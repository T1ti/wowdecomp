"""Sort a tile's unmatched WMO floor polygons into kinds of miss (docs/PM4.md "What is left").

    python -I floor_misses.py 32_23

File polygons the generator does not reproduce exactly:
  - uncut: every corner is a placed WMO vertex or on the tile border, so only the merge (the partition) differs;
    split by whether the polygon has an edge that is no mesh edge (a quad split along the other diagonal);
  - cut: a corner is neither, split by what the generator does with those cut corners: makes them all (only the
    partition differs), has them on one of its edges only (the cut line is there, the pieces are split or merged
    differently), or never makes one (a cut line is missing: trims along walls, or a wrong cutter);
  - and whether the generator has any floor at its centre (0.3 yd in height).
Generated polygons that match nothing: whether the file has floor at their centre (removal differences when not).

    python -I floor_misses.py 32_23 --corners

also sorts the cut corners of the missed polygons that the generator never makes (not a vertex, not on an edge, in 3D):
made in xy with another height (a different pre-cut polygon: the height is interpolated along its edges); on an edge of
one of the WMO's own cutters 0.05-2.1 yd above; on the extension of such an edge (a split of the whole piece); 2 yd
under a cutter's fit plane; on another object's cutter edge above; on another object's face (its floor crossing, or a wall); none of these.
"""
import os
import sys
sys.path[:0] = [os.path.dirname(os.path.abspath(__file__)), os.path.dirname(os.path.dirname(os.path.abspath(__file__)))]
import collections
import numpy as np
import pm4diff as D
import models
import pm4gen as G
import pm4gen_ruled_out as older
from pm4lib import NearPoints, Pm4, pm4_path

TOL = 0.006
TILE = 1600 / 3


def segments(polys):
    return np.concatenate([np.stack([P, np.roll(P, -1, 0)], 1) for P in polys])


def on_segment(v, S):
    A, B = S[:, 0], S[:, 1]
    box = ((np.minimum(A[:, 0], B[:, 0]) <= v[0] + 0.01) & (np.maximum(A[:, 0], B[:, 0]) >= v[0] - 0.01) &
           (np.minimum(A[:, 1], B[:, 1]) <= v[1] + 0.01) & (np.maximum(A[:, 1], B[:, 1]) >= v[1] - 0.01))
    A, d = A[box], (B - A)[box]
    if not len(A):
        return False
    t = np.clip(np.einsum('ij,ij->i', v - A, d) / np.maximum(np.einsum('ij,ij->i', d, d), 1e-12), 0, 1)
    return bool((np.linalg.norm(A + t[:, None] * d - v, axis=1) <= TOL).any())


def inside(pt, P):
    A = P[:, :2]
    B = np.roll(A, -1, 0)
    c = (B[:, 0] - A[:, 0]) * (pt[1] - A[:, 1]) - (B[:, 1] - A[:, 1]) * (pt[0] - A[:, 0])
    if not (np.all(c >= -1e-6) or np.all(c <= 1e-6)):
        return False
    n = G.newell(P)
    if abs(n[2]) < 1e-9:
        return False
    z = P[0, 2] - (n[0] * (pt[0] - P[0, 0]) + n[1] * (pt[1] - P[0, 1])) / n[2]
    return abs(z - pt[2]) < 0.3


def covered(pt, polys):
    return any(inside(pt, Q) for Q in polys
               if Q[:, 0].min() <= pt[0] <= Q[:, 0].max() and Q[:, 1].min() <= pt[1] <= Q[:, 1].max())


