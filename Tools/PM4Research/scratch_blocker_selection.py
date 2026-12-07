"""Measure candidate blocker geometry against the PM4 complete-ring scorer.

Set PM4_DATA and WOW_CLIENT_ROOT as documented in Tools/PM4Research/README.md.
Run both tile controls with --mode footprint --mode tile-supported-gap-0.1-slope.
Use --detailed to probe whether the recorded upper surface survives at each cut,
and to label isolated splits by their exact match to a newly recorded ring.
Those probes are used only for evaluation.
"""
import argparse
from collections import Counter, defaultdict
from pathlib import Path
import sys

import numpy as np

sys.path.insert(0, str(Path(__file__).resolve().parent))
import models
import pm4lib as pm
import wmo_floor_merge as merge
from wmo_floor_clearance import heights
import wmo_floors as floors


def plane_sets(ring):
    n = merge.plane_normal(ring)
    gap = np.r_[-n[:2] / n[2], -1, ring[0] @ n / n[2]]
    edge = np.roll(ring, -1, axis=0) - ring
    sides = np.column_stack((-edge[:, 1], edge[:, 0], np.zeros(len(ring))))
    footprint = np.column_stack((sides, -np.sum(sides * ring, axis=1)))
    low = gap - [0, 0, 0, .001]
    return footprint, low, [*footprint, low, -gap + [0, 0, 0, 2]]


def inside(poly, planes):
    for plane in planes:
        distance = poly @ plane[:3] + plane[3]
        if distance.max() <= 1e-7:
            return None
        if distance.min() < -1e-7:
            poly, _ = merge.split_face(poly, distance)
    return poly


def carve(rings, pairs, rule):
    out = []
    for ring, candidates in zip(rings, pairs):
        pieces = [ring]
        for planes, low, features in candidates:
            if rule(features):
                pieces = [part for piece in pieces for part in merge.outside_pieces(piece, planes, low)]
        if len(pieces) <= 1:
            out.extend(pieces)
            continue
        pieces = [piece for piece in pieces if merge.horizontal_area(piece) > .00001]
        if not pieces:
            continue
        points = np.vstack(pieces)
        _, first, indices = np.unique(np.round(points, 6), axis=0, return_index=True, return_inverse=True)
        vertices = points[first]
        loops = np.split(indices.reshape(-1), np.cumsum([len(piece) for piece in pieces])[:-1])
        loops = [loop for loop in loops if merge.horizontal_area(vertices[loop]) > .00001]
        out.extend(vertices[loop] for loop in merge.directed_merge(vertices, loops, [0] * len(loops)))
    return out


def candidates(rings, outlines, tri_groups, tris, tri_flags):
    lo = np.array([p.min(0) for p in rings])
    hi = np.array([p.max(0) for p in rings])
    slopes = np.array([merge.plane_normal(p) for p in rings])
    by_vertex = defaultdict(list)
    for j, t in enumerate(tris):
        for v in t:
            by_vertex[v].append(j)
    ring_faces = []
    for outline in outlines:
        faces = set(j for v in outline for j in by_vertex[v] if np.all(np.isin(tris[j], outline)))
        ring_faces.append(faces)
    group = [set(tri_groups[list(face)]) for face in ring_faces]
    flags = [set(tri_flags[list(face)]) for face in ring_faces]
    obstacles = [plane_sets(p) for p in rings]
    result = []
    for i, ring in enumerate(rings):
        near = np.flatnonzero(np.all((lo[:, :2] < hi[i, :2]) & (hi[:, :2] > lo[i, :2]), axis=1)
                             & (lo[:, 2] < hi[i, 2] + 2) & (hi[:, 2] > lo[i, 2] + .0005))
        row = []
        for j in near:
            if i == j:
                continue
            footprint, low_plane, planes = obstacles[j]
            overlap = inside(ring, footprint)
            if overlap is None:
                continue
            cut = inside(overlap, planes[-2:])
            if cut is None or merge.horizontal_area(cut) < .01 or np.max(cut @ low_plane[:3] + low_plane[3]) < .03:
                continue
            delta = overlap @ low_plane[:3] + low_plane[3] + .001
            lower_slope, upper_slope = slopes[[i, j]]
            area = merge.horizontal_area(cut)
            upper = rings[j]
            row.append((planes, low_plane, dict(
                lower=i, upper=int(j), cut=cut, upper_flags=flags[j], overlap=overlap,
                min=float(delta.min()), max=float(delta.max()), area=float(area),
                fraction=float(area / merge.horizontal_area(ring)),
                upper_fraction=float(area / merge.horizontal_area(upper)),
                overlap_fraction=float(area / merge.horizontal_area(overlap)),
                cut_width=float(2 * area / np.linalg.norm(
                    np.roll(cut, -1, axis=0)[:, :2] - cut[:, :2], axis=1).sum()),
                lower_corner_hits=int(np.all(ring @ np.array(planes)[:, :3].T +
                                             np.array(planes)[:, 3] > .0001, axis=1).sum()),
                slope_delta=float(np.linalg.norm(lower_slope - upper_slope)),
                upper_nz=float(upper_slope[2]), lower_nz=float(lower_slope[2]),
                same_group=bool(group[i] & group[j]), shared=len(set(outlines[i]) & set(outlines[j])),
            )))
        result.append(row)
    return result


