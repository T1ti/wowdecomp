"""Compares whole folders of written PM4 files (pm4gen.py's or the C++ tool's) with the recorded ones, or checks that they are sound.

    python -I compare_files.py DIR [X_Y ...] [--against DIR2]     (against PM4_DATA by default)
        Per tile the chunks that differ, "bytes wrong / longer length", and the floors paired by shape; then the totals. Only tiles that
        both folders have. pm4diff.py says which fields they are.
    python -I compare_files.py --check DIR [X_Y ...]              (any map, no recorded file; exit code 1 when a file is unsound)
        Every rule that all recorded files keep: chunks, contiguous index windows, links and their counterparts, walkable floors inside
        the tile, one minimal quadtree over its 512 x 512 cells, contacts on open leaves.
"""
import collections
import concurrent.futures
import glob
import os
import re
import sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import numpy as np
import pm4lib

WORKERS = 6
TERRAIN = {'MPRL', 'MPRR', 'MSHD'}
CHUNKS = ('MVER', 'MPRL', 'MPRR', 'MDBH', 'MSHD', 'MSPV', 'MSPI', 'MSCN', 'MSLK', 'MSVT', 'MSVI', 'MSUR', 'MDOS', 'MDSF')
CORNER = 0.006      # yd: floors pair when each corner of one is this close to one of the other's
OUTSIDE = 0.02      # yd: a corner this far outside its tile is still sound (TILE_ON and the corner pool)
WALKABLE = 0.601   # the limit is 0.601815, but it is asked of the polygon, and the file has the normal of a joined one's plane


def files(folder):
    """{(x, y): path} of a folder's tiles, whatever the map."""
    found = ((re.search(r'_(\d+)_(\d+)\.pm4$', p, re.I), p) for p in glob.glob(os.path.join(folder, '*.pm4')))
    return {(int(m[1]), int(m[2])): p for m, p in found if m}


# ================================================================ comparing

def floors(pm4):
    """Every floor's corners, in file order."""
    return [pm4.polygon(i) for i in range(len(pm4.msur))]


def pair(ours, theirs):
    """How many floors of each side the other lacks: same corner count, every corner in order within CORNER, one to one."""
    left = collections.defaultdict(list)
    for q in ours:
        left[(len(q), *np.floor(q.mean(0) / 0.05).astype(int))].append(q)
    missed = 0
    for q in theirs:
        cell, hit = np.floor(q.mean(0) / 0.05).astype(int), None
        for d in np.ndindex(3, 3, 3):
            near = left.get((len(q), *(cell + d - 1)), ())
            hit = next((k for k, p in enumerate(near) if any(np.abs(np.roll(p, r, 0) - q).max() < CORNER for r in range(len(q)))), None)
            if hit is not None:
                del near[hit]
                break
        missed += hit is None
    return missed, sum(map(len, left.values()))


def compare(args):
    tile, a, b = args
    if not os.path.getsize(a) or not os.path.getsize(b):
        same = os.path.getsize(a) == os.path.getsize(b)
        return tile, {} if same else {'(empty)': (0, 0)}, 0, 0, 0
    if open(a, 'rb').read() == open(b, 'rb').read():
        return tile, {}, 0, 0, len(pm4lib.Pm4(b).msur)
    ours, theirs = pm4lib.Pm4(a), pm4lib.Pm4(b)
    wrong = {}
    if [c for c, _ in ours.raw] != [c for c, _ in theirs.raw]:
        wrong['(order)'] = (0, 0)
    for name in dict.fromkeys([*theirs.c, *ours.c]):
        p, q = (b''.join(f.c.get(name, [])) for f in (ours, theirs))
        n = min(len(p), len(q))
        bytes_ = int((np.frombuffer(p, 'u1', n) != np.frombuffer(q, 'u1', n)).sum()) + abs(len(p) - len(q))
        if bytes_:
            wrong[name] = bytes_, max(len(p), len(q))
    missed, false = pair(floors(ours), floors(theirs)) if {'MSVT', 'MSVI', 'MSUR'} & set(wrong) else (0, 0)
    return tile, wrong, missed, false, len(theirs.msur)


