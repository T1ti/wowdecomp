"""How WMO collision triangles become PM4 floor polygons (docs/PM4.md, "Merging", "Removed floor").

    set PM4_DATA=...  and  WOW_CLIENT_ROOT=<extracted client>
    python -I wmo_floors.py            (all objects below; several minutes)
    python -I wmo_floors.py --walls    (the three Wintergrasp walls only)

For each object (a MODF placement whose WMO still matches the PM4 floors, see survey numbers in PM4.md) it prints:
  - the plane rule: the stored normal is the polygon's Newell normal, and d puts vertex 0 on the plane;
  - a simulation of the merge: seeded greedy growth over the walkable collision triangles in WMO order (group, then
    MOVI order), adding neighbours across the polygon's edges in order from vertex 0 while it stays convex in xy (inward bends up to sine 0.001 allowed),
    has at most 10 vertices once collinear ones are dropped, and stays within TOL of the plane through the seed's
    first vertex; matched against the PM4 polygons by area overlap (98%);
  - for matched polygons, the order rules: MSUR order = seed order, polygon vertex 0 = the seed's vertex 0;
  - the edges that cut across WMO triangles (not along any WMO edge), and how many lie inside a wall triangle
    (floor clipped where a wall passes through it), against random chords of the same polygons;
  - how much walkable floor has no polygon, and how much of it the two known removal tests explain: a walkable face
    less than 2 yd above, inside a solid (docs/PM4.md, "Removed floor"). The ray tests use raycast(), binned per direction.
"""
import os
import sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import collections
import numpy as np
from pm4lib import *
import models

TOL = 0.08  # yd, best of 0.05..0.2 on the walls (0.08 to 0.1 all within a few polygons)
WALKABLE = 0.601815  # cos 53 degrees: no PM4 polygon is steeper
CONVEX_TOL = 0.001  # sine of the inward bend a corner may have (~0.06 deg); 16 objects: 2467 matches, 2343 strict, peak 0.001-0.002
OBJECTS = [('0_0', 2540839), ('0_0', 2540840), ('0_0', 2540841),  # WG_Wall01C, WG_Wall01D, WG_Wall02D: every corner a WMO vertex
           ('49_28', 2420247),  # GuardTower
           ('32_23', 1106934),  # Westfall_HumanTwoStory
           ('20_38', 1471913)]  # Redridge_LumberMill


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


def pm4_polygons(m, tile):
    x, y = map(int, tile.split('_'))
    p = Pm4(pm4_path(x, y))
    k = np.float32(m['pos'][1]).view(np.uint32).item()
    out = []
    for i in np.where(p.msur['objZ'] == k)[0]:
        n = p.msur['nrm'][i].astype(float)
        d = float(p.msur['d'][i])
        out.append(dict(i=int(i), P=world(p.polygon(i)), n=np.array([-n[0], -n[1], n[2]]), d=d + n[0] * ORIGIN + n[1] * ORIGIN))
    return out


def newell(P):
    P = np.asarray(P)
    Q = np.roll(P, -1, 0)
    n = np.array([((P[:, 1] - Q[:, 1]) * (P[:, 2] + Q[:, 2])).sum(), ((P[:, 2] - Q[:, 2]) * (P[:, 0] + Q[:, 0])).sum(),
                  ((P[:, 0] - Q[:, 0]) * (P[:, 1] + Q[:, 1])).sum()])
    return n / np.linalg.norm(n)


def turn(a, b, c):
    """Sine of the turn at b in xy; > 0 to the left."""
    u = (b[0] - a[0], b[1] - a[1])
    v = (c[0] - b[0], c[1] - b[1])
    return (u[0] * v[1] - u[1] * v[0]) / max(np.hypot(*u) * np.hypot(*v), 1e-12)


def outline(tris, V):
    """Boundary loop (vertex keys) of a set of triangles; None unless one simple loop."""
    cnt = collections.Counter()
    for j in tris:
        for k in range(3):
            a, b = key(V[j][k]), key(V[j][(k + 1) % 3])
            if cnt[(b, a)]:
                cnt[(b, a)] -= 1
            else:
                cnt[(a, b)] += 1
    E = [e for e, c in cnt.items() for _ in range(c)]
    nxt = {}
    for a, b in E:
        if a in nxt:
            return None
        nxt[a] = b
    L = [E[0][0]]
    v = nxt[L[0]]
    while v != L[0]:
        L.append(v)
        v = nxt.get(v)
        if v is None or len(L) > len(E):
            return None
    return L if len(L) == len(E) else None


def drop_collinear(L):
    P = [np.array(v) for v in L]
    changed = True
    while changed and len(P) > 3:
        changed = False
        for k in range(len(P)):
            if turn(P[k - 1], P[k], P[(k + 1) % len(P)]) == 0:
                del P[k]
                changed = True
                break
    return P


