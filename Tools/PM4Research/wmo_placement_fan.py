"""Test the placement-stage fan on edge-walk WMO floors, using the checked control tiles.

Run from the repository with PM4_DATA and WOW_CLIENT_ROOT set:
    python -I Tools/PM4Research/wmo_placement_fan.py --other-objects --plane-epsilon .01
"""
import argparse
from collections import Counter, defaultdict
from itertools import product
from pathlib import Path
import sys

import numpy as np

sys.path.insert(0, str(Path(__file__).resolve().parent))
import models
import pm4gen as gen
import pm4lib as pm
import wmo_floor_merge as merge


def source_floors(placement):
    groups, _, triangles, _, _ = gen.wmo_collision(placement['file'])
    vertices, indices = np.unique(triangles.reshape(-1, 3), axis=0, return_inverse=True)
    faces = indices.reshape(-1, 3)
    normals, _ = gen.normals(triangles)
    rings, owners = [], []
    for group in np.unique(groups):
        walkable = (groups == group) & (normals[:, 2] >= gen.WALKABLE)
        loops = merge.directed_merge(vertices, faces, groups, walkable)
        rings.extend(vertices[loop] for loop in loops)
        owners.extend([group] * len(loops))
    return rings, owners


def placement_merge(pieces, placement, x, y, scope, others):
    """Fan from corner zero, clip each placed triangle, weld and merge in source order."""
    vertices, loops, groups = [], [], []
    bins = defaultdict(list)
    retained = []

    def weld(point):
        cell = np.floor(point / gen.WELD).astype(int)
        for key in product(*(range(v - 1, v + 2) for v in cell)):
            for idx in bins.get(key, ()):
                if np.linalg.norm(point - vertices[idx]) <= gen.WELD:
                    return idx
        idx = len(vertices)
        vertices.append(point)
        bins[tuple(cell)].append(idx)
        return idx

    fans, owners = [], []
    for source, group, cut, ring in pieces:
        stored = gen.to_stored(models.place(ring, placement))
        if scope == 'intact-only' and cut:
            retained.append(gen.tile_clip_ordered(stored, x, y))
            continue
        stored = stored.astype(np.float32).astype(float)
        keep_source = scope == 'source' or (scope == 'protect-cuts' and cut)
        for k in range(1, len(ring) - 1):
            fans.append(stored[[0, k, k + 1]])
            owners.append((group, source if keep_source else -1))
    fragments = enumerate(fans)
    if others and fans:
        world = pm.world(np.stack(fans))
        cutters = gen._other_cutters({'m': placement}, others, world)
        if cutters:
            parts = gen.subtract_cut(world, range(len(world)), cutters, gen.M2_CLEARANCE, gen.M2_CUT_DZ,
                                     np.full(len(cutters), gen.OTHERS_PLANE0), gen.SUBTRACT_ORDER)
            fragments = ((i, gen.to_stored(np.asarray(p))) for i, p in parts)
    for i, polygon in fragments:
        clip = gen.tile_clip_ordered(polygon, x, y)
        loop = []
        for point in clip:
            idx = weld(point)
            if not loop or loop[-1] != idx:
                loop.append(idx)
        if len(loop) > 1 and loop[0] == loop[-1]:
            loop.pop()
        if len(set(loop)) >= 3:
            loops.append(tuple(loop))
            groups.append(owners[i])
    vertices = np.asarray(vertices)
    result = gen.directed_merge(vertices, loops, groups, np.ones(len(loops), bool), 'strict')
    return [vertices[loop] for loop in result] + retained


def finished(rings):
    return [q for p in rings if (q := merge.finish_floor(p)) is not None]