RULES = {
    'base': lambda f: False,
    'footprint': lambda f: True,
    'cross-2': lambda f: f['max'] > 2.001,
    'cross-0-or-2': lambda f: f['max'] > 2.001 or f['min'] < -.001,
    'entirely-above': lambda f: f['min'] >= -.001,
    'other-connected-mesh': lambda f: f['shared'] == 0,
    'same-group': lambda f: f['same_group'],
    'upper-no-0x40': lambda f: not f['upper_flags'] or any(not x & 0x40 for x in f['upper_flags']),
    'upper-not-flat': lambda f: f['upper_nz'] < .999,
    'different-slopes': lambda f: f['slope_delta'] > .015,
    'deepest-above-0.25': lambda f: f['max'] > .25,
    'deepest-above-0.5': lambda f: f['max'] > .5,
    'deepest-above-1': lambda f: f['max'] > 1.,
    'upper-before': lambda f: f['upper'] < f['lower'],
    'upper-after': lambda f: f['upper'] > f['lower'],
    'gap-margin-0.1': lambda f: f['min'] < 1.9,
    'gap-margin-0.167': lambda f: f['min'] < 2 - 1 / 6,
    'gap-margin-0.25': lambda f: f['min'] < 1.75,
    'gap-margin-0.33': lambda f: f['min'] < 2 - 1 / 3,
    'width-0.05': lambda f: f['cut_width'] > .05,
    'width-0.1': lambda f: f['cut_width'] > .1,
    'relative-upper-1pct': lambda f: f['upper_fraction'] > .01,
    'relative-lower-1pct': lambda f: f['fraction'] > .01,
    'relative-overlap-10pct': lambda f: f['overlap_fraction'] > .10,
    'tile-supported': lambda f: f['in_tile_cut_area'] > 1e-7,
    'tile-supported-gap-0.1': lambda f: f['in_tile_cut_area'] > 1e-7 and f['min'] < 1.9,
    'tile-supported-gap-0.1-slope': lambda f: (f['in_tile_cut_area'] > 1e-7 and f['min'] < 1.9
                                              and f['slope_delta'] > .015),
    'upper-no-higher-walkable': lambda f: f['upper_walkable_clearance'] >= 2,
    'upper-not-in-solid': lambda f: f['upper_nearest_normal'] <= 0,
}


