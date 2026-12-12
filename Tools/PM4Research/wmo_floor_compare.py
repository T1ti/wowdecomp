"""Score WMO floors per placement. Save a snapshot before changing the generator, then compare by MSUR identity.

    python -I Tools/PM4Research/wmo_floor_compare.py 46_52 60_1 --save before.json
    python -I Tools/PM4Research/wmo_floor_compare.py 46_52 60_1 --baseline before.json
"""
import argparse
import hashlib
import json
from pathlib import Path
import sys

import numpy as np

sys.path.insert(0, str(Path(__file__).resolve().parent))
import pm4diff as D
import pm4gen as G
import pm4lib as P


def score(tile):
    x, y = map(int, tile.split('_'))
    path = Path(P.pm4_path(x, y))
    pm4 = P.Pm4(str(path))
    floor = (pm4.msur['cls'] & 0x14) == 0x10
    objects = D.baked_objects(x, y)
    placements = {}
    seen = set()
    for obj in objects:
        if obj['kind'] != 'wmo':
            continue
        key = obj['key']
        if key in seen:
            raise ValueError(f'{tile}: two WMO placements have objZ {key}. Check registration before comparing.')
        seen.add(key)
        ids = np.flatnonzero(floor & (pm4.msur['objZ'] == key))
        polys = G.wmo_floors(x, y, obj, others=objects)
        matches, same0 = D.match_polygons([pm4.polygon(i) for i in ids], [q['P'] for q in polys])
        placements[str(obj['m']['uid'])] = dict(
            name=Path(obj['m']['file'].replace(chr(92), '/')).stem, recorded=len(ids), emitted=len(polys),
            matched=sorted(int(ids[i]) for i in matches), same0=len(same0))
    if sum(row['recorded'] for row in placements.values()) != int(floor.sum()):
        raise ValueError(f'{tile}: recorded WMO floors have unassigned objZ keys. Check registration.')
    return dict(pm4_sha256=hashlib.sha256(path.read_bytes()).hexdigest(), placements=placements)


def report(tile, current, previous):
    rows = current['placements']
    if previous is not None and (current['pm4_sha256'] != previous['pm4_sha256']
                                 or rows.keys() != previous['placements'].keys()):
        raise ValueError(f'{tile}: the PM4 file or set of placements differs from the baseline')
    print('tile uid model recorded matched emitted vertex0' +
          (' before_matched before_emitted gained lost' if previous is not None else ''))
    total = [0] * (8 if previous is not None else 4)
    for uid, row in rows.items():
        hits = set(row['matched'])
        counts = [row['recorded'], len(hits), row['emitted'], row['same0']]
        if previous is not None:
            old = previous['placements'][uid]
            old_hits = set(old['matched'])
            counts += [len(old_hits), old['emitted'], len(hits - old_hits), len(old_hits - hits)]
        print(tile, uid, row['name'], *counts)
        total = [a + b for a, b in zip(total, counts)]
    print(tile, 'TOTAL', '-', *total, flush=True)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('tiles', nargs='+')
    parser.add_argument('--save', type=Path)
    parser.add_argument('--baseline', type=Path)
    args = parser.parse_args()
    previous = json.loads(args.baseline.read_text()) if args.baseline else None
    snapshots = {}
    for tile in args.tiles:
        snapshots[tile] = score(tile)
        report(tile, snapshots[tile], previous[tile] if previous is not None else None)
    if args.save:
        args.save.write_text(json.dumps(snapshots, indent=2))


if __name__ == '__main__':
    main()
