"""Lists the PM4 cases no rule explains yet, with world coordinates and an editor command to look at each.

    set PM4_DATA=...   (and WOW_CLIENT_ROOT for nothing here)
    python -I odd_cases.py > ..\\..\\docs\\PM4-odd-cases.md

Each line gives the tile, the world position (x y z), and a `camGoto` line for WowEditCommands.txt (camera 40 yd
south and 30 yd above the spot, looking north and down). docs/PM4.md explains each category.
"""
import os
import sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import collections
import numpy as np
from pm4lib import *

LIMIT = 8  # examples per category and tile


def goto(w):
    return 'camGoto %.1f %.1f %.1f 0 -35' % (w[0] - 40.0, w[1], w[2] + 30.0)


def cell_world(tx, ty, cx, cy, z):
    return (ORIGIN - ty * TILE - (cy + 0.5) * CELL, ORIGIN - tx * TILE - (cx + 0.5) * CELL, z)


def label(mask):
    lab = np.zeros(mask.shape, np.int32)
    n = 0
    H, W = mask.shape
    for y0, x0 in zip(*np.nonzero(mask)):
        if lab[y0, x0]:
            continue
        n += 1
        st = [(y0, x0)]
        lab[y0, x0] = n
        while st:
            y, x = st.pop()
            for dy, dx in ((1, 0), (-1, 0), (0, 1), (0, -1), (1, 1), (1, -1), (-1, 1), (-1, -1)):
                yy, xx = y + dy, x + dx
                if 0 <= yy < H and 0 <= xx < W and mask[yy, xx] and not lab[yy, xx]:
                    lab[yy, xx] = n
                    st.append((yy, xx))
    return lab, n


def clusters(mask, tx, ty, H, inner, limit=LIMIT):
    lab, n = label(mask)
    if not n:
        return []
    sizes = np.bincount(lab.ravel())[1:]
    out = []
    for k in np.argsort(-sizes)[:limit]:
        ys, xs = np.nonzero(lab == k + 1)
        cx, cy = xs.mean(), ys.mean()
        z = float(adt_height(H, inner, np.array([cx / 4]), np.array([cy / 4]))[0]) if H is not None else 0.0
        out.append((int(sizes[k]), cell_world(tx, ty, cx, cy, z)))
    return out


def poly_centroid(P):
    A = 0.0
    C = np.zeros(3)
    for k in range(1, len(P) - 1):
        a = 0.5 * np.linalg.norm(np.cross(P[k] - P[0], P[k + 1] - P[0]))
        A += a
        C += a * (P[0] + P[k] + P[k + 1]) / 3
    return C / A if A > 0 else P.mean(0)


sections = collections.OrderedDict()


def add(section, line):
    sections.setdefault(section, []).append(line)


# ---- tiles whose terrain matches the bake (MPRL on the ADT ground) vs changed since
agree = []
for x, y, f in tiles():
    p = Pm4(f)
    if not p.raw or not len(p.mprl):
        continue
    g = adt_grid(x, y)
    if g is None:
        continue
    H, inner, _, _ = g
    q = p.mprl['p'].astype(np.float64)
    gz = adt_height(H, inner, (q[:, 0] - x * TILE) / ADT_CELL, (q[:, 2] - y * TILE) / ADT_CELL)
    dz = q[:, 1] - gz
    med = float(np.median(np.abs(dz)))
    agree.append(((x, y), med))
    if med > 1.0:
        worst = int(np.argmax(np.abs(dz)))
        w = placement_world(q[worst])
        add('Terrain changed since the bake (MPRL median |dz| > 1 yd)',
            'tile %d_%d: median |dz| %.1f yd, worst %.1f yd at %.1f %.1f %.1f; `%s`' % (x, y, med, dz[worst], w[0], w[1], w[2], goto(w)))
good = [t for t, m in agree if m < 0.1]