def trace(rings, clip_rings, pairs, observed, ids, baseline, uid, place, detailed):
    first = merge.NearPoints(np.array([p[0] for p in observed]))
    false = []
    for i, ring in enumerate(clip_rings):
        if not len(ring):
            continue
        hit = None
        for k, vertex in enumerate(ring):
            for j in first.nearby(vertex):
                if len(ring) == len(observed[j]) and np.all(
                        np.linalg.norm(np.roll(ring, -k, axis=0) - observed[j], axis=1) <= merge.CORNER_TOL):
                    hit = j
        if hit is not None:
            false.extend((i, int(ids[hit]), f) for _, _, f in pairs[i])
    print(f'  {uid} confirmed surviving rings intersected by candidate: '
          f'{len(set(i for i, _, _ in false))} rings, {len(false)} pairs')
    print('  passing on surviving rings:', {k: sum(fn(f) for _, _, f in false) for k, fn in RULES.items()})
    print('  candidate positions inside the tile:',
          sum(f['in_tile_cut_area'] > 1e-7 for _, _, f in false), '/', len(false), 'surviving-floor pairs')
    witnesses = sorted(false, key=lambda a: a[2]['area'], reverse=True)[:3]
    if false:
        largest_inside = max(false, key=lambda a: a[2]['in_tile_cut_area'])
        if not any((i, j, f['upper']) == (largest_inside[0], largest_inside[1], largest_inside[2]['upper'])
                   for i, j, f in witnesses):
            witnesses.append(largest_inside)
    for i, hit, f in witnesses:
        print(f'  counterexample lower {i} PM4 ring {hit} '
              f'{ {k: v for k, v in f.items() if k not in ("cut", "overlap")} }')
    if not detailed:
        return
    print('  upper collision is registered to PM4 at the cut centroid:',
          sum(f['upper_distance'] < .08 for _, _, f in false), '/', len(false), 'surviving-floor pairs')
    proven = []
    for i, row in enumerate(pairs):
        if len(clip_rings[i]) < 3 or len(row) != 1 or any(a[0] == i for a in false):
            continue
        planes, low, f = row[0]
        pieces = place(carve([rings[i]], [[(planes, low, f)]], RULES['footprint']))
        for piece in pieces:
            hit = next((j for k, vertex in enumerate(piece) for j in first.nearby(vertex)
                        if j not in baseline and len(piece) == len(observed[j]) and np.all(
                            np.linalg.norm(np.roll(piece, -k, axis=0) - observed[j], axis=1) <= merge.CORNER_TOL)), None)
            if hit is not None:
                proven.append((f, int(ids[hit])))
                break
    if proven:
        print(f'  exactly one candidate, split produces a complete ring outside baseline: {len(proven)}')
        print('  passing on those pairs:', {k: sum(fn(f) for f, _ in proven) for k, fn in RULES.items()})
        print('  upper collision is registered to PM4 at the cut centroid:',
              sum(f['upper_distance'] < .08 for f, _ in proven), '/', len(proven), 'isolated-cut pairs')
        qualified = [(f, hit) for f, hit in proven if RULES['tile-supported-gap-0.1-slope'](f)
                     and f['same_group'] and 0 < f['min'] < 2 < f['max'] and f['upper_distance'] < .08]
        if qualified:
            f, hit = max(qualified, key=lambda match: match[0]['in_tile_cut_area'])
            print(f'  positive lower {f["lower"]} upper {f["upper"]} PM4 ring {hit}'
                  f' same-group gap {f["min"]:.6f} to {f["max"]:.6f}'
                  f' total XY overlap {merge.horizontal_area(f["overlap"]):.6f}'
                  f' carve area in tile {f["in_tile_cut_area"]:.6f}'
                  f' upper distance {f["upper_distance"]:.6f}')


def upper_presence(pairs, observed, place):
    """Place the lower-overlap center on the blocker's plane for an upper-floor visibility probe."""
    probes = []
    for row in pairs:
        for _, low, f in row:
            p = f['cut'].mean(0)
            p[2] += p @ low[:3] + low[3] + .001
            probes.append(p)
    if not probes:
        return
    points = place(np.array(probes))
    distance = np.full(len(points), np.inf)
    for poly in observed:
        for i in range(1, len(poly) - 1):
            ix, z = heights(points, poly[[0, i, i + 1]])
            distance[ix] = np.minimum(distance[ix], abs(points[ix, 2] - z))
    for f, dz in zip((f for row in pairs for _, _, f in row), distance):
        f['upper_distance'] = float(dz)


def upper_clearance(pairs, triangles, nz):
    features = [f for row in pairs for _, _, f in row]
    if not features:
        return
    points = []
    for row in pairs:
        for _, low, f in row:
            p = f['cut'].mean(0)
            p[2] += p @ low[:3] + low[3] + .001
            points.append(p)
    points = np.array(points)
    nearest = np.full(len(points), np.inf)
    nearest_normal = np.zeros(len(points))
    walkable = np.full(len(points), np.inf)
    for tri, normal in zip(triangles, nz):
        ix, z = heights(points, tri)
        dz = z - points[ix, 2]
        forward = dz > .2
        indices = ix[forward]
        distances = dz[forward]
        if normal >= floors.WALKABLE:
            walkable[indices] = np.minimum(walkable[indices], distances)
        closer = distances < nearest[indices]
        nearest[indices[closer]] = distances[closer]
        nearest_normal[indices[closer]] = normal
    for f, dz, normal in zip(features, walkable, nearest_normal):
        f['upper_walkable_clearance'] = float(dz)
        f['upper_nearest_normal'] = float(normal)


