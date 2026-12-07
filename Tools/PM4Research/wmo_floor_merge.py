"""Reproduce the WMO merge and tile-boundary experiment in docs/PM4.md.

Set PM4_DATA and WOW_CLIENT_ROOT as for wmo_floors.py. Run with python -I.
The default compares both algorithms against both terrain- and placement-checked tiles.
"""
import argparse
from collections import Counter, defaultdict
from itertools import product
from pathlib import Path
import sys

import numpy as np

sys.path.insert(0, str(Path(__file__).resolve().parent))
import wmo_floors as floors
import pm4lib as pm
import models
from pm4gen import area3d, MIN_AREA_3D, tile_clip_ordered

PLANE_TOL = 1 / 6
CORNER_TOL = .006  # measurement tolerance in yards, separate from the merge
STRAIGHT_TOL = .001  # horizontal distance in yards, fitted simplification tolerance
MIN_FLOOR_EDGE = .1  # 3D output edge length, yd
TILES = ('46_52', '60_1')


def edges(loop):
    return zip(loop, loop[1:] + loop[:1])


def turns(points):
    delta = np.roll(points, -1, axis=0) - points
    return np.cross(np.roll(delta, 1, axis=0), delta)[:, 2]


def plane_normal(points):
    # Translation-invariant form of the Newell normal.
    n = np.cross(points[1:-1] - points[0], points[2:] - points[0]).sum(0)
    return n / np.linalg.norm(n)


def boundary_turns(points):
    """Treat a corner within STRAIGHT_TOL of the segment between its neighbors as straight."""
    xy = points[:, :2]
    prev = np.roll(xy, 1, axis=0)
    span = np.roll(xy, -1, axis=0) - prev
    along = np.sum((xy - prev) * span, axis=1) / np.maximum(np.sum(span * span, axis=1), 1e-24)
    projected = prev + np.clip(along, 0, 1)[:, None] * span
    return np.where(np.linalg.norm(xy - projected, axis=1) <= STRAIGHT_TOL, 0., turns(points))


def directed_merge(vertices, faces, groups, walkable=None):
    """Visit receivers in MOVI order. Earlier surviving polygons remain eligible donors."""
    indices = range(len(faces)) if walkable is None else np.flatnonzero(walkable)
    loops = {i: tuple(faces[i]) for i in indices}
    adjacent = defaultdict(set)

    def index(i, add):
        for edge in edges(loops[i]):
            if add:
                adjacent[edge].add(i)
            else:
                adjacent[edge].discard(i)

    for i in loops:
        index(i, True)
    for i in list(loops):
        while i in loops:
            loop = loops[i]
            p = vertices[list(loop)]
            n = plane_normal(p)
            joined = False
            for k, (a, b) in enumerate(edges(loop)):
                for j in sorted(adjacent.get((b, a), ())):
                    donor = loops[j]
                    if i == j or groups[i] != groups[j] or len(set(loop).intersection(donor)) != 2:
                        continue
                    if np.max(abs((vertices[list(donor)] - p[0]) @ n)) > PLANE_TOL:
                        continue
                    start = (donor.index(a) + 1) % len(donor)
                    extra = (donor[start:] + donor[:start])[:-2]
                    merged = loop[:k + 1] + extra + loop[k + 1:]
                    t = boundary_turns(vertices[list(merged)])
                    if np.any(t < 0) or not 3 <= np.count_nonzero(t) <= 10:
                        continue
                    index(i, False)
                    index(j, False)
                    del loops[j]
                    loops[i] = tuple(np.asarray(merged)[t != 0])
                    index(i, True)
                    joined = True
                    break
                if joined:
                    break
            if not joined:
                break
    result = []
    for loop in loops.values():
        idx = np.array(loop)
        keep = boundary_turns(vertices[idx]) != 0
        result.append(idx[keep] if np.count_nonzero(keep) >= 3 else idx)
    return result


def horizontal_area(p):
    if len(p) < 3:
        return 0.
    xy = p[:, :2] - p[0, :2]
    q = np.roll(xy, -1, axis=0)
    return abs(np.sum(xy[:, 0] * q[:, 1] - xy[:, 1] * q[:, 0])) / 2


