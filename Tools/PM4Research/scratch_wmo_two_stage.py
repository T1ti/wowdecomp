"""Compare WMO triangle-first clearance with a second cut on the surviving merged floors.

Use PM4_DATA and WOW_CLIENT_ROOT as in Tools/PM4Research/README.md. PM4 records
are used only to score complete XYZ rings and describe a concrete lost ring.
"""
import argparse
from collections import Counter, defaultdict
from pathlib import Path
import sys
from unittest.mock import patch

import numpy as np

sys.path.insert(0, str(Path(__file__).resolve().parent))
import models
import pm4gen as gen
import pm4lib as pm
import wmo_floor_merge as merge


def triangle_first(x, y, obj, **kwargs):
    """Reproduce the triangle-first comparator even when the reference defaults use the fan."""
    with patch.multiple(gen, WMO_CUT_POLYGONS=False, WMO_FAN_AFTER=False, WMO_MODEL_STRAIGHT='drop'):
        return gen.wmo_floors(x, y, obj, **kwargs)


def uncut_rings(obj):
    groups, _, local, _, _ = gen.wmo_collision(obj['m']['file'])
    vertices, inverse = np.unique(local.reshape(-1, 3), axis=0, return_inverse=True)
    normals, _ = gen.normals(local)
    loops = merge.directed_merge(vertices, inverse.reshape(-1, 3), groups,
                                 normals[:, 2] >= gen.WALKABLE)
    return [vertices[loop] for loop in loops]


def to_local(stored, placement):
    world = pm.world(stored) - pm.placement_world(placement['pos'])
    return world @ models.rotation(placement) / (placement.get('scale', 1024) / 1024)


def placed_rings(local, placement, x, y):
    return (merge.tile_clip(gen.to_stored(models.place(ring, placement)), x, y) for ring in local)


def finish(rings):
    return [floor for ring in rings if (floor := merge.finish_floor(ring)) is not None]


def late_cut_witness(late_source, triangle_finished, observed, lost, placement, x, y):
    """Find a lost, intact triangle-first ring and quantify its overlapping second cutter."""
    if not lost:
        return None
    targets = sorted(lost, key=lambda i: gen.area3d(observed[i]), reverse=True)
    for i in targets:
        expected = observed[i]
        for j, p in enumerate(triangle_finished):
            if p is None or len(p) != len(expected):
                continue
            if not any(np.all(np.linalg.norm(np.roll(p, -k, axis=0) - expected, axis=1) <= merge.CORNER_TOL)
                       for k in range(len(p))):
                continue
            lower = late_source[j]
            lo, hi = lower.min(0), lower.max(0)
            for k, upper in enumerate(late_source):
                upper_lo, upper_hi = upper.min(0), upper.max(0)
                if (j == k or np.any(upper_lo[:2] >= hi[:2]) or np.any(upper_hi[:2] <= lo[:2])
                        or upper_lo[2] >= hi[2] + 2. or upper_hi[2] <= lo[2] + .0005):
                    continue
                normal = merge.plane_normal(upper)
                gap = np.r_[-normal[:2] / normal[2], -1, upper[0] @ normal / normal[2]]
                edge = np.roll(upper, -1, axis=0) - upper
                sides = np.column_stack((-edge[:, 1], edge[:, 0], np.zeros(len(upper))))
                xy = np.column_stack((sides, -np.sum(sides * upper, axis=1)))
                footprint, _ = merge.partition(lower, xy)
                if footprint is None:
                    continue
                low, high = gap - [0, 0, 0, .001], -gap + [0, 0, 0, 2.]
                cut, _ = merge.partition(footprint, (low, high))
                if not merge.cuts_floor(cut, low):
                    continue
                parts = merge.outside_pieces(lower, [*xy, low, high], low, supported_sides=True)
                if len(parts) > 1:
                    parts = merge.merge_fragments(parts)
                remaining = finish(placed_rings(parts, placement, x, y))
                if merge.ring_matches([expected], remaining)[0]:
                    continue
                dz = footprint @ gap[:3] + gap[3]
                in_tile, = placed_rings([cut], placement, x, y)
                cut_area = merge.horizontal_area(in_tile)
                if cut_area > 1e-7:
                    return i, j, k, float(dz.min()), float(dz.max()), cut_area
    return None