def run(tile, mode, trace_uid, detailed):
    x, y = map(int, tile.split('_'))
    pm4 = pm.Pm4(pm.pm4_path(x, y))
    totals = defaultdict(Counter)
    for placement in pm.objects(x, y)['modf']:
        uid = placement['uid']
        if trace_uid and uid not in trace_uid:
            continue
        groups = models.wmo_groups(placement['file'])
        local, face_group, face_flag = [], [], []
        for g, group in enumerate(groups):
            flags = group['F'][:, 0]
            collision = ((flags & 8) != 0) | (((flags & 32) != 0) & ((flags & 4) == 0))
            local.extend(group['V'][group['I'][collision]])
            face_group.extend([g] * int(np.sum(collision)))
            face_flag.extend(flags[collision])
        local = np.array(local)
        vertices, inverse = np.unique(local.reshape(-1, 3), axis=0, return_inverse=True)
        tris = inverse.reshape(-1, 3)
        normal = np.cross(local[:, 1] - local[:, 0], local[:, 2] - local[:, 0])
        nz = normal[:, 2] / np.maximum(np.linalg.norm(normal, axis=1), 1e-12)
        outlines = merge.directed_merge(vertices, tris, np.array(face_group), nz >= floors.WALKABLE)
        rings = [vertices[idx] for idx in outlines]
        pairs = candidates(rings, outlines, np.array(face_group), tris, np.array(face_flag))
        key = np.float32(placement['pos'][1]).view(np.uint32).item()
        ids = np.flatnonzero(pm4.msur['objZ'] == key)
        observed = [pm4.polygon(i) for i in ids]

        def placed_and_clipped(local_rings):
            return [merge.tile_clip(pm.world(models.place(r, placement)), x, y) for r in local_rings]

        clip_rings = placed_and_clipped(rings)
        for row in pairs:
            for _, _, f in row:
                f['in_tile_cut_area'] = float(merge.horizontal_area(placed_and_clipped([f['cut']])[0]))
        upper_clearance(pairs, local, nz)
        if detailed:
            upper_presence(pairs, observed, lambda points: pm.world(models.place(points, placement)))
        baseline, _ = merge.ring_matches(observed, [r for r in clip_rings if len(r) >= 3])
        print(f'{tile} {uid} {placement["file"].split(chr(92))[-1]} {len(observed)} recorded', flush=True)
        trace(rings, clip_rings, pairs, observed, ids, baseline, uid, placed_and_clipped, detailed)
        outcomes = {}
        for name in mode:
            predicted = [r for r in placed_and_clipped(carve(rings, pairs, RULES[name])) if len(r) >= 3]
            hits, _ = merge.ring_matches(observed, predicted)
            counts = dict(matches=len(hits), predictions=len(predicted), gained=len(hits - baseline),
                          lost=len(baseline - hits))
            totals[name].update(counts)
            outcomes[name] = hits
            print(' ', name, counts, flush=True)
        if 'footprint' in outcomes:
            footprint = outcomes['footprint']
            for name in outcomes.keys() - {'footprint', 'base'}:
                delta = dict(new_vs_footprint=len(outcomes[name] - footprint),
                             lost_vs_footprint=len(footprint - outcomes[name]))
                totals[name].update(delta)
                print(' ', name, delta, flush=True)
    print(tile, {name: dict(count) for name, count in totals.items()}, flush=True)


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--tile', action='append', choices=merge.TILES)
    parser.add_argument('--uid', action='append', type=int)
    parser.add_argument('--mode', action='append', choices=RULES)
    parser.add_argument('--detailed', action='store_true')
    args = parser.parse_args()
    for tile in args.tile or merge.TILES:
        run(tile, args.mode or list(RULES), args.uid, args.detailed)