def finish_floor(p):
    """Collapse short directed edges to their start, including the closing edge."""
    while len(p) >= 3:
        lengths = np.linalg.norm(np.roll(p, -1, axis=0) - p, axis=1)
        i = int(lengths.argmin())
        if lengths[i] >= MIN_FLOOR_EDGE:
            return p if area3d(p) >= MIN_AREA_3D else None
        p = np.delete(p, (i + 1) % len(p), axis=0)
    return None


def split_face(poly, distances, edge_walk=False):
    inside, outside = [], []
    a, da = poly[-1], distances[-1]
    for b, db in zip(poly, distances):
        if da * db < 0:
            hit = a + (da / (da - db)) * (b - a)
            inside.append(hit)
            outside.append(hit)
        if db >= 0:
            inside.append(b)
        if db <= 0:
            outside.append(b)
        a, da = b, db
    # Visiting edge 0->1 first puts a crossing on the closing edge last.
    # All other retained vertices and crossings already have that order.
    if edge_walk and distances[-1] * distances[0] < 0:
        inside.append(inside.pop(0))
        outside.append(outside.pop(0))
    return np.array(inside), np.array(outside)


def partition(lower, planes, edge_walk=False, plane_epsilon=0.):
    """Return the common interior and the outside pieces in clipping-plane order."""
    inside = lower
    outside = []
    for i, plane in enumerate(planes):
        distance = inside @ plane[:3] + plane[3]
        if plane_epsilon:
            distance[abs(distance) <= plane_epsilon * np.linalg.norm(plane[:3])] = 0.
        if distance.max() <= 1e-7:
            return None, []
        if distance.min() < -1e-7:
            inside, piece = split_face(inside, distance, edge_walk)
            if horizontal_area(piece) > 1e-7:
                outside.append((i, piece))
    return inside, outside


def cuts_floor(inside, gap_plane):
    return (inside is not None and horizontal_area(inside) >= .01
            and np.max(inside @ gap_plane[:3] + gap_plane[3]) >= .03)


def outside_pieces(lower, planes, gap_plane, supported_sides=False, edge_walk=False, plane_epsilon=0.):
    """Keep the pieces outside the footprint and clearance interval of one cutter."""
    inside, outside = partition(lower, planes, edge_walk, plane_epsilon)
    if not cuts_floor(inside, gap_plane):
        return [lower]
    if supported_sides and len(outside) > 1:
        # A footprint side can split the lower ring far beyond either end of the
        # actual cut. Keep that split only if it bounds an edge of the removed ring.
        lengths = np.linalg.norm(np.roll(inside[:, :2], -1, axis=0) - inside[:, :2], axis=1)
        skipped = set()
        side_epsilon = max(1e-7, plane_epsilon)
        for i, _ in outside:
            plane = planes[i]
            if plane[2] != 0:  # Both clearance planes still apply.
                continue
            tolerance = side_epsilon * np.linalg.norm(plane[:2])
            on = abs(inside @ plane[:3] + plane[3]) <= tolerance
            if not np.any(on & np.roll(on, -1) & (lengths > 1e-7)):
                skipped.add(i)
        if skipped:
            trial, pieces = partition(lower, [q for i, q in enumerate(planes) if i not in skipped],
                                      edge_walk, plane_epsilon)
            # A warped lower ring interpolates Z along different chords on the
            # second pass. Check the removal still lies inside the cutter.
            if cuts_floor(trial, gap_plane) and all(
                    np.min(trial @ planes[i][:3] + planes[i][3]) >= -side_epsilon * np.linalg.norm(planes[i][:2])
                    for i in skipped):
                outside = pieces
    return [piece for _, piece in outside]


def merge_fragments(pieces):
    pieces = [piece for piece in pieces if horizontal_area(piece) > .00001]
    if not pieces:
        return []
    points = np.vstack(pieces)
    _, first, indices = np.unique(np.round(points, 6), axis=0, return_index=True, return_inverse=True)
    vertices = points[first]
    loops = np.split(indices.reshape(-1), np.cumsum([len(piece) for piece in pieces])[:-1])
    loops = [loop for loop in loops if horizontal_area(vertices[loop]) > .00001]
    return [vertices[loop] for loop in directed_merge(vertices, loops, [0] * len(loops))]


