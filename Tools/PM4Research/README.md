# PM4 research toolkit

Python readers and checks behind `docs/PM4.md` (the PM4 format reference). Needs Python 3 and numpy; run every
script with `python -I`.

**Where things are written down**

| Document | Holds |
|---|---|
| [`docs/PM4.md`](../../docs/PM4.md) | The format, the rules now, what is left, what was ruled out. Start at "What is left" |
| [`wmo-floor-controls.md`](wmo-floor-controls.md) | How WMO floors are scored and what each adopted rule changed |
| [`wmo-floor-history.md`](wmo-floor-history.md) | Older measurements, replaced rules and witness polygons, unchanged. Search it by flag or model name; do not read it as the current state |
| [`docs/PM4-odd-cases.md`](../../docs/PM4-odd-cases.md) | Unexplained cases with `camGoto` lines, written by `odd_cases.py` |

**Running an experiment.** A number of a rule is an upper-case global of `pm4gen.py`; a new rule is tried behind one of its own, default off. An old flag is run in `pm4gen_ruled_out.py`:

1. Look the idea up in PM4.md "Ruled out", then search the history file for its flag.
2. `wmo_floor_compare.py <tiles> --save before.json` once on the unchanged generator.
3. Set the flag (in a scratch driver, or as the default) and run `wmo_floor_compare.py <tiles> --baseline before.json`
   for gained / lost rings per placement: 32_23 and 29_19 first (about 10 s each), then 29_18, 60_1 and 46_52 (45 to 80 s each), in parallel.
4. `pm4gen.changed_flags()` shows what a driver left set, `pm4gen.reset_flags()` restores the defaults.
5. Adopt only a net gain over the five tiles, with `verify.py --quick` unchanged apart from the scores, and `changed_flags()` empty before a commit.
6. Record it either way. Adopted: rewrite the rule and the scores in PM4.md in place, add a row to the score history, move the text it replaces to the history file. Lost: one short entry
   under "Ruled out", with numbers.

Recorded PM4 data is for scoring and diagnosis only: no rule may read it, nor hardcode a tile, placement or coordinate. A result can flip after a pipeline change: rerun the
cheap ones that touch the stage you changed.

`pm4gen.wmo_floors(x, y, o, others=objs)` and `m2_floors(x, y, o, objs)` build the whole tile on the first call, because all its floors are cut in one list. `raw` holds a polygon's corners before the pool.

