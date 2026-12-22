"""Chunk-by-chunk diff of pm4gen.py's reference PM4 against Blizzard's file (docs/PM4.md, "Reference generator").

    set PM4_DATA=...  and  WOW_CLIENT_ROOT=<extracted client>
    python -I pm4diff.py 32_23              (all stages)
    python -I pm4diff.py 32_23 --stage mprr  (one stage: mprr, mscn, mprl, floors, layout, mslk)
    python -I pm4diff.py 29_18 --refit-scale (refit the M2 scales the Cataclysm _obj0 re-quantized)

Each stage is scored on its own: a stage that needs upstream data (MPRL needs the polygons and the MPRR leaves, MSCN
the polygons and links) is fed Blizzard's own upstream chunks, so an error upstream does not count twice. The last
lines give the end-to-end polygon score (generated WMO and M2 floors against the file's polygons).
"""
import os
import sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import collections
import time
import numpy as np
from pm4lib import *
import pm4gen as G

# Placements on the original tiles that the bake did not see (no PM4 polygon and no terrain cover on them; see
# docs/PM4.md, "Comparison sources"). Left out of every generated stage.
NOT_BAKED_MODELS = ('FENCE_GHOSTLANDS04.M2', 'FENCE_GHOSTLANDS02.M2', 'EXCAVATIONROPE.M2')
# 32_23: the 11 WestfallBarrel01 at scale 8.5 (10 inside windmill caps, 1103920 on the ground): no polygon on their
# 24 yd2 tops and no terrain cover under the one on the ground
NOT_BAKED_UIDS = {1103920, 1113036, 1113216, 1113554, 1111406, 1113042, 1113219, 1113410, 1106817, 1106820, 1106810}


def baked_objects(x, y):
    return [o for o in G.objects(x, y) if o['m']['uid'] not in NOT_BAKED_UIDS
            and o['m']['file'].split('\\')[-1].upper() not in NOT_BAKED_MODELS]


def point_triangle_distance(P, T):
    """Distance from each point (n, 3) to the nearest of the triangles (m, 3, 3): (n,)."""
    best = np.full(len(P), np.inf)
    if not len(P) or not len(T):
        return best
    a, b, c = T[:, 0], T[:, 1], T[:, 2]
    n = np.cross(b - a, c - a)
    ln = np.linalg.norm(n, axis=1)
    ok = ln > 1e-12
    a, b, c, n = a[ok], b[ok], c[ok], n[ok] / ln[ok, None]
    for i, q in enumerate(P):
        d = q - a
        h = np.einsum('ij,ij->i', d, n)
        f = q - h[:, None] * n
        inside = np.ones(len(a), bool)
        for u, v in ((a, b), (b, c), (c, a)):
            inside &= np.einsum('ij,ij->i', np.cross(v - u, f - u), n) >= -1e-9
        dist = np.where(inside, np.abs(h), np.inf)
        for u, v in ((a, b), (b, c), (c, a)):
            e = v - u
            t = np.clip(np.einsum('ij,ij->i', q - u, e) / np.maximum(np.einsum('ij,ij->i', e, e), 1e-18), 0, 1)
            dist = np.minimum(dist, np.linalg.norm(u + t[:, None] * e - q, axis=1))
        best[i] = dist.min()
    return best


REFERENCE_TOL = 0.03       # yd: a file corner lies on the placed collision
REFERENCE_SHARE = 0.95     # share of an object's file polygons that must lie on it


