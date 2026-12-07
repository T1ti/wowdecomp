"""Compare WMO cut experiments against the two recorded triangle MSCN formulas.

Set PM4_DATA and WOW_CLIENT_ROOT as for wmo_floor_merge.py, then run:
    python -I Tools/PM4Research/scratch_wmo_cut_markers.py --premerge --trace
"""
import argparse
from collections import Counter, defaultdict
from itertools import product
from pathlib import Path
import sys

import numpy as np

sys.path.insert(0, str(Path(__file__).resolve().parent))
import models
import pm4lib as pm
import wmo_floor_merge as merge
import wmo_floors as floors


MARKER_TOL = .003
PREFIX = {'46_52': 29}
LABELS = ('exact', 'scaled', 'neither', 'both')


def near_points(points):
    grid = defaultdict(list)
    for i, point in enumerate(points):
        grid[tuple(np.floor(point / MARKER_TOL).astype(int))].append(i)

    def nearby(point):
        cell = np.floor(point / MARKER_TOL).astype(int)
        for offset in product((-1, 0, 1), repeat=3):
            for i in grid.get(tuple(cell + offset), ()):
                if np.linalg.norm(point - points[i]) <= MARKER_TOL:
                    yield i

    return nearby


def keyed_triangles(data):
    """Use index ownership and check whether any other triangle fits either formula."""
    triangle_ids = np.flatnonzero(data.msur['n'] == 3)
    triangles = np.array([data.polygon(i) for i in triangle_ids])
    sums = triangles.sum(1)
    predicted = np.stack((sums / 3, sums * .33333), axis=1).astype(np.float32).astype(float)
    stored = data.mscn[triangle_ids].astype(float)
    error = np.linalg.norm(predicted - stored[:, None], axis=2)
    labels = {int(i): ('both' if all(fit) else 'exact' if fit[0] else 'scaled' if fit[1] else 'neither')
              for i, fit in zip(triangle_ids, error <= MARKER_TOL)}
    nearby_predictions = near_points(predicted.reshape(-1, 3))
    nearby_stored = near_points(data.mscn)
    alternatives = {}
    point_alternatives = {}
    for row, (idx, point) in enumerate(zip(triangle_ids, stored)):
        fits = [(int(triangle_ids[k // 2]), LABELS[k % 2]) for k in nearby_predictions(point) if k // 2 != row]
        if fits:
            alternatives[int(idx)] = fits
        points = {k for formula in np.flatnonzero(error[row] <= MARKER_TOL)
                  for k in nearby_stored(predicted[row, formula]) if k != idx}
        if points:
            point_alternatives[int(idx)] = sorted(points)
    errors = {int(i): e for i, e in zip(triangle_ids, error)}
    min_separation = np.linalg.norm(predicted[:, 0] - predicted[:, 1], axis=1).min()
    print('  centroid mapping', dict(Counter(labels.values())), 'minimum formula separation', f'{min_separation:.6f}',
          'cross-record ambiguity', len(alternatives), 'with other formula',
          sum(any(label != labels[i] for _, label in fits) for i, fits in alternatives.items()))
    rescue = (error.min(1) > MARKER_TOL)[:, None] & (error <= .006)
    print('  stored point ambiguity', len(point_alternatives), 'including portal points',
          sum(any(k >= len(data.msur) for k in points) for points in point_alternatives.values()),
          '| rescued by 0.006 yd exact/scaled', rescue.sum(0).tolist())
    if alternatives:
        print('  alternative records', list(alternatives.items())[:10])
    if point_alternatives:
        print('  alternative stored points for accepted formulas', list(point_alternatives.items())[:10])
    return labels, errors, alternatives.keys() | point_alternatives.keys()


def count_labels(rows, labels):
    counts = Counter(labels[i] for i in rows if i in labels)
    return '/'.join(str(counts[k]) for k in LABELS)


def generate(x, y, placement, observed, premerge):
    ids, _ = floors.collision_triangles(placement)
    groups = models.wmo_groups(placement['file'])
    triangles = np.array([groups[g]['V'][groups[g]['I'][i]] for g, i in ids])
    vertices, inv = np.unique(triangles.reshape(-1, 3), axis=0, return_inverse=True)
    faces = inv.reshape(-1, 3)
    normals = np.cross(triangles[:, 1] - triangles[:, 0], triangles[:, 2] - triangles[:, 0])
    nz = normals[:, 2] / np.maximum(np.linalg.norm(normals, axis=1), 1e-12)
    walk = nz >= floors.WALKABLE
    outlines = merge.directed_merge(vertices, faces, np.array([g for g, _ in ids]), walk)
    local = [vertices[r] for r in outlines]
    stored_vertices = pm.world(models.place(vertices, placement))

    def clipped(pieces):
        return [q for p in pieces if len(q := merge.tile_clip(pm.world(models.place(p, placement)), x, y)) >= 3]

    supported = clipped(merge.carve_overlaps(local, supported_sides=True))
    predictions = {
        'collision': list(stored_vertices[faces[walk]]),
        'direct': [stored_vertices[r] for r in outlines],
        'border': clipped(local),
        'footprint': clipped(merge.carve_overlaps(local)),
        'supported before finish': supported,
        'supported': [q for p in supported if (q := merge.finish_floor(p)) is not None],
    }
    if premerge:
        import pm4gen as gen
        from scratch_wmo_two_stage import triangle_first
        _, _, source, _, _ = gen.wmo_collision(placement['file'])
        placed = models.place(source.reshape(-1, 3), placement).reshape(source.shape)
        obj = dict(m=placement, key=key_for(placement), tris=placed, kind='wmo')
        predictions['premerge'] = [r['P'] for r in triangle_first(x, y, obj, rules=('cut',))]
    matches = {stage: merge.ring_matches(observed, rings)[0] for stage, rings in predictions.items()}
    sources, _ = merge.source_loops(observed, stored_vertices)
    return matches, {stage: len(rings) for stage, rings in predictions.items()}, sources


def key_for(placement):
    return np.float32(placement['pos'][1]).view(np.uint32).item()


def ring_geometry(poly, source, x, y):
    new = poly[np.array(source) < 0, :2]
    if not len(new):
        return 'source corners'
    lower = np.array([np.float32(v * pm.TILE) for v in (y, x)])
    upper = np.array([np.float32(v * pm.TILE) for v in (y + 1, x + 1)])
    distance = np.minimum(abs(new - lower), abs(new - upper))
    return 'new interior' if np.any(np.min(distance, axis=1) > merge.CORNER_TOL) else 'new border only'


def group_records(matches, size):
    remaining = set(range(size))
    footprint, supported = matches['footprint'], matches['supported']
    for name, members in (
            ('uncut control', matches['direct']),
            ('border control', matches['border']),
            ('recovered by both', footprint & supported),
            ('footprint only', footprint - supported),
            ('supported only before finish', matches['supported before finish'] & supported),
            ('supported finish only', supported),
            ('missed by both cuts', remaining)):
        rows = remaining & members
        yield name, rows
        remaining -= rows


def run(tile, premerge, trace):
    x, y = map(int, tile.split('_'))
    data = pm.Pm4(pm.pm4_path(x, y))
    objects = pm.objects(x, y)['modf']
    keys = [key_for(p) for p in objects]
    assert len(set(keys)) == len(keys) and set(keys) == set(data.msur['objZ'])
    assert np.all((data.msur['cls'] & 0x14) == 0x10)
    assert len(data.mscn) == len(data.msur) + len(np.unique(data.mslk['conn']))
    print(tile, len(data.msur), 'recorded floors', flush=True)
    labels, errors, alternatives = keyed_triangles(data)
    bins = defaultdict(set)
    geometry = {}
    matches_by_stage = defaultdict(set)
    emitted = Counter()
    placement_by_id = {}
    for obj, key in zip(objects, keys):
        ids = np.flatnonzero(data.msur['objZ'] == key)
        observed = [data.polygon(i) for i in ids]
        matches, numbers, sources = generate(x, y, obj, observed, premerge)
        emitted.update(numbers)
        for stage, rows in matches.items():
            matches_by_stage[stage].update(map(int, ids[sorted(rows)]))
        for stage, rows in group_records(matches, len(ids)):
            bins[stage].update(map(int, ids[sorted(rows)]))
        for i, p, source in zip(ids, observed, sources):
            geometry[int(i)] = ring_geometry(p, source, x, y)
            placement_by_id[int(i)] = obj['uid']
    print('  matched / generated', {s: (len(m), emitted[s]) for s, m in matches_by_stage.items()})
    print('  triangle columns exact/scaled/neither/both')
    for stage, rows in bins.items():
        print(f'  {stage:29s} all rings {len(rows):4d}', count_labels(rows, labels),
              '| interior', count_labels((i for i in rows if geometry[i] == 'new interior'), labels),
              '| border', count_labels((i for i in rows if geometry[i] == 'new border only'), labels))
    footprint, supported = matches_by_stage['footprint'], matches_by_stage['supported']
    border = matches_by_stage['border']
    print('  supported vs footprint gains', count_labels(supported - footprint, labels),
          'losses', count_labels(footprint - supported, labels))
    for kind in ('source corners', 'new border only', 'new interior'):
        print('  geometry total', kind, count_labels((i for i, g in geometry.items() if g == kind), labels))
    if tile in PREFIX:
        prefix = range(PREFIX[tile])
        print('  known re-cut prefix', count_labels(prefix, labels), 'body',
              count_labels(range(PREFIX[tile], len(data.msur)), labels))
    if premerge:
        early = matches_by_stage['premerge'] - border
        late = (footprint | supported) - border
        for what, rows in (('premerge only', early - late), ('both orders', early & late), ('postmerge only', late - early)):
            rows = {i for i in rows if geometry[i] == 'new interior'}
            print('  new interior order test', what, 'all rings', len(rows), count_labels(rows, labels))
    if trace:
        cases = {
            'untouched collision triangle with exact mean': {i for i in matches_by_stage['collision'] & bins['uncut control']
                                                            if labels.get(i) == 'exact'},
            'supported-only exact mean interior': {i for i in supported - footprint
                                                   if labels.get(i) == 'exact' and geometry[i] == 'new interior'},
            'supported-only scaled interior': {i for i in supported - footprint
                                               if labels.get(i) == 'scaled' and geometry[i] == 'new interior'},
        }
        if premerge:
            cases['both cut orders, interior'] = {i for i in early & late if geometry[i] == 'new interior'}
        for name, rows in cases.items():
            for label in ('exact', 'scaled'):
                candidates = sorted(i for i in rows if labels.get(i) == label and i not in alternatives)
                if candidates:
                    i = candidates[0]
                    p = data.polygon(i)
                    print('  case', name, 'MSUR', i, 'placement', placement_by_id[i], label,
                          'errors exact/scaled', errors[i].round(8).tolist(), 'count', len(candidates))
                    print('    predictions fit', [stage for stage, records in matches_by_stage.items() if i in records])
                    print('    corners', p.tolist(), 'MSCN', data.mscn[i].tolist())


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--tile', action='append', choices=merge.TILES)
    parser.add_argument('--premerge', action='store_true',
                        help='also score pm4gen cutting source triangles before merge (no sampled or step-group rules)')
    parser.add_argument('--trace', action='store_true', help='show example records with unambiguous centroid mapping')
    args = parser.parse_args()
    for name in args.tile or merge.TILES:
        run(name, args.premerge, args.trace)
