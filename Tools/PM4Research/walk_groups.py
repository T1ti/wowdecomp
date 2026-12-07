"""Step-connected walkable groups of an object (docs/PM4.md, "Removed floor", rule 3).

    set PM4_DATA=...  and  WOW_CLIENT_ROOT=<extracted client>
    python -I walk_groups.py                      (the test objects below, default step 1.6 yd, gap 0.5 yd)
    python -I walk_groups.py 48_37:1138381        (one placement)
    python -I walk_groups.py --step 1.5 --gap 1.0 --drop 99 --lift 0.6

Definitions:
  piece   walkable collision triangles (normal z >= cos 53 deg) joined by shared edges;
  link    piece a -> piece b when a point of a and a point of b lie within GAP yd of each other in xy, b is at most
          STEP yd higher and at most DROP yd lower, and a level segment between the two points, LIFT yd above the
          higher one, crosses no collidable triangle (no wall between them; a slanted segment from both points
          would cut through the riser of a step). The segment test is skipped with --lift 0;
  ground  the ADT terrain under the piece's edge points, as one more node (tile 48_18 has no matching terrain);
  group   pieces joined by links in both directions (undirected components with DROP = STEP);
  reach   pieces reachable from the ground by climbing at most STEP and dropping at most DROP per link.

For each piece the output gives: area, the kept fraction (sample points inside a PM4 polygon of the tile), the
number of polygons pm4gen's directed merge makes of it, its group (id, area, number of pieces,
touches ground), and whether it is reachable from the ground. The removal rule (docs/PM4.md, "Removed floor",
rule 3): a group whose pieces make a single polygon is dropped, so the summary splits pieces by their group's
polygon count and lists the pieces the rule gets wrong. Floor the 2-yd and solid rules remove is not tested here,
so dropped pieces in larger groups are often those.
The functions take plain arrays so other scripts can reuse them: pieces(), piece_points(), links(), ground_links(),
components(), reachable().
"""
import os
import sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import collections
import numpy as np
from pm4lib import *
import models
from pm4gen import WALKABLE, directed_merge

OBJECTS = [('48_37', 1138381),   # Human_Barracks
           ('50_29', 2420864),   # Duskwood barracks
           ('49_28', 2420247),   # GuardTower
           ('32_23', 1106934),   # Westfall_HumanTwoStory
           ('20_38', 1471913),   # Redridge_LumberMill
           ('35_22', 1096171),   # orc two-storey house
           ('48_37', 1138437),   # high elf house
           ('40_16', 1102418),   # TaurenTallHut
           ('36_24', 1093428),   # troll tent
           ('29_41', 1147909),   # ND_Nerubian_Temple03
           ('0_0', 3050888)]     # WG_Gate01


def key(v, r=3):
    return tuple(np.round(v, r))


def placement(tile, uid):
    x, y = map(int, tile.split('_'))
    return [r for r in objects(x, y)['modf'] if r['uid'] == uid][0]


def collision_triangles(m):
    """Placed collidable triangles of a WMO: (group, triangle index) list and an (n, 3, 3) array, in WMO order."""
    ids, tris = [], []
    for k, g in enumerate(models.wmo_groups(m['file'])):
        if g['V'] is None:
            continue
        W = models.place(g['V'], m)
        f = g['F'][:, 0].astype(int)
        coll = ((f & 0x08) > 0) | (((f & 0x20) > 0) & ((f & 0x04) == 0))
        for t in np.where(coll)[0]:
            ids.append((k, int(t)))
            tris.append(W[g['I'][t].astype(int)])
    return ids, np.array(tris)


def tile_polygons(tile, centre, radius):
    """Every PM4 polygon of the tile near the object, whatever its key (floors under liquid, other objects)."""
    x, y = map(int, tile.split('_'))
    p = Pm4(pm4_path(x, y))
    out = []
    for i in range(len(p.msur)):
        W = world(p.polygon(i))
        if np.linalg.norm(W.mean(0)[:2] - centre[:2]) <= radius:
            n = p.msur['nrm'][i].astype(float)
            out.append(dict(i=i, P=W, n=np.array([-n[0], -n[1], n[2]]), d=float(p.msur['d'][i]) + n[0] * ORIGIN + n[1] * ORIGIN))
    return out


