"""Measure two-yard cuts across sloping WMO floors on the wmo_floor_merge.py sample.

python -I Tools/PM4Research/wmo_floor_clearance.py
"""
from collections import Counter
from pathlib import Path
import sys

import numpy as np

sys.path.insert(0, str(Path(__file__).resolve().parent))
import wmo_floor_merge as merge
import wmo_floors as floors
import pm4lib as pm


def heights(points, triangle, eps=1e-10):
    """Vertical intersections within this triangle's projected footprint."""
    a, b, c = triangle
    n = np.cross(b - a, c - a)
    if abs(n[2]) < 1e-10:
        return np.empty(0, int), np.empty(0)
    xy = triangle[:, :2]
    ix = np.flatnonzero(np.all((points[:, :2] >= xy.min(0) - eps) &
                               (points[:, :2] <= xy.max(0) + eps), axis=1))
    d = points[ix, :2] - a[:2]
    s = (d[:, 0] * (c[1] - a[1]) - d[:, 1] * (c[0] - a[0])) / n[2]
    t = ((b[0] - a[0]) * d[:, 1] - (b[1] - a[1]) * d[:, 0]) / n[2]
    ok = (s >= -eps) & (t >= -eps) & (s + t <= 1 + eps)
    return ix[ok], a[2] + s[ok] * (b[2] - a[2]) + t[ok] * (c[2] - a[2])


def side_test(a, b, normal, upper, triangles, candidates):
    mid = (a + b) / 2
    tangent = (b - a)[:2]
    left = np.array([-tangent[1], tangent[0]]) / np.linalg.norm(tangent)
    offsets = np.array([.12, -.12])[:, None] * left
    sides = np.column_stack((mid[:2] + offsets, mid[2] - offsets @ normal[:2] / normal[2]))
    _, z_upper = heights(sides, triangles[upper])
    if len(z_upper) != 2:
        return None
    for lower in candidates(sides):
        _, z_lower = heights(sides, triangles[lower])
        if len(z_lower) != 2 or max(abs(z_lower - sides[:, 2])) >= .035:
            continue
        gap = z_upper - z_lower
        if min(gap) < 1.997 and max(gap) > 2.003:
            return np.column_stack((sides[:, :2], z_lower)), gap > 2, lower
    return None


def measure(tile, placement):
    x, y = map(int, tile.split('_'))
    origin = np.array([y, x]) * 1600 / 3
    ids, v = floors.collision_triangles(placement)
    q = floors.pm4_polygons(placement, tile)
    tree = merge.NearPoints(np.unique(v.reshape(-1, 3), axis=0))
    points = np.unique(np.vstack([r['P'] for r in q]), axis=0)
    new = {tuple(p) for p in points if next(tree.nearby(p), None) is None}
    normals = np.cross(v[:, 1] - v[:, 0], v[:, 2] - v[:, 0])
    nz = normals[:, 2] / np.maximum(np.linalg.norm(normals, axis=1), 1e-14)
    lo, hi = v[:, :, :2].min(1) - .006, v[:, :, :2].max(1) + .006

    def candidates(points):
        return np.flatnonzero((nz >= floors.WALKABLE) & np.all(
            (lo <= points[:, :2].min(0)) & (hi >= points[:, :2].max(0)), axis=1))

    counts = Counter()
    seen = set()
    probes = []
    upper_probes = []
    for r in q:
        poly = r['P']
        normal = floors.newell(poly)
        for a, b in zip(poly, np.roll(poly, -1, axis=0)):
            if tuple(a) not in new and tuple(b) not in new:
                continue
            edge = tuple(sorted((tuple(a), tuple(b))))
            if edge in seen or np.linalg.norm((a - b)[:2]) < .2:
                continue
            seen.add(edge)
            mid = pm.world((a + b) / 2)[:2] - origin
            if np.min(np.minimum(abs(mid), abs(mid - 1600 / 3))) < .02:
                continue
            samples = np.stack((.8 * a + .2 * b, .2 * a + .8 * b))
            hits = set()
            for j in candidates(samples):
                if np.linalg.norm(normals[j, :2] / normals[j, 2] - normal[:2] / normal[2]) < .08:
                    continue
                _, z = heights(samples, v[j], eps=.0005)
                if len(z) != 2:
                    continue
                dz = z - samples[:, 2]
                for h in (0, .5, 1, 1.5, 1.75, 1.9, 2, 2.1, 2.25, 2.5):
                    if h in hits or max(abs(dz - h)) > .012:
                        continue
                    hits.add(h)
                    if h == 2:
                        upper_probes.append((a + b) / 2 + [0, 0, 2])
                        test = side_test(a, b, normal, j, v, candidates)
                        if test is not None:
                            sides, greater, lower = test
                            probes.append((sides, greater))
                            counts['same_group' if ids[lower][0] == ids[j][0] else 'cross_group'] += 1
            counts['edges'] += 1
            counts.update(hits)
    if upper_probes:
        points = np.vstack([*upper_probes, *[sides for sides, greater in probes]])
        distance = np.full(len(points), np.inf)
        for r in q:
            poly = r['P']
            for i in range(1, len(poly) - 1):
                ix, z = heights(points, poly[[0, i, i + 1]])
                distance[ix] = np.minimum(distance[ix], abs(points[ix, 2] - z))
        counts['upper_floor_in_pm4'] = int(np.count_nonzero(distance[:len(upper_probes)] < .08))
        if not probes:
            return counts
        greater = np.vstack([g for sides, g in probes])
        kept = distance[len(upper_probes):].reshape(-1, 2) < .08
        counts['greater_only'] += int(np.all(kept == greater, axis=1).sum())
        counts['lesser_only'] += int(np.all(kept != greater, axis=1).sum())
        counts['both'] += int(np.all(kept, axis=1).sum())
        counts['neither'] += int(np.all(~kept, axis=1).sum())
    return counts


if __name__ == '__main__':
    total = Counter()
    for tile in merge.TILES:
        for obj in pm.objects(*map(int, tile.split('_')))['modf']:
            counts = measure(tile, obj)
            total.update(counts)
            print(tile, obj['uid'], dict(counts))
    print('Totals', dict(total))
