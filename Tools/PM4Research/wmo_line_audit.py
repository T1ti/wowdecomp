"""Line provenance of recorded WMO floor edges (diagnosis only: recorded rings are compared, never used as input).

For every recorded floor ring of each WMO placement on a tile, test which line of the generator each edge lies on:
both ends within 0.006 yd of a segment's line (3D for surfaces, xy for cutter outlines and triangle projections),
'seg' when the edge overlaps the segment's span, 'ext' when it lies on the line's extension only. Sources: the
emitted rings, walkable and other collision triangle edges, the pre-cut merge, the own cutters, the cut pieces, the
stage-1 polygons and their fans from vertex 0, the other objects' cutter polygons and triangles, the tile border, the
line 2 yd under an own or other cutter's fit plane (inside its box), and chords between vertices that exist at some
stage. Summary per tile: missed-ring edges by first explaining source; --save writes the rows for later analysis.

    python -I Tools/PM4Research/wmo_line_audit.py 29_19 32_23 [--save audit.pkl]
"""
import argparse
import collections
import pickle
from pathlib import Path
import sys

import numpy as np

sys.path.insert(0, str(Path(__file__).resolve().parent))
import models as M
import pm4diff as D
import pm4gen_ruled_out as G
import pm4lib as P

TOL = 0.006
SURFACE = ('src', 'wall', 'precut', 'piece', 'st1', 'fan1')
CUTTER = ('own', 'nbr', 'border')
EXTRA = ('clr', 'own_tri_xy', 'own_wall_xy', 'nbr_tri_xy', 'nbr_wall_xy', 'chord')
XY = {'own', 'nbr', 'own_tri_xy', 'own_wall_xy', 'nbr_tri_xy', 'nbr_wall_xy'}


def ring_segments(rings):
    return np.array([(r[k], r[(k + 1) % len(r)]) for r in rings for k in range(len(r))]).reshape(-1, 2, 3)


def fan_segments(rings):
    return np.array([(r[0], r[k]) for r in rings for k in range(2, len(r) - 1)]).reshape(-1, 2, 3)


def on_line(A, B, S, xy):
    """2 when AB overlaps a segment of S on its line, 1 when it lies on a line's extension only, else 0."""
    if not len(S):
        return 0
    d = S[:, 1] - S[:, 0]
    a, b = A - S[:, 0], B - S[:, 0]
    if xy:
        d, a, b = d.copy(), a.copy(), b.copy()
        d[:, 2] = a[:, 2] = b[:, 2] = 0
    L2 = np.maximum((d * d).sum(1), 1e-18)
    ta, tb = (a * d).sum(1) / L2, (b * d).sum(1) / L2
    on = ((np.linalg.norm(a - ta[:, None] * d, axis=1) <= TOL) & (np.linalg.norm(b - tb[:, None] * d, axis=1) <= TOL)
          & (L2 > 1e-8))
    if not on.any():
        return 0
    eps = TOL / np.sqrt(L2)
    return 2 if np.any(on & (np.maximum(ta, tb) > eps) & (np.minimum(ta, tb) < 1 - eps)) else 1