def reference_m2s(x, y, p, objs):
    """docs/PM4.md "Comparison sources": an M2 is a usable reference only where the _obj0 placement still matches the
    model the bake used. A file class-3 polygon is explained by an M2 when all its corners lie within REFERENCE_TOL of
    that M2's placed collision faces (cut corners lie on the faces too); an unexplained polygon goes to the M2 whose
    faces are nearest to its corners (mean distance) among those whose box holds its centroid. Status per M2:
    'reference' when it explains at least REFERENCE_SHARE of its polygons; 'model changed' when not; 'no file polygon'
    when it has none but floors are generated for it (not baked, or no walkable collision in the bake's model).
    Returns ({uid: status}, set of MSUR indices of the polygons that belong to the left-out M2s)."""
    oi = np.flatnonzero(p.msur['cls'] == 3)
    polys = [p.polygon(i) for i in oi]
    cen = np.array([P.mean(0) for P in polys]) if polys else np.zeros((0, 3))
    m2 = [o for o in objs if o['kind'] == 'm2' and len(o['tris'])]
    stored = [G.to_stored(o['tris']) for o in m2]
    boxes = [(S.reshape(-1, 3).min(0) - 0.05, S.reshape(-1, 3).max(0) + 0.05) for S in stored]
    E = collections.Counter()
    U = collections.defaultdict(list)
    for k, P in enumerate(polys):
        cand = [j for j, (lo, hi) in enumerate(boxes) if np.all((cen[k] >= lo) & (cen[k] <= hi))]
        if not cand:
            continue
        d = {j: point_triangle_distance(P, stored[j]) for j in cand}
        ok = [j for j in cand if np.all(d[j] <= REFERENCE_TOL)]
        if ok:
            for j in ok:
                E[j] += 1
        else:
            U[min(cand, key=lambda j: d[j].mean())].append(int(oi[k]))
    status, drop = {}, set()
    for j, o in enumerate(m2):
        e, u = E[j], len(U[j])
        if e + u == 0:
            if G.m2_floors(x, y, o):
                status[o['m']['uid']] = 'no file polygon'
        elif e / (e + u) >= REFERENCE_SHARE:
            status[o['m']['uid']] = 'reference'
        else:
            status[o['m']['uid']] = 'model changed'
            drop.update(U[j])
    # the polygons a left-out M2 explains go too, unless a reference M2 explains them as well
    ref = [j for j, o in enumerate(m2) if status.get(o['m']['uid']) == 'reference']
    for k, P in enumerate(polys):
        owners = [j for j, (lo, hi) in enumerate(boxes) if np.all((cen[k] >= lo) & (cen[k] <= hi))
                  and np.all(point_triangle_distance(P, stored[j]) <= REFERENCE_TOL)]
        if owners and not any(j in ref for j in owners) and any(status.get(m2[j]['m']['uid']) != 'reference' for j in owners):
            drop.add(int(oi[k]))
    return status, drop


def line(name, a, b, extra=''):
    print('  %-58s %8d / %-8d %6.4f %s' % (name, a, b, a / b if b else 0, extra))


def diff_mprr(x, y, p, objs):
    t0 = time.time()
    T, Lq, det = G.terrain_types(x, y, objs)
    if T is None:
        print('  no root ADT: terrain not generated')
        return None
    nodes, order = G.build_mprr(T, Lq)
    A, Lr = p.type_raster()
    raw, leaf = p.mprr_nodes()
    print('MPRR (%.1f s)' % (time.time() - t0))
    line('cells: type equal', int((T == A).sum()), T.size)
    for name, m in (('walkable/steep (0x03/0x05) where Blizzard has one', (A == 3) | (A == 5)),
                    ('liquid bit 0x08 equal', np.ones_like(A, bool)), ('cover bit 0x10 equal', np.ones_like(A, bool))):
        if 'liquid' in name:
            line(name, int(((T & 8) == (A & 8)).sum()), T.size)
        elif 'cover' in name:
            r, g = (A & 0x10) > 0, (T & 0x10) > 0
            line(name, int((r == g).sum()), T.size, 'IoU %.4f (Blizzard %d, generated %d)' % ((r & g).sum() / max((r | g).sum(), 1), r.sum(), g.sum()))
        else:
            line(name, int((T[m] == A[m]).sum()), int(m.sum()))
    both = ((T & 8) > 0) & ((A & 8) > 0)
    line('liquid height (quarter yards) equal where both liquid', int((Lq[both] == Lr[both]).sum()), int(both.sum()))
    conf = collections.Counter(zip(A.ravel().tolist(), T.ravel().tolist()))
    print('  confusion (Blizzard -> generated): ' + ', '.join('%#x->%#x %d' % (a, b, n) for (a, b), n in sorted(conf.items()) if a != b))
    same_tree = len(nodes) == len(raw) and bool(np.all((nodes[:, 1:] == raw[:, 1:]) | ~leaf[:, None])) and \
        bool(np.all(nodes[~leaf] == raw[~leaf])) and bool(np.all((nodes[leaf, 0] >> 24) == (raw[leaf, 0] >> 24)))
    line('quadtree nodes (count)', min(len(nodes), len(raw)), max(len(nodes), len(raw)), 'identical tree' if same_tree else '')
    # the tree given Blizzard cell types: checks the builder alone
    n2, _ = G.build_mprr(A, np.where((A & 8) > 0, Lr, -1))
    ident = len(n2) == len(raw) and bool(np.all(n2[~leaf] == raw[~leaf])) and bool(np.all(n2[leaf][:, 1:] == raw[leaf][:, 1:])) and \
        bool(np.all((n2[leaf, 0] >> 24) == (raw[leaf, 0] >> 24)))
    line('quadtree rebuilt from Blizzard\'s cell types: identical nodes', int(ident), 1)
    return T, Lq, det