# ---- terrain cells
for (x, y) in good:
    p = Pm4(pm4_path(x, y))
    if not p.mprr_bytes:
        continue
    H, inner, holes, flags = adt_grid(x, y)
    T, L = p.type_raster()
    mn = cell_min_normal_z(H, inner)
    extra = (T == 5) & (mn >= 0.6)
    for size, w in clusters(extra, x, y, H, inner, 4):
        if size >= 6:
            add('Extra steep cells (type 0x05 on ground the slope rule calls walkable)',
                'tile %d_%d: %d cells around %.1f %.1f %.1f; `%s`' % (x, y, size, w[0], w[1], w[2], goto(w)))
    R = adt_liquid(x, y)
    M = np.kron(R['mask'], np.ones((4, 4), bool))
    for size, w in clusters(((T & 8) > 0) & ~M, x, y, H, inner, 3):
        add('Liquid cells with no MH2O under them',
            'tile %d_%d: %d cells around %.1f %.1f %.1f; `%s`' % (x, y, size, w[0], w[1], w[2], goto(w)))
    Wh = np.kron(R['hmax'], np.ones((4, 4)))
    bad = ((T & 8) > 0) & M & (np.abs(L - 4 * Wh) >= 1)
    for size, w in clusters(bad, x, y, H, inner, 3):
        add('Liquid cells whose stored height is off the MH2O height',
            'tile %d_%d: %d cells around %.1f %.1f %.1f; `%s`' % (x, y, size, w[0], w[1], w[2], goto(w)))
    for tv, name in ((0x19, 'Type 0x19 cells (liquid + object, unexplained)'), (0x29, 'Type 0x29 cells (liquid, object in it)')):
        for size, w in clusters(T == tv, x, y, H, inner, 2):
            add(name, 'tile %d_%d: %d cells around %.1f %.1f %.1f; `%s`' % (x, y, size, w[0], w[1], w[2], goto(w)))

# ---- objects and contacts
miss_tiles = collections.Counter()
for x, y, f in tiles():
    p = Pm4(f)
    if not len(p.msur):
        continue
    me = 0xFFFF0000 | (y << 8) | x
    for i in np.where(p.msur['cls'] >= 20)[0][:LIMIT]:
        w = world(p.polygon(i)).mean(0)
        add('MSUR classes 20/21 (steep bit 0x04 on a WMO surface)',
            'tile %d_%d: MSUR %d class %d at %.1f %.1f %.1f; `%s`' % (x, y, i, p.msur['cls'][i], w[0], w[1], w[2], goto(w)))
    # MSCN centroid shifts, the largest per tile
    shifts = []
    for i in range(len(p.msur)):
        P = p.polygon(i)
        d = np.linalg.norm(p.mscn[i, :2] - poly_centroid(P)[:2])
        if d > 0.15:
            shifts.append((d, i))
    if shifts and (x, y) in [(22, 18), (0, 0), (23, 18), (31, 22), (42, 49), (17, 51)]:
        for d, i in sorted(shifts)[-3:]:
            w = world(p.polygon(i)).mean(0)
            add('MSCN polygon points off the area centroid',
                'tile %d_%d: MSUR %d off by %.2f yd (%d of %d polygons off > 0.15) at %.1f %.1f %.1f; `%s`' % (
                    x, y, i, d, len(shifts), len(p.msur), w[0], w[1], w[2], goto(w)))
    own = p.link_owner()
    first, cnt = p.portal_window()
    for flag, name in ((0x04, 'MSLK flag 0x04 (target edge not collinear)'), (0x10, 'MSLK bit 0x10 (WMO-only, unexplained)')):
        js = np.where((p.mslk['flags'] & flag) > 0)[0]
        if len(js) and (x, y) in [(0, 0), (22, 18), (42, 49), (17, 51)]:
            for j in js[:3]:
                w = world(p.polygon(own[j])).mean(0)
                add(name, 'tile %d_%d: MSLK %d (flags 0x%02x) from MSUR %d to %d at %.1f %.1f %.1f; `%s`' % (
                    x, y, j, p.mslk['flags'][j], own[j], p.mslk['ref'][j], w[0], w[1], w[2], goto(w)))
    for j in np.where(p.mslk['tile'] != me)[0]:
        tx, ty = int(p.mslk['tile'][j] & 0xFF), int((p.mslk['tile'][j] >> 8) & 0xFF)
        if not os.path.exists(pm4_path(tx, ty)) or os.path.getsize(pm4_path(tx, ty)) == 0:
            miss_tiles[((x, y), (tx, ty))] += 1
    # MPRL far from the ground or off their edge
    if len(p.mprl) and (x, y) in good:
        H, inner, _, _ = adt_grid(x, y)
        q = p.mprl['p'].astype(np.float64)
        gz = adt_height(H, inner, (q[:, 0] - x * TILE) / ADT_CELL, (q[:, 2] - y * TILE) / ADT_CELL)
        dz = q[:, 1] - gz
        for k in np.argsort(-np.abs(dz))[:3]:
            if abs(dz[k]) > 2:
                w = placement_world(q[k])
                add('MPRL contacts far from the ADT ground (> 2 yd)',
                    'tile %d_%d: MPRL %d (MSUR %d, edge %d) %.1f yd from the ground at %.1f %.1f %.1f; `%s`' % (
                        x, y, k, p.mprl['surface'][k], p.mprl['edge'][k], dz[k], w[0], w[1], w[2], goto(w)))