def covered(pts, polys):
    """Points lying on some polygon (inside in xy, within 0.3 yd of its plane)."""
    cov = np.zeros(len(pts), bool)
    for q in polys:
        Q = q['P']
        idx = np.where(np.all((pts[:, :2] >= Q.min(0)[:2] - 0.01) & (pts[:, :2] <= Q.max(0)[:2] + 0.01), 1))[0]
        if not len(idx):
            continue
        X = pts[idx]
        ins = np.ones(len(idx), bool)
        for k in range(len(Q)):
            a, b = Q[k], Q[(k + 1) % len(Q)]
            ins &= (b[0] - a[0]) * (X[:, 1] - a[1]) - (b[1] - a[1]) * (X[:, 0] - a[0]) >= -1e-4
        z = -(q['n'][0] * X[:, 0] + q['n'][1] * X[:, 1] + q['d']) / q['n'][2]
        cov[idx[ins & (np.abs(z - X[:, 2]) < 0.3)]] = True
    return cov


def pieces(V, nz):
    """Walkable triangles grouped by shared edges: list of triangle index lists."""
    walk = np.where(nz >= WALKABLE)[0]
    par = {j: j for j in walk}

    def find(a):
        while par[a] != a:
            par[a] = par[par[a]]
            a = par[a]
        return a
    by_e = collections.defaultdict(list)
    for j in walk:
        for k in range(3):
            by_e[frozenset([key(V[j][k]), key(V[j][(k + 1) % 3])])].append(j)
    for js in by_e.values():
        for a in js[1:]:
            par[find(a)] = find(js[0])
    out = collections.defaultdict(list)
    for j in walk:
        out[find(j)].append(j)
    return list(out.values())


def piece_points(V, PC, rng, density=2.0, spacing=0.25):
    """Sample points of every piece: random interior points (density per yd2, at least 3 per triangle) plus points
    every `spacing` yd along every triangle edge. Returns (points, piece index, is-edge flag)."""
    P, pid, edge = [], [], []
    for i, js in enumerate(PC):
        for j in js:
            a, b, c = V[j]
            n = max(3, int(0.5 * np.linalg.norm(np.cross(b - a, c - a)) * density))
            r = rng.random((n, 2))
            r[r.sum(1) > 1] = 1 - r[r.sum(1) > 1]
            P.append(a + r[:, :1] * (b - a) + r[:, 1:] * (c - a))
            pid += [i] * n
            edge += [False] * n
            for u, w in ((a, b), (b, c), (c, a)):
                m = max(2, int(np.ceil(np.linalg.norm(w - u) / spacing)) + 1)
                P.append(u + np.linspace(0, 1, m)[:, None] * (w - u))
                pid += [i] * m
                edge += [True] * m
    return np.concatenate(P), np.array(pid), np.array(edge)


def xy_pairs(A, r):
    """Index pairs (i < j) of points within r of each other in xy (grid hashing)."""
    c = np.floor(A[:, :2] / r).astype(np.int64)
    cells = collections.defaultdict(list)
    for i, cc in enumerate(map(tuple, c.tolist())):
        cells[cc].append(i)
    cells = {k: np.array(v) for k, v in cells.items()}
    out = []
    for (cx, cy), I in cells.items():
        for dx, dy in ((0, 0), (1, -1), (1, 0), (1, 1), (0, 1)):
            J = cells.get((cx + dx, cy + dy))
            if J is None:
                continue
            d = np.hypot(A[I, None, 0] - A[None, J, 0], A[I, None, 1] - A[None, J, 1])
            ii, jj = np.where(d <= r)
            a, b = I[ii], J[jj]
            if dx == 0 and dy == 0:
                keep = a < b
                a, b = a[keep], b[keep]
            out.append(np.c_[a, b])
    return np.concatenate(out) if out else np.zeros((0, 2), int)