def blizzard_leaves(p):
    raw, leaf = p.mprr_nodes()
    order = []

    def walk(k):
        if leaf[k]:
            order.append(k)
            return
        for c in raw[k]:
            walk(int(c))
    for r in range(256):
        walk(r)
    return G.leaf_list(raw, order), raw, leaf


def mprl_owner(p, raw, leaf):
    owner = np.full(len(p.mprl), -1)
    for k in np.flatnonzero(leaf):
        f, c = int(raw[k][0] & 0xFFFF), int((raw[k][0] >> 16) & 0xFF)
        owner[f:f + c] = k
    return owner


def m2_cut_triangles(x, y, p, objs):
    """File class-3 triangles with a corner that is no placed M2 collision vertex (tile borders apart): the cut pieces."""
    V = np.unique(np.round(np.vstack([G.to_stored(o['tris']).reshape(-1, 3) for o in objs if o['kind'] == 'm2' and len(o['tris'])]), 3), axis=0)         if any(o['kind'] == 'm2' and len(o['tris']) for o in objs) else np.zeros((0, 3))
    grid = collections.defaultdict(list)
    for k, v in enumerate(V):
        grid[tuple(np.floor(v[:2] / 0.01).astype(int))].append(k)

    def on_vertex(q):
        c = np.floor(q[:2] / 0.01).astype(int)
        return any(np.linalg.norm(V[k] - q) < 0.006 for dx in (-1, 0, 1) for dy in (-1, 0, 1) for k in grid.get((c[0] + dx, c[1] + dy), ()))
    b0, b1 = y * TILE, x * TILE
    out = set()
    for i in np.flatnonzero((p.msur['cls'] == 3) & (p.msur['n'] == 3)):
        if any(not on_vertex(q) and min(abs(q[0] - b0), abs(q[0] - b0 - TILE), abs(q[1] - b1), abs(q[1] - b1 - TILE)) > 0.01
               for q in p.polygon(i)):
            out.add(int(i))
    return out


def diff_mscn(x, y, p, objs=None):
    """MSCN polygon points from Blizzard's polygons."""
    n = len(p.msur)
    cut = m2_cut_triangles(x, y, p, objs) if objs else set()
    d = np.array([np.linalg.norm(G.centroid(p.polygon(i), i in cut).astype(np.float64) - p.mscn[i]) for i in range(n)])
    tri = p.msur['n'] == 3
    print('MSCN (polygon points, from Blizzard polygons)')
    line('triangles: (a+b+c)*0.33333, exact for M2 cut pieces, within 0.003 yd (float32 grain)', int((d[tri] < 0.003).sum()), int(tri.sum()))
    m2t = tri & (p.msur['cls'] == 3)
    line('  M2 triangles', int((d[m2t] < 0.003).sum()), int(m2t.sum()), '%d cut pieces' % len(cut))
    line('4+ corners: area centroid within 0.006 yd (xy) ', int(sum(np.linalg.norm(G.centroid(p.polygon(i))[:2] - p.mscn[i, :2]) < 0.006
                                                                for i in np.flatnonzero(~tri))), int((~tri).sum()))
    line('4+ corners: z on the plane within 0.01 yd', int(sum(abs(float(G.centroid(p.polygon(i))[2]) - float(p.mscn[i, 2])) < 0.01
                                                             for i in np.flatnonzero(~tri))), int((~tri).sum()))


