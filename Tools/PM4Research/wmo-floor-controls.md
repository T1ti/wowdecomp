# WMO floor control placements

Results behind the WMO floor rules in `docs/PM4.md` (recipe step 1, "What is left"): what each rule recovers on
the five control tiles, the witness polygons, and what is still wrong. Variants that lost are listed once, in
PM4.md "Ruled out". Scorer:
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

Blank cells: unchanged from the row above. Net against b02e9419: +202 / −2 (rerun 2026-12-13); the last three rows
(2026-12-13) +98 net, 329 fewer polygons.

## Own-cut rules and their witnesses

Each rule below lost nothing on the five tiles when adopted. **Since 2026-12-22 the cut is one polygon clip (`clip_cut`,
PM4.md "The cut") and these rules act only with `WMO_CLIP_CUT=False`**, except the cut order, the tile planes, the
identical-surface test and the walkability screen. The witness polygons stay useful.

### Cut order, tile planes, identical surfaces (December 9)

- Cut pieces re-merged first, ordered by first cutter, ties by last cutter (`WMO_CUT_PIECES_FIRST='first_last'`):
  +11 / −2 (Tuskarr Hut01 1327517 MSUR 1758 / 1759 still lost).
- Float32 tile planes (`tile_limit`, PM4.md "Clipping"): 60_1 +7, 46_52 +8.
- An identical 3D ring does not cut itself (`skip_same_surface`): Forge 1326674 742 → 751 (MSUR 3653, 4203), Hut03
  1414775 464 → 466. Skipping any cutter that shares a MOVI triangle loses a ring on the round building.

### Walkability after fanning (December 10)

The placed fan triangles and the finished rings screened at the 53° limit: +76 / −0 (46_52 Hut03 +17, Hut01 +14,
Fortress +12; 32_23 Westfall_Human_Farm +4 each). Screening only the finished rings gains nothing; the same screen on
a WMO as a cutter changes nothing.

### Floor partition and cut traces

Local replays that located errors before the cut by others (none is a rule):
- **HumanTwoStory** 29_18 1092736 / 29_19 1092293 (MSUR 4915 / 777): in group 2 MOVI 14 absorbs 53 then 19 and drops
  two straight corners at local x 6.180127; the own cut leaves the source intact, so they never return. Refusing such
  a join near a steep face of another group: +5 / −1 on one Westfall copy only.
- **FARM** 29_18 1092743 / 29_19 1092294 (MSUR 3318 / 474): every cut corner is made by roof cutters MOVI 135–137 and
  155; the two surviving quads leave 0.0044 yd² uncovered: an own-cut partition error.
- **DragonIsles_C** 60_1 MSUR 693 / 694: group 2 MOVI 1437 joins 1434 / 1436 / 1435 and drops the needed corner
  (stored (868.824585, 32511.080078, 8.536629), 0.00001366 yd inward on a 74.952 yd edge); refusing the join keeps it
  to the final merge input but not the output.
- **Own-floor subtraction on 46_52**: Forge cut 186 / 114 removes 5.076 yd² under MSUR 4143 (wrong), 744 / 334
  10.240 yd² (right); Fortress source 3712: cutter 3800 removes 2.156 yd² under 4769 / 4827 (wrong), 4254 29.15 yd²
  (right). Neither the raw collision gap, the distance to raw receiver triangles nor a backing wall separates them.

### Fortress 4827 and Forge 3855

Receiver 3712 (group 7 MOVI 981/982) is cut 13 times before cutter 3800 (MOVI 1273/1274); group 6 cutters 3638 / 3650
cover all but 0.008 yd² of 3800's footprint. Trimming each cutter under earlier floors of its group keeps 4769 / 4827
covered and the 4254 cut, but as such loses Forge 3855. **4827**'s unexplained edge is the short diagonal of cutter
3799 after the cover trims it from a triangle to a quad (within 0.0004 yd); with the 3653 clearance plane moved by
the 0.005 yd weld, all four corners within 0.001 yd. **3855**: where one trimmed overlap contains the original
within the weld distance, the original planes are used.

