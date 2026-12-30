# WMO floor scores and controls

How WMO floor scores are measured, and what each rule changed. The rules themselves are in `docs/PM4.md`; the witnesses and tests of replaced rules are in
[wmo-floor-history.md](wmo-floor-history.md). **Add a row here whenever a rule is adopted.**
A flag named here that `pm4gen.py` lacks is one of `pm4gen_ruled_out.py`, the generator as it was until 2026-12-30.

Scorer:
`wmo_floor_compare.py`, one-to-one matching of recorded MSUR floors (`(cls & 0x14) == 0x10`) to generated rings,
same corner count and winding, every corner within 0.006 yd in 3D after a cyclic shift. 83 WMO placements; each
placement key is unique on its tile. MSUR numbers are tile-local; MOVI numbers are group-local collision faces;
receiver and cutter numbers are indices of the generator's model-space own cut. Recorded rings enter only the
scoring, never a rule.

```powershell
python -I Tools/PM4Research/wmo_floor_compare.py 29_18 46_52 60_1 32_23 29_19 --save before.json
python -I Tools/PM4Research/wmo_floor_compare.py 29_18 46_52 60_1 32_23 29_19 --baseline before.json
python -I Tools/PM4Research/wmo_subdivision_trace.py 46_52 1327540 2909 --check-export
python -I Tools/PM4Research/wmo_line_audit.py 29_19 32_23 --save audit.pkl
python -I Tools/PM4Research/verify.py --quick
```

## Score history

Exact / emitted per tile. Recorded: 29_18 5734, 46_52 9189, 60_1 1048, 32_23 1349, 29_19 766. Every step left
`verify.py --quick` unchanged apart from the WMO counts.