def diff_mprl(x, y, p, **kw):
    """MPRL from Blizzard's polygons, MSCN points and MPRR leaves."""
    g = adt_grid(x, y)
    if g is None or not p.mprr_bytes:
        print('MPRL: no terrain')
        return
    H, inner = g[0], g[1]
    leaves, raw, leaf = blizzard_leaves(p)
    polys = [p.polygon(i) for i in range(len(p.msur))]
    t0 = time.time()
    own = p.link_owner()
    linked = {(int(own[j]), int(r['edge'])) for j, r in enumerate(p.mslk)}
    gen = G.contacts(x, y, leaves, polys, p.mscn[:len(polys)], p.msur['nrm'], p.msur['d'], H, inner, linked, **kw)
    owner = mprl_owner(p, raw, leaf)
    real = {}
    for j, r in enumerate(p.mprl):
        real[(int(owner[j]), int(r['surface']))] = j
    wet = {k for k, t, _, _ in leaves if t & 8}
    print('MPRL (from Blizzard polygons and leaves, %.1f s)' % (time.time() - t0))
    for kind in ('interior', 'edge'):
        rk = {key for key, j in real.items() if key[0] not in wet and ((p.mprl['edge'][j] < 0) == (kind == 'interior'))}
        gk = {(r['leaf'], r['surface']) for r in gen if (r['edge'] < 0) == (kind == 'interior')}
        both = rk & gk
        line('dry %s contacts: (leaf, polygon) pairs found' % kind, len(both), len(rk), 'generated %d, extra %d' % (len(gk), len(gk - rk)))
    pos = 0
    tot = 0
    for r in gen:
        j = real.get((r['leaf'], r['surface']))
        if j is None:
            continue
        q = p.mprl['p'][j].astype(np.float64)
        tot += 1
        pos += (abs(q[2] - r['p'][0]) < 0.02 and abs(q[0] - r['p'][1]) < 0.02 and abs(q[1] - r['p'][2]) < 0.02 and int(p.mprl['edge'][j]) == r['edge'])
    line('matched pairs: position (xyz within 0.02 yd) and edge index', pos, tot)
    rw = sum(1 for key in real if key[0] in wet)
    line('liquid-leaf contacts (not generated yet)', 0, rw)
    return gen


def refit_m2_scales(x, y, p, objs):
    """Comparison-source correction, not a rule: the Cataclysm _obj0 stores MDDF scales that differ from the bake's by
    up to 0.3% (the factor depends on the stored value: TirisfallGladeCanopyTree02 at 225 needs x0.9984, at 234
    x1.0028; WinterSpringTree02 at 1002 x1.00095). For each M2 with collision, pick the scale factor in [0.995, 1.005]
    that puts the most file class-3 corners on its placed collision vertices (3 mm), and keep it when it wins by 3 or
    more corners. Returns the number of placements changed."""
    import models
    corners = np.unique(np.vstack([p.polygon(i) for i in np.flatnonzero(p.msur['cls'] == 3)]), axis=0) if np.any(p.msur['cls'] == 3) else np.zeros((0, 3))
    changed = 0
    for o in objs:
        if o['kind'] != 'm2' or not len(o['tris']) or not len(corners):
            continue
        V, I = models.m2_collision(o['m']['file'])
        m = dict(o['m'])
        sc = m['scale']
        best = (-1, 1.0)
        base = None
        for f in np.r_[1.0, np.linspace(0.995, 1.005, 201)]:
            m['scale'] = sc * f
            S = G.to_stored(models.place(V, m))
            lo, hi = S.min(0) - 0.2, S.max(0) + 0.2
            C = corners[np.all((corners >= lo) & (corners <= hi), 1)]
            if not len(C):
                break
            k = int((np.linalg.norm(C[:, None, :] - S[None], axis=2).min(1) < 0.003).sum())
            if base is None:
                base = k
            if k > best[0]:
                best = (k, f)
        if base is not None and best[0] >= base + 3:
            o['m'] = dict(o['m'], scale=sc * best[1])
            o['tris'] = models.place(V, o['m'])[I.astype(int)]
            changed += 1
    return changed