def compare_all(folder, against, tiles):
    ours, theirs = files(folder), files(against)
    wanted = sorted(t for t in tiles or ours if t in ours and t in theirs)
    for t in sorted(set(tiles or ours) - set(wanted)):
        print('%d_%d: not in %s' % (*t, folder if t not in ours else against))
    total = collections.Counter()
    with concurrent.futures.ProcessPoolExecutor(WORKERS) as pool:
        for (x, y), wrong, missed, false, n in pool.map(compare, [(t, ours[t], theirs[t]) for t in wanted], chunksize=2):
            total.update(tiles=1, identical=not wrong, terrain=bool(wrong) and set(wrong) <= TERRAIN, floors=n, missed=missed, false=false)
            print('%-6s %s' % ('%d_%d' % (x, y), ', '.join('%s %d / %d' % (k, *v) for k, v in wrong.items()) or 'identical') +
                  ('; floors missed %d, false %d of %d' % (missed, false, n) if missed or false else ''), flush=True)
    print('%(tiles)d tiles: %(identical)d identical, %(terrain)d more but for MPRL, MPRR and MSHD; %(floors)d floors, %(missed)d missed, %(false)d false' % total)
    return total['identical'] == total['tiles']


# ================================================================ checking

def window(first, count, size):
    """Windows back to back that use up a chunk."""
    first, count = first.astype(np.int64), count.astype(np.int64)
    return bool(np.array_equal(first, np.cumsum(count) - count) and count.sum() == size)


def quadtree(raw, leaf, say):
    """The leaves cover 512 x 512 cells once, every node hangs in the tree once, and no four leaves of one type could be one."""
    if len(raw) < 256:
        say('MPRR has %d nodes, under the 256 roots' % len(raw))
        return
    inner = np.flatnonzero(~leaf)
    kids = raw[inner].astype(np.int64)
    if kids.size and (kids.min() < 256 or kids.max() >= len(raw)):
        say('MPRR child out of range')
        return
    if not np.array_equal(np.sort(kids.ravel()), np.arange(256, len(raw))):
        say('MPRR nodes not in the tree exactly once')
        return
    x0, y0, x1, y1 = (raw[:, 2] & 0xFFFF).astype(int), (raw[:, 2] >> 16).astype(int), (raw[:, 3] & 0xFFFF).astype(int), (raw[:, 3] >> 16).astype(int)
    # where each node's square is, from the roots down
    X, Y, S = np.zeros((3, len(raw)), int)
    k = np.arange(256)
    X[:256], Y[:256], S[:256] = k % 16 * 32, k // 16 * 32, 32
    level = k[~leaf[:256]]
    while len(level):
        half = S[level] // 2
        if half.min() < 1:
            say('MPRR square under one cell')
            return
        for q, (dx, dy) in enumerate(((0, 0), (1, 0), (1, 1), (0, 1))):
            c = raw[level, q].astype(int)
            X[c], Y[c], S[c] = X[level] + dx * half, Y[level] + dy * half, half
        level = raw[level].astype(int).ravel()
        level = level[~leaf[level]]
    at = np.flatnonzero(leaf)
    bad = (x0[at] != X[at]) | (y0[at] != Y[at]) | (x1[at] != X[at] + S[at] - 1) | (y1[at] != Y[at] + S[at] - 1)
    if bad.any():
        say('MPRR: %d leaves are not the squares their place in the tree gives' % bad.sum())
    types = np.where(leaf, raw[:, 0] >> 24, 0)
    if len(kids):
        t = types[kids]
        merged = np.all(leaf[kids], 1) & np.all(t == t[:, :1], 1)
        if merged.any():
            say('MPRR: %d nodes with four leaves of one type' % merged.sum())
    odd = set(np.unique(types[at]).tolist()) - {0x03, 0x05, 0x09, 0x11, 0x19, 0x29}
    if odd:
        say('MPRR leaf types ' + ' '.join('0x%02X' % t for t in sorted(odd)))


def leaf_order(raw, leaf):
    """The leaves depth-first, the order MPRL's windows follow."""
    out, stack = [], list(range(255, -1, -1))
    while stack:
        k = stack.pop()
        if leaf[k]:
            out.append(k)
        else:
            stack.extend(raw[k, ::-1].tolist())
    return np.array(out, int)