Rule (`_wmo_cell`, `WMO_PARTITION_CELLS`): a used triangle cutter trimmed to a quad, its shorter diagonal, the intact
side, a side of an earlier partly trimmed cutter and an earlier clearance face close a convex walkable cell covered
within weld × perimeter; taken only as the single candidate. One cell over 83 placements (Fortress 4768, 4769, 4826,
4827).

### Isolating the 5335 partition

All 817 accepted own cuts that remove recorded floor on the four Tuskarr huts, and 449 of 465 on the Fortress, use a
cutter of the receiver's own group. Replaying same-group cuts with the outlines left after same-group cover loses
(46_52 +31 / −42); only the bend case holds. On Fortress receiver 3946 cutters 4122 / 4124 / 4125 reproduce 5335.
Rule (`_replay_wmo_bends`): take the exposed-outline replay only when the ordinary cleanup would erase a bend larger
than weld × perimeter and the bend survives the remaining own cuts. The repair of two successive dropped vertices
(0.000251 yd apart) applies only when cleanup's own result is a valid ring (else Hut01 1470 is lost).

### Exposed cuts on Hut03 2853 and Fortress 6510

Each loss starts at the first accepted cut: the removal runs along one receiver side (3.744 / 5.467 yd) and touches
the next for under 7 mm, no receiver corner is in the clearance band, and it reaches less far inward than it runs
along the edge. Rule (`_is_wmo_corner_graze`, `_long_cut_side_first`): skip such a first same-group cut while exposed;
later cuts on that receiver split along the longest supported side first when the leading one is under `MIN_EDGE`.
+2853, +6510, +7800. Without the inward-depth test it skips Fortress cutter 3824 and loses 4831 / 4832.

### Combined Hut03 rules

- Later grazes (`_replay_wmo_perimeter_cuts`): Hut03 receiver 57 / cutter 34 (MSUR 2729), same geometry after
  cutters 23 and 30; every removal of the cutter must pass on the original receiver and the fragment.
- Shared collision rim (`_wmo_shallow_rim`): two downward collision triangles of one group, one joined to the receiver
  and one to the cutter, cover the removal within the weld budget and the gap is under 0.1 yd (Hut03 603 / 613 →
  MSUR 3500, 606 / 609 → 3501). Skipping every rim-covered cut loses 8 Hut01, 3 Hut04 and 12 Fortress rings.

Hut03 484 → 487, the other 82 placements identical.

### Cells traced from the cut history (December 12)

The own cut keeps ordered histories (`_WmoSubdivision`); a unique supported cell set is installed before the placed
fan and its edges protected through both merges. The WMO still cuts other objects with its ordinary partition
(exporting the new one: 29_18 +67 / −2). 29_18 +65 (33 FARM placements), 46_52 +4, 29_19 +9, no losses.
- FARM 29_18 1092720 (MSUR 2477 / 2493, on 37 placements): cutter 15 splits cutter 24; the side the two surviving
  pieces share is followed through 25's clearance contour and closed against 47 (`regions`).
- Hut03 46_52 1414775 (MSUR 2786): cutter 521 leaves a 0.0003 yd² sliver; the adjacent 0.0011 yd² removal continues
  across the old split (`_connected_wmo_cuts`; on any contact: 46_52 +6 / −17).
- Fortress 46_52 1327540 (MSUR 4815, 4918): adjacent cutters' clearance planes meet at one cap point; the rim strip
  splits there (`rim_regions`, budget 0.005 yd per unit perimeter).

### Cutters merged as floors; MOPY 0x40 by file era (December 13)

Own cutters merged as the floors (strict, 7 mm straight): +37 / −2. Merged walkable polygons made only of MOPY 0x40
faces are floors on the Northrend files of 46_52 (lone 0x60 triangles 471 covered / 303 not) and not on the
vanilla-era ones (2 / 441). The files differ in MOHD flags: 0 on every vanilla-era file, 0x3 / 0x7 / 0xF on the
Northrend ones (bit 0x2). Rule: walkable 0x40 faces without 0x08 are neither floors nor cutters in files without
MOHD 0x2: +78 / −38 net +40 (footbridges 42 → 51, every FARM +1–4; HumanTwoStory −20 net, its corner quad 29_18
MSUR 4654 once per placement). Normal z is not the reason (recorded triangles go down to 0.6018).