def carve_overlaps(rings, height_first=False, supported_sides=False, edge_walk=False, plane_epsilon=0.):
    """Subtract upper walkable polygons from lower polygons within one placed WMO."""
    return [p for _, p in carved_sources(rings, height_first, supported_sides, edge_walk, plane_epsilon)]


def carved_sources(rings, height_first=False, supported_sides=False, edge_walk=False, plane_epsilon=0.):
    """Yield the lower source index with each generated fragment, in generation order."""
    if not rings:
        return
    bounds_lo = np.array([p.min(0) for p in rings])
    bounds_hi = np.array([p.max(0) for p in rings])
    obstacles = []
    for p in rings:
        normal = plane_normal(p)
        gap = np.r_[-normal[:2] / normal[2], -1., p[0] @ normal / normal[2]]
        guard = gap - [0, 0, 0, .001]
        low = gap if edge_walk else guard
        high = -gap + [0, 0, 0, 2.]
        edge = np.roll(p, -1, axis=0) - p
        sides = np.column_stack((-edge[:, 1], edge[:, 0], np.zeros(len(p))))
        xy = np.column_stack((sides, -np.sum(sides * p, axis=1)))
        planes = [low, high, *xy] if height_first else [*xy, low, high]
        obstacles.append((planes, guard))
    for i, p in enumerate(rings):
        lo, hi = bounds_lo[i], bounds_hi[i]
        near = np.flatnonzero(np.all((bounds_lo[:, :2] < hi[:2]) & (bounds_hi[:, :2] > lo[:2]), axis=1)
                              & (bounds_lo[:, 2] < hi[2] + 2.) & (bounds_hi[:, 2] > lo[2] + .0005))
        pieces = [p]
        for j in near:
            if i == j:
                continue
            parts = [part for piece in pieces for part in outside_pieces(
                piece, *obstacles[j], supported_sides, edge_walk, plane_epsilon)]
            if supported_sides and len(parts) > 1 and (
                    len(parts) != len(pieces) or any(a is not b for a, b in zip(parts, pieces))):
                parts = merge_fragments(parts)
            pieces = parts
            if not pieces:
                break
        if not supported_sides and len(pieces) > 1:
            pieces = merge_fragments(pieces)
        for piece in pieces:
            if supported_sides and piece is not p:
                anchor = np.flatnonzero(np.linalg.norm(piece - p[0], axis=1) <= 1e-6)
                if len(anchor):
                    piece = np.roll(piece, -int(anchor[0]), axis=0)
            yield i, piece


def tile_clip(points, x, y):
    """Clip in MSVT coordinates. The file's x is coordinate 1."""
    poly = list(points)
    for axis, tile in ((0, y), (1, x)):
        for end, sign in ((tile, 1), (tile + 1, -1)):
            if not poly:
                return np.empty((0, 3))
            limit = float(np.float32(end * 1600 / 3))
            result = []
            a = poly[-1]
            da = sign * (a[axis] - limit)
            for b in poly:
                db = sign * (b[axis] - limit)
                if da * db < 0:
                    result.append(a + (da / (da - db)) * (b - a))
                if db >= 0:
                    result.append(b)
                a, da = b, db
            poly = result
    return np.asarray(poly)


class NearPoints:
    def __init__(self, points):
        self.points = points
        self.cells = defaultdict(list)
        for i, cell in enumerate(np.floor(points / CORNER_TOL).astype(int)):
            self.cells[tuple(cell)].append(i)

    def nearby(self, point):
        lo = np.floor(point / CORNER_TOL - 1).astype(int)
        hi = np.floor(point / CORNER_TOL + 1).astype(int)
        for cell in product(*(range(a, b + 1) for a, b in zip(lo, hi))):
            for i in self.cells.get(cell, ()):
                if np.linalg.norm(self.points[i] - point) <= CORNER_TOL:
                    yield i


def ring_matches(observed, predicted):
    """Maximum one-to-one matching of CCW rings. Allow cyclic shifts, retain the first-corner test."""
    first = NearPoints(np.array([p[0] for p in observed]))
    choices = []
    for p in predicted:
        candidates = {}
        for k, v in enumerate(p):
            for i in first.nearby(v):
                if len(p) == len(observed[i]) and np.all(
                        np.linalg.norm(np.roll(p, -k, axis=0) - observed[i], axis=1) <= CORNER_TOL):
                    candidates[i] = candidates.get(i, False) or k == 0
        choices.append(candidates)
    used = {}

    def assign(j, visited):
        for i in choices[j]:
            if i in visited:
                continue
            visited.add(i)
            if i not in used or assign(used[i], visited):
                used[i] = j
                return True
        return False

    for j in range(len(predicted)):
        assign(j, set())
    return set(used), sum(choices[j][i] for i, j in used.items())