def generate_floors(x, y, objs, verbose=True, skip=frozenset()):
    """All generated floors of a tile: M2s (MDDF order, leaving out the uids in skip), then WMOs (MODF order)."""
    out = []
    t0 = time.time()
    for o in objs:
        if o['kind'] == 'm2' and o['m']['uid'] not in skip:
            out += G.m2_floors(x, y, o, objs)
    t1 = time.time()
    for o in objs:
        if o['kind'] == 'wmo':
            out += G.wmo_floors(x, y, o, others=objs)
    if verbose:
        print('  floors generated: %d M2 polygons (%.1f s), %d WMO polygons (%.1f s)' % (
            sum(q['cls'] == 3 for q in out), t1 - t0, sum(q['cls'] != 3 for q in out), time.time() - t1))
    return out


def match_polygons(observed, generated):
    """Maximum one-to-one matching of 3D loops, plus matches that preserve vertex 0.
    Keep the cyclic-shift, winding and corner tolerance of the original WMO floor benchmark."""
    if not observed or not generated:
        return {}, set()
    first = G.NearPoints(np.array([q[0] for q in observed]))
    choices = []
    for P in generated:
        candidates = {}
        for k, v in enumerate(P):
            for i in first.nearby(v):
                if len(P) != len(observed[i]):
                    continue
                if np.all(np.linalg.norm(np.roll(P, -k, axis=0) - observed[i], axis=1) <= G.CORNER_TOL):
                    candidates[i] = candidates.get(i, False) or k == 0
        choices.append(candidates)

    assigned = {}

    def assign(j, visited):
        for i in choices[j]:
            if i in visited:
                continue
            visited.add(i)
            if i not in assigned or assign(assigned[i], visited):
                assigned[i] = j
                return True
        return False

    for j in range(len(generated)):
        assign(j, set())
    return assigned, {i for i, j in assigned.items() if choices[j][i]}


def diff_floors(x, y, p, objs, floors=None):
    print('Floors (generated from the models)')
    status, drop = reference_m2s(x, y, p, objs)
    skip = {u for u, st in status.items() if st != 'reference'}
    names = {o['m']['uid']: o['m']['file'].split(chr(92))[-1] for o in objs}
    excl = collections.Counter((names[u], st) for u, st in status.items() if st != 'reference')
    print('  M2 references: %d placements; left out: %s; %d file polygons on them' % (
        sum(st == 'reference' for st in status.values()),
        ', '.join('%s %d (%s)' % (n, c, st) for (n, st), c in excl.most_common()) or 'none', len(drop)))
    floors = floors if floors is not None else generate_floors(x, y, objs, skip=skip)
    obs = [p.polygon(i) for i in range(len(p.msur))]
    cls = p.msur['cls']
    m2sel = (cls == 3) & ~np.isin(np.arange(len(cls)), sorted(drop))
    for name, osel, gsel in (('M2 (class 3, references)', m2sel, lambda q: q['cls'] == 3),
                             ('WMO (bit 0x10, not 0x04)', ((cls & 0x10) > 0) & ((cls & 0x04) == 0), lambda q: q['cls'] != 3)):
        oi = np.flatnonzero(osel)
        gl = [q for q in floors if gsel(q)]
        mp, same0 = match_polygons([obs[i] for i in oi], [q['P'] for q in gl])
        line('%s: file polygons reproduced exactly' % name, len(mp), len(oi), 'generated %d (%d unmatched); vertex 0 kept %d' % (
            len(gl), len(gl) - len(mp), len(same0)))
        pt = [np.linalg.norm(gl[j]['mscn'].astype(np.float64) - p.mscn[oi[i]]) for i, j in mp.items() if 'mscn' in gl[j]]
        n3 = [len(gl[j]['P']) == 3 for i, j in mp.items() if 'mscn' in gl[j]]
        line('%s: MSCN point of matched polygons (triangles 0.003, others 0.006 yd)' % name.split(' ')[0],
             sum(d_ < (0.003 if t3 else 0.006) for d_, t3 in zip(pt, n3)), len(pt))
        if name.startswith('WMO'):
            ok = sum(int(cls[oi[i]]) == gl[j]['cls'] for i, j in mp.items())
            line('WMO: class byte equal on matched polygons', ok, len(mp))
            per = collections.defaultdict(lambda: [0, 0, 0])
            for q in gl:
                per[q['obj']['m']['uid']][1] += 1
            for i, j in mp.items():
                per[gl[j]['obj']['m']['uid']][0] += 1
            keys = {o['m']['uid']: o for o in objs if o['kind'] == 'wmo'}
            for uid, (a, b, _) in per.items():
                o = keys[uid]
                nobs = int(np.sum(p.msur['objZ'] == o['key']))
                print('    %-34s uid %8d: %4d of %4d reproduced, %4d generated' % (o['m']['file'].split(chr(92))[-1], uid, a, nobs, b))
    return floors