def missed_corners(placement, x, y, observed, predicted, hits):
    """Classify unmatched recorded rings against this placement's collision and predictions."""
    import floor_misses as misses
    _, _, local, _, _ = gen.wmo_collision(placement['file'])
    vertices = gen.to_stored(models.place(local.reshape(-1, 3), placement))
    model = merge.NearPoints(vertices)
    generated = merge.NearPoints(np.vstack(predicted)) if predicted else None
    segments = misses.segments(predicted) if predicted else None
    bounds = np.float32(np.array([[y, x], [y + 1, x + 1]]) * pm.TILE)
    kinds = Counter()
    for i, ring in enumerate(observed):
        if i in hits:
            continue
        cuts = [q for q in ring if np.min(abs(q[:2] - bounds)) > merge.CORNER_TOL
                and next(model.nearby(q), None) is None]
        if not cuts:
            kinds['model_or_border_only'] += 1
            continue
        missing = [q for q in cuts if generated is None or next(generated.nearby(q), None) is None]
        if not missing:
            kinds['all_cut_corners_generated'] += 1
        elif segments is not None and all(misses.on_segment(q, segments) for q in missing):
            kinds['on_generated_edge_only'] += 1
        else:
            kinds['missing_cut_corner'] += 1
    return kinds


def run(tile, scopes, epsilon, other_objects, misses):
    x, y = map(int, tile.split('_'))
    recorded = pm.Pm4(pm.pm4_path(x, y))
    totals = defaultdict(Counter)
    others = gen.objects(x, y) if other_objects else []
    for placement in pm.objects(x, y)['modf']:
        rings, groups = source_floors(placement)
        pieces = [(i, groups[i], piece is not rings[i], piece)
                  for i, piece in merge.carved_sources(rings, supported_sides=True, edge_walk=True, plane_epsilon=epsilon)]
        key = np.float32(placement['pos'][1]).view(np.uint32)
        ids = np.flatnonzero(recorded.msur['objZ'] == key)
        observed = [recorded.polygon(i) for i in ids]
        baseline = finished(gen.tile_clip_ordered(gen.to_stored(models.place(p, placement)), x, y)
                            for _, _, _, p in pieces)
        old, first = merge.ring_matches(observed, baseline)
        previous = finished(merge.tile_clip(gen.to_stored(models.place(p, placement)), x, y)
                            for p in merge.carve_overlaps(rings, supported_sides=True))
        supported, _ = merge.ring_matches(observed, previous)
        for mode in scopes:
            predicted = finished(placement_merge(pieces, placement, x, y, mode, others))
            hits, anchored = merge.ring_matches(observed, predicted)
            counts = dict(recorded=len(ids), before=len(old), before_emitted=len(baseline), before_first=first,
                          matches=len(hits), gained=len(hits - old), lost=len(old - hits), emitted=len(predicted),
                          first=anchored, gained_vs_supported=len(hits - supported),
                          lost_vs_supported=len(supported - hits))
            if misses:
                counts.update(missed_corners(placement, x, y, observed, predicted, hits))
            totals[mode].update(counts)
            print(tile, placement['uid'], mode, counts, 'examples gained', ids[sorted(hits-old)[:3]],
                  'lost', ids[sorted(old-hits)[:3]], flush=True)
    print(tile, {mode: dict(count) for mode, count in totals.items()}, flush=True)


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--tile', action='append', choices=merge.TILES)
    parser.add_argument('--scope', action='append', choices=('group', 'source', 'protect-cuts', 'intact-only'),
                        help='compare merge restrictions; protect-cuts keeps cut fragments with their lower source')
    parser.add_argument('--plane-epsilon', type=float, default=0., metavar='YD')
    parser.add_argument('--other-objects', action='store_true', help="cut the placement fans by nearby objects' floors")
    parser.add_argument('--misses', action='store_true', help='classify the unmatched corners of each placement')
    args = parser.parse_args()
    if not np.isfinite(args.plane_epsilon) or args.plane_epsilon < 0:
        parser.error('--plane-epsilon needs a finite nonnegative distance')
    for tile in args.tile or merge.TILES:
        run(tile, args.scope or ['protect-cuts'], args.plane_epsilon, args.other_objects, args.misses)