def source_loops(observed, world):
    tree = NearPoints(world)
    point_id = {}
    for p in np.unique(np.vstack(observed), axis=0):
        point_id[tuple(p)] = min(tree.nearby(p), key=lambda i: np.linalg.norm(world[i] - p), default=-1)
    return [tuple(point_id[tuple(p)] for p in poly) for poly in observed], point_id


def pair_evidence(vertices, triangles, groups, walkable, targets, observed):
    """Label exact quads and neighboring singleton triangles solely from recorded corner loops."""
    at = defaultdict(set)
    by_edge = defaultdict(list)
    for j in np.flatnonzero(walkable):
        for a, b in edges(tuple(triangles[j])):
            at[a].add(j)
            by_edge[a, b].append(j)
    singles = set()
    joined = []
    for qi, loop in enumerate(targets):
        if len(loop) not in (3, 4) or -1 in loop or len(set(loop)) != len(loop):
            continue
        if np.any(turns(vertices[list(loop)]) <= 0):
            continue
        inside = sorted(j for j in set.union(*(at[v] for v in loop)) if set(triangles[j]).issubset(loop))
        if len(inside) != len(loop) - 2 or len(set(groups[inside])) != 1:
            continue
        segs = Counter(edge for j in inside for edge in edges(tuple(triangles[j])))
        outer = {e: n - segs[e[::-1]] for e, n in segs.items() if n > segs[e[::-1]]}
        if outer != Counter(edges(loop)):
            continue
        if len(inside) == 1:
            singles.add(inside[0])
        else:
            joined.append((qi, *inside))
    separate = []
    for i in sorted(singles):
        for a, b in edges(tuple(triangles[i])):
            for j in by_edge[b, a]:
                if j <= i or j not in singles or groups[i] != groups[j]:
                    continue
                vi = set(triangles[i]) - set(triangles[j])
                vj = set(triangles[j]) - set(triangles[i])
                if len(vi) == len(vj) == 1 and np.all(turns(vertices[[a, vj.pop(), b, vi.pop()]]) > 0):
                    separate.append((None, i, j))
    result = Counter()
    largest_join = 0.
    smallest_split = np.inf
    for qi, i, j in joined + separate:
        a, b = vertices[triangles[[i, j]]]
        da = np.max(abs((b - a[0]) @ plane_normal(a)))
        db = np.max(abs((a - b[0]) @ plane_normal(b)))
        h = min(da, db)
        if qi is None:
            result['separate'] += 1
            result['separate_above'] += int(h > PLANE_TOL)
            smallest_split = min(smallest_split, h)
        else:
            result['joined'] += 1
            result['joined_within'] += int(h <= PLANE_TOL)
            largest_join = max(largest_join, h)
            if h > PLANE_TOL:
                # The stored corners and the placed WMO vertices differ by float rounding.
                ring = targets[qi]
                a, b = [observed[qi][[ring.index(v) for v in triangles[k]]] for k in (i, j)]
                measured = min(np.max(abs((b - a[0]) @ plane_normal(a))),
                               np.max(abs((a - b[0]) @ plane_normal(b))))
                result['over_limit_inside_on_stored_corners'] += int(measured <= PLANE_TOL)
            if da > PLANE_TOL >= db:
                result['later_only'] += 1
                result['later_first'] += int(targets[qi][0] == triangles[j, 0])
    return result, largest_join, smallest_split


