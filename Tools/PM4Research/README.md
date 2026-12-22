# PM4 research toolkit

Python readers and checks behind `docs/PM4.md` (the PM4 format reference). Needs Python 3 and numpy; run every
script with `python -I`.

**Start here (generator work).** `docs/PM4.md` "What is left" is the current state and the order of work;
"Ruled out: do not retry" lists every measured variant by topic; `wmo-floor-controls.md` has the score history and
the witnesses behind each WMO floor rule. An experiment is a `pm4gen` flag, default off:

1. `wmo_floor_compare.py <tiles> --save before.json` once on the unchanged generator;
2. set the flag (in a scratch driver, or as the default) and run `wmo_floor_compare.py <tiles> --baseline before.json`
   for gained / lost rings per placement; 32_23 + 29_19 first (fast), then 29_18, 60_1 and 46_52 (slow, background);
3. `pm4gen.changed_flags()` shows what a driver left set, `pm4gen.reset_flags()` restores the defaults;
4. adopt only a net gain on the five tiles with `verify.py --quick` unchanged; record the row in the score history
   and a one-line entry under "Ruled out" for each loser. Recorded PM4 data is for scoring and diagnosis only: no
   rule may read it, nor hardcode a tile, placement or coordinate.

| File | What it is |
|---|---|
| `pm4lib.py` | PM4 reader (records as numpy structured arrays, the MPRR quadtree, coordinate transforms) and ADT readers (MCNK heights and holes, the exact ADT triangle surface, per-cell slope, MH2O liquid, `_obj0` placements) |
| `models.py` | WMO group and M2 collision meshes from an extracted client, placed as MODF/MDDF place them (full rotation: `Rz(rot[1] + 180) Ry(rot[0]) Rx(rot[2])`) |
| `verify.py` | Re-checks the "verified" claims of `docs/PM4.md`, one line per claim with passed/total. With `WOW_CLIENT_ROOT` set it also checks the barracks battlements and the lone-polygon rule on the original tile 32_23 |
| `walk_groups.py` | Removal rule 3: step groups of a placed WMO's walkable pieces (0.5 yd gap, 1.6 yd step, level wall test 0.6 yd above the higher point, the terrain as one more node), their polygon count under `pm4gen`'s directed merge, reachability from the ground, against kept/dropped; lists the pieces the lone-polygon rule gets wrong. `python -I walk_groups.py [tile:uid ...] [--step --gap --drop --lift]`. Objects straddling a tile border get the PM4 polygons of every tile they touch. About 20 s per barracks. Also holds the analysis helpers `placement`, `collision_triangles`, `tile_polygons`, `covered` |
| `wmo_liquid.py` | Floors under WMO liquid (MSUR bit 0x04): traces Stormwind's and the Undead Ziggurat's polygons to their WMO triangles and prints how deep each kind lies |
| `pm4gen.py` | Reference generator (research): rebuilds a tile's chunks in memory from the ADT, WMOs and M2s: placed collision, MPRR cell types (slope, liquid, object cover: band + inside test, ADT holes) and the minimal quadtree, MSCN points, MPRL contacts, M2 floors (float32 placement, triangles >= 1 yd2, cut 2 yd under the model's own merged floors by their least-squares planes, then under the other objects' uncut merged floors lowest first, by subtraction (cuts under 0.005 yd2 skipped), tile clip before the merge, directed merge with a 0.2 mm convexity limit, polygons under 0.01 yd2 dropped), WMO floors (per model: kept triangles merged per group, cut under the WMO's own merged floors by `clip_cut` (the cutter's 3D ring clipped by the floor polygon, the floor split along what is left), merged again; per placement as M2s: fanned from vertex 0, float32 placement, cut by the other objects' merged floors with `clip_cut`, clipped to the tile, triangles under 0.01 yd2 dropped, merged with the 0.2 mm limit; the WMO merges drop corners within 7 mm of straight; step-group rule, tile clipping, class byte), MSLK link candidates and flags. The only generator: the directed merge, tile clips, corner lookup (`NearPoints`) and the binned `raycast(O, d, V)` (use it for any ray test, seconds per building) live here too. Writes no PM4 file |
| `pm4gen_ruled_out.py` | Ruled-out `pm4gen` experiments, whole functions only an off-by-default flag calls (the cascades, T-junction insertion, the earlier M2 cuts). `pm4gen._ruled_out(name)` runs this file in `pm4gen`'s namespace on first use; skip it unless rerunning one of those flags |
| `pm4diff.py` | Chunk-by-chunk diff of `pm4gen.py` against the file: `python -I pm4diff.py 32_23 [--stage mprr\|mscn\|mprl\|mslk\|floors] [--refit-scale]`. Each stage is fed the file's own upstream chunks; floors are scored by exact corner rings, M2s only on references (`reference_m2s`: models whose data differ from 3.3.5 are left out on both sides). About 20 s for 32_23 |
| `floor_misses.py` | Sorts a tile's unmatched WMO floor polygons by kind of miss (uncut or cut; cut corners made, on a generated edge only, or never made; floor present or not): `python -I floor_misses.py 32_23`, 8 s. The table in `docs/PM4.md` "What is left" |
| `pm4navmesh.py` | Navigation-mesh passes of the time adapted to `pm4gen` (Tozour's 3→2 merge, his restarting merge loop), installed per merge stage: `pm4navmesh.install(pm4gen, passes=('t32',), stages=('final',))`. As a script, the merge-maximality check: WMO floor pairs that could still merge in the file and in `pm4gen`'s output, `python -I pm4navmesh.py 32_23 29_19` (`docs/PM4.md`, Merging) |
| `pm4qbsp.py` | The floor routines rebuilt from the Quake BSP compiler (TryMergeWinding with its far-point convexity metric, MergeFaceToList, MergeNodeFaces, ClipWindingEpsilon, SubtractBrush's prepended fragments), installed into `pm4gen` in place of its own: `pm4qbsp.install(pm4gen, merge='directed', eps='map', start='receiver', ...)` before scoring. Every one loses against `pm4gen` (`docs/PM4.md`, Ruled out, "qbsp routines") |
| `wmo_floor_compare.py` | WMO floor score per placement, by MSUR identity (one-to-one matching, 0.006 yd corners): save a snapshot before a generator change, compare after it: `python -I wmo_floor_compare.py 46_52 60_1 32_23 29_18 29_19 --save before.json`, then `--baseline before.json` (gained/lost per placement). 46_52 takes minutes |
| `wmo_subdivision_trace.py` | Dumps one WMO placement's model-space own-cut subdivision (source triangles, cutter histories, remnants, installed cells) from collision data only: `python -I wmo_subdivision_trace.py 29_18 1092720 [receiver ...] [--check-export]` |
| `wmo_line_audit.py` | Line provenance of recorded WMO floor edges: which generator line (emitted ring, collision edge, stage-1 edge or fan diagonal, own or other cutter side, clearance line, chord between existing vertices) each edge of a missed ring lies on, per tile: `python -I wmo_line_audit.py 29_19 32_23 [--save audit.pkl]`. Recorded rings are only compared |
| `wmo_partition_evidence.py` | Edge-level evidence for the WMO floor partition: every internal walkable source edge labelled by the file (kept or merged across) against the final output, with the stage that decides each disagreement, and at every own-cutter corner which cut line runs past it: `python -I wmo_partition_evidence.py 32_23 29_19` (`docs/PM4.md`, What is left) |
| `wmo-floor-controls.md` | Results behind the WMO own-cut rules in `docs/PM4.md`: score history per rule, witness polygons, ruled-out variants and the open own-cut cases |
| `material_mix.py` | Materials under the file's WMO floor polygons, matched against missed by size; `--list` gives the large mixed-material misses with `camGoto` lines: `python -I material_mix.py 32_23 --list`, 10 s. `docs/PM4.md` "Merging" (lead: mixed materials) |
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
- Use `adt_height` (the ADT's 4-triangles-per-cell surface), not a bilinear surface. MPRL points sit exactly on it.
- The Cataclysm ADTs are newer than the PM4s. Pick tiles where MPRL matches the ground (median |dz| < 0.1),
  e.g. 22_18, 23_18, 31_22, 47_38, 34_24, before blaming a rule. 48_18's terrain does not match its objects.
- MSUR 0x1C is the WMO's MODF height as a float; select an object's polygons by that key and its bounding box.
- 00_00 is the only tile with destructible-building data.
- M2 placements need the full rotation (`models.place` does it); the yaw alone made the tilted dock pieces, fallen trees
  and wagons of 29_18 look like changed models.
- The Cataclysm `_obj0` re-quantized the M2 scales (up to 0.3% off the bake's). Compare scaled M2s with
  `pm4diff.py --refit-scale`. `pm4diff.NOT_BAKED_*` lists placements of 32_23 the bake did not see (fences, scale-8714
  barrels).