| Step | 29_18 | 46_52 | 60_1 | 32_23 | 29_19 | Gained / lost |
|---|---|---|---|---|---|---|
| merge, cut, merge again (first version) | 1708 | 5623 | 984 | 737 | 254 | |
| fan and merge after stage 1 | 1953 | 5873 | 1003 | 860 | 292 | |
| the stage-2 cut by other objects | 2199 | 5926 | 1001 | 876 | 326 | |
| corners within 7 mm of straight dropped | 2605 | 6566 | 1008 | 976 | 390 | |
| b02e9419 (fanned stage-1 cutters) | 2758 / 6237 | 6682 / 9784 | 1008 / 1110 | 1008 / 1438 | 414 / 823 | |
| last-cutter tie-break, float32 tile planes, no identical-surface self-cut | 2758 / 6237 | 6703 / 9795 | 1016 / 1109 | 1014 / 1437 | 414 / 823 | +37 / −2 |
| placed fan and finished floor walkable | 2759 / 6234 | 6770 / 9769 | 1016 / 1109 | 1022 / 1432 | 414 / 823 | +76 / −0 |
| supported cell from a trimmed cutter (Fortress 4827) | 2759 / 6234 | 6774 / 9762 | | | | +4 / −0 |
| material bend kept through cleanup (Fortress 5335) | | 6775 / 9768 | | | | +1 / −0 |
| exposed first-cut corner grazes (Hut03 2853, Fortress 6510/7800) | | 6778 / 9767 | | | | +3 / −0 |
| later grazes and the shallow collision rim (Hut03) | | 6781 / 9766 | | | | +3 / −0 |
| cells traced from the cut history | 2824 / 6269 | 6785 / 9767 | 1016 / 1109 | 1022 / 1432 | 423 / 826 | +78 / −0 |
| own cutters merged as the floors (strict, 7 mm) | 2844 / 6275 | 6796 / 9766 | | 1022 / 1425 | 427 / 827 | +37 / −2 |
| vanilla-era 0x60 faces not floors (MOHD without 0x2) | 2862 / 6038 | | 1017 / 1064 | 1024 / 1396 | 429 / 792 | +76 / −18 with the row above |
| and not own cutters | 2892 / 6055 | 6796 / 9766 | 1019 / 1062 | 1037 / 1394 | 424 / 797 | +78 / −38 |
| degenerate source triangles not floors (under 0.01 yd², collision-only under 4 cm) | 2935 / 6091 | 6804 / 9766 | | 1046 / 1401 | 427 / 800 | +63 / −0 |
| walkable faces under 5 cm not own cutters; the cut by others from 0.05 yd | 2981 / 6128 | 6805 / 9764 | 1019 / 1062 | 1046 / 1401 | 431 / 813 | +57 / −6 |
| the cut by others on stage-1 polygons, fan triangles clipped to the pieces | 2990 / 5975 | 6805 / 9763 | 1019 / 1062 | 1046 / 1401 | 431 / 803 | +50 / −41 |
| the writer's finish on the stage-1 polygons (stage 1 as a PD4, `WMO_STAGE1_FINISH`) | 2990 / 5976 | 6811 / 9751 | 1019 / 1062 | 1046 / 1400 | 433 / 804 | +26 / −18 |
| the other objects' cutters one object at a time, placement order (`WMO_OTHERS_ORDER`) | 3023 / 5917 | 6811 / 9751 | 1019 / 1062 | 1046 / 1400 | 438 / 797 | +68 / −30 |
| removed parts thinner than 4 cm stay in the cut by others (`OTHERS_MIN_REMOVED_WIDTH`) | 3031 / 5914 | 6811 / 9751 | 1019 / 1062 | 1046 / 1400 | 438 / 795 | +8 / −0 |
| own-cut crossings within 5 cm snapped to a kept floor vertex, vanilla-era files (`SPLIT_SNAP`) | 3029 / 5835 | 6811 / 9751 | 1019 / 1062 | 1054 / 1394 | 441 / 782 | +24 / −15 |
| parts split off thinner than 4 cm go with the removed part (`WMO_MIN_REST_WIDTH`) | | 6812 / 9751 | | 1060 / 1394 | | |
| own-cut removal by width alone: under 5 cm skipped, no area minimum (2026-12-14) | 3042 / 5833 | 6829 / 9753 | 1019 / 1062 | 1062 / 1389 | 441 / 782 | +73 / −41 |
| own-cut corners within 5 cm of any cutting plane on it (2026-12-15) | 3237 | 7012 | 1019 | 1071 | 465 | |
| the cut by others on whole merged polygons, earlier groups' finished cutters, no cutters under 0.01 yd² (2026-12-16) | 3544 | 7023 | 1019 | 1071 | 487 | |
| the removed part's edges in the ring order of the clipped cutter outline (2026-12-22) | 3569 / 5788 | 7076 / 9654 | 1024 / 1061 | 1071 / 1378 | 491 / 772 | +121 / −34 |
| corners with a triangle under 0.01581 yd² dropped from stage-1 polygons and own cutters (`WMO_EAR_DROP`, 2026-12-22) | 3609 / 5788 | 7134 / 9648 | 1024 / 1061 | 1081 / 1376 | 493 / 772 | +122 / −12 |
| source faces under 0.01581 yd² neither floors nor cutters (`WMO_SOURCE_MIN_AREA`, `WMO_CUTTER_SOURCE_FILTER`, 2026-12-22) | 3629 / 5777 | 7136 / 9647 | 1024 / 1061 | 1085 / 1374 | 494 / 771 | +27 / −0 |
| a removed part under 5 cm by its smallest width stays (`THIN_TEST`, 2026-12-22) | 3629 / 5777 | 7141 / 9648 | 1024 / 1061 | 1084 / 1381 | 494 / 771 | +5 / −1 |
| both WMO cuts as one polygon clip (`clip_cut`, 2026-12-22); the special rules below dropped | 3757 / 5791 | 7409 / 9759 | 1025 / 1062 | 1104 / 1398 | 505 / 778 | +645 / −217 |
| a neighbour's unjoined cutters first, float32 corners, a cut polygon's pieces merged apart (`OTHERS_CUTTER_JOINED_LAST`, 2026-12-22) | 3891 / 5970 | 7410 / 9759 | | 1103 / 1399 | 528 / 791 | +237 / −80 |
| the clip's parts finished before they are stored and merged once at the end, an empty clip when no corner is in front (2026-12-22) | 3965 / 6004 | 7497 / 9780 | 1025 / 1062 | 1117 / 1412 | 534 / 794 | +223 / −42 |
| the cut by other objects in float32 stored coordinates (`OTHERS_CLIP_F32`), its pieces merged with the group again (2026-12-22) | 4006 / 6003 | 7495 / 9780 | | | 534 / 802 | +126 / −87 |
| one cross-product corner test in every merge, WMO merges by surface class (`MERGE_CROSS`, `WMO_MERGE_CLASS`); the own cut group by group in passes (`WMO_OWN_INPLACE='passes'`, 2026-12-22) | 4544 / 5827 | 8001 / 9914 | 1037 / 1069 | 1194 / 1415 | 591 / 771 | +1368 / −178 |
| the cut by other objects in passes, a floor's parts in the order made (`OTHERS_CUT_PASSES`, 2026-12-22) | 4556 / 5824 | | | | 596 / 773 | +27 / −10 |
| the cut by other objects as one list over the tile (`OTHERS_CUT_LIST`, 2026-12-22) | 4918 / 5937 | 8003 / 9914 | | | 621 / 777 | +450 / −61 |
| corners within 10 mm on every axis are one over the tile (`TILE_WELD`, 2026-12-22) | 4978 / 5937 | 8042 / 9914 | | | 622 / 777 | +126 / −26 |
| a stage-1 floor without a link in its model dropped, before the finish (`WMO_LINK_DROP`; the step groups of rule 3 gone, 2026-12-22) | 5114 / 5789 | 8036 / 9334 | 1037 / 1053 | 1195 / 1331 | 644 / 759 | +172 / −19 |
| source faces with an edge under 0.1 yd neither floors nor cutters (`WMO_SOURCE_MIN_EDGE`; both thin-face widths gone, 2026-12-22) | 5124 / 5789 | 8072 / 9335 | | 1209 / 1331 | 645 / 759 | +61 / −0 |
| the link rule complete: one facing edge, cover filter (`link_floors`, 2026-12-22) | | 8068 / 9280 | 1037 / 1048 | | | +2 / −6 |
| faces steeper than 50° out in WMOs unchanged since the release (`WMO_RELEASE_WALKABLE`; the rule by MOPY 0x40 and tile gone, 2026-12-22) | 5157 / 5810 | | | 1217 / 1337 | 651 / 763 | +47 / −0 |
| the own cutters out of a 2 yd grid, one list per WMO (`OWN_CUT_GRID`), and no cut by a clipped cutter with a side under 0.0316 yd (`CLIP_EDGE_MIN2`, 2026-12-22) | 5187 / 5803 | 8465 / 9203 | 1040 / 1048 | 1276 / 1361 | 659 / 761 | +720 / −223 |
| all M2 and WMO floors of the tile in one list (`TILE_ONE_LIST`, `STAGE1_RING_MERGE`, `TILE_CLIP_FINISH`), the float32 sums in MSUR's order (`PLANE_DOT_ORDER`, 2026-12-22) | 5411 / 5755 | 8493 / 9202 | 1041 / 1048 | 1282 / 1360 | 720 / 767 | +373 / −53 |
| the 32 ExcavationRopes of 29_18 left out of the input (not baked; `pm4diff.NOT_BAKED_MODELS`, 2026-12-22) | 5435 / 5733 | | | | | +24 / −0 |
| the 2 yd cells of the own cut read as the leaves of an octree (`OWN_CUT_OCTREE`, 2026-12-22) | | 8496 / 9212 | | 1297 / 1358 | | +65 / −47 |
| the small end triangles of a placed WMO polygon's fan dropped, corner 1 before the last one, instead of any small corner of the stage-1 polygon (`WMO_EAR_ORDER`, `WMO_EAR_DROP`, 2026-12-22) | | 8511 / 9213 | | | | +16 / −1 |
| the link rule solved: portals, 2/3 yd step, line of sight (`link_floors`, 2026-12-22) | | 8523 / 9217 | 1041 / 1047 | | | +12 / −0 |
| WMO vertices placed in float32 (`models.place`, 2026-12-22) | 5442 / 5731 | 8524 / 9216 | 1042 / 1046 | | | +16 / −7 |
| the cut's plane from the frame routine, heights summed x, y, z, crossings in ring order (`floor_frame`, 2026-12-22) | 5508 / 5727 | 8535 / 9216 | | | 727 / 767 | +106 / −22 |
| edges are one within 10 mm, as the pool; the slope test in model space (2026-12-22) | | 8536 / 9217 | | | | +1 / −0 |
| the cut's plane distance summed x, z, y; the own cut in float32 (`WMO_CLIP_F32`, 2026-12-22) | 5516 / 5729 | 8538 / 9217 | | | | +13 / −3 |
| the own cut's side planes through three corners, their length unrounded (`CLIP_PRISM_SIDES`, `OWN_CUT_LENGTH_64`, now `OWN_CUT_ARITHMETIC`, 2026-12-23): 180 more corners bit for bit on 215 models | | | | | | 0 |
| the clip to the tile is the cut's routine, in float32, a corner within 10 mm of a border on it (`TILE_CLIP_EPS`, 2026-12-23) | 5517 / 5729 | 8539 / 9217 | | | 729 / 766 | +4 / −0 |
| every straight corner of a joined ring dropped in one walk, instead of the small end corners of the placed polygons; source faces to 0.01 yd² (`MERGE_WALK`, `WMO_SOURCE_MIN_AREA`, 2026-12-23) | 5540 / 5733 | 8548 / 9225 | 1300 / 1356 | | 738 / 762 | +50 / −6 |
| M2 scales decoded from the `_obj0`, six decimals in float32, no refit to the recorded file (`pm4lib.bake_scale`, `models.scale_of`, 2026-12-23): M2 floors 32_23 546 → 551 / 551, 29_18 222 → 232 / 232 | 5540 / 5733 | | 1300 / 1356 | | 738 / 762 | 0 |
| the cutters out of a k-d tree in whole yards, over the model's header box and over the tile's placements (`_Tree`, `OWN_CUT_ORDER`, `OWN_TREE_LEAF`, `TILE_TREE_LEAF`, 2026-12-23) | 5688 / 5727 | 9064 / 9230 | 1340 / 1357 | | 749 / 761 | +735 / −20 |
| the corner pool compares with the earlier corners as they came in, the newest first (`_PointPool`, 2026-12-23) | 5691 / 5727 | 9067 / 9230 | 1340 / 1358 | | 752 / 761 | +9 / 0 |
| the tree's boxes made a yard larger before the cast to integers (`_Tree.first`, 2026-12-23) | 5691 / 5727 | 9090 / 9229 | 1340 / 1358 | | 752 / 761 | +23 / 0 |
| walkable faces picked in the model's space for tilted placements too (`_wmo_sources`, 2026-12-23): the five tiles have none; 100 tilted ones of the corpus 11145 → 11907 of 13160 | 5691 / 5727 | 9090 / 9229 | 1340 / 1358 | | 752 / 761 | 0 |
| both tests of a join in float32 on the receiver's own plane, the MSUR normal and d (`_plane_reach`, `_laid_turn`, 2026-12-23); 60_1 1048 / 1049 | 5719 / 5737 | 9134 / 9234 | 1344 / 1357 | | 766 / 766 | +101 / −5 |
| the corner pool also at the end of stage 1 (`_pool_stage1`), both merges on the tile over the whole list, corners matched pair by pair, the walk stops at three corners, the boxes a yard higher (2026-12-23) | 5731 / 5734 | 9169 / 9219 | 1349 / 1349 | | 766 / 766 | +54 / −2 |
| no upper limit on a polygon's corners in the merge (it was 10; 2026-12-23): the five tiles have none over 10; 114 tiles with every object 179696 → 179823 of 185312 (+127 / −0) | 5731 / 5734 | 9169 / 9219 | 1349 / 1349 | | 766 / 766 | 0 |
| the own cut's arithmetic by the age of the WMO (`OWN_CUT_ARITHMETIC`, `wmo_ages.txt`, 2026-12-24); 60_1 1048 / 1049; the corpus alone 122223 → 122243 of 127945 | 5734 / 5734 | 9174 / 9219 | 1349 / 1349 | | 766 / 766 | +8 / −0 |
| on the tile floors join whatever their MOGP 0x8000 (`_merge_class`, 2026-12-24); 16_37 +17 / −0, 46_51 +3 / −0 | 5734 / 5734 | 9174 / 9219 | 1349 / 1349 | | 766 / 766 | 0 |
| the sight eye of the links at 0.33 yd instead of 1/3, a link to an edge another floor shares (`link_floors`, 2026-12-24) | 5734 / 5734 | 9176 / 9221 | 1349 / 1349 | | 766 / 766 | +2 / −0 |
| a collinear link to an edge wholly beside, at any distance; cover by every portal of the polygon, on tiles only (`link_floors`, 2026-12-24) | 5734 / 5734 | 9176 / 9222 | 1349 / 1349 | | 766 / 766 | 0 |
| a face at the very end of a sight line blocks it (tolerance 0.000001 of its length, `SegmentTest.hit`, 2026-12-24); 32_23 emits 1351, before 1353 | 5734 / 5734 | 9176 / 9221 | 1349 / 1351 | | 766 / 766 | 0 |
| the own cut of WMOs of 3.0 age in two builds, by MOHD flag 4 (`_BUILDS`, 2026-12-24); the corpus alone 122243 → 122249 | 5734 / 5734 | 9185 / 9220 | 1349 / 1351 | | 766 / 766 | +9 / −0 |
| a model's links as a tile's: in the tree, uncut, cut, joined (`_linked_floors`, 2026-12-24); 60_1 emits 1048, before 1049 | 5734 / 5734 | 9185 / 9195 | 1349 / 1351 | | 766 / 766 | +1 / −1 |
| faces under their group's liquid cut at the surface, the part below a floor of its own (`wmo_floor_faces`, 2026-12-24): 49_51 703 → 736 / 738, 49_28 2790 → 2822 / 2837, 16_37 the same 5010 / 5037 | 5734 / 5734 | 9185 / 9195 | 1349 / 1351 | | 766 / 766 | 0 |
| an edge has one shared link, so the copy of a floor that is there twice has none (`link_floors`, 2026-12-24) | 5734 / 5734 | 9185 / 9191 | 1349 / 1351 | | 766 / 766 | 0 |
| the tile's tree is 8 levels deep instead of leaves of 66 yd: the floors stay, every link of an edge is in the file's order (`TILE_TREE_DEPTH`, 2026-12-24) | 5734 / 5734 | 9185 / 9190 | 1349 / 1351 | | 766 / 766 | 0 |
| a joined floor of a model steeper than 53° is dropped (`_walkable_ring`, 2026-12-24) | 5734 / 5734 | 9185 / 9189 | 1349 / 1349 | | 766 / 766 | +0 / −0 |
| a model's links are seen from the frame's graph point, like the tile's (`_linked_floors`, 2026-12-24) | 5734 / 5734 | 9186 / 9188 | 1349 / 1349 | | 766 / 766 | +1 / −0 |
| a cut's part is asked for its area before its short edges collapse (`finish_polygon`, 2026-12-24) | 5734 / 5734 | 9187 / 9188 | 1349 / 1349 | | 766 / 766 | +1 / −0 |
| the 0.0316 yd of a clipped cutter's side are measured in 3D (`CLIP_EDGE_MIN2`, 2026-12-24) | 5734 / 5734 | 9189 / 9189 | 1349 / 1349 | | 766 / 766 | +2 / −0 |
| no fan triangles with a side under 0.1 yd (`FAN_MIN_EDGE`, 2026-12-24); 45_41 +2, 36_45 +1, 50_30 +1 | 5734 / 5734 | 9189 / 9189 | 1349 / 1349 | | 766 / 766 | 0 |
| M2s under 1 yd wide before their scale neither make nor cut floors (`M2_MIN_WIDTH`, 2026-12-24), for the models left out by name | 5734 / 5734 | 9189 / 9189 | 1349 / 1349 | | 766 / 766 | 0 |
| one float32 matrix places every object, a WMO's vertices and an M2's first corner summed (y + z) + x (`models.placement_matrix`, `models.place`, 2026-12-25); floors to the bit 39_30 1429 → 2404 of 2437, 20_38 2130 → 3070 of 3206, 49_39 2415 → 2854 of 3801 | 5734 / 5734 | 9189 / 9189 | 1349 / 1349 | | 766 / 766 | 0 |
| a fan triangle whose cross product is under 0.001 does not count for a joined floor's normal (`MIN_CROSS`, 2026-12-25); 29_18 msur 285, 29_46 msur 2 | 5734 / 5734 | 9189 / 9189 | 1349 / 1349 | | 766 / 766 | 0 |
| WMO parts under 0.01 yd² stay until the finish, so the last merge takes them too (2026-12-25); the order of 29_18: msur 1171 had stood at 2035 | 5734 / 5734 | 9189 / 9189 | 1349 / 1349 | | 766 / 766 | 0 |
| the first merge matches corners within 5 mm, like the later ones (2026-12-25); floors to the bit 46_51 6502 → 6513 of 6575, 36_24 2822 → 2830 of 2868 | 5734 / 5734 | 9189 / 9189 | 1349 / 1349 | | 766 / 766 | 0 |
| a model's floors without a link go after the finish, not before it (2026-12-25); 46_51 has the file's 6575 floors | 5734 / 5734 | 9189 / 9189 | 1349 / 1349 | | 766 / 766 | 0 |
| the tile's high border is its low one plus the tile's width (2026-12-29); 35_21's floors to the bit | 5734 / 5734 | 9189 / 9189 | 1349 / 1349 | | 766 / 766 | 0 |
| a cut's part steeper than a floor is left out (2026-12-29); 16_32 897 → 898 of 898 | 5734 / 5734 | 9189 / 9189 | 1349 / 1349 | | 766 / 766 | 0 |
| the tile's tree starts at the float32 border planes (2026-12-29); 105 other tiles +230 floors, −226 false | 5734 / 5734 | 9189 / 9189 | 1349 / 1349 | | 766 / 766 | 0 |
| a piece at the border with a diagonal under 0.1 yd is left out (2026-12-29); 26_34 420 of 420, 37_45 1264 of 1264 | 5734 / 5734 | 9189 / 9189 | 1349 / 1349 | | 766 / 766 | 0 |
| a WMO's tree starts at its groups' boxes, not the header's (2026-12-29); seven tiles +22 floors, −15 false | 5734 / 5734 | 9189 / 9189 | 1349 / 1349 | | 766 / 766 | 0 |
| a part of a WMO's own cut steeper than a floor is left out (2026-12-29); 49_43 1439 of 1439, 47_52 5671 of 5671 | 5734 / 5734 | 9189 / 9189 | 1349 / 1349 | | 766 / 766 | 0 |
| M2s with particles have the header box of a later client (`m2_boxes.txt`, 2026-12-29), which sizes the tile's tree; 41_50 7169 → 7624 of 7779, all tiles +460, −445 false | 5734 / 5734 | 9189 / 9189 | 1349 / 1349 | | 766 / 766 | 0 |
| a face that a model has twice cuts its twin (2026-12-29); 34_43 +19 floors, −35 false, 41_21 +17, −21 | 5734 / 5734 | 9189 / 9189 | 1349 / 1349 | | 766 / 766 | 0 |
| of several partners on an edge a merge takes the one made first (2026-12-29); 14_51 +11 floors, −14 false, 49_29 4853 of 4853, eight tiles better and none worse | 5734 / 5734 | 9189 / 9189 | 1349 / 1349 | | 766 / 766 | 0 |
| the model's own cut looks for cutters a yard over and under a floor, as the tile's does (2026-12-29); 14_51 +15 floors, −6 false, no other WMO changes | 5734 / 5734 | 9189 / 9189 | 1349 / 1349 | | 766 / 766 | 0 |
| an M2 that only 3.3.5 has off its place takes the 7.3.5 client's collision mesh: ROWBOAT01 (2026-12-29); its five tiles 119 fewer missed, 173 fewer false, the five here unchanged | 5734 / 5734 | 9189 / 9189 | 1349 / 1349 | | 766 / 766 | 0 |
| every polygon of a list cuts, also one the finish would drop (2026-12-29); 42_49 +17 floors, −14 false, 54_22 and 41_50 +1, −1 each, no tile worse | 5734 / 5734 | 9189 / 9189 | 1349 / 1349 | | 766 / 766 | 0 |
| a search of the tile's tree finds 4096 polygons at most, for cuts and links (2026-12-29); 42_49 +11 floors, −17 false, no other tile has as many | 5734 / 5734 | 9189 / 9189 | 1349 / 1349 | | 766 / 766 | 0 |
| stage 1's last merge tries all edges for polygons later in the list first (2026-12-29); 35_44 3082 → 3084 of 3084, no other WMO changes; not the tile's last merge, 41_50 −1 | 5734 / 5734 | 9189 / 9189 | 1349 / 1349 | | 766 / 766 | 0 |
| on an edge the merges after a cut take the partner that leaves the receiver's plane least (2026-12-30); 14_51 5285 → 5288 of 5291, false 6 → 2, 43 other tiles the same | 5734 / 5734 | 9189 / 9189 | 1349 / 1349 | | 766 / 766 | 0 |
| a merge sees only polygons whose box touches the receiver's (2026-12-30), and the two rules above are gone; 1_2, 2_2, 16_37 and 27_45 without a wrong floor, 54_22 better, no tile worse | 5734 / 5734 | 9189 / 9189 | 1349 / 1349 | | 766 / 766 | 0 |
| on the tile M2s and WMOs join, the class is interior or exterior and liquid (2026-12-30); 48_19 540 of 540, no tile worse | 5734 / 5734 | 9189 / 9189 | 1349 / 1349 | | 766 / 766 | 0 |
| of several near corners the pool takes the one whose polygon the tree finds first (2026-12-30); 22_21 3468 of 3468, 28 of 28 such corners for 25 | 5734 / 5734 | 9189 / 9189 | 1349 / 1349 | | 766 / 766 | 0 |
| only the height of an M2 triangle's first corner is summed (y + z) + x (2026-12-30); 43_39 6047 of 6047, 49_39 +2 floors, −3 false | 5734 / 5734 | 9189 / 9189 | 1349 / 1349 | | 766 / 766 | 0 |
| the finish collapses short edges in one loop round the ring (2026-12-30); 42_49 2 missed, 1 false for 11, 17 (measured scales), the 270 tiles as written the same or better | 5734 / 5734 | 9189 / 9189 | 1349 / 1349 | | 766 / 766 | 0 |
| the tile's merges look for partners in the tree as well, 4096 at most (2026-12-30); 42_49 all 20,467 floors with none false, no other tile changes | 5734 / 5734 | 9189 / 9189 | 1349 / 1349 | | 766 / 766 | 0 |
| the clip at the tile's border leaves equal corners to the finish (2026-12-30); 50_29 msur 499 starts at the file's corner, 269 tiles the same | 5734 / 5734 | 9189 / 9189 | 1349 / 1349 | | 766 / 766 | 0 |
| a floor under a WMO liquid is cut like the others, its clearance ends 0.5 yd over the surface (2026-12-30); 15_37 with STORMWINDHARBOR placed from 16_37's list: 14,739 → 14,771 floors to the bit, none false, of those under the liquid 147 → 179 of 179; 49_51 and 49_28 the same | 5734 / 5734 | 9189 / 9189 | 1349 / 1349 | | 766 / 766 | 0 |
| the corner pool's search ends at 4096 polygons too (2026-12-30); 42_49 all 74,970 corners for 74,968, no floor changes on another tile | 5734 / 5734 | 9189 / 9189 | 1349 / 1349 | | 766 / 766 | 0 |

Blank cells: unchanged from the row above. Every single step, without the emitted counts: [history](wmo-floor-history.md#how-the-generator-was-built-step-by-step).