def diff_mslk(x, y, p, objs):
    """MSLK same-tile links from Blizzard's polygons and polygon points, past the objects' collision: (owner, edge, target)
    found, and flags."""
    me = 0xFFFF0000 | (y << 8) | x
    polys = [p.polygon(i) for i in range(len(p.msur))]
    t0 = time.time()
    tris = G.to_stored(np.concatenate([o['tris'].reshape(-1, 3) for o in objs if len(o['tris'])])).reshape(-1, 3, 3)
    links = G.link_floors(polys, tris, p.mscn[:len(polys)])
    own = p.link_owner()
    real = {}
    for j, r in enumerate(p.mslk):
        if r['tile'] == me:
            real[(int(own[j]), int(r['edge']), int(r['ref']))] = int(r['flags'])
    gen = {(a, e, b): f for (a, b), (f, e, _) in links.items()}
    print('MSLK (same-tile links from Blizzard polygons, %.1f s)' % (time.time() - t0))
    both = set(real) & set(gen)
    line('links (owner, edge, target) found', len(both), len(real), 'generated %d, extra %d' % (len(gen), len(set(gen) - set(real))))
    line('flags equal on found links (bit 0x10 left out)', sum(real[k] & 0xF == gen[k] for k in both), len(both))
    for f in sorted(set(real.values())):
        rk = {k for k, v in real.items() if v == f}
        line('  flag %#04x: found / flag equal' % f, len(rk & set(gen)), len(rk), 'flag equal %d' % sum(gen[k] == f & 0xF for k in rk & set(gen)))
    return links


def main():
    args = sys.argv[1:]
    stage = None
    args = [a for a in args if a != '--refit-scale']
    if '--stage' in args:
        k = args.index('--stage')
        stage = args[k + 1]
        del args[k:k + 2]
    tile = args[0] if args else '32_23'
    x, y = map(int, tile.split('_'))
    p = Pm4(pm4_path(x, y))
    objs = baked_objects(x, y)
    if '--refit-scale' in sys.argv:
        print('M2 scales refitted on %d placements (comparison-source correction)' % refit_m2_scales(x, y, p, objs))
    print('Tile %s: %d MODF, %d MDDF rows used' % (tile, sum(o['kind'] == 'wmo' for o in objs), sum(o['kind'] == 'm2' for o in objs)))
    if stage in (None, 'mprr'):
        diff_mprr(x, y, p, objs)
    if stage in (None, 'mscn'):
        diff_mscn(x, y, p, objs)
    if stage in (None, 'mprl'):
        diff_mprl(x, y, p)
    if stage in (None, 'mslk'):
        diff_mslk(x, y, p, objs)
    if stage in (None, 'floors'):
        diff_floors(x, y, p, objs)


if __name__ == '__main__':
    main()
