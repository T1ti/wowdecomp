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
"""
import os
import sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import collections
import numpy as np
import pm4diff as D
import pm4gen as G
import wmo_floor_merge as M
from pm4lib import Pm4, pm4_path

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
    objs = D.baked_objects(x, y)
    gen = [q['P'] for o in objs if o['kind'] == 'wmo' for q in G.wmo_floors(x, y, o, others=objs)]
    cls = p.msur['cls']
    obs = [p.polygon(i) for i in np.flatnonzero(((cls & 0x10) > 0) & ((cls & 0x04) == 0))]
    mp, _ = D.match_polygons(obs, gen)

    W = np.concatenate([G.to_stored(o['tris'].reshape(-1, 3)).reshape(-1, 3, 3) for o in objs if o['kind'] == 'wmo'])
    V = W.reshape(-1, 3)
    vnear = M.NearPoints(V)
    mesh = np.concatenate([np.stack([W[:, i], W[:, (i + 1) % 3]], 1) for i in range(3)])
    GC = np.concatenate(gen)
    gnear = M.NearPoints(GC)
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


if __name__ == '__main__':
    main()