def terrain_report(p, x, y):
    grid = pm.adt_grid(x, y)
    if grid is None or not p.mprr_bytes:
        raise ValueError('Missing ADT surface or PM4 terrain')
    h, inner, _, _ = grid
    types, _ = p.type_raster()
    dry = (types == 3) | (types == 5)
    pred = np.where(pm.quad_min_normal_z(h, inner) >= pm.WALKABLE_NZ, 3, 5)
    raw, leaf = p.mprr_nodes()
    contacts = np.zeros(len(p.mprl), bool)
    for value in raw[leaf, 0]:
        word = int(value)
        if not ((word >> 24) & 8):
            start = word & 65535
            contacts[start:start + ((word >> 16) & 255)] = True
    q = p.mprl['p'][contacts & (p.mprl['edge'] == -1)].astype(float)
    if not len(q):
        raise ValueError('No dry interior contacts for the height comparison')
    z = pm.adt_height(h, inner, (q[:, 0] - x * pm.TILE) / pm.ADT_CELL, (q[:, 2] - y * pm.TILE) / pm.ADT_CELL)
    print(f'  Dry slope cells {(pred[dry] == types[dry]).sum()}/{dry.sum()}; '
          f'{len(q)} dry interior contacts, max |dz| {max(abs(z - q[:, 1])):.5f} yd')


