"""Dump the subdivisions the older own cut (subtract_cut and its cell passes, WMO_OWN_INPLACE=None and WMO_CLIP_CUT=False)
makes of a WMO, in model space, from ADT and collision data only. The current cut ('passes') makes none."""
import argparse
import json
from pathlib import Path
import sys

import numpy as np

sys.path.insert(0, str(Path(__file__).resolve().parent))
import pm4gen_ruled_out as G


def describe(state, indices):
    def sources(i, cutter):
        return [dict(group=int(g), movi=int(m), triangle=p.tolist())
                for g, m, p in state.source_faces(i, cutter)]

    def events(history):
        return [dict(cutter=int(w), fragments=[
            dict(parent=np.asarray(f.parent).tolist(), removed=f.removed.tolist(),
                 outside=[np.asarray(r).tolist() for r in f.outside],
                 accepted=f.accepted, extended=f.extended) for f in fragments])
                for w, fragments in history]

    changed = set(state.cells)
    changed.update(j for j, cuts in state.lower.items() for _, parts in cuts if any(f.extended for f in parts))
    receivers, cutters = {}, {}
    for j in sorted(indices or changed):
        cuts = state.lower.get(j, ())
        receivers[int(j)] = dict(sources=sources(j, False), outline=state.receivers[j].tolist(),
                                 cuts=events(cuts), cells=[p.tolist() for p in state.cells.get(j, ())])
        for w, _ in cuts:
            if w in cutters:
                continue
            upper = state.upper.get(w, ())
            cutters[int(w)] = dict(sources=sources(w, True), outline=state.cutters[w].tolist(),
                                   cuts=events(upper), parents={int(k): sources(k, True) for k, _ in upper},
                                   remnants=[r.tolist() for r in state.remnants[w]],
                                   inherited=[(n.tolist(), float(d)) for n, d in state.inherited(w)])
    return dict(changed=sorted(map(int, changed)), receivers=receivers, cutters=cutters)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('tile')
    parser.add_argument('uid', type=int)
    parser.add_argument('receivers', nargs='*', type=int, help='defaults to changed receivers')
    parser.add_argument('--check-export', action='store_true', help='compare exported fans with a separate collision pass')
    args = parser.parse_args()
    x, y = map(int, args.tile.split('_'))
    obj = next((o for o in G.objects(x, y) if o['kind'] == 'wmo' and o['m']['uid'] == args.uid), None)
    if obj is None:
        parser.error('WMO placement missing from the ADT')
    G.WMO_OWN_INPLACE, G.WMO_CLIP_CUT = None, False
    result = {}
    obj['_trace_subdivision'] = lambda state: result.update(describe(state, args.receivers))
    G.wmo_floors(x, y, obj, clip=False)
    if args.check_export:
        control = {k: v for k, v in obj.items() if not k.startswith('_')}
        control['_export_only'] = True
        actual, expected = G.cutter_polygons(obj), G.cutter_polygons(control)
        if len(actual) != len(expected) or any(not np.array_equal(a, b) for a, b in zip(actual, expected)):
            raise RuntimeError('Exported collision fans differ from the independent pass')
        result['identical_export_loops'] = len(actual)
    print(json.dumps(result, indent=2))


if __name__ == '__main__':
    main()