### Degenerate sources; thin faces do not cut (December 13)

- Collision-only source triangles thinner than 4 cm (2 × xy area / longest edge) and any under 0.01 yd² are not
  floors (`WMO_SOURCE_MIN_WIDTH`, `WMO_SOURCE_MIN_AREA`): +63 / −0. Witness HumanTwoStory triangle 620 (0x08, 2.96 cm,
  in no recorded ring), which the pre-cut merge took after 606 and grew over a whole ring. Render faces stay floors
  when thin (Fortress keeps 1.5 cm faces).
- Walkable faces thinner than 5 cm are not own cutters (`WMO_CUTTER_MIN_WIDTH`): FARM porch line x = −5.931 is the
  edge of sill faces 203/210, ours was the edge of 4.9 cm render faces 322/339. +37 / −2.

## Own cut: what is still wrong

**The pre-cut partition is not the error.** Scored alone, the pre-cut merge has 758 edge errors (8200 kept, 1697
merged internal source edges), but a join across a triangle's edge 0 or 2 (59% / 14% of the wrong joins) makes a
quad whose stage-2 fan diagonal is that edge, so the pre-cut cannot be scored alone. Against the final output
(32_23 + 29_19, `wmo_partition_evidence.py`): 3348 edges labelled, 88 disagree. The corners of missed rings that we
never make lie on one of our edges where the file's ring bends (210 / 211), along a line we lack.

**Cut-line extents.** At each own-cutter corner the edge split first is the line that runs past it. File and ours
agree at 336 corners, differ at 162; where both extend, the direction agrees 319 / 15 (the plane order is right).
Extensions 999 yd in both, 425 yd ours only, 141 yd the file's only. Of the 120 corners only we extend: removal
agrees at 88; 43 are near-collinear lines of two cutters (WetlandsFootbridge01 1113551 cutters 12 / 15, 18 mm apart
over 6.4 yd), where the file keeps the earlier cutter's line (18 of 25) and our re-merge after each cutter keeps the
later one; at 66 the corner V is not a file vertex. No rule found (re-merge off −13, only the new pieces −4).