def check(args):
    """(tile, what is wrong with its file, its counts, its links over the border (tile, target))."""
    (x, y), path = args
    wrong, border = [], []
    say = wrong.append
    if not os.path.getsize(path):
        return (x, y), wrong, {'empty': 1}, border
    try:
        p = pm4lib.Pm4(path)
        used = sum(8 + len(d) for _, d in p.raw)
        if used != os.path.getsize(path):
            say('chunks end at %d of %d bytes' % (used, os.path.getsize(path)))
        order = [c for c, _ in p.raw if c not in ('MDBI', 'MDBF')]
        if tuple(order) != CHUNKS:
            say('chunk order ' + ' '.join(order))
        for name, size in dict(MSUR=32, MSLK=20, MPRL=24, MPRR=16, MSVT=12, MSPV=12, MSCN=12, MSVI=4, MSPI=4, MDSF=8, MDOS=8, MSHD=32).items():
            if len(p.c.get(name, [b''])[0]) % size:
                say(name + ' is not whole records')
        n = len(p.msur)
        for name, v in (('MSVT', p.msvt), ('MSPV', p.mspv), ('MSCN', p.mscn), ('MSUR', p.msur['nrm']), ('MSUR d', p.msur['d']), ('MPRL', p.mprl['p'])):
            if not np.isfinite(v).all():
                say(name + ' holds numbers that are not finite')
        # floors
        if not window(p.msur['first'], p.msur['n'], len(p.msvi)):
            say('MSVI windows are not back to back')
        if not window(p.msur['firstLink'], p.msur['nlinks'], len(p.mslk)):
            say('MSLK windows are not back to back')
        if n and p.msur['n'].min() < 3:
            say('floors under 3 corners')
        if len(p.msvi) and p.msvi.max() >= len(p.msvt):
            say('MSVI out of range')
        elif not np.array_equal(np.unique(p.msvi), np.arange(len(p.msvt))):
            say('MSVT corners no floor uses')
        dry = p.msur['cls'] & 4 == 0
        steep = dry & (p.msur['nrm'][:, 2] < WALKABLE)
        if steep.any():
            say('%d floors too steep, normal z from %.4f' % (steep.sum(), p.msur['nrm'][steep, 2].min()))
        if n and abs(np.linalg.norm(p.msur['nrm'].astype(float), axis=1) - 1).max() > 1e-5:
            say('MSUR normals not of length 1')
        if n and p.msur['pad'].any():
            say('MSUR 0x03 is not 0')
        low = np.array([y, x]) * pm4lib.TILE
        if len(p.msvt):
            out = np.maximum(low - p.msvt[:, :2], p.msvt[:, :2] - low - pm4lib.TILE).max()
            if out > OUTSIDE:
                say('corners up to %.3f yd outside the tile' % out)
        # links
        links = p.mslk
        ids = np.zeros(0, int)
        if len(links):
            first, count = p.portal_window()
            has, owner = first >= 0, p.link_owner() if window(p.msur['firstLink'], p.msur['nlinks'], len(links)) else None
            if not window(first[has], count[has], len(p.mspi)) or count[~has].any():
                say('MSPI windows are not back to back')
            shared = links['flags'] & 1 > 0
            if (shared == has).any() or has.any() and count[has].min() < 4:
                say('links with a shared edge and a portal, neither, or a portal under 4 corners')
            seen = np.unique(links['conn'], return_index=True)
            if not np.array_equal(seen[0], np.arange(len(seen[0]))) or np.any(np.diff(seen[1]) < 0):
                say('MSLK connection ids are not numbered by first use')
            ids = seen[0]
            tile = links['tile']
            if (tile >> 16 != 0xFFFF).any():
                say('MSLK tile without 0xFFFF')
            if owner is not None:
                if (links['edge'] >= p.msur['n'][owner]).any():
                    say('MSLK edge out of range')
                own = tile & 0xFFFF == (y << 8 | x)
                target = links['ref'].astype(np.int64)
                if (target[own] >= n).any():
                    say('MSLK target out of range')
                else:
                    pairs = owner[own].astype(np.int64) * 65536 + target[own]
                    back = target[own] * 65536 + owner[own]
                    lone = ~np.isin(back, pairs)
                    if lone.any():
                        say('%d links inside the tile without a counterpart' % lone.sum())
                    if len(np.unique(pairs)) != len(pairs) or (owner[own] == target[own]).any():
                        say('a floor linked twice to another one, or to itself')
                u = np.unique(np.c_[tile[~own] & 0xFFFF, target[~own]], axis=0)
                border = [((int(t) & 0xFF, int(t) >> 8), int(k)) for t, k in u]
                far = [t for t, _ in border if max(abs(t[0] - x), abs(t[1] - y)) != 1]
                if far:
                    say('links to tiles that are not beside it: ' + ' '.join('%d_%d' % t for t in sorted(set(far))))
        elif len(p.mspi):
            say('MSPI without links')
        if len(p.mspi) and p.mspi.max() >= len(p.mspv):
            say('MSPI out of range')
        if len(p.mscn) != n + len(ids):
            say('MSCN holds %d points for %d floors and %d connections' % (len(p.mscn), n, len(ids)))
        # terrain
        raw, leaf = p.mprr_nodes()
        if len(raw):
            before = len(wrong)
            quadtree(raw, leaf, say)
            if len(wrong) == before:
                at = leaf_order(raw, leaf)
                count = raw[at, 0] >> 16 & 0xFF
                start, some = raw[at, 0] & 0xFFFF, count > 0
                # the first index is 16 bits wide; an empty leaf's is 0
                if (start[some] != (np.cumsum(count) - count)[some] & 0xFFFF).any() or start[~some].any() or count.sum() != len(p.mprl):
                    say('MPRL windows are not back to back')
                else:
                    on = np.repeat(raw[at, 0] >> 24, count)
                    if (on & 0x10).any():
                        say('contacts on covered leaves')
        elif len(p.mprl):
            say('MPRL without MPRR')
        if len(p.mprl):
            c = p.mprl
            if c['surface'].max() >= n:
                say('MPRL floor out of range')
            elif (c['edge'] >= p.msur['n'][c['surface']]).any() or c['edge'].min() < -1:
                say('MPRL edge out of range')
            if (c['tile'] != (y << 8 | x)).any() or (c['inside3fff'] != np.where(c['edge'] < 0, 0x3FFF, 0)).any():
                say('MPRL tile id or 0x16')
        # destructible buildings
        if len(p.mdsf) and (p.mdsf[:, 0].max() >= n or p.mdsf[:, 1].max() >= len(p.mdos) or np.any(np.diff(p.mdsf[:, 0].astype(int)) < 0)):
            say('MDSF out of range or not sorted')
        return (x, y), wrong, dict(tiles=1, floors=n, links=len(links), contacts=len(p.mprl), leaves=int(leaf.sum())), border
    except Exception as e:      # a file so broken that it cannot be read
        return (x, y), wrong + ['unreadable: %r' % e], {'tiles': 1}, border