def audit(tile):
    x, y = map(int, tile.split('_'))
    objects = D.baked_objects(x, y)
    pm4 = P.Pm4(P.pm4_path(x, y))
    floor = (pm4.msur['cls'] & 0x14) == 0x10
    captured = collections.defaultdict(dict)      # {id(object): its own cut and other cutters}; one call builds the whole tile
    own_cut, other_cutters = G._own_cut, G._other_cutters

    def own_hook(o, L, walk, keep, vertices, tris, polys, g, sources, cutters, plane0):
        result = own_cut(o, L, walk, keep, vertices, tris, polys, g, sources, cutters, plane0)
        captured[id(o)].update(rec=[np.asarray(p, float) for p in polys], cut=[np.asarray(c.ring, float) for c in cutters],
                               pieces=[np.asarray(p, float) for _, p in result[0]])
        return result

    def other_hook(o, others, T, *order):
        cutters = other_cutters(o, others, T, *order)
        captured[id(o)]['nbr'] = [np.asarray(c, float) for c in cutters]
        return cutters

    G._own_cut, G._other_cutters = own_hook, other_hook
    rows = []
    try:
        for o in objects:
            if o['kind'] != 'wmo':
                continue
            generated = G.wmo_floors(x, y, o, others=objects)
            cap = captured[id(o)]
            ids = np.flatnonzero(floor & (pm4.msur['objZ'] == o['key']))
            observed = [pm4.polygon(i).astype(float) for i in ids]
            matches, _ = D.match_polygons(observed, [q['P'] for q in generated])
            place = lambda R: [M.place(np.asarray(r, float), o['m']) for r in R]
            Lt = G.wmo_collision(o['m']['file'])[2]
            Wt = M.place(Lt.reshape(-1, 3), o['m']).reshape(-1, 3, 3) if len(Lt) else np.zeros((0, 3, 3))
            nz = G._nz(Wt) if len(Wt) else np.zeros(0)
            stage1 = [np.asarray(r, float) for r in o.get('_stage1', [])]
            lo, hi = (Wt.reshape(-1, 3).min(0), Wt.reshape(-1, 3).max(0)) if len(Wt) else (np.zeros(3), np.zeros(3))
            near = [q for q in objects if q is not o and len(q['tris']) and np.all(q['tris'].max((0, 1))[:2] >= lo[:2] - 1)
                    and np.all(q['tris'].min((0, 1))[:2] <= hi[:2] + 1)]
            Nt = np.concatenate([q['tris'] for q in near]) if near else np.zeros((0, 3, 3))
            Nz = G._nz(Nt) if len(Nt) else np.zeros(0)
            emitted = [P.world(q['P']) for q in generated]
            segments = dict(out=ring_segments(emitted), src=ring_segments(list(Wt[nz >= G.WALKABLE])),
                            wall=ring_segments(list(Wt[nz < G.WALKABLE])), precut=ring_segments(place(cap.get('rec', []))),
                            own=ring_segments(place(cap.get('cut', []))), piece=ring_segments(place(cap.get('pieces', []))),
                            st1=ring_segments(stage1), fan1=fan_segments(stage1), nbr=ring_segments(cap.get('nbr', [])),
                            nbr_tri_xy=ring_segments(list(Nt[Nz >= G.WALKABLE])),
                            nbr_wall_xy=ring_segments(list(Nt[Nz < G.WALKABLE])))
            segments['own_tri_xy'], segments['own_wall_xy'] = segments['src'], segments['wall']
            planes = [(C, G.fit_plane(C)) for C in place(cap.get('cut', [])) + cap.get('nbr', [])]
            stage_vertices = np.concatenate(place(cap.get('pieces', [])) + stage1 + emitted or [np.zeros((0, 3))])
            limits = [G.tile_limit(x), G.tile_limit(x, True), G.tile_limit(y), G.tile_limit(y, True)]
            for i, S in zip(ids, observed):
                W = P.world(S)
                edges = []
                for k in range(len(W)):
                    A, B = W[k], W[(k + 1) % len(W)]
                    flags = {name: on_line(A, B, seg, name in XY) for name, seg in segments.items()}
                    a, b = S[k], S[(k + 1) % len(S)]
                    flags['border'] = 2 * int(any(abs(a[0] - v) < 1e-3 and abs(b[0] - v) < 1e-3 for v in limits[:2]) or
                                              any(abs(a[1] - v) < 1e-3 and abs(b[1] - v) < 1e-3 for v in limits[2:]))
                    flags['clr'] = 0
                    for C, (n, d) in planes:
                        za = (d - n[0] * A[0] - n[1] * A[1]) / n[2]
                        zb = (d - n[0] * B[0] - n[1] * B[1]) / n[2]
                        if (abs(za - G.M2_CLEARANCE - A[2]) < 0.01 and abs(zb - G.M2_CLEARANCE - B[2]) < 0.01 and
                                np.all(np.minimum(A, B)[:2] > C.min(0)[:2] - .01) and np.all(np.maximum(A, B)[:2] < C.max(0)[:2] + .01)):
                            flags['clr'] = 2
                            break
                    flags['chord'] = 2 * int(len(stage_vertices) > 0 and np.linalg.norm(stage_vertices - A, axis=1).min() <= TOL
                                             and np.linalg.norm(stage_vertices - B, axis=1).min() <= TOL)
                    edges.append(flags)
                rows.append(dict(tile=tile, uid=o['m']['uid'], name=Path(o['m']['file'].replace(chr(92), '/')).stem,
                                 msur=int(i), matched=list(ids).index(i) in matches, edges=edges))
            print(tile, o['m']['uid'], len(ids), len(matches), flush=True)
    finally:
        G._own_cut, G._other_cutters = own_cut, other_cutters
    return rows


def explain(e):
    if e['out'] == 2:
        return 'emitted edge'
    if any(e[k] == 2 for k in ('src', 'wall')):
        return 'collision edge'
    if any(e[k] == 2 for k in ('precut', 'piece', 'st1')):
        return 'stage-1 edge'
    if e['fan1'] == 2:
        return 'stage-1 fan diagonal'
    if any(e[k] == 2 for k in CUTTER):
        return 'cutter side'
    if any(e[k] == 1 for k in SURFACE + CUTTER + ('out',)):
        return 'extension of a line'
    if e['chord'] == 2:
        return 'chord between existing vertices'
    if e['clr'] == 2:
        return 'clearance line'
    if any(e[k] for k in EXTRA):
        return 'triangle edge projection'
    return 'no line'


def report(rows):
    missed = [r for r in rows if not r['matched']]
    count = collections.Counter(explain(e) for r in missed for e in r['edges'])
    total = sum(count.values())
    print(f'{len(missed)} missed rings, {total} edges')
    for name, n in count.most_common():
        print(f'   {name:34s} {n:7d} {100 * n / max(total, 1):5.1f}%')
    rings = collections.Counter('no line' in [explain(e) for e in r['edges']] for r in missed)
    print(f'missed rings with an edge on no line: {rings[True]} of {len(missed)}')


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument('tiles', nargs='+')
    parser.add_argument('--save', type=Path)
    args = parser.parse_args()
    rows = []
    for tile in args.tiles:
        rows += audit(tile)
    report(rows)
    if args.save:
        args.save.write_bytes(pickle.dumps(rows))


if __name__ == '__main__':
    main()