def triangle_marks(pm4, ids, rings):
    """Label recorded triangles by the closer of the two MSCN formulas, within 0.003 yd."""
    labels = {}
    for i, (p, ring) in enumerate(zip(ids, rings)):
        if len(ring) != 3:
            labels[i] = 'polygon'
            continue
        point = pm4.mscn[p].astype(float)
        distances = [np.linalg.norm(point - gen.centroid(ring, cut)) for cut in (False, True)]
        mode = int(np.argmin(distances))
        labels[i] = ('times_0.33333', 'exact_mean')[mode] if distances[mode] < .003 else 'neither'
    return labels


def run(tile, uids):
    x, y = map(int, tile.split('_'))
    pm4 = pm.Pm4(pm.pm4_path(x, y))
    totals = defaultdict(Counter)
    for obj in gen.objects(x, y):
        placement = obj['m']
        if obj['kind'] != 'wmo' or uids and placement['uid'] not in uids:
            continue
        ids = np.flatnonzero(pm4.msur['objZ'] == obj['key'])
        observed = [pm4.polygon(i) for i in ids]
        original = uncut_rings(obj)
        supported = finish(placed_rings(merge.carve_overlaps(original, supported_sides=True), placement, x, y))
        triangle_unclipped = [q['P'] for q in triangle_first(x, y, obj, clip=False)]
        triangle_clipped = [merge.tile_clip(ring, x, y) for ring in triangle_unclipped]
        reference = [ring for ring in triangle_clipped if len(ring) >= 3 and gen.area3d(ring) >= gen.MIN_AREA_3D]
        triangle_finished = [merge.finish_floor(ring) for ring in triangle_clipped]
        normalized = [p for p in triangle_finished if p is not None]
        first_pass = [to_local(ring, placement) for ring in triangle_unclipped]
        second_pass = merge.carve_overlaps(first_pass, supported_sides=True)
        both = finish(placed_rings(second_pass, placement, x, y))
        outcome = {'supported': supported, 'triangle': reference, 'triangle-finished': normalized, 'two-stage': both}
        matches = {name: merge.ring_matches(observed, prediction)[0] for name, prediction in outcome.items()}
        labels = triangle_marks(pm4, ids, observed)
        print(tile, placement['uid'], placement['file'].split(chr(92))[-1], len(observed), flush=True)
        for name, prediction in outcome.items():
            counts = dict(matches=len(matches[name]), predictions=len(prediction))
            counts.update(Counter(labels[i] for i in matches[name]))
            if name == 'two-stage':
                for baseline in ('supported', 'triangle', 'triangle-finished'):
                    gained, lost = matches[name] - matches[baseline], matches[baseline] - matches[name]
                    counts[f'gained_vs_{baseline}'] = len(gained)
                    counts[f'lost_vs_{baseline}'] = len(lost)
                    counts[f'exact_mean_gained_vs_{baseline}'] = sum(labels[i] == 'exact_mean' for i in gained)
                    counts[f'exact_mean_lost_vs_{baseline}'] = sum(labels[i] == 'exact_mean' for i in lost)
            totals[name].update(counts)
            print(' ', name, counts, flush=True)
        evidence = late_cut_witness(first_pass, triangle_finished, observed,
                                    matches['triangle-finished'] - matches['two-stage'], placement, x, y)
        if evidence:
            i, j, k, min_gap, max_gap, cut_area = evidence
            print(f'  lost P{ids[i]} ({labels[i]}) lower {j}, cutter {k}: '
                  f'gap {min_gap:.6f} to {max_gap:.6f} yd, in-tile overlap {cut_area:.6f} yd2',
                  flush=True)
    print(tile, {name: dict(count) for name, count in totals.items()}, flush=True)


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--tile', action='append', choices=merge.TILES)
    parser.add_argument('--uid', action='append', type=int)
    args = parser.parse_args()
    for tile in args.tile or merge.TILES:
        run(tile, args.uid)