def segments_blocked(A, B, V, chunk=4096):
    """For each segment A[i] -> B[i]: does it cross any triangle of V (two-sided, open segment)?"""
    out = np.zeros(len(A), bool)
    if not len(A):
        return out
    lo, hi = V.min(1), V.max(1)
    e1 = V[:, 1] - V[:, 0]
    e2 = V[:, 2] - V[:, 0]
    for s in range(0, len(A), 64):
        a, b = A[s:s + 64], B[s:s + 64]
        smin, smax = np.minimum(a, b).min(0) - 1e-3, np.maximum(a, b).max(0) + 1e-3
        cand = np.where(np.all(hi >= smin, 1) & np.all(lo <= smax, 1))[0]
        if not len(cand):
            continue
        for c0 in range(0, len(cand), chunk):
            cj = cand[c0:c0 + chunk]
            d = (b - a)[:, None, :]
            p = np.cross(d, e2[cj][None])
            det = (e1[cj][None] * p).sum(2)
            ok = np.abs(det) > 1e-12
            inv = np.where(ok, 1 / np.where(ok, det, 1), 0)
            tv = a[:, None, :] - V[cj, 0][None]
            u = (tv * p).sum(2) * inv
            q = np.cross(tv, e1[cj][None])
            v = (q * d).sum(2) * inv
            t = (q * e2[cj][None]).sum(2) * inv
            hit = ok & (u >= 0) & (v >= 0) & (u + v <= 1) & (t > 1e-4) & (t < 1 - 1e-4)
            out[s:s + 64] |= hit.any(1)
    return out


def links(P, pid, V, gap=0.5, step=1.6, drop=1.6, lift=0.6, first=20, spread=100):
    """Directed links between pieces: {(a, b): smallest climb from a to b} over point pairs within `gap` in xy whose
    climb is at most `step` and whose drop is at most `drop`. With lift > 0 a pair counts only if a level segment
    between the two points, `lift` yd above the higher one, is clear. Per piece pair and direction, the `first`
    candidates with the smallest climb and `spread` more spaced evenly over the rest are tested in one batch (testing
    only the first ones in order misses links when a wall blocks the closest points)."""
    pr = xy_pairs(P, gap)
    pa, pb = pid[pr[:, 0]], pid[pr[:, 1]]
    m = pa != pb
    pr, pa, pb = pr[m], pa[m], pb[m]
    dz = P[pr[:, 1], 2] - P[pr[:, 0], 2]       # climb from a to b
    # both directions as rows: (from point, to point, from piece, to piece, climb)
    F = np.r_[pr[:, 0], pr[:, 1]]
    T = np.r_[pr[:, 1], pr[:, 0]]
    PA, PB, C = np.r_[pa, pb], np.r_[pb, pa], np.r_[dz, -dz]
    ok = (C <= step) & (-C <= drop)
    F, T, PA, PB, C = F[ok], T[ok], PA[ok], PB[ok], C[ok]
    order = np.lexsort((C, PB, PA))
    keys = PA[order].astype(np.int64) * 1000003 + PB[order]
    starts = np.r_[0, np.flatnonzero(np.diff(keys)) + 1, len(keys)]
    out = {}
    pick = []
    for s0, s1 in zip(starts[:-1], starts[1:]):
        n = s1 - s0
        idx = np.arange(min(n, first))
        if n > first:
            idx = np.r_[idx, np.unique(np.linspace(first, n - 1, min(spread, n - first)).astype(int))]
        pick.append(order[s0 + idx])
    if not pick:
        return out
    ks = np.concatenate(pick)
    if lift > 0:
        a, b = P[F[ks]].copy(), P[T[ks]].copy()
        a[:, 2] = b[:, 2] = np.maximum(a[:, 2], b[:, 2]) + lift
        ks = ks[~segments_blocked(a, b, V)]
    for k in ks:
        kk = (int(PA[k]), int(PB[k]))
        if C[k] < out.get(kk, np.inf):
            out[kk] = float(C[k])
    return out
    todo = {kk: 0 for kk in cand}
    while todo:
        ks = np.array([cand[kk][r] for kk, r in todo.items()], int)
        a, b = P[F[ks]].copy(), P[T[ks]].copy()
        a[:, 2] = b[:, 2] = np.maximum(a[:, 2], b[:, 2]) + lift
        clear = ~segments_blocked(a, b, V)
        nxt = {}
        for (kk, r), k, c in zip(todo.items(), ks, clear):
            if c:
                out[kk] = float(C[k])
            elif r + 1 < len(cand[kk]):
                nxt[kk] = r + 1
        todo = nxt
    return out


def tiles_under(P):
    """Tiles ('x_y') that the points' xy fall on and that have a PM4 file."""
    tx = np.floor((ORIGIN - P[:, 1]) / TILE).astype(int)
    ty = np.floor((ORIGIN - P[:, 0]) / TILE).astype(int)
    out = sorted(set(zip(tx.tolist(), ty.tolist())))
    return ['%d_%d' % t for t in out if os.path.exists(pm4_path(*t))]