def main():
    tile = sys.argv[1] if len(sys.argv) > 1 else '32_23'
    x, y = map(int, tile.split('_'))
    p = Pm4(pm4_path(x, y))
    objs = G.objects(x, y)
    gen = [q['P'] for o in objs if o['kind'] == 'wmo' for q in G.wmo_floors(x, y, o, others=objs)]
    cls = p.msur['cls']
    obs = [p.polygon(i) for i in np.flatnonzero(((cls & 0x10) > 0) & ((cls & 0x04) == 0))]
    mp, _ = D.match_polygons(obs, gen)

    W = np.concatenate([G.to_stored(o['tris'].reshape(-1, 3)).reshape(-1, 3, 3) for o in objs if o['kind'] == 'wmo'])
    V = W.reshape(-1, 3)
    vnear = NearPoints(V)
    mesh = np.concatenate([np.stack([W[:, i], W[:, (i + 1) % 3]], 1) for i in range(3)])
    GC = np.concatenate(gen)
    gnear = NearPoints(GC)
    gseg = segments(gen)

    def model_corner(v):
        r = [v[0] % TILE, v[1] % TILE]
        if min(min(a, TILE - a) for a in r) < TOL:
            return True
        return any(np.linalg.norm(V[i] - v) <= TOL for i in vnear.nearby(v))

    def gen_vertex(v):
        return any(np.linalg.norm(GC[i] - v) <= TOL for i in gnear.nearby(v))

    count, area = collections.Counter(), collections.Counter()
    for k, P in enumerate(obs):
        if k in mp:
            continue
        cuts = [v for v in P if not model_corner(v)]
        if not cuts:
            mids = [0.5 * (P[i] + P[(i + 1) % len(P)]) for i in range(len(P))]
            kind = 'uncut, an edge that is no mesh edge' if any(
                not on_segment(m, mesh) for m in mids) else 'uncut, all edges on mesh edges'
        else:
            made = ['vertex' if gen_vertex(v) else 'edge' if on_segment(v, gseg) else 'none' for v in cuts]
            kind = ('cut, a cut corner the generator never makes' if 'none' in made else
                    'cut, a cut corner on a generated edge only' if 'edge' in made else 'cut, all cut corners made')
        if not covered(P.mean(0), gen):
            kind += ' (generator has no floor there)'
        count['file: ' + kind] += 1
        area['file: ' + kind] += G.area3d(P)
    matched = set(mp.values())
    for j, P in enumerate(gen):
        if j not in matched:
            kind = 'generated: file has floor there' if covered(P.mean(0), obs) else 'generated: file has no floor'
            count[kind] += 1
            area[kind] += G.area3d(P)
    print('%s: file WMO polygons %d, reproduced %d, generated %d' % (tile, len(obs), len(mp), len(gen)))
    for k in sorted(count):
        print('  %-75s %5d %9.1f yd2' % (k, count[k], area[k]))
    if '--corners' in sys.argv:
        corners(p, objs, obs, mp, gen, model_corner, gen_vertex, gseg)