| File | What it is |
|---|---|
| `pm4lib.py` | PM4 reader (records as numpy structured arrays, the MPRR quadtree, coordinate transforms) and ADT readers (MCNK heights and holes, the exact ADT triangle surface, per-cell slope, MH2O liquid, `_obj0` placements) |
| `models.py` | WMO group and M2 collision meshes from an extracted client, placed as MODF/MDDF place them (full rotation: `Rz(rot[1] + 180) Ry(rot[0]) Rx(rot[2])`) |
| `release_wmos.py` | Writes `release_wmos.txt`, the 466 WMOs that are unchanged since the release client (their navmesh was made with a 50° slope limit): compares the group files with the CRC list of a 1.x client's `Data/wmo.MPQ`: `python -I release_wmos.py <1.x client>/Data/wmo.MPQ`. `models.release_wmo` reads the list, so the archive is not needed to run the generator |
| `wmo_ages.py` | Writes `wmo_ages.txt`, when each WMO was last exported: the 854 whose group files are the same in the beta of 2.0 (build 5991), the 185 that are the same in the 2.4 client only and the 445 that came with a patch after 3.0; the own cut of their navmeshes was rounded differently in each age (`pm4gen.MODEL_BUILD`): `python -I wmo_ages.py <extracted 2.0 beta client> <extracted 2.4 client> <3.3.5 client>/Data`. `models.wmo_age` reads the list, so no client is needed to run the generator |
| `m2_boxes.py` | Writes `m2_boxes.txt`, the header boxes of the 118 M2s with particles that a later client has with another box and the same collision mesh; the navmeshes were made with those (`docs/PM4.md`, "later-boxes"): `python -I m2_boxes.py <extracted 7.3.5 client>`. `models.later_box` reads the list, so that client is not needed to run the generator |
| `m2_meshes.py` | Writes `m2_meshes.txt`, the collision meshes of the M2s that only the 3.3.5 client has off their place (one, ROWBOAT01); the navmeshes were made with the repaired mesh, which the 7.3.5 client has (`docs/PM4.md`, "later-meshes"): `python -I m2_meshes.py <extracted 2.4 client> <extracted 7.3.5 client>`. `models.later_mesh` reads the list, so neither client is needed to run the generator |
| `verify.py` | Re-checks the "verified" claims of `docs/PM4.md`, one line per claim with passed/total. With `WOW_CLIENT_ROOT` set it also checks the barracks battlements and the lone-polygon rule on the original tile 32_23 |
| `walk_groups.py` | The older removal rule for lone floors, replaced by the link rule (`_model_floors`): step groups of a placed WMO's walkable pieces (0.5 yd gap, 1.6 yd step, level wall test 0.6 yd above the higher point, the terrain as one more node), their polygon count under `pm4gen`'s directed merge, reachability from the ground, against kept/dropped; lists the pieces the lone-polygon rule gets wrong. `python -I walk_groups.py [tile:uid ...] [--step --gap --drop --lift]`. Objects straddling a tile border get the PM4 polygons of every tile they touch. About 20 s per barracks. Also holds the analysis helpers `placement`, `collision_triangles`, `tile_polygons`, `covered` |
| `wmo_liquid.py` | Floors under WMO liquid (MSUR bit 0x04): traces Stormwind's and the Undead Ziggurat's polygons to their WMO triangles and prints how deep each kind lies |
| `pm4gen.py` | Reference generator (research), the only one: `python -I pm4gen.py 32_23 OUT.pm4` writes a tile's PM4 file from the ADT, WMOs and M2s. Built from the few parts the original seems to have (`docs/PM4.md`, "shared-parts"): one search in a k-d tree that ends at 4096 polygons (`_Search`), the room over a floor (`_Room`), one finish (`finish_polygon`), one list of floors that is merged, cut and merged again (`_Floors`), for a model (`_model_floors`) and for the tile (`_tile_floors`), the links (`link_floors`) and the pool (`_Pool`); then the terrain's cells and quadtree and the contacts. The module docstring says how they fit |
| `pm4gen_ruled_out.py` | The generator as it was until 2026-12-30, with every rule it replaced and every experiment that lost, behind some 300 flags (the older cut `subtract_cut` and its variants, the cascades, the other own-cut modes, T-junction insertion, the non-default orders). It stands alone (`import pm4gen_ruled_out as G`), with its flags at their defaults it writes what `pm4gen.py` did that day, and it is not kept in step; skip it unless rerunning one of those flags |
| `pm4diff.py` | `python -I pm4diff.py 32_23 OUT.pm4` writes the generated file and compares it with the recorded one, every field of every chunk (46_52 takes three minutes, the others under one). Without a file, stage by stage: `python -I pm4diff.py 32_23 [--stage mprr\|mscn\|mprl\|mslk\|floors]`. Each stage is fed the file's own upstream chunks; floors are scored by exact corner rings, M2s only on references (`reference_m2s`: models whose data differ from 3.3.5 are left out on both sides). About 20 s for 32_23 |
| `floor_misses.py` | Sorts a tile's unmatched WMO floor polygons by kind of miss (uncut or cut; cut corners made, on a generated edge only, or never made; floor present or not): `python -I floor_misses.py 32_23`, 8 s. |
| `pm4navmesh.py` | Navigation-mesh passes of the time adapted to `pm4gen_ruled_out` (Tozour's 3→2 merge, his restarting merge loop), installed per merge stage: `pm4navmesh.install(pm4gen_ruled_out, passes=('t32',), stages=('final',))`. As a script, the merge-maximality check: WMO floor pairs that could still merge in the file and in `pm4gen`'s output, `python -I pm4navmesh.py 32_23 29_19` (`docs/PM4.md`, "How the generator was built") |
| `pm4qbsp.py` | The floor routines rebuilt from the Quake BSP compiler (TryMergeWinding with its far-point convexity metric, MergeFaceToList, MergeNodeFaces, ClipWindingEpsilon, SubtractBrush's prepended fragments), installed into `pm4gen_ruled_out` in place of its own: `pm4qbsp.install(pm4gen_ruled_out, merge='directed', eps='map', start='receiver', ...)` before scoring. Every one loses against `pm4gen` (`wmo-floor-history.md`, "qbsp") |
| `wmo_floor_compare.py` | WMO floor score per placement, by MSUR identity (one-to-one matching, 0.006 yd corners): save a snapshot before a generator change, compare after it: `python -I wmo_floor_compare.py 46_52 60_1 32_23 29_18 29_19 --save before.json`, then `--baseline before.json` (gained/lost per placement). 46_52 takes minutes |
| `wmo_subdivision_trace.py` | Dumps one WMO placement's model-space subdivision by the older own cut (`subtract_cut`; the current one makes none): (source triangles, cutter histories, remnants, installed cells) from collision data only: `python -I wmo_subdivision_trace.py 29_18 1092720 [receiver ...] [--check-export]` |
| `wmo_line_audit.py` | Line provenance of recorded WMO floor edges: which generator line (emitted ring, collision edge, stage-1 edge or fan diagonal, own or other cutter side, clearance line, chord between existing vertices) each edge of a missed ring lies on, per tile: `python -I wmo_line_audit.py 29_19 32_23 [--save audit.pkl]`. Recorded rings are only compared |
| `wmo_partition_evidence.py` | Edge-level evidence for the WMO floor partition: every internal walkable source edge labelled by the file (kept or merged across) against the final output, with the stage that decides each disagreement, and at every own-cutter corner which cut line runs past it: `python -I wmo_partition_evidence.py 32_23 29_19` (results: `wmo-floor-history.md`) |
| `material_mix.py` | Materials under the file's WMO floor polygons, matched against missed by size; `--list` gives the large mixed-material misses with `camGoto` lines: `python -I material_mix.py 32_23 --list`, 10 s. Results: `wmo-floor-history.md`, "Lead: mixed materials" |
| `odd_cases.py` | Writes `docs/PM4-odd-cases.md`: the unexplained cases with world positions and `camGoto` lines |

The geometry scripts need `WOW_CLIENT_ROOT`.
With `PM4_WMO_ROOT` set to another extracted client, WMO files are read from there first (the 0.6 comparison in
`docs/PM4.md`, "Comparison sources"; WMO v16 reads too).

## Set-up

```powershell
$env:PM4_DATA = "<folder with <map>_<x>_<y>.pm4 and the split ADTs>"
$env:PM4_MAP = "development"                      # default
$env:WOW_CLIENT_ROOT = "<extracted client root>"  # for models.py and the geometry scripts
python -I Tools\PM4Research\verify.py --quick
```

`--quick` runs the structure checks on every file and the ADT and geometry comparisons on 3 tiles. Without it,
the comparisons run on 14 tiles (a few minutes).

## Conventions worth knowing before writing a new experiment

- Only the Cataclysm split ADTs next to the PM4s are a reliable comparison source; the WotLK models are right for most
  objects but some changed (boats, dock pieces). Compare objects the `_obj0` places and that still match their model
  (check that PM4 corners lie on the placed collision faces; corner-on-vertex undercounts cut floors).
- 29_18, 29_19 and 32_23 have their original object placements: check rules there first. 29_18 and 29_19 have no
  terrain ADT. 46_52 and 60_1 are terrain- and placement-checked (the merge study).
- PM4 file `X_Y` = ADT `X_Y`. MPRR cell `(cx, cy)`: `cx` along the file's x (world −Y), `cy` along world −X.
  ADT outer-grid column = `cx / 4`, row = `cy / 4`.
- Terrain heights: `adt_height` is the ADT's own surface (4 triangles per cell). The bake reads one height per path cell, wrong in six of the 16 cells of an ADT cell: `pm4gen.cell_ground`. MPRL points sit on that one.
- The Cataclysm ADTs are newer than the PM4s. Pick tiles where MPRL matches the ground (median |dz| < 0.1),
  e.g. 22_18, 23_18, 31_22, 47_38, 34_24, before blaming a rule. 48_18's terrain does not match its objects.
- MSUR 0x1C is the WMO's MODF height as a float; select an object's polygons by that key and its bounding box.
- 00_00 is the only tile with destructible-building data.
- M2 placements need the full rotation (`models.place` does it); the yaw alone made the tilted dock pieces, fallen trees
  and wagons of 29_18 look like changed models.
- The Cataclysm `_obj0` re-quantized the M2 scales (573 is stored as 572); `pm4lib.objects` returns them decoded (`bake_scale`),
  and the bake read them as text with six decimals (`models.scale_of`). An M2 under 1 yd wide in x or y before its scale only blocks
  the sight (`pm4gen._solid`).