def object_polygons(V, margin=10):
    """PM4 polygons of every tile the triangles touch (an object can straddle a tile border), each tagged with its tile."""
    allv = V.reshape(-1, 3)
    lo, hi = allv.min(0) - margin, allv.max(0) + margin
    corners = np.array([[lo[0], lo[1], 0], [lo[0], hi[1], 0], [hi[0], lo[1], 0], [hi[0], hi[1], 0]])
    out = []
    for t in tiles_under(corners):
        for q in tile_polygons(t, allv.mean(0), np.ptp(allv[:, :2], 0).max() + margin):
            q['tile'] = t
            out.append(q)
    return out


def ground_heights(P, tile=None):
    """ADT height under each point, from whichever tile it falls on (nan without terrain; 48_18's terrain does not
    match its objects and is left out)."""
    gz = np.full(len(P), np.nan)
    tx = np.floor((ORIGIN - P[:, 1]) / TILE).astype(int)
    ty = np.floor((ORIGIN - P[:, 0]) / TILE).astype(int)
    for x, y in set(zip(tx.tolist(), ty.tolist())):
        if (x, y) == (48, 18):
            continue
        adt = adt_grid(x, y)
        if not adt:
            continue
        m = (tx == x) & (ty == y)
        gx = (ORIGIN - P[m, 1] - x * TILE) / ADT_CELL
        gy = (ORIGIN - P[m, 0] - y * TILE) / ADT_CELL
        ok = (gx >= 0) & (gx < 128) & (gy >= 0) & (gy < 128)
        idx = np.where(m)[0][ok]
        gz[idx] = adt_height(adt[0], adt[1], gx[ok], gy[ok])
    return gz


def ground_links(P, pid, edge, gz, n, step=1.6, drop=1.6):
    """Links between node n (the ground) and pieces, through edge points with terrain within the step band."""
    out = {}
    ok = edge & np.isfinite(gz)
    for i, c in zip(pid[ok], (P[ok, 2] - gz[ok])):   # c = climb from ground to piece
        i = int(i)
        if c <= step and -c <= drop and c < out.get((n, i), np.inf):
            out[(n, i)] = float(c)
        if -c <= step and c <= drop and -c < out.get((i, n), np.inf):
            out[(i, n)] = float(-c)
    return out


def components(n, L):
    """Undirected components over links that exist in both directions."""
    par = list(range(n))

    def find(a):
        while par[a] != a:
            par[a] = par[par[a]]
            a = par[a]
        return a
    for (a, b) in L:
        if (b, a) in L:
            par[find(a)] = find(b)
    return [find(i) for i in range(n)]


def reachable(n, L, src):
    adj = collections.defaultdict(list)
    for (a, b) in L:
        adj[a].append(b)
    seen = {src}
    todo = [src]
    while todo:
        a = todo.pop()
        for b in adj[a]:
            if b not in seen:
                seen.add(b)
                todo.append(b)
    return np.array([i in seen for i in range(n)])


def analyse(tile, uid, rng, gap=0.5, step=1.6, drop=1.6, lift=0.6):
    """Pieces of one placement with kept fraction, group and reach. Returns a dict of per-piece arrays."""
    m = placement(tile, uid)
    _, V = collision_triangles(m)
    N = np.cross(V[:, 1] - V[:, 0], V[:, 2] - V[:, 0])
    nz = N[:, 2] / np.maximum(np.linalg.norm(N, axis=1), 1e-12)
    PC = pieces(V, nz)
    P, pid, edge = piece_points(V, PC, rng)
    allv = V.reshape(-1, 3)
    polys = object_polygons(V)
    kept = covered(P, polys)
    n = len(PC)
    L = links(P, pid, V, gap, step, drop, lift)
    gz = ground_heights(P, tile)
    L.update(ground_links(P, pid, edge, gz, n, step, drop))
    comp = components(n + 1, L)
    area = np.array([sum(0.5 * np.linalg.norm(N[j]) for j in js) for js in PC])
    garea = collections.Counter()
    gcount = collections.Counter()
    for i in range(n):
        garea[comp[i]] += area[i]
        gcount[comp[i]] += 1
    reach = reachable(n + 1, L, n)[:n]
    kf = np.array([kept[pid == i].mean() for i in range(n)])
    cen = np.array([P[pid == i].mean(0) for i in range(n)])
    owner = {j: i for i, js in enumerate(PC) for j in js}
    # polygons per piece: pm4gen's directed merge of the walkable triangles per WMO group, each loop counted for the
    # piece of a triangle on one of its edges
    ids, _ = collision_triangles(m)
    verts, inv = np.unique(V.reshape(-1, 3), axis=0, return_inverse=True)
    tris = inv.reshape(-1, 3)
    edge_tri = {(tris[j][k], tris[j][(k + 1) % 3]): j for j in owner for k in range(3)}
    rings = directed_merge(verts, tris, [g for g, t in ids], nz >= WALKABLE)
    hit = [next((edge_tri[e] for e in zip(r, np.roll(r, -1)) if e in edge_tri), None) for r in rings]
    npoly = np.bincount([owner[j] for j in hit if j is not None], minlength=n)
    gp = collections.Counter()
    for i in range(n):
        gp[comp[i]] += npoly[i]
    gpoly = np.array([gp[comp[i]] for i in range(n)])   # polygons in the piece's group: 1 -> predicted dropped
    return dict(npoly=npoly, gpoly=gpoly, m=m, V=V, PC=PC, area=area, kf=kf, centre=cen, comp=np.array(comp[:n]),
                garea=np.array([garea[comp[i]] for i in range(n)]), gcount=np.array([gcount[comp[i]] for i in range(n)]),
                ground=np.array([comp[i] == comp[n] for i in range(n)]), reach=reach, has_ground=bool(np.isfinite(gz).any()),
                links=L)