def run(tile, overlap=None, plane_epsilon=0.):
    x, y = map(int, tile.split('_'))
    p = pm.Pm4(pm.pm4_path(x, y))
    obj = pm.objects(x, y)
    if obj is None:
        raise ValueError(f'Missing placement ADT for {tile}')
    print(f'Tile {tile}')
    terrain_report(p, x, y)
    keys = [np.float32(m['pos'][1]).view(np.uint32).item() for m in obj['modf']]
    if len(set(keys)) != len(keys) or set(keys) != set(p.msur['objZ']) or np.any((p.msur['cls'] & 0x14) != 0x10):
        raise ValueError('Sample requires uniquely keyed ordinary WMO floors')
    print(f'  All {len(keys)} MODF keys match. MDDF rows {len(obj["mddf"])}')
    for row in obj['mddf']:
        mesh = models.m2_collision(row['file'])
        print(f'  {row["file"]}: {len(mesh[1]) if mesh is not None else "unknown"} collision triangles')
    totals = Counter()
    largest_join, smallest_split = 0., np.inf
    smallest_edge, smallest_area = np.inf, np.inf
    for m, key in zip(obj['modf'], keys):
        if m['rot'][0] or m['rot'][2] or m.get('scale', 1024) != 1024:
            raise ValueError('This sample uses yaw-only, unscaled WMO placements')
        ids, placed = floors.collision_triangles(m)
        gs = models.wmo_groups(m['file'])
        local = np.array([gs[g]['V'][gs[g]['I'][i]] for g, i in ids])
        vertices, inverse = np.unique(local.reshape(-1, 3), axis=0, return_inverse=True)
        tris = inverse.reshape(-1, 3)
        groups = np.array([g for g, _ in ids])
        n = np.cross(local[:, 1] - local[:, 0], local[:, 2] - local[:, 0])
        nz = n[:, 2] / np.maximum(np.linalg.norm(n, axis=1), 1e-12)
        walkable = nz >= floors.WALKABLE
        observed = [p.polygon(i) for i in np.flatnonzero(p.msur['objZ'] == key)]
        smallest_edge = min(smallest_edge, min(np.linalg.norm(np.roll(q, -1, axis=0) - q, axis=1).min()
                                               for q in observed))
        smallest_area = min(smallest_area, min(area3d(q) for q in observed))
        source = pm.world(models.place(vertices, m))  # world -> MSVT is the same reflection
        targets, points = source_loops(observed, source)
        evidence, upper, lower = pair_evidence(vertices, tris, groups, walkable, targets, observed)
        largest_join, smallest_split = max(largest_join, upper), min(smallest_split, lower)
        totals.update(evidence)
        # Registration against the placed collision soup independently of either generator.
        lo, hi = placed.min(1) - .04, placed.max(1) + .04
        on_model = sum(i >= 0 for i in points.values())
        for point, i in points.items():
            if i >= 0:
                continue
            v = pm.world(point)
            near = np.flatnonzero((nz > .5) & np.all((lo <= v) & (v <= hi), axis=1))
            on_model += any(floors.point_in_triangle_3d(v, placed[j], .04) for j in near)
        legacy = floors.merge(placed, nz)
        old = [pm.world(floors.drop_collinear(floors.outline(faces, placed))) for faces in legacy]
        outlines = directed_merge(vertices, tris, groups, walkable)
        rings = [source[idx] for idx in outlines]
        cuts = [tile_clip(poly, x, y) for poly in rings]
        baseline, _ = ring_matches(observed, old)
        merged, anchored = ring_matches(observed, rings)
        cuts = [poly for poly in cuts if len(poly) >= 3]
        clipped, _ = ring_matches(observed, cuts)
        off_seam = 0
        edge_xy = np.array([y, x]) * 1600 / 3
        for i, (poly, target) in enumerate(zip(observed, targets)):
            if i in clipped:
                continue
            new = poly[np.array(target) < 0, :2]
            seam_dist = np.minimum(abs(new - edge_xy), abs(new - (edge_xy + 1600 / 3)))
            off_seam += int(np.any(np.min(seam_dist, axis=1) > CORNER_TOL))
        counts = dict(observed=len(observed), baseline=len(baseline), directed=len(merged), first=anchored,
                      clipped=len(clipped), predictions=len(cuts), gained=len(clipped - merged), lost=len(merged - clipped),
                      misses_with_new_interior_corner=off_seam, registered=on_model, unique_corners=len(points))
        if overlap:
            local_rings = [vertices[idx] for idx in outlines]

            def overlap_predictions(mode):
                walk = mode == 'edge-walk'
                pieces = carve_overlaps(local_rings, height_first=(mode == 'height-first'),
                                        supported_sides=(walk or mode == 'supported-sides'), edge_walk=walk,
                                        plane_epsilon=plane_epsilon if walk else 0.)
                clip = tile_clip_ordered if walk else tile_clip
                predicted = [clip(pm.world(models.place(piece, m)), x, y) for piece in pieces]
                return [piece for piece in predicted if len(piece) >= 3]

            predicted = overlap_predictions(overlap)
            if overlap in ('supported-sides', 'edge-walk'):
                before_finish, _ = ring_matches(observed, predicted)
                counts.update(before_finish_matches=len(before_finish), before_finish_predictions=len(predicted))
                predicted = [q for piece in predicted if (q := finish_floor(piece)) is not None]
            carved, first = ring_matches(observed, predicted)
            counts.update(overlap_matches=len(carved), overlap_predictions=len(predicted), overlap_first=first,
                          overlap_gained=len(carved - clipped), overlap_lost=len(clipped - carved))
            if overlap == 'supported-sides':
                original = overlap_predictions('footprint-first')
                footprint, first_before = ring_matches(observed, original)
                counts.update(footprint_matches=len(footprint), footprint_predictions=len(original),
                              footprint_first=first_before, gained_vs_footprint=len(carved - footprint),
                              lost_vs_footprint=len(footprint - carved), finish_gained=len(carved - before_finish),
                              finish_lost=len(before_finish - carved))
            if overlap == 'edge-walk':
                previous = [q for piece in overlap_predictions('supported-sides') if (q := finish_floor(piece)) is not None]
                supported, first_before = ring_matches(observed, previous)
                counts.update(supported_matches=len(supported), supported_predictions=len(previous),
                              supported_first=first_before, gained_vs_supported=len(carved - supported),
                              lost_vs_supported=len(supported - carved))
        totals.update(counts)
        print(f'  {m["uid"]} {m["file"].split(chr(92))[-1]}: {counts}')
    print(f'  Totals {dict(totals)}')
    print(f'  Smallest recorded 3D edge {smallest_edge:.6f} yd; area {smallest_area:.6f} sq yd')
    print(f'  Largest joined pair distance {largest_join:.8f}; smallest separate {smallest_split:.8f} yd')


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--tile', action='append', choices=TILES, help='repeat to select multiple checked tiles')
    parser.add_argument('--overlap', choices=('footprint-first', 'height-first', 'supported-sides', 'edge-walk'),
                        help='score WMO carving; edge-walk compares oriented cuts against supported-sides')
    parser.add_argument('--plane-epsilon', type=float, default=0., metavar='YD',
                        help='edge-walk experiment: treat vertices within this distance of a split plane as on it')
    args = parser.parse_args()
    if args.plane_epsilon and (args.overlap != 'edge-walk' or not np.isfinite(args.plane_epsilon) or args.plane_epsilon < 0):
        parser.error('--plane-epsilon needs a finite nonnegative distance and --overlap edge-walk')
    for name in args.tile or TILES:
        run(name, args.overlap, args.plane_epsilon)
