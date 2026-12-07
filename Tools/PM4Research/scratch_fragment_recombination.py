"""Trace and score footprint-first fragment recombination on two WMO placements.

Set PM4_DATA and WOW_CLIENT_ROOT as for wmo_floor_merge.py, then run:
    python -I Tools/PM4Research/scratch_fragment_recombination.py --trace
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
import wmo_floors as floors


CASES = (('60_1', 392056), ('46_52', 1327518))
ALIGN_TOL = 1e-6


def obstacles(rings):
    result = []
    for ring in rings:
        normal = merge.plane_normal(ring)
        gap = np.r_[-normal[:2] / normal[2], -1., ring[0] @ normal / normal[2]]
        low = gap - [0, 0, 0, .001]
        high = -gap + [0, 0, 0, 2.]
        edge = np.roll(ring, -1, axis=0) - ring
        sides = np.column_stack((-edge[:, 1], edge[:, 0], np.zeros(len(ring))))
        result.append(([*np.column_stack((sides, -np.sum(sides * ring, axis=1))), low, high], low))
    return result


def anchor(poly, parent, exact=True):
    """Use the earliest retained parent corner as the start of the output ring."""
    for vertex in parent:
        kept = np.flatnonzero(np.all(poly == vertex, axis=1) if exact else
                              np.linalg.norm(poly - vertex, axis=1) <= ALIGN_TOL)
        if len(kept):
            return np.roll(poly, -int(kept[0]), axis=0)
    return poly


def split_planes(poly, planes, indices, keep_start):
    inside = poly
    outside = []
    for plane_no in indices:
        plane = planes[plane_no]
        distance = inside @ plane[:3] + plane[3]
        if distance.max() <= 1e-7:
            return None, []
        if distance.min() < -1e-7:
            parent = inside
            inside, piece = merge.split_face(inside, distance)
            if keep_start:
                inside, piece = anchor(inside, parent), anchor(piece, parent)
            if merge.horizontal_area(piece) > 1e-7:
                outside.append((plane_no, piece))
    return inside, outside


def subtract(poly, planes, gap, keep_start, supported_sides):
    inside, outside = split_planes(poly, planes, range(len(planes)), keep_start)
    if inside is None or merge.horizontal_area(inside) < .01 or np.max(inside @ gap[:3] + gap[3]) < .03:
        return None, (), 0.
    skipped = []
    area_change = 0.
    if supported_sides:
        length = np.linalg.norm(np.roll(inside, -1, axis=0)[:, :2] - inside[:, :2], axis=1)
        for i, _ in outside:
            if i >= len(planes) - 2:
                continue
            plane = planes[i]
            on = abs(inside @ plane[:3] + plane[3]) <= 1e-7 * np.linalg.norm(plane[:3])
            if not np.any(on & np.roll(on, -1) & (length > 1e-7)):
                skipped.append(i)
        if skipped:
            reduced, outside = split_planes(poly, planes, [i for i in range(len(planes)) if i not in skipped], keep_start)
            assert reduced is not None
            area_change = merge.horizontal_area(reduced) - merge.horizontal_area(inside)
    return outside, tuple(skipped), area_change


def carve(rings, reverse=False, keep_start=False, supported_sides=False):
    lo = np.array([p.min(0) for p in rings])
    hi = np.array([p.max(0) for p in rings])
    cutters = obstacles(rings)
    for i, ring in enumerate(rings):
        nearby = np.flatnonzero(np.all((lo[:, :2] < hi[i, :2]) & (hi[:, :2] > lo[i, :2]), axis=1)
                                & (lo[:, 2] < hi[i, 2] + 2.) & (hi[:, 2] > lo[i, 2] + .0005))
        pieces = [((), ring)]
        cuts = []
        for j in nearby[::-1] if reverse else nearby:
            if i == j:
                continue
            next_pieces = []
            for path, piece in pieces:
                split, skipped, area_change = subtract(piece, *cutters[j], keep_start, supported_sides)
                if split is None:
                    next_pieces.append((path, piece))
                else:
                    cuts.append((int(j), path, tuple(n for n, _ in split), skipped, round(float(area_change), 8)))
                    next_pieces.extend((path + ((int(j), n),), part) for n, part in split)
            pieces = next_pieces
        yield pieces, cuts


def indexed(pieces):
    points = np.vstack(pieces)
    _, first, indices = np.unique(np.round(points, 6), axis=0, return_index=True, return_inverse=True)
    return points[first], [tuple(ids) for ids in np.split(indices.reshape(-1),
                              np.cumsum([len(piece) for piece in pieces])[:-1])]


def conform(vertices, loops):
    """Insert vertices lying on a longer shared 3D segment before indexing edges."""
    for loop in loops:
        result = []
        for a, b in merge.edges(loop):
            if a == b:
                continue
            result.append(a)
            direction = vertices[b] - vertices[a]
            offset = vertices - vertices[a]
            t = offset @ direction / (direction @ direction)
            distance = np.linalg.norm(offset - t[:, None] * direction, axis=1)
            inner = np.flatnonzero((t > 1e-8) & (t < 1 - 1e-8) & (distance <= ALIGN_TOL))
            result.extend(inner[np.argsort(t[inner])])
        yield tuple(result)


def join_boundary(receiver, donor):
    re = tuple(merge.edges(receiver))
    de = tuple(merge.edges(donor))
    shared = set(re) & {edge[::-1] for edge in de}
    remaining = [edge for edge in re if edge not in shared]
    remaining.extend(edge for edge in de if edge[::-1] not in shared)
    successor = dict(remaining)
    if len(successor) != len(remaining):
        return None
    start = next((v for v in receiver if v in successor), None)
    ring = []
    cursor = start
    while cursor in successor:
        ring.append(cursor)
        cursor = successor.pop(cursor)
    if not successor and cursor == start:
        return tuple(ring)
    return None


def partial_merge(vertices, original_loops):
    loops = dict(enumerate(conform(vertices, original_loops)))
    inserted = sum(len(loop) - len(set(original_loops[i])) for i, loop in loops.items())
    adjacent = defaultdict(set)
    initial = loops.copy()

    def index(i, add):
        for edge in merge.edges(loops[i]):
            (adjacent[edge].add if add else adjacent[edge].discard)(i)

    for i in loops:
        index(i, True)
    events = []
    for i in tuple(loops):
        while i in loops:
            loop = loops[i]
            p = vertices[list(loop)]
            normal = merge.plane_normal(p)
            accepted = False
            for a, b in merge.edges(loop):
                for j in sorted(adjacent.get((b, a), set()) - {i}):
                    donor = loops[j]
                    if np.max(abs((vertices[list(donor)] - p[0]) @ normal)) > merge.PLANE_TOL:
                        continue
                    joined = join_boundary(loop, donor)
                    if joined is None or len(joined) < 3:
                        continue
                    t = merge.boundary_turns(vertices[list(joined)])
                    if np.any(t < 0) or not 3 <= np.count_nonzero(t) <= 10:
                        continue
                    original_re = set(merge.edges(original_loops[i]))
                    original_de = set(merge.edges(original_loops[j]))
                    before = i in initial and j in initial
                    partial = before and not (original_re & {edge[::-1] for edge in original_de})
                    if partial:
                        events.append((i, j, int(a), int(b), vertices[list(joined)][t != 0]))
                    index(i, False)
                    index(j, False)
                    del loops[j]
                    initial.pop(i, None)
                    initial.pop(j, None)
                    loops[i] = joined
                    index(i, True)
                    accepted = True
                    break
                if accepted:
                    break
            if not accepted:
                break
    result = []
    for loop in loops.values():
        ring = vertices[list(loop)]
        keep = merge.boundary_turns(ring) != 0
        result.append(ring[keep] if np.count_nonzero(keep) >= 3 else ring)
    return result, inserted, events


def recombine(pieces, method, multiple):
    if not multiple or not pieces or method == 'raw':
        return pieces, 0, []
    vertices, loops = indexed(pieces)
    if method == 'partial':
        return partial_merge(vertices, loops)
    loops = [loop for loop in loops if merge.horizontal_area(vertices[list(loop)]) > .00001]
    return [vertices[loop] for loop in merge.directed_merge(vertices, loops, [0] * len(loops))], 0, []


def run(tile, uid, traced):
    x, y = map(int, tile.split('_'))
    placement = next(o for o in pm.objects(x, y)['modf'] if o['uid'] == uid)
    pm4 = pm.Pm4(pm.pm4_path(x, y))
    key = np.float32(placement['pos'][1]).view(np.uint32).item()
    records = np.flatnonzero(pm4.msur['objZ'] == key)
    observed = [pm4.polygon(i) for i in records]
    ids, _ = floors.collision_triangles(placement)
    groups = models.wmo_groups(placement['file'])
    triangles = np.array([groups[g]['V'][groups[g]['I'][i]] for g, i in ids])
    vertices, inverse = np.unique(triangles.reshape(-1, 3), axis=0, return_inverse=True)
    n = np.cross(triangles[:, 1] - triangles[:, 0], triangles[:, 2] - triangles[:, 0])
    nz = n[:, 2] / np.maximum(np.linalg.norm(n, axis=1), 1e-12)
    outlines = merge.directed_merge(vertices, inverse.reshape(-1, 3),
                                    np.array([g for g, _ in ids]), nz >= floors.WALKABLE)
    rings = [vertices[loop] for loop in outlines]
    standard = list(carve(rings))
    shape = Counter(len(pieces) for pieces, cuts in standard if cuts)
    print(tile, uid, placement['file'].split('\\')[-1], 'observed', len(observed), 'sources', len(rings),
          'cut_sources', sum(shape.values()), 'cuts', sum(len(cuts) for _, cuts in standard),
          'cut_piece_histogram', dict(sorted(shape.items())))

    def clipped(p):
        return merge.tile_clip(pm.world(models.place(p, placement)), x, y)

    def score(name, predictions, base=None):
        matched, anchored = merge.ring_matches(observed, [p for _, p in predictions])
        delta = (f' gained {len(matched - base)} lost {len(base - matched)}' if base is not None else '')
        print(f'  {name:16s} predicted {len(predictions):4d} matched {len(matched):4d} vertex0 {anchored:4d}{delta}')
        return matched

    score('tile only', [(i, p) for i, ring in enumerate(rings) if len(p := clipped(ring)) >= 3])
    base = None
    baseline_predictions = []
    supported = list(carve(rings, supported_sides=True))
    removed_changes = [abs(cut[4]) for _, cuts in supported for cut in cuts if cut[3]]
    print('  supported-side cuts with skipped planes', len(removed_changes),
          'area changes above 1e-6 yd^2', sum(d > 1e-6 for d in removed_changes),
          'max absolute area change', max(removed_changes, default=0.))
    variants = [
        ('exact', standard, 'exact', False, False),
        ('unmerged', standard, 'raw', False, False),
        ('partial edges', standard, 'partial', False, False),
        ('reverse pieces', standard, 'exact', True, False),
        ('parent vertex 0', standard, 'exact', False, True),
        ('split vertex 0', carve(rings, keep_start=True), 'exact', False, False),
        ('reverse cutters', carve(rings, reverse=True), 'exact', False, False),
        ('supported sides', supported, 'exact', False, False),
        ('supported+anchor', supported, 'exact', False, True),
    ]
    for name, carved, method, reverse, keep_parent in variants:
        predictions = []
        inserted = 0
        events = []
        sources = []
        for i, (traced_pieces, cuts) in enumerate(carved):
            multiple = len(traced_pieces) > 1
            if multiple:
                traced_pieces = [(path, piece) for path, piece in traced_pieces if merge.horizontal_area(piece) > .00001]
            sources.append((traced_pieces, cuts))
            pieces = [piece for _, piece in traced_pieces]
            result, count, joins = recombine(pieces[::-1] if reverse else pieces, method, multiple)
            if keep_parent and cuts:
                result = [anchor(poly, rings[i][:1], exact=False) for poly in result]
            predictions.extend((i, p) for poly in result if len(p := clipped(poly)) >= 3)
            inserted += count
            if joins:
                events.append((i, traced_pieces, cuts, joins))
        matched = score(name, predictions, base)
        if base is None:
            base = matched
            baseline_predictions = predictions
            control = [p for ring in merge.carve_overlaps(rings) if len(p := clipped(ring)) >= 3]
            assert len(control) == len(predictions)
            assert all(np.array_equal(a, b) for a, (_, b) in zip(control, predictions))
        if method == 'partial':
            print('  inserted edge vertices', inserted, 'initial partial-edge joins', sum(len(e[3]) for e in events))
            for matches, label in ((matched - base, 'new PM4 matches'), (base - matched, 'lost PM4 matches')):
                print(' ', label, [int(records[j]) for j in sorted(matches)[:12]])
            if traced:
                report_examples(events, observed, records, base, matched, clipped)
        if traced and name == 'unmerged' and base - matched:
            report_record('exact recombination', min(base - matched), baseline_predictions,
                          sources, rings, records, observed)
        if traced and name == 'reverse cutters' and matched - base:
            i = report_record('reverse blockers', min(matched - base), predictions,
                              sources, rings, records, observed)
            print('    forward cut steps', standard[i][1])
        if traced and name == 'supported sides' and matched - base:
            print('  supported-side added MSUR records', [int(records[j]) for j in sorted(matched - base)])
            i = report_record('supported sides', min(matched - base), predictions,
                              sources, rings, records, observed)
            print('    baseline cut steps', standard[i][1])
            print('    baseline fragments', [(path, p.round(7).tolist()) for path, p in standard[i][0]])
            for blocker, path, _, skipped, _ in sources[i][1]:
                if skipped and not path:
                    planes, _ = obstacles([rings[blocker]])[0]
                    inside, _ = split_planes(rings[i], planes, range(len(planes)), keep_start=False)
                    print('    blocker', blocker, 'corners', rings[blocker].round(7).tolist())
                    print('    skipped side distances from removed ring, yards',
                          {j: ((inside @ planes[j][:3] + planes[j][3]) / np.linalg.norm(planes[j][:3])).round(7).tolist()
                           for j in skipped})
        if traced and name == 'parent vertex 0':
            first = merge.NearPoints(np.array([p[0] for p in observed]))
            def ordered_match_ids(items):
                return {idx for _, p in items for idx in first.nearby(p[0]) if len(p) == len(observed[idx]) and
                        np.all(np.linalg.norm(p - observed[idx], axis=1) <= merge.CORNER_TOL)}

            before, after = ordered_match_ids(baseline_predictions), ordered_match_ids(predictions)
            print('  vertex0 changes', len(after - before), 'gained', len(before - after), 'lost')
            if after - before:
                report_record('parent anchor', min(after - before), predictions, sources, rings, records, observed)
            if before - after:
                report_record('parent anchor breaks', min(before - after), predictions, sources, rings, records, observed)


def same_ring(a, b):
    return len(a) == len(b) and any(np.all(np.linalg.norm(np.roll(a, k, axis=0) - b, axis=1) <= merge.CORNER_TOL)
                                    for k in range(len(a)))


def report_record(label, idx, predictions, sources, rings, records, observed):
    i, predicted = next((i, p) for i, p in predictions if same_ring(p, observed[idx]))
    pieces, cuts = sources[i]
    print('  record', label, int(records[idx]), 'source', i, 'cut steps', cuts)
    print('    source corners', rings[i].round(7).tolist())
    print('    fragment paths and corners')
    for path, piece in pieces:
        print('    ', path, piece.round(7).tolist())
    print('    predicted MSVT', predicted.round(7).tolist())
    print('    recorded MSVT ', observed[idx].round(7).tolist())
    return i


def report_examples(events, observed, records, base, matched, clipped):
    for select, label in ((matched - base, 'gained'), (range(len(observed)), 'unmatched')):
        if not select:
            continue
        for i, pieces, cuts, joins in events:
            for rx, dx, a, b, joined in joins:
                result = clipped(joined)
                ids = [int(records[j]) for j in sorted(select) if same_ring(result, observed[j])]
                if bool(ids) != (label == 'gained'):
                    continue
                print('  example', label, 'record', ids, 'source', i, 'cut steps', cuts)
                for piece in (rx, dx):
                    path, polygon = pieces[piece]
                    print('    fragment', piece, 'path', path, 'corners', polygon.round(7).tolist())
                print('    joined polygon, model space', joined.round(7).tolist())
                print('    seam IDs, aligned vertex array', a, b)
                return


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--tile', choices=[tile for tile, _ in CASES])
    parser.add_argument('--trace', action='store_true', help='print one traced partial-edge join per object')
    args = parser.parse_args()
    for tile, uid in CASES:
        if args.tile is None or tile == args.tile:
            run(tile, uid, args.trace)