**Near misses** (other agent's topic, 2026-12-14). About 45% of the missed rings have a generated ring with the same
corners but one or two, mostly a cut corner slid 6 mm–5 cm along a ring edge; cut edges turned under 1° or moved
7–36 mm. At the clearance corners the file lies 2.0027–2.0030 yd under the cutter's fit plane (median), ours 1.9999;
a constant 2.002 / 2.003 / 2.005 gives +4 / −3 / −29. Snapping crossings within 5 cm onto a kept floor vertex
(`SPLIT_SNAP`, vanilla-era files) gained 32_23 +8, 29_19 +3.

**Small-shift traces on 46_52 (December 14, no neighbours).** Of 433 off corners, the file's lies on our receiver
edge (median 0.8 mm) but 280 lie on no side, plane or clearance line of a cutter over them, nor of our stage-1 pieces
(3 mm; the file stores 46_52 to 2 mm). Three traced kinds (scratch `trace1.py`, `trace2.py`):
- Hut01 1327517 MSUR 1169 (receiver 24 under roof-ridge cutters 213 / 215): cutter 213 acts first and splits the
  whole receiver along its bottom side extended 2 yd under 215; 215's side runs 1–2 cm above that line and the 4 cm
  rest rule gives the sliver to 215's removed part. The file's edge is 215's side: no extension under 215. Shortest
  chord first, or rest width 0 with thin removals of a piece under 4 cm allowed when the cutter removes a real part
  of the receiver, give 1169 exactly; both lose elsewhere (PM4.md, Ruled out).
- Tower 1327518 MSUR 188 (receiver 470, triangle cutter 529 whose corner lies 9 cm outside the receiver): sides e0
  and e1 cross the receiver edge 4.6 cm apart; ours keeps e1's crossing and its 10 yd extension, the file's edge
  runs from the same far point to e0's crossing (a chord, 0.17° off). Snapping onto the same cutter's earlier
  crossing loses.
- Hut03 1414775 MSUR 2771 (receiver 537): the file trims a 4–6 cm wedge along the ridge with neighbour floor 539;
  the edge lies on no cutter side, plane or collision plane (539's plane 5–9 cm above it).

**Always-missed FARM and HumanTwoStory rings.** 20 FARM and 18 HumanTwoStory rings are missed on every placement of
29_18 / 29_19, mostly near misses:
- FARM loft (z 15.54, 29_18 1092720 rings 2480 / 2481 / 2484 / 2485): the file's line runs from (−0.6701, 7.3775)
  where hexagon 8's top side (a 0x20 barrel top that splits without removing) meets the loft edge, to hexagon 7's
  corner (1.5568, 7.4186); ours along y = 7.3775, 4 cm apart.
- Own-cutter plane at recorded corners on a 0 / 2 yd line: least squares 0.20 / 0.16 mm median, none exact.

**Two partitions the cut order does not explain.** Footbridge 32_23 1113551: the file splits the deck along the
handrail end x = −10.86 first; our handrail cutter 11 is a pentagon whose first supported edge is a short kink edge
crossing the deck at a slant. Hut01 46_52 1327517 roof receiver 39: the file's chord follows the 2 yd line of plank
cutters 253 / 254 before 254's long edge; heights first fixes this roof and loses broadly.

**Open witnesses on 46_52.**
- Hut01 roof panels (MSUR 1130, 1160, 1302 on receiver 8): 1302's corners are where the clearance limits of adjacent
  triangle cutters 147 / 148 cross 715 and the side shared by 148 / 146; it needs 705 to trim both panels before 715
  cuts (else mirrored receiver 31 loses 1271). Scratch trial +3, fitted.
- Hut03 2751 / 2759 (receivers 239 / 242): corners on surviving pieces lost in later re-merges. 2800 (receiver 385):
  extending 593's seam gives the corner plus a 0.006 yd² ear.
- **Forge MSUR 3813**: receiver 61 (group 0 MOVI 537/538/536), own cutters 18 and 211. Corners B, C, D are off by
  0.046 / 0.250 / 0.080 yd already at the own cut. B lies on the MOVI 536/219 edge 1.962 yd under cutter 18's fit
  plane; no plane choice reaches it; a vertical clearance of `2 · nz²` puts it at 0.004 yd but does not generalise
  (PM4.md, Ruled out, Cuts). Splitting at raw seams, omitting 18 or 211, or longest side first: no 3813.

## The cut by other objects

29_18 holds only FARM (36) and HumanTwoStory (12) placements, every one overlapping others (one HumanTwoStory roof
is cut by eight farms); without the cut by others it scores 2587 instead of 2892 (2026-12-13).

**Canonical and placement-specific rings.** A recorded ring at the same model-space place (centroid within 0.02 yd)
on half the placements of its model is canonical: FARM 1522 / 2207 (69%), HumanTwoStory 948 / 1193 (80%);
placement-specific 151 / 1153 (13%) and 167 / 1003 (17%). Of the 1838 missed placement-specific rings, 1577 lie on
generated floor (a partition difference): inside one bigger generated ring 492, the same shape 1–9 cm off 303, a
union 103, crossing 512. Neighbour cutter corners are about 1 mm off the file's under every plane choice (least
squares 1.01 mm median, fan triangle 0.81), which moves corners on sloped floors by centimetres (29_19 HumanTwoStory
1098938 MSUR 86 / 144: the file's corner 2.000 yd under the containing fan triangle, ours 2 cm away, and the 1.2 mm
bend that keeps the file's pieces apart becomes convex). The neighbours' recorded polygons as cutters (oracle): 29_18
+149 / −62, 29_19 +21 / −9: the receiver side decides.

**Rules adopted:**
- Coplanar floors: the higher stays (138 yd² against 10); the cut starts 0.05 yd above (`WMO_OTHERS_CUT_DZ`):
  +19 / −4 on 29_18 + 29_19.
- The cut on the placed stage-1 polygons, each fan triangle clipped to the kept pieces in fan order
  (`WMO_OTHERS_CUT_POLYGONS='fan'`): +50 / −41. The file keeps a fan diagonal from the polygon's vertex 0 (29_19 FARM
  MSUR 557) and runs cut lines past the cutter to the stage-1 polygon's boundary (29_18 HumanTwoStory 1092736 MSUR
  366: 265 of the chains end at that boundary). After it, 259 recorded extension edges inside the cut fan triangle
  and 102 past our stage-1 polygon are still missing.