def accept(P, v0, tol):
    if len(P) > 10 or any(turn(P[k - 1], P[k], P[(k + 1) % len(P)]) < -CONVEX_TOL for k in range(len(P))):
        return False
    Pa = np.array(P)
    n = newell(Pa)
    keys = [key(p) for p in P]
    o = Pa[keys.index(v0)] if v0 in keys else Pa[0]
    return np.abs((Pa - o) @ n).max() <= tol


def merge(V, nz, tol=TOL):
    """The greedy merge: lists of triangle indices, seed first, in emission order."""
    W = [j for j in range(len(V)) if nz[j] >= WALKABLE]
    by_edge = collections.defaultdict(list)
    for j in W:
        for k in range(3):
            by_edge[frozenset([key(V[j][k]), key(V[j][(k + 1) % 3])])].append(j)
    done = set()
    out = []
    for s in W:
        if s in done:
            continue
        cur = [s]
        done.add(s)
        v0 = key(V[s][0])
        while True:
            # Grow across the polygon's edges in order from vertex 0, not by lowest triangle index: the three
            # barracks WMOs (same floor, different triangle order) pair their triangles this way. On 16 objects:
            # 2343 of 3427 polygons, against 2284 by lowest index.
            L = outline(cur, V)
            i0 = L.index(v0) if v0 in L else 0
            L = L[i0:] + L[:i0]
            added = False
            for k in range(len(L)):
                for j in sorted(by_edge[frozenset([L[k], L[(k + 1) % len(L)]])]):
                    if j in done:
                        continue
                    L2 = outline(cur + [j], V)
                    if L2 is not None and accept(drop_collinear(L2), v0, tol):
                        cur.append(j)
                        done.add(j)
                        added = True
                        break
                if added:
                    break
            if not added:
                break
        out.append(cur)
    return out


def area2(P):
    P = np.asarray(P)
    return 0.5 * (P[:, 0] * np.roll(P[:, 1], -1) - np.roll(P[:, 0], -1) * P[:, 1]).sum()


def ccw(P):
    P = [tuple(p[:2]) for p in P]
    return P if area2(P) > 0 else P[::-1]


def clip(S, C):
    out = S
    for k in range(len(C)):
        a, b = C[k], C[(k + 1) % len(C)]
        inp, out = out, []
        side = lambda p: (b[0] - a[0]) * (p[1] - a[1]) - (b[1] - a[1]) * (p[0] - a[0])
        for i in range(len(inp)):
            p, q = inp[i], inp[(i + 1) % len(inp)]
            sp, sq = side(p), side(q)
            if sp >= 0:
                out.append(p)
            if (sp >= 0) != (sq >= 0):
                t = sp / (sp - sq)
                out.append((p[0] + t * (q[0] - p[0]), p[1] + t * (q[1] - p[1])))
        if not out:
            break
    return out


def match(sim, V, polys):
    """For each PM4 polygon, the simulated polygon covering the same area (xy overlap / union >= 0.98), or None."""
    S = [ccw(drop_collinear(outline(c, V))) for c in sim]
    SA = np.array([area2(s) for s in S])
    SC = np.array([np.mean(s, 0) for s in S])
    res = []
    for q in polys:
        D = ccw(q['P'])
        DA = area2(D)
        best, which = 0, None
        for k in np.where(np.linalg.norm(SC - np.mean(D, 0), axis=1) < 40)[0]:
            c = clip(D, S[k])
            I = area2(c) if len(c) >= 3 else 0
            u = I / max(DA + SA[k] - I, 1e-9)
            if u > best:
                best, which = u, k
        res.append(which if best >= 0.98 else None)
    return res


def point_in_triangle_3d(p, tri, eps=0.01):
    n = np.cross(tri[1] - tri[0], tri[2] - tri[0])
    ln = np.linalg.norm(n)
    if ln < 1e-12 or abs((p - tri[0]) @ n) / ln > eps:
        return False
    for k in range(3):
        e = tri[(k + 1) % 3] - tri[k]
        c = np.cross(e, p - tri[k]) @ n / ln
        if c < -eps * np.linalg.norm(e):
            return False
    return True


