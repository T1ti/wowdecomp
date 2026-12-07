# PM4 research toolkit

Python readers and checks behind `docs/PM4.md` (the PM4 format reference). Needs Python 3 and numpy; run every
script with `python -I`.

| File | What it is |
|---|---|
| `pm4lib.py` | PM4 reader (records as numpy structured arrays, the MPRR quadtree, coordinate transforms) and ADT readers (MCNK heights and holes, the exact ADT triangle surface, per-cell slope, MH2O liquid, `_obj0` placements) |
| `models.py` | WMO group and M2 collision meshes from an extracted client, placed as MODF/MDDF place them (full rotation: `Rz(rot[1] + 180) Ry(rot[0]) Rx(rot[2])`) |
| `verify.py` | Re-checks the "verified" claims of `docs/PM4.md`, one line per claim with passed/total. With `WOW_CLIENT_ROOT` set it also checks the barracks battlements and the lone-polygon rule on the original tile 32_23 |
| `wmo_floors.py` | First WMO floor study: the plane rule (Newell normal, d through vertex 0), a greedy convex merge in WMO triangle order scored against the PM4 polygons, floor edges clipped by walls, and the removed floor against removal rules 1–2 (walkable face < 2 yd above; inside a solid). Its `raycast(O, d, V)` bins the triangles per direction: use it for any ray test (seconds per building) |
| `wmo_floor_merge.py` | The directed convex merge (used by `pm4gen`), straight-edge simplification and tile clipping, scored on the terrain-checked tiles 46_52 and 60_1 by complete 3D corner loops; `--overlap footprint-first\|height-first\|supported-sides\|edge-walk [--plane-epsilon YD]` scores the other agent's cut of overlapping floors |
| `wmo_placement_fan.py` | The other agent's full WMO pipeline (supported-sides cut, edge-walk order, placement fan, other objects, short-edge finish): `python -I wmo_placement_fan.py --other-objects --plane-epsilon .01`; 46_52 6515, 60_1 1009 (`docs/PM4.md`, Merging) |
| `scratch_*.py` | The other agent's traces: `scratch_fragment_recombination.py --trace` (fragment joins), `scratch_blocker_selection.py --detailed` (which cutters cut), `scratch_wmo_cut_markers.py` (MSCN markers of cut pieces), `scratch_wmo_two_stage.py` (triangle-first against a second cut) |
| `wmo_floor_clearance.py` | The 2-yd cuts under sloping walkable faces on 46_52 and 60_1, and which side keeps the lower floor |
| `walk_groups.py` | Removal rule 3: step groups of a placed WMO's walkable pieces (0.5 yd gap, 1.6 yd step, level wall test 0.6 yd above the higher point, the terrain as one more node), their simulated polygon count, reachability from the ground, against kept/dropped; lists the pieces the lone-polygon rule gets wrong. `python -I walk_groups.py [tile:uid ...] [--step --gap --drop --lift]`. Objects straddling a tile border get the PM4 polygons of every tile they touch. About 20 s per barracks |
| `wmo_liquid.py` | Floors under WMO liquid (MSUR bit 0x04): traces Stormwind's and the Undead Ziggurat's polygons to their WMO triangles and prints how deep each kind lies |
| `pm4gen.py` | Reference generator (research): rebuilds a tile's chunks in memory from the ADT, WMOs and M2s: placed collision, MPRR cell types (slope, liquid, object cover: band + inside test, ADT holes) and the minimal quadtree, MSCN points, MPRL contacts, M2 floors (float32 placement, triangles >= 1 yd2, cut 2 yd under the model's own merged floors by their least-squares planes, then under the other objects' uncut merged floors lowest first, by subtraction (cuts under 0.005 yd2 skipped), tile clip before the merge, directed merge with a 0.2 mm convexity limit, polygons under 0.01 yd2 dropped), WMO floors (per model: kept triangles merged per group, the M2 rule-1 cut under the WMO's own merged floors, merged again; per placement as M2s: fanned from vertex 0, float32 placement, cut by the other objects' merged floors, clipped to the tile, merged with the 0.2 mm limit; step-group rule, tile clipping, class byte), MSLK link candidates and flags. Writes no PM4 file |
| `pm4diff.py` | Chunk-by-chunk diff of `pm4gen.py` against the file: `python -I pm4diff.py 32_23 [--stage mprr\|mscn\|mprl\|mslk\|floors] [--refit-scale]`. Each stage is fed the file's own upstream chunks; floors are scored by exact corner rings, M2s only on references (`reference_m2s`: models whose data differ from 3.3.5 are left out on both sides). About 20 s for 32_23 |
| `floor_misses.py` | Sorts a tile's unmatched WMO floor polygons by kind of miss (uncut or cut; cut corners made, on a generated edge only, or never made; floor present or not): `python -I floor_misses.py 32_23`, 8 s. The table in `docs/PM4.md` "What is left" |
| `odd_cases.py` | Writes `docs/PM4-odd-cases.md`: the unexplained cases with world positions and `camGoto` lines |

The geometry scripts need `WOW_CLIENT_ROOT`.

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