- One object at a time, in placement order, each object's cutters in its own order (`WMO_OTHERS_ORDER='list'`):
  +68 / −30. Any object order is within 3 rings; mixing the objects' cutters loses. M2 floors keep lowest first
  (highest first: 32_23 527 against 530).
- Removed parts thinner than 4 cm stay (`OTHERS_MIN_REMOVED_WIDTH`, the own cut's value): +8 / −0. Witnesses: 29_18
  Farm 1092738 msur 3072 (and 1092740 / 1092780 / 1092791): a 7 cm sliver under the 0.2 yd strip cutter of Farm 1092737
  (msur 2998); those four rings stay missed.

**Removal is right; the cascade is small.** On a 0.15 yd grid over our stage-1 polygons (29_18 + 29_19, cover within
30 cm), 185 yd² is removed by us and kept by the file against 11748 yd² removed by both. 122 yd² of it lies under a
cutter whose own floor the file lacks there, against 658 of 4550 yd² of right removals; placement or uid order does
not separate them. Cutting with what is left of the neighbours: `OTHERS_CASCADE_FINAL` −9, 'decide' −8, 'decide' with
`OTHERS_CASCADE_SPLIT` −5, `OTHERS_CUTTER_CASCADE` +4 net with 186 more polygons; with the file's own floors as the
finished floors (oracle) only +14.

**Not in the other-object cut.** The block cut (`WMO_BLOCK_CUT`, neighbours in the model-space stage 1): 29_18
2850–2974 against 3023. Portals (`models.wmo_portals`, MOPV / MOPT / MOPR): none near the hand-marked lines of 29_19
Farm 1092305 msur 569 and 29_18 HumanTwoStory 1092736 msur 62 / 4; the red outlines in those renders are cutters.
Msur 62 and 4 are removal differences; msur 569 joins fan triangles of our stage-1 polygons 43 and 54 (union not
convex) across source edge (−0.11, −6.03)–(0.23, 2.2): a stage-2 merge across stage-1 polygons that our order does
not make.

## Diagnostics

**Where the corners go** (2026-12-12 generator; first stage where all of a missed ring's corners exist):

| Tile | Exact | Corner never made | Only on a temporary split | Lost before the final merge | All at the final merge input |
|---|---|---|---|---|---|
| 29_18 | 2759 / 5734 | 1896 | 377 | 172 | 530 |
| 46_52 | 6781 / 9189 | 1182 | 528 | 187 | 511 |
| 32_23 | 1022 / 1349 | 120 | 72 | 53 | 82 |
| 29_19 | 414 / 766 | 206 | 42 | 29 | 75 |

The generator covers 97.6–99.7% of the recorded floor area; with the corner tolerance at 0.02 / 0.10 yd, 29_18
matches 2896 / 3254 and 46_52 6934 / 7267.

**Line provenance of missed edges** (`wmo_line_audit.py`, 2026-12-13): of 23863 edges on 6016 missed rings, 57.7%
are emitted edges, 6.0% collision edges, 8.4% cutter sides, 5.6% extensions of a line, 3.2% chords, 1.3% clearance
lines, 13.3% on no line the generator makes (on 2580 rings). Rings with an edge on another object's cutter line
match 17% on 29_18 against 64% for the rest.

**What the misses are made of** (2026-12-13 evening). Nothing the generator drops carries the missing lines: WMO
doodads (the floor continues under 151 of 188 barrels), render-only faces (0.9% of no-line edges on an extension),
intermediate geometry (2.4% on an edge that existed at some stage). No-line edges are placement-specific (7 of 173
recur on 3+ placements on 29_19). Missed interior rings fully under generated floor: 75–84%; of these we split less
in about a third, more in a third, across in a third. Floor on one side only: 29_18 167 yd² extra, 184 yd² missing,
of 31041.