def cut_edges(V, nz, polys, rng):
    """(edges cutting across WMO triangles, of them inside a wall triangle, random chords inside a wall triangle)."""
    allv = np.unique(np.round(V.reshape(-1, 3), 2), axis=0)
    k2 = lambda v: tuple(np.round(v, 2))
    edges = set(frozenset([k2(V[j][k]), k2(V[j][(k + 1) % 3])]) for j in range(len(V)) for k in range(3))
    lo, hi = V.min(1) - 0.02, V.max(1) + 0.02
    walls = nz < WALKABLE

    def along_wmo(a, b):
        if frozenset([k2(a), k2(b)]) in edges:
            return True
        d = b - a
        t = (allv - a) @ d / (d @ d)
        off = np.linalg.norm(allv - a - np.outer(t, d), axis=1)
        pts = sorted([tuple(p) for p, s, o in zip(allv, t, off) if -1e-3 <= s <= 1 + 1e-3 and o < 0.01], key=lambda p: (np.array(p) - a) @ d)
        return len(pts) >= 2 and all(frozenset([pts[i], pts[i + 1]]) in edges for i in range(len(pts) - 1))

    def in_wall(a, b):
        pts = [a, (a + b) / 2, b]
        near = np.where(walls & np.all((lo <= pts[1]) & (pts[1] <= hi), 1))[0]
        return any(all(point_in_triangle_3d(p, V[j]) for p in pts) for j in near)

    seen = set()
    n = inside = 0
    for q in polys:
        P = q['P']
        for k in range(len(P)):
            a, b = P[k], P[(k + 1) % len(P)]
            e = frozenset([k2(a), k2(b)])
            if e in seen or along_wmo(a, b):
                continue
            seen.add(e)
            n += 1
            inside += in_wall(a, b)
    chords = 0
    for _ in range(n):
        P = polys[rng.integers(len(polys))]['P']
        i, j = rng.choice(len(P), 2, replace=False)
        a = P[i] + rng.random() * (P[(i + 1) % len(P)] - P[i])
        b = P[j] + rng.random() * (P[(j + 1) % len(P)] - P[j])
        chords += in_wall(a, b)
    return n, inside, chords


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


def raycast(O, d, V, cell=2.0):
    """First hit along direction d from each origin: (t, triangle index), (inf, -1) for none. Moller-Trumbore, two-sided.
    The triangles are binned on a grid in the plane perpendicular to d, so each ray is tested only against the
    triangles of its cell: 40-50 times faster than testing every triangle (same hits; the 8-ray inside test on a
    barracks went from minutes to seconds)."""
    d = np.asarray(d, float)
    d = d / np.linalg.norm(d)
    a = np.array([1.0, 0, 0]) if abs(d[0]) < 0.9 else np.array([0, 1.0, 0])
    u = np.cross(d, a)
    u /= np.linalg.norm(u)
    w = np.cross(d, u)
    Pu, Pw, Ou, Ow = V @ u, V @ w, O @ u, O @ w
    lo_u, lo_w = min(Pu.min(), Ou.min()), min(Pw.min(), Ow.min())
    iu0, iu1 = np.floor((Pu.min(1) - lo_u) / cell).astype(int), np.floor((Pu.max(1) - lo_u) / cell).astype(int)
    iw0, iw1 = np.floor((Pw.min(1) - lo_w) / cell).astype(int), np.floor((Pw.max(1) - lo_w) / cell).astype(int)
    bins = collections.defaultdict(list)
    for j in range(len(V)):
        for i in range(iu0[j], iu1[j] + 1):
            for k in range(iw0[j], iw1[j] + 1):
                bins[(i, k)].append(j)
    e1, e2 = V[:, 1] - V[:, 0], V[:, 2] - V[:, 0]
    p = np.cross(d, e2)
    det = (e1 * p).sum(1)
    ok = np.abs(det) > 1e-12
    inv = np.where(ok, 1 / np.where(ok, det, 1), 0)
    T, I = np.full(len(O), np.inf), np.full(len(O), -1)
    rays = collections.defaultdict(list)
    for i, c in enumerate(zip(np.floor((Ou - lo_u) / cell).astype(int).tolist(), np.floor((Ow - lo_w) / cell).astype(int).tolist())):
        rays[c].append(i)
    for c, idx in rays.items():
        js = bins.get(c)
        if not js:
            continue
        js, idx = np.array(js), np.array(idx)
        tv = O[idx][:, None, :] - V[js, 0][None]
        uu = (tv * p[js][None]).sum(2) * inv[js]
        q = np.cross(tv, e1[js][None])
        vv = (q * d).sum(2) * inv[js]
        t = (q * e2[js][None]).sum(2) * inv[js]
        t = np.where(ok[js] & (uu >= 0) & (vv >= 0) & (uu + vv <= 1) & (t > 1e-4), t, np.inf)
        k = t.argmin(1)
        T[idx] = t[np.arange(len(k)), k]
        I[idx] = np.where(np.isfinite(T[idx]), js[k], -1)
    return T, I


def first_hit_up(O, V, N):
    """Straight up from each point: the first triangle hit (index, -1 for none)."""
    return raycast(O, [0.0, 0.0, 1.0], V)[1]


