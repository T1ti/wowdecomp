"""Materials under the WMO floor polygons of the file: do missed polygons span several MOPY materials more often than
matched ones, at the same size? (docs/PM4.md "Merging", lead: mixed materials)

    python -I material_mix.py [tile ...]          (default 32_23; ~10 s a tile)
    python -I material_mix.py 32_23 --list        (also the large mixed-material misses, with camGoto lines)

A file polygon's triangles are the walkable WMO triangles whose centroid lies inside it (floor_misses.inside). The 3.3.5
exporter sorts MOVI into material batches (MOBA); a bake that saw another face order would differ most where a floor
mixes materials.
"""
import os
import sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import collections
import numpy as np
import pm4gen as G
import pm4diff as D
import floor_misses as FM
from pm4lib import Pm4, pm4_path, world


def size_class(n):
    return '1' if n == 1 else '2' if n == 2 else '3-4' if n <= 4 else '5+'


def main():
    tiles = [a for a in sys.argv[1:] if not a.startswith('--')] or ['32_23']
    for tile in tiles:
        x, y = map(int, tile.split('_'))
        p = Pm4(pm4_path(x, y))
        objs = D.baked_objects(x, y)
        gen = [q['P'] for o in objs if o['kind'] == 'wmo' for q in G.wmo_floors(x, y, o, others=objs)]
        cls = p.msur['cls']
        idx = np.flatnonzero(((cls & 0x10) > 0) & ((cls & 0x04) == 0))
        obs = [p.polygon(i) for i in idx]
        mp, _ = D.match_polygons(obs, gen)
        tri, mat = [], []
        for o in objs:
            if o['kind'] != 'wmo':
                continue
            g, t, L, f, gs = G.wmo_collision(o['m']['file'])
            W = G.to_stored(o['tris'].reshape(-1, 3)).reshape(-1, 3, 3)
            for j in np.flatnonzero(G._nz(o['tris']) >= G.WALKABLE):
                tri.append(W[j])
                mat.append((o['m']['uid'], o['m']['file'].split(chr(92))[-1], int(gs[g[j]]['F'][t[j], 1])))
        C = np.array(tri).mean(1)
        res, cases = collections.Counter(), []
        for k, P in enumerate(obs):
            lo, hi = P.min(0) - 0.01, P.max(0) + 0.01
            cand = np.flatnonzero(np.all((C[:, :2] >= lo[:2]) & (C[:, :2] <= hi[:2]), 1))
            inn = [j for j in cand if FM.inside(C[j], P)]
            if not inn:
                continue
            ms = {mat[j] for j in inn}
            key = ('matched' if k in mp else 'missed', size_class(len(inn)))
            res[key] += 1
            res[key + ('mixed',)] += len(ms) > 1
            if k not in mp and len(inn) > 4 and len(ms) > 1:
                cases.append((int(idx[k]), mat[inn[0]][0], mat[inn[0]][1], len(inn), sorted(m[2] for m in ms), world(P.mean(0))))
        print('Tile %s: file WMO polygons by triangles under them; share with 2+ materials' % tile)
        for size in ('1', '2', '3-4', '5+'):
            print('  %-4s' % size + ''.join('   %s %4d, mixed %3d (%4.1f%%)' % (s, res[(s, size)], res[(s, size, 'mixed')],
                  100.0 * res[(s, size, 'mixed')] / max(res[(s, size)], 1)) for s in ('matched', 'missed')))
        if '--list' in sys.argv:
            for i, uid, name, n, ms, w in cases:
                print('  polygon %5d  uid %8d %-28s %2d triangles, materials %s  camGoto %.1f %.1f %.1f 0 -60' % (
                    i, uid, name, n, ms, w[0], w[1], w[2] + 25))


if __name__ == '__main__':
    main()