def check_all(folder, tiles):
    have = files(folder)
    wanted = sorted(t for t in tiles or have if t in have)
    total, unsound, floors_of, over = collections.Counter(), 0, {}, []
    with concurrent.futures.ProcessPoolExecutor(WORKERS) as pool:
        for tile, wrong, counts, border in pool.map(check, [(t, have[t]) for t in wanted], chunksize=2):
            total.update(counts)
            floors_of[tile] = counts.get('floors', 0)
            over += [(tile, *b) for b in border]
            if wrong:
                unsound += 1
                print('%d_%d: %s' % (*tile, '; '.join(wrong)), flush=True)
    bad, missing = collections.Counter(), 0
    for tile, target, k in over:
        if target not in floors_of:
            missing += 1                # a neighbour that was not checked
        elif k >= floors_of[target]:
            bad[tile, target] += 1
    for (tile, target), k in sorted(bad.items()):
        print('%d_%d: %d links to floors that %d_%d does not have' % (*tile, k, *target))
    unsound += len({tile for tile, _ in bad})
    print('%d files, %d of them empty: %d floors, %d links, %d contacts, %d terrain leaves; %d linked floors in other tiles, %d of them in tiles not here; %s' %
          (len(wanted), total['empty'], total['floors'], total['links'], total['contacts'], total['leaves'], len(over), missing,
           'all sound' if not unsound else '%d unsound' % unsound))
    return not unsound


def main():
    args, against = sys.argv[1:], pm4lib.DATA
    checking = '--check' in args
    if checking:
        args.remove('--check')
    if '--against' in args:
        k = args.index('--against')
        against = args[k + 1]
        del args[k:k + 2]
    if not args or not os.path.isdir(args[0]):
        sys.exit(__doc__)
    tiles = [tuple(map(int, t.split('_'))) for t in args[1:]]
    good = check_all(args[0], tiles) if checking else compare_all(args[0], against, tiles)
    sys.exit(0 if good else 1)


if __name__ == '__main__':
    main()