for ((x, y), (tx, ty)), n in sorted(miss_tiles.items(), key=lambda kv: -kv[1])[:20]:
    add('Cross-tile links to missing or empty tiles', 'tile %d_%d -> %d_%d: %d links' % (x, y, tx, ty, n))

# ---- MSUR 0x1C without a MODF match, and the destructibles' gaps (00_00)
for x, y, f in tiles():
    p = Pm4(f)
    o = objects(x, y)
    if not len(p.msur) or o is None:
        continue
    zs = set()
    for dx in (-1, 0, 1):
        for dy in (-1, 0, 1):
            oo = objects(x + dx, y + dy)
            if oo:
                zs |= set(np.float32(m['pos'][1]).view(np.uint32).item() for m in oo['modf'])
    for key in set(p.msur['objZ'].tolist()) - {0} - zs:
        i = int(np.where(p.msur['objZ'] == key)[0][0])
        w = world(p.polygon(i)).mean(0)
        add('MSUR 0x1C with no MODF height in the tile or its neighbours (object moved or removed since the bake?)',
            'tile %d_%d: 0x1C = %.3f (%d surfaces) at %.1f %.1f %.1f; `%s`' % (
                x, y, np.uint32(key).view(np.float32), int(np.sum(p.msur['objZ'] == key)), w[0], w[1], w[2], goto(w)))

p = Pm4(pm4_path(0, 0))
o = objects(0, 0)
uid = {m['uid']: m for m in o['modf']}
states = collections.defaultdict(set)
for s, d in p.mdsf.tolist():
    u, st = p.mdos[d]
    states[int(u)].add(int(st))
for u, ss in sorted(states.items()):
    m = uid.get(u)
    if m:
        w = placement_world(np.array(m['pos']))
        add('Destructible buildings on 00_00 (states with surfaces)',
            '%s uid %d: states %s at %.1f %.1f %.1f; `%s`' % (m['file'].split(chr(92))[-1], u, sorted(ss), w[0], w[1], w[2], goto(w)))

# ---- MSHD groups
groups = collections.defaultdict(list)
for x, y, f in tiles():
    p = Pm4(f)
    if p.raw and int(p.mshd[1]) != 1:
        groups[int(p.mshd[1])].append('%d_%d (a=%d c=%d)' % (x, y, p.mshd[0], p.mshd[2]))
for b, ts in sorted(groups.items(), key=lambda kv: -len(kv[1])):
    if len(ts) > 1:
        add('MSHD b values shared by several tiles', 'b = %d: %s' % (b, ', '.join(ts)))

print('# PM4 odd cases\n')
print('Generated by `Tools/PM4Research/odd_cases.py`; see `docs/PM4.md` for each category. To look at one, put its')
print('`camGoto` line (with `viewToggle Pathing 1`) in `WowEditCommands.txt` next to WowEdit64.exe, or type it in the')
print('console. Tiles where the terrain matches the bake: %s.\n' % ', '.join('%d_%d' % t for t in good))
for name, lines in sections.items():
    print('## %s\n' % name)
    for line in lines[:40]:
        print('- ' + line)
    if len(lines) > 40:
        print('- ... %d more' % (len(lines) - 40))
    print()