def removed_floor(V, N, nz, polys, rng, density=4.0):
    """Sample the walkable triangles; return (points, kept mask, covered mask, solid mask).

    covered: the first collidable face straight up (from 0.02 yd above the point) is walkable and less than 2 yd away
             (docs/PM4.md, "Removed floor", rule 1).
    solid:   from 0.5 yd above the point, 6 or more of 8 horizontal rays first hit a face from behind (inside a
             closed shell: under a wall, a bench, a bed)."""
    pts = []
    for j in np.where(nz >= WALKABLE)[0]:
        n = max(3, int(0.5 * np.linalg.norm(N[j]) * density))
        r = rng.random((n, 2))
        r[r.sum(1) > 1] = 1 - r[r.sum(1) > 1]
        pts.append(V[j][0] + r[:, :1] * (V[j][1] - V[j][0]) + r[:, 1:] * (V[j][2] - V[j][0]))
    pts = np.concatenate(pts)
    T, I = raycast(pts + [0, 0, 0.02], [0.0, 0.0, 1.0], V)
    cov = (I >= 0) & (nz[np.maximum(I, 0)] >= WALKABLE) & (T < 2.0)
    back = np.zeros(len(pts), int)
    for ang in np.arange(8) * np.pi / 4:
        d = np.array([np.cos(ang), np.sin(ang), 0.0])
        T, I = raycast(pts + [0, 0, 0.5], d, V)
        back += (I >= 0) & ((N[np.maximum(I, 0)] @ d) > 0)
    return pts, covered(pts, polys), cov, back >= 6


def run(tile, uid, rng):
    m = placement(tile, uid)
    ids, V = collision_triangles(m)
    N = np.cross(V[:, 1] - V[:, 0], V[:, 2] - V[:, 0])
    nz = N[:, 2] / np.maximum(np.linalg.norm(N, axis=1), 1e-12)
    polys = pm4_polygons(m, tile)
    vs = set(tuple(np.round(v, 2)) for v in V.reshape(-1, 3))
    corners = np.mean([tuple(np.round(v, 2)) in vs for q in polys for v in q['P']])
    print('%s %s uid %d: %d polygons, %.1f%% of their corners are WMO vertices' % (tile, m['file'].split('\\')[-1], uid, len(polys), 100 * corners))
    nrm = np.array([np.degrees(np.arccos(np.clip(abs(newell(q['P']) @ q['n']), -1, 1))) for q in polys])
    dv0 = np.array([abs(q['d'] + q['n'] @ q['P'][0]) for q in polys])
    dmean = np.array([abs(q['d'] + q['n'] @ q['P'].mean(0)) for q in polys])
    print('  plane: normal = Newell normal (< 0.05 deg) %d/%d; d through vertex 0 (< 0.001) %d/%d, through the vertex mean %d/%d'
          % ((nrm < 0.05).sum(), len(polys), (dv0 < 1e-3).sum(), len(polys), (dmean < 1e-3).sum(), len(polys)))
    sim = merge(V, nz)
    hit = match(sim, V, polys)
    ok = [(q, sim[h]) for q, h in zip(polys, hit) if h is not None]
    print('  greedy merge (tolerance %.2f yd): %d of %d polygons reproduced (%.0f%%), %d simulated' % (TOL, len(ok), len(polys), 100 * len(ok) / len(polys), len(sim)))
    seeds = [c[0] for q, c in sorted(ok, key=lambda x: x[0]['i'])]
    first = sum(key(q['P'][0], 2) == key(V[c[0]][0], 2) for q, c in ok)
    print('  matched polygons: MSUR order follows seed order %d/%d steps; vertex 0 = the seed\'s vertex 0 %d/%d'
          % (sum(b > a for a, b in zip(seeds, seeds[1:])), max(len(seeds) - 1, 0), first, len(ok)))
    n, inside, chords = cut_edges(V, nz, polys, rng)
    print('  edges cutting across WMO triangles: %d; inside a wall triangle: %d (random chords: %d)' % (n, inside, chords))
    allv = V.reshape(-1, 3)
    pts, kept, cov, solid = removed_floor(V, N, nz, tile_polygons(tile, allv.mean(0), np.ptp(allv[:, :2], 0).max() + 20), rng)
    rem = ~kept
    print('  walkable floor without a polygon: %.1f%% of %d sample points; explained: walkable face < 2 yd above %.0f%%, inside a solid %.0f%%, either %.0f%% '
          '(kept points flagged: %.2f%%, %.2f%%)' % (100 * rem.mean(), len(pts), 100 * cov[rem].mean() if rem.any() else 0, 100 * solid[rem].mean() if rem.any() else 0,
                                                    100 * (cov | solid)[rem].mean() if rem.any() else 0, 100 * cov[kept].mean(), 100 * solid[kept].mean()))

if __name__ == '__main__':
    rng = np.random.default_rng(1)
    for tile, uid in OBJECTS[:3] if '--walls' in sys.argv else OBJECTS:
        run(tile, uid, rng)