def report(tile, uid, rng, **kw):
    R = analyse(tile, uid, rng, **kw)
    name = R['m']['file'].split('\\')[-1]
    big = R['area'] >= 0.5
    st = np.where(R['kf'] > 0.5, 'kept', np.where(R['kf'] < 0.02, 'DROP', 'part'))
    print('== %s %d %s: %d pieces (%d of 0.5 yd2 or more)%s' % (tile, uid, name, len(R['area']), big.sum(),
                                                            '' if R['has_ground'] else ', no terrain'))
    for lab, cond in (('reachable from the ground', R['reach']), ('in the ground group', R['ground']),
                      ('neither', ~R['reach'] & ~R['ground'])):
        s = big & cond
        print('   %-26s %3d pieces %8.1f yd2: kept %3d (%7.1f yd2), dropped %3d (%6.1f yd2), partly %d' % (
            lab, s.sum(), R['area'][s].sum(), np.sum(s & (st == 'kept')), R['area'][s & (st == 'kept')].sum(),
            np.sum(s & (st == 'DROP')), R['area'][s & (st == 'DROP')].sum(), np.sum(s & (st == 'part'))))
    for lab, cond in (('group of one polygon', R['gpoly'] == 1), ('group of several polygons', R['gpoly'] > 1)):
        s = big & cond
        print('   %-26s %3d pieces %8.1f yd2: kept %3d (%7.1f yd2), dropped %3d (%6.1f yd2), partly %d' % (
            lab, s.sum(), R['area'][s].sum(), np.sum(s & (st == 'kept')), R['area'][s & (st == 'kept')].sum(),
            np.sum(s & (st == 'DROP')), R['area'][s & (st == 'DROP')].sum(), np.sum(s & (st == 'part'))))
    order = np.argsort(-R['area'])
    for i in order:
        if not big[i] or st[i] == 'part' or (R['gpoly'][i] == 1) == (st[i] == 'DROP'):
            continue      # list only the pieces the lone-polygon rule gets wrong
        c = R['centre'][i]
        print('   %s area %7.1f  %2d polygons  group %3d: %7.1f yd2, %2d pieces, %2d polygons%s%s  at (%.1f, %.1f, %.1f)' % (
            st[i], R['area'][i], R['npoly'][i], R['comp'][i], R['garea'][i], R['gcount'][i], R['gpoly'][i], ', ground' if R['ground'][i] else '',
            ', reachable' if R['reach'][i] else '', c[0], c[1], c[2]))
    return R


if __name__ == '__main__':
    args = sys.argv[1:]
    kw = {}
    for flag in ('--step', '--gap', '--drop', '--lift'):
        if flag in args:
            k = args.index(flag)
            kw[flag[2:]] = float(args[k + 1])
            del args[k:k + 2]
    if 'drop' not in kw:
        kw['drop'] = kw.get('step', 1.6)
    objs = [(a.split(':')[0], int(a.split(':')[1])) for a in args] or OBJECTS
    rng = np.random.default_rng(0)
    for t, u in objs:
        report(t, u, rng, **kw)