def corners(p, objs, obs, mp, gen, model_corner, gen_vertex, gseg):
    cls = p.msur['cls']
    oi = np.flatnonzero(((cls & 0x10) > 0) & ((cls & 0x04) == 0))
    bykey = {o['key']: o for o in objs if o['kind'] == 'wmo'}
    GC = np.concatenate(gen)
    placed = [(o, G.to_stored(o['tris'])) for o in objs if len(o['tris'])]
    cache = {}

    def own_cutters(o):
        u = o['m']['uid']
        if u not in cache:
            g, t, L, f, gs = G.wmo_collision(o['m']['file'])
            n = np.cross(L[:, 1] - L[:, 0], L[:, 2] - L[:, 0])
            walk = n[:, 2] / np.maximum(np.linalg.norm(n, axis=1), 1e-12) >= G.WALKABLE
            V, inv = np.unique(L.reshape(-1, 3), axis=0, return_inverse=True)
            cache[u] = [V[r] for r in older.directed_merge(V, inv.reshape(-1, 3), g, walk, older.WMO_CUTTER_STRAIGHT)]
        return cache[u]

    def local(v, o):
        w = np.array([G.ORIGIN - v[0], G.ORIGIN - v[1], v[2]])
        return (w - models.placement_world(np.array(o['m']['pos']))) @ models.rotation(o['m']) / models.scale_of(o['m'])

    def made_xy(v):
        if ((np.linalg.norm(GC[:, :2] - v[:2], axis=1) <= TOL) & (np.abs(GC[:, 2] - v[2]) < 0.3)).any():
            return True
        A, B = gseg[:, 0], gseg[:, 1]
        e = B - A
        t = np.clip(np.einsum('ij,ij->i', v[:2] - A[:, :2], e[:, :2]) / np.maximum(np.einsum('ij,ij->i', e[:, :2], e[:, :2]), 1e-12), 0, 1)
        q = A + t[:, None] * e
        return bool(((np.linalg.norm(q[:, :2] - v[:2], axis=1) <= TOL) & (np.abs(q[:, 2] - v[2]) < 0.3)).any())

    def kind(v, o):
        if made_xy(v):
            return 'made in xy, height off (a different pre-cut polygon)'
        q = local(v, o)
        ext = False
        for P in own_cutters(o):
            fn, fd = older.fit_plane(P)
            h = (fd - fn[:2] @ q[:2]) / fn[2] - q[2]
            for k in range(len(P)):
                A, B = P[k], P[(k + 1) % len(P)]
                e = B[:2] - A[:2]
                l2 = e @ e
                if l2 < 1e-10 or abs(e[0] * (q[1] - A[1]) - e[1] * (q[0] - A[0])) / np.sqrt(l2) >= TOL:
                    continue
                t = (q[:2] - A[:2]) @ e / l2
                if -0.01 <= t <= 1.01 and 0.05 < h < 2.1:
                    return 'on an own cutter edge 0.05-2.1 yd above'
                if P[:, 2].min() - q[2] < 2.1 and P[:, 2].max() - q[2] > 0.05:
                    ext = True
        if ext:
            return 'on the extension of an own cutter edge'
        for P in own_cutters(o):
            fn, fd = older.fit_plane(P)
            if inside(np.r_[q[:2], (fd - fn[:2] @ q[:2]) / fn[2]], P) and abs((fd - fn[:2] @ q[:2]) / fn[2] - q[2] - 2.0) < 0.02:
                return '2 yd under an own cutter'
        for o2, T in placed:
            if o2 is o:
                continue
            for C in older.cutter_polygons(o2):
                C = G.to_stored(C)
                if C[:, 0].max() < v[0] - 0.01 or C[:, 0].min() > v[0] + 0.01 or C[:, 1].max() < v[1] - 0.01 or C[:, 1].min() > v[1] + 0.01:
                    continue
                for k in range(len(C)):
                    A, B = C[k], C[(k + 1) % len(C)]
                    e = B[:2] - A[:2]
                    l2 = e @ e
                    if l2 < 1e-10:
                        continue
                    t = (v[:2] - A[:2]) @ e / l2
                    if (-0.01 <= t <= 1.01 and abs(e[0] * (v[1] - A[1]) - e[1] * (v[0] - A[0])) / np.sqrt(l2) < TOL and
                            0.05 < A[2] + t * (B[2] - A[2]) - v[2] < 2.05):
                        return "on another object's cutter edge above"
        for o2, T in placed:
            if o2 is o:
                continue
            sel = ((T[:, :, 0].min(1) <= v[0] + 0.02) & (T[:, :, 0].max(1) >= v[0] - 0.02) &
                   (T[:, :, 1].min(1) <= v[1] + 0.02) & (T[:, :, 1].max(1) >= v[1] - 0.02))
            if sel.any() and D.point_triangle_distance(v[None], T[sel])[0] < 0.01:
                return "on another object's face"
        return 'none of these'

    cnt = collections.Counter()
    for k, P in enumerate(obs):
        if k in mp:
            continue
        o = bykey.get(p.msur['objZ'][oi[k]])
        for v in P:
            if o is None or model_corner(v) or gen_vertex(v) or on_segment(v, gseg):
                continue
            cnt[kind(v, o)] += 1
    print('  cut corners of missed polygons that the generator never makes: %d' % sum(cnt.values()))
    for k, n in cnt.most_common():
        print('    %-60s %5d' % (k, n))


if __name__ == '__main__':
    main()
