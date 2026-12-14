# WMO floor control placements

Results behind the WMO own-cut rules in `docs/PM4.md` (recipe step 1 and "Reference generator and chunk diff"):
what each rule recovers on the five control tiles, the witness polygons, and the variants that lost. Scorer:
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

Blank cells: unchanged from the row above. Net against b02e9419: +202 / −2 (rerun 2026-12-13); the last three rows
(2026-12-13) +98 net, 329 fewer polygons.

## December 9: cut order, tile planes, identical surfaces

- **Tie-break by last cutter** (`WMO_CUT_PIECES_FIRST = 'first_last'`): +11 / −2 against the first-cutter order
  alone. The two losses are Tuskarr Hut01 (1327517) MSUR 1758 and 1759 on 46_52, still lost.
- **Tile planes** (`tile_limit`): see PM4.md "Clipping"; +7 on 60_1 and +8 on 46_52 at the same emission counts.
- **Identical surface** (`skip_same_surface`): Forge 1326674 742 → 751 (MSUR 3653, 4203 among them; four
  quads had already split into two pieces when their own cutter came, e.g. source 34 lost 19.334 and 3.148 yd²
  0.03–0.05 yd under its fitted plane), Hut03 1414775 464 → 466 (sources 623/631 equal to cutters 622/630).
  Skipping any cutter that merely shares a MOVI triangle also skips a different ring on the round building.
- MSCN points on the rings that match in both runs, before → after: 46_52 5914 → 5921, 60_1 919 → 935,
  29_18 2367 → 2480, 29_19 357 → 372, 32_23 unchanged, no losses (late-cut corners and surviving fan pieces,
  PM4.md "MSCN").

## 2026-12-10 walkability after fanning

The baseline is the December 9 generator. Screening the placed fan triangles and the finished rings at the 53°
limit gains 76 and loses none; unmatched predictions 7496 → 7386. Checking only the finished rings gains nothing
(on 46_52 it removes 28 predictions). Screening just before the other-object cut or after the tile clip gives the
same IDs. The same screen on a WMO acting as a cutter changes nothing on 29_18, 29_19 and 32_23. MSCN with
partly failed fans: 46_52 +7, 32_23 +4 points, no losses.

| Placement | Exact before → after | Emitted before → after |
|---|---|---|
| 46_52 Hut03 1414775 | 466 → 483 | 912 → 906 |
| 46_52 Hut01 1327517 | 791 → 805 | 1367 → 1363 |
| 46_52 Fortress 1327540 | 3480 → 3492 | 4512 → 4503 |
| 46_52 Tower 1327518 / Forge 1326674 / Hut04 1414776 / Hut02 1414774 / Hovel 1327519 | +6 / +6 / +5 / +4 / +3 | |
| 32_23 Westfall_Human_Farm 1113212, 1113040 | 100 → 104 each | 141 → 140 each |
| 29_18 HumanTwoStory 1092777 | 106 → 107 | |

Counterexamples at that stage:
- Forge MSUR 3813: generated pieces 77 and 79 share one vertex and no edge and cover 3.396 of 3.597 yd². A second
  final merge keeps all IDs; inserting T-junctions before it gains 1 and loses 51 (1222 emitted).
- Splitting T-junctions after stage 2 and merging again: 46_52 +2 / −8, 32_23 +2 / −4, 29_19 +3 / −4.
- Convexity and straightness tested in the final receiver's plane: 60_1 +3 / −1, 46_52 +21 / −142, 32_23 +2 / −29.

## 2026-12-10 floor partition and cut traces

Local replays (none in the generator) that locate errors before the other-object cut.

- **HumanTwoStory, 29_18 1092736 and 29_19 1092293** (MSUR 4915 / 777): all six corners lie on raw collision
  vertices. In group 2 MOVI 14 absorbs 53 and drops the corner near local (6.180127, −4.242476, 4.261222), then
  absorbs 19 and drops (6.180127, −0.244106, 4.261229); the own cut leaves the source intact, so the corners never
  return. Refusing a join that drops a straight corner within the weld distance of a steep face in another group
  brings both corners to the fan but drops a third; it loses 4911/774 and gains only on Westfall HumanTwoStory
  1113033 (+5 / −1).
- **FARM, 29_18 1092743 and 29_19 1092294** (MSUR 3318 / 474): the shared receiver (group 0 MOVI 237/238) gets
  every cut corner from roof cutters MOVI 135–137 and 155, but the two surviving quads leave 0.0044 yd² of the
  recorded triangle uncovered: the error is in the own-cut partition.
- **DragonIsles_C 60_1 MSUR 693 / 694**: group 2 MOVI 1437 joins 1434/1436/1435 and drops the needed corner before
  the own cut. Refusing that join, or both joins, keeps the corner to the final merge input but not the output:
  1009 / 1098 either way. PM4.md "What is left" item 2.
- **Own-floor subtraction on 46_52.** Forge cut 186 / 114 removes 5.076 yd² under recorded MSUR 4143 (wrong);
  744 / 334 removes 10.240 yd² where the file has no floor (right; omitting it loses 4010). Fortress source 3712:
  cutter 3800 removes 2.156 yd² under MSUR 4769/4827 (wrong), cutter 4254 removes 29.15 yd² with no floor (right).
  Neither the raw collision gap nor the distance to raw receiver triangles separates them: "any probe within the
  clearance" accepts all four; "a probe on a raw receiver face" rejects both wrong cuts and loses 18 Forge, 27
  Fortress, 30 Hut01 and 25 Hut03 records.

## Fortress receiver 3712 before cutter 3800

Receiver 3712 (group 7 MOVI 981/982, 407 yd²) is cut 13 times by ten group 6 cutters before 3800 (MOVI 1273/1274)
reaches the 4.664 yd² branch; 3798 and 3799 already take 0.211 and 0.218 yd² of 4769 and 4827. Earlier group 6
cutters 3638 and 3650 cover all but 0.008 yd² of 3800's footprint. Trimming each cutter under the earlier floors
of its own group before it cuts a receiver of another group (original fitted plane kept) leaves 4769 and 4827
covered (2.0997 of 2.0997 and 9.225 of 9.239 yd²) and keeps the 4254 cut. Extending an intact side of the
partly covered 3799 across the remaining quad gives 4769's triangle; with the new seams protected through both
merges the Fortress gains 4769 but the Forge loses 3855, and 29_18 / 29_19 emit 36 / 5 more. Not adopted as such.

## Fortress 4827 and Forge 3855

- **4827**: its unexplained edge lies within 0.0004 yd of the short diagonal of cutter 3799 after the group 6 cover
  trims it from a triangle to a quad. The other sides: the intact side of 3799, a supported side of 3795, and the
  3653 clearance plane moved by the 0.005 yd weld distance (unshifted, two corners miss by more than 0.006 yd).
  All four corners within 0.001 yd.
- **3855** (Forge source 113, group 0 MOVI 796): with trimmed cutter outlines, cutter 753 (group 1 MOVI 7345,
  trimmed by 620 and 622) gets a new side that splits the kept 7.31 yd² survivor in two. Where one trimmed overlap
  contains the original one within the weld distance, the original cutter's planes are used: 3855 and 4010 stay.

The rule (`_wmo_cell`, under `WMO_PARTITION_CELLS`): on a receiver, a used triangle cutter trimmed to a quad; its
shorter diagonal from the original endpoint, the intact side there, a side of an earlier partly trimmed cutter and
an earlier supported clearance face of the same group close a convex, walkable cell whose projected area the
surviving floor covers within the weld distance times its perimeter. Taken only when it is the single candidate on
that receiver; otherwise the receiver keeps the original cut. One cell over all 83 placements (Fortress 4768,
4769, 4826, 4827; Forge unchanged; 4254 removes the same 29.098 yd² in projection).

## Tuskarr huts and Fortress own-cut coverage

Of the accepted own cuts that remove recorded floor, all 817 on the four Tuskarr huts and 449 of 465 on the
Fortress use a cutter of the receiver's own group, so the hut and Fortress losses are mostly within a group.
Replaying every same-group cut with the cutter outlines left after same-group cover (later faces included):

| Variant | 29_18 | 46_52 | 60_1 | 32_23 | 29_19 |
|---|---|---|---|---|---|
| all exposed outlines | 0 / 0 | +31 / −42 (9958 emitted) | +2 / −0 | +4 / −29 | 0 / 0 |
| only fully covered cuts skipped | 0 / 0 | +9 / −11 (9736) | 0 / 0 | +2 / −12 | 0 / 0 |

Exposed cover therefore explains several early removals (Hut01 receivers 11/26, Fortress 3946/3978 in groups 9/10,
planar Fortress 3126) but not the partitions. Hut03 58 / 31 (MSUR 2853) and Fortress 1006 / 231 (6510) remove
recorded floor with the cutter fully exposed; they led to the graze rule below.

### Hut01 1470 and the cleanup fallback

On Fortress receiver 3946, cutter 4124's re-merge drops two successive vertices 0.000251 yd apart: each is straight
against its own neighbours, but together they make a turn, and the survivor shrinks from 14.88 to 10.30 yd². Keeping
one of such a pair whenever cleanup drops vertices loses Hut01 1470: on receiver 716 the ordinary cleanup falls back
to the original quad (a two-corner result is invalid) and the pair rule turns it into a triangle. The repair is
therefore applied only when the cleanup's own result is a valid ring.

### Isolating the 5335 partition

On receiver 3946 the smallest subset of exposed outlines that reproduces 5335 is cutters 4122, 4124 and 4125 (4125
alone accounts for most of the missing footprint). The rule (`_replay_wmo_bends`): replay the same-group cuts with
exposed outlines as a proposal and take it only when the ordinary cleanup would erase a bend whose recovered
projected area exceeds the weld distance times the perimeter, and the bend survives the remaining own cuts as a
vertex. Fortress +5335, 4496 → 4502 emitted; Hut01 keeps 1470 and all 805 IDs; nothing else changes.

### Exposed cuts on Hut03 2853 and Fortress 6510

Both losses start at the first accepted cut. Each removal touches two adjacent receiver sides, one along a long edge
and one for under 0.007 yd (Hut03 3.744 / 0.0064 yd, Fortress 5.467 / 0.0050 yd); one cutter corner lies inside the
receiver, no receiver corner lies in the strict clearance band, and the removal reaches less far inward than it runs
along the edge (0.049 and 0.388 yd). Omitting the cut restores 6510; on Hut03 cutter 228 (group 0 MOVI 4554) then
splits along a 0.053 yd supported side before its 3.549 yd side, and taking the longer side first makes 2853's corner.

The rule (`_is_wmo_corner_graze`, `_long_cut_side_first`): skip such a first same-group cut when its removal stays
exposed; later same-group cuts on that receiver split along the longest supported vertical side first when the
leading one is shorter than `MIN_EDGE`. +2853, +6510, +7800; Fortress 4502 → 4501 emitted.

- Without the inward-depth test it also skips Fortress cutter 3824 on receiver 3768 (1.712 yd inward along a
  1.592 yd contact) and loses 4831/4832.
- Longest side first on every later cut changes other splits and still misses 2853.

### Remaining Hut01 and Hut03 own cuts

- **Later grazes**: Hut03 receiver 57 / cutter 34 (MSUR 2729) is the same geometry after earlier cutters 23 and 30.
  Extending the graze test to later cutters (original receiver and current fragment both pass, every removal of the
  cutter passes and stays exposed) gains 2729 alone.
- **Shared collision rim**: two downward collision triangles sharing an edge, one joined to the receiver and one to
  the cutter, cover the removal (Hut03 603 / 613 → MSUR 3500, 606 / 609 → 3501; the recorded rings follow the uncut
  triangles within a millimetre). Skipping every rim-covered cut loses Hut01 1415, 1555, 1556, 1636, 1637, 1737,
  1741, 1756, Hut04 689, 789, 790 and 12 Fortress records; pristine raw triangles only still loses Hut01 1737 and
  Hut04 789/790. With both triangles in one group, coverage within the weld budget and the whole gap under 0.1 yd
  (the M2 gap guard; Hut03 0.081 and 0.080 yd, Hut04 412 / 423 0.104 yd), it gains 3500 and 3501 alone. Hut04
  receiver 53 / cutter 162 (MSUR 790, 0.58–0.63 yd under the cutter) shows a downward connector alone is no rule.
- Hut01 receiver 8 / cutter 146 (MSUR 1130, 1160, 1302): the largest remaining loss; omitting 146 restores
  0.41 yd² but no ring.

### Combined Hut03 rules

The rim check (`_wmo_shallow_rim`) runs on the unextended intersection before the strip extension, then later
grazes (`_replay_wmo_perimeter_cuts`) are tested on the surviving partition, keeping receivers already changed by
the bend or first-graze replay. Hut03 484 → 487 (+2729, 3500, 3501), 906 → 905 emitted; the other 82 placements
identical.

### Hut01 roof panels (not in the generator)

On receiver 8 the corners of MSUR 1302 are the intersections of the clearance limits of adjacent triangle cutters
147 and 148 (MOVI 1205, 1206) with 715 (MOVI 8067/8068) and the side shared by 148 and 146 (within 0.0008, 0.0035,
0.0035 yd), a cell with zero projected area inside 147. Required condition: the two panels sharing the side were
trimmed by a common cover before the crossing panel cut (705 before 715 on receiver 8); without it the mirrored
receiver 31 emits an extra cell and loses 1271. 1130 and 1160 follow from lines through intermediate collision
points (fitted, not unique). Scratch trial: Hut01 805 → 808 (+1130, 1160, 1302), emissions unchanged, no losses.

## December 12 — Retaining intermediate collision subdivisions

The own cut keeps ordered histories (`_WmoSubdivision`): per receiver and per cutter, every candidate removal in the
height band with its input fragment, outside pieces and decision (an area or width rejection stays distinguishable).
Before the placed fan, a unique supported cell set is installed and its edges protected through both merges. A WMO
whose floors change this way exports its ordinary partition as a cutter of other objects (a second model pass).

| Tile | Exact before → after | Emitted | Gained / lost |
|---|---|---|---|
| 29_18 | 2759 → 2824 | 6234 → 6269 | 65 / 0 (33 FARM placements, 2 rings each on most) |
| 46_52 | 6781 → 6785 | 9766 → 9767 | 4 / 0 (Hut03 2786, Fortress 4815, 4918, 5145) |
| 29_19 | 414 → 423 | 823 → 826 | 9 / 0 (five FARM placements) |
| 60_1, 32_23 | unchanged | | |

The three constructions:
- **FARM, 29_18 1092720** (MSUR 2477 / 2493, recurring on 37 FARM placements): receiver 62 (group 1 MOVI
  1339/1340). Group 0 cutter 15 (MOVI 142) splits cutter 24 (162); the two surviving pieces share a side that
  is followed through the clearance contour of 25 (163) and closed against 47 (group 1 MOVI 304/305/307): a
  pentagon and a triangle. A tiny third remnant does not count as a boundary (both incident pieces must reach the
  minimum area). `_WmoSubdivision.regions`.
- **Hut03, 46_52 1414775** (MSUR 2786): receiver 481 (group 1 MOVI 2042–2049); cutter 521 removes 0.0292 yd² from
  one fragment and leaves 0.0003 yd²; the adjacent 0.0011 yd² removal fails alone. Both removed regions and both
  outside pieces share positive-length sides, so the cut continues across the old split. `_connected_wmo_cuts`.
- **Fortress, 46_52 1327540** (MSUR 4815, 4918): receiver 2909 (group 3 MOVI 18866–18868). Cutter 2747 leaves a
  strip to the rim whose endpoint vanishes in a re-merge; adjacent cutter 3229 clips the rim corner and its
  clearance plane meets 2747's at the same cap point; splitting from there to the rim endpoint and the corner adds
  0.0274 yd² (0.0048 yd per unit perimeter). Receivers 2156 / 2159 fail the same budget at 0.083 / 0.080 yd.
  `_WmoSubdivision.rim_regions`.

Ruled out:
- Exporting the new partition as the cutter of other objects: 29_18 +67 / −2 (FARM 1092741 MSUR 1114 / 1115, through
  neighbour 1092744's changed footprint).
- Without the 0.005 yd plane-error limit on the receiver: Westfall FarmB 1117457 / 1113038 each emit two extra
  predictions (receiver 0.026 yd off its plane against 0.002 on FARM).
- Continuing a cut on any contact between removed fragments: 46_52 +6 / −17 (Hut01 1388, 1560, 1690; Hut02 2392,
  2414, 2444, 2460, 2491; Hut03 2696, 2775, 3035; Hut04 559, 618; Fortress 5095, 5499, 5500, 5501).

Open on Hut03: 2751 (receiver 239) and 2759 (242) have their corners on surviving pieces after cutters 169 and 29,
lost in later re-merges. 2800 (receiver 385): rejected removals by 593 and 594 then an accepted one by 595 (group 1
MOVI 3117–3119); extending 593's seam through the survivor gives the corner plus a 0.006 yd² ear. A scratch trial
that drops the ear gains 2800 alone (Hut03 488 → 489, 905 → 906), on one witness only.

## Where the remaining corners go (2026-12-12)

Each missed ring classified by the first stage where its corners are all present anywhere on its placement:

| Tile | Exact | Corner never made | Only on a temporary split | Lost before the final merge | All at the final merge input |
|---|---|---|---|---|---|
| 29_18 | 2759 / 5734 | 1896 | 377 | 172 | 530 |
| 46_52 | 6781 / 9189 | 1182 | 528 | 187 | 511 |
| 60_1 | 1016 / 1048 | 10 | 6 | 4 | 12 |
| 32_23 | 1022 / 1349 | 120 | 72 | 53 | 82 |
| 29_19 | 414 / 766 | 206 | 42 | 29 | 75 |

Final joins alone can recover at most the last column. Area is not the problem: the generator covers 97.6% (29_18)
to 99.7% (32_23) of the recorded floor area within 0.03 yd, and on 46_52 1878 of 2415 misses keep at least 99% of
their area. Of the never-made 29_18 corners, 1675 of 2601 lie on a cutter side or clearance face (a translated
control: 210), but cutting all intact receiver edges by every cutter volume supplies only 16: the corners come
from sides that earlier cuts give later ones. Disabling the other-object cut costs 29_18 248 and 29_19 40 rings.

## December 13 — line audit, overlapping buildings and MOPY 0x40

A review of the other agent's unfinished "fundamental" investigation, rerun on the current generator.

**The other agent's prototypes** (scratch `fund_*.py` one directory up, run on 29_19 and 60_1, 46_52 for the
pre-fan trial) scored below the generator or within one ring of it: a planar region graph of the own cut ('mesh') 29_19 346 / 60_1
1009, the same restricted to exposed regions 360 / 978, to clearance volumes 355 / 1010, a local re-fan and merge
after each fragmented lower cut 424 (+1) / —, the pre-fan replay 46_52 6785 (no change). Its stage audit on the
2026-12-12 generator: 4804 of the 6016 misses lack a required corner at the final merge input; 707 of the remaining 1212 lack a
required edge there.

**Where the floor is and where the boundaries are.** Restoring the earlier audit's numbers (generator of 2026-12-12):
with the corner tolerance relaxed from 0.006 to 0.02 / 0.10 yd (same winding, corner count, one-to-one), 29_18 matches
2896 / 3254 and 46_52 6934 / 7267 rings. So most misses are different partitions of floor the generator does make,
not rounding. Beyond the WMO rings (from the recorded upstream inputs, each component alone): MSLK finds 4684 of 4698
same-tile links on 32_23 with 5644 extra candidates; MPRL 738 of 1047 dry edge contacts with 249 extras; MSCN on
exact 32_23 WMO rings 861 of 1022 points; M2 floors 502 of 551 from the ADT scales (530 with refitted scales); 46_52
object-cover cells 0.7956 IoU while the quadtree is identical when fed the recorded cell types.

**Line provenance of missed edges** (`wmo_line_audit.py`, generator before today's rules). Each edge of a missed
ring is assigned to the first source whose line it lies on (0.006 yd; 3D for surfaces, xy for cutter outlines):

| Tile | Missed rings | Edges | Emitted edge | Collision edge | Stage-1 edge / fan diagonal | Cutter side | Extension of a line | Chord between existing vertices | Clearance line | Triangle projection | No line | Rings with a no-line edge |
|---|---|---|---|---|---|---|---|---|---|---|---|---|
| 29_18 | 2910 | 11644 | 55.5% | 6.0% | 0.6 / 2.1% | 10.8% | 5.9% | 2.7% | 1.7% | 1.6% | 13.0% | 1222 |
| 46_52 | 2404 | 9393 | 59.9% | 5.8% | 2.3 / 1.4% | 5.9% | 5.3% | 3.8% | 0.9% | 0.7% | 14.1% | 1092 |
| 60_1 | 32 | 122 | 69.7% | 10.7% | 0 / 2.5% | 2.5% | 4.1% | 0.8% | 0.8% | 0 | 9.0% | 10 |
| 32_23 | 327 | 1335 | 59.0% | 8.7% | 2.6 / 2.4% | 6.7% | 5.7% | 5.0% | 0.4% | 1.6% | 7.8% | 86 |
| 29_19 | 343 | 1369 | 58.3% | 4.0% | 0.4 / 2.5% | 7.8% | 5.7% | 2.6% | 1.2% | 1.3% | 16.1% | 170 |
| all | 6016 | 23863 | 57.7% | 6.0% | 1.4 / 1.9% | 8.4% | 5.6% | 3.2% | 1.3% | 1.2% | 13.3% | 2580 |

Every edge of a matched ring is an emitted edge. On a missed ring more than half the edges are already emitted, and
14% lie on a cutter side or its extension: the line exists, the pieces around it are split or joined differently.
13% lie on no line the generator makes at any stage, on 2580 rings (43% of the misses).

**Overlapping buildings (29_18).** The tile is a test layout: FARM and HumanTwoStory placements overlap each other
(one HumanTwoStory roof is cut by eight FARM placements). Rings with an edge on another object's cutter line are
the weakest class: 301 of 1783 matched on 29_18 (17%) against 2523 of 3951 for the rest (64%); 29_19 38 of 187.
Witness: FARM 1092720 and HumanTwoStory 1092724. The HumanTwoStory upper floor around its stairwell is recorded as
four rings (4841–4844), exactly its uncut cutter polygons; the generator cut them with the farm's raised block (two
ramps of MOPY 0x60 faces, normal z 0.60–0.62, and a 0x08 top at z 6.2 local, x −1.04…3.36, y 4.80…5.68). That
block is in no recorded farm ring on any of the 43 FARM placements of 29_18 and 29_19, and the generator emitted it
(five rings) on every one.

**MOPY 0x40 by file era.** Merged walkable polygons made only of 0x40 faces, judged by whether a recorded ring at
the same height covers their centroid: on the vanilla-era files (farms, HumanTwoStory, Westfall buildings, the
footbridge, DragonIsles) lone 0x60 triangles 2 covered / 441 not, larger 0x60 polygons 14 / 93, 0x48 (collision)
10 / 7; on the Northrend files of 46_52 lone 0x60 471 / 303, larger 101 / 42. The files differ in MOHD flags: 0 on
every vanilla-era file, 0x3 / 0x7 / 0xF on the Northrend ones (bit 0x2, the unified render path), except
ND_WinterOrc_Stables (0, unchanged by the rule). Normal z is not the reason: recorded triangles go down to 0.6018
(302 between 0.60 and 0.62 on 46_52), and a 0.621 / 0.63 walkable limit scores +15 / −21 and +28 / −21 on 29_19 and
32_23. Dropping pure-0x40 polygons everywhere loses 646 on 46_52; dropping 0x60 faces everywhere loses 710.

| Rule (cumulative) | 29_18 | 46_52 | 60_1 | 32_23 | 29_19 | Gained / lost |
|---|---|---|---|---|---|---|
| before | 2824 / 6269 | 6785 / 9767 | 1016 / 1109 | 1022 / 1432 | 423 / 826 | |
| own cutters merged as the floors (strict, 7 mm) | 2844 / 6275 | 6796 / 9766 | | 1022 / 1425 | 427 / 827 | +37 / −2 |
| and walkable 0x40 faces without 0x08 not floors in files without MOHD 0x2 | 2862 / 6038 | 6796 / 9766 | 1017 / 1064 | 1024 / 1396 | 429 / 792 | +76 / −18 |
| and not own cutters either | 2892 / 6055 | 6796 / 9766 | 1019 / 1062 | 1037 / 1394 | 424 / 797 | +40 net |

The last step against the one before: +78 / −38. Every FARM placement gains 1–4, the footbridges 42 → 51 and
43 → 51, DragonIsles_C +2; HumanTwoStory loses 20 net over its placements (its three walkable 0x60 triangles
cut in the file, and the floor rule alone loses its corner quad, 29_18 MSUR 4654 on 1092722, once per placement).
`WMO_CUTTER_STRAIGHT`, `WMO_CUTTER_STRAIGHT_TOL`, `WMO_FLOOR_SKIP_RENDER40`, `WMO_CUTTER_SKIP_RENDER40`.

**Two partitions the cut order does not explain** (both stay open):
- Footbridge 32_23 1113551, deck receiver x −13.55…−8.38: the file splits the whole deck along the handrail end
  x = −10.86 (rings 14 and 29) before the inner handrail and post-top lines. The generator's handrail cutter 11 is a
  pentagon (one handrail quad plus a triangle of the next segment), and its first supported edge is the short kink
  edge, whose extension crosses the whole deck at a slant (y −3.354 … −3.457). The cutter vertex order is otherwise
  right (every ring rotation loses, below).
- Hut01 46_52 1327517, roof receiver 39 (sloped 15.86 → 8.37 yd): the file's chord runs along the 2 yd clearance
  line of plank cutters 253 / 254 from (5.568, 0) to the hypotenuse at (6.180, 2.787), before 254's long edge
  y = 0.826 splits the left part. The generator splits along the edge first. Heights first fixes this one roof and
  loses broadly (below).

Ruled out on the current generator (32_23 + 29_19 unless noted; documented once at older scores):
- Own cutters by height: +15 / −49 (footbridges +3 each, 29_19 farms −40). Rotated cutter rings by +1 / −1 / +2:
  +3 / −119, +19 / −134, +17 / −167. Reversed edge order: +16 / −209. Single triangles as own cutters: +13 / −132.
- Splitting along the removed part's own edges in its clipped order: +3 / −43; from its vertex nearest the piece's
  vertex 0: +4 / −129.
- Height planes before the edges (clearance and own plane, or the clearance alone): +2 / −68; 46_52 +53 / −496 (that
  run used the edge-order clearance index for the strip rule, now fixed in `subtract_cut`); the own plane alone first:
  no change.
- Other objects' cutters in list order: 29_19 +6 / −5; mean height rounded to 0.1 yd, stable: 29_19 +5 / −1, 29_18
  +19 / −15; rounded to 0.01 yd 0 / −1; lowest corner +1 / −7.

```powershell
python -I Tools/PM4Research/wmo_line_audit.py 29_18 46_52 60_1 32_23 29_19 --save audit.pkl
```

## December 13 (later) — the cut by other objects on 29_18

29_18 holds only FARM (36) and HUMANTWOSTORY (12) placements, and every one overlaps others. Without the cut by
other objects the tile scores 2587 instead of 2892. Scratch scripts in the session scratchpad (`canon.py`,
`pairs.py`, `relate.py`, `hgap.py`, `ghost.py`, `planes.py`); recorded rings are only compared.

**Own cut vs neighbour cut.** A recorded ring that appears at the same model-space place (centroid to 0.02 yd,
same corner count) on at least half the placements of its model is canonical; the rest are placement-specific.
29_18 and 29_19 together:

| Model | Canonical | Placement-specific | Border | Canonical, isolated generator |
|---|---|---|---|---|
| FARM (43) | 1522 / 2207 (69%) | 151 / 1153 (13%) | 68 / 147 | 1557 (70.5%) |
| HUMANTWOSTORY (15) | 948 / 1193 (79.5%) | 167 / 1003 (17%) | 59 / 134 | 949 |

(plus "shared", two to a few placements: FARM 205 / 275, HUMANTWOSTORY 196 / 388). The canonical misses are the
same few rings on every placement: 20 distinct FARM rings never match (650 instances), 21 HUMANTWOSTORY rings (244).
That is an own-cut error on two models, repeated, and the cheapest lever on these tiles. The FARM misses lie at
local heights about 4.1, 8.7–8.8, 10.4, 13.4 and 15.5; the HUMANTWOSTORY ones at −0.5…1.4 and 4.2.

**Placement-specific rings** (2156, 318 matched): 1128 lie under one FARM cutter polygon (76 matched), 193 under
one HUMANTWOSTORY polygon (27), 795 under none (211; the rest of a split piece). Of the 1838 missed, sampling both
partitions at 8 cm: 1577 are covered by generated floor (a partition difference), 261 differ in area. Against the generated partition: inside
one bigger generated ring 492 (the generator merged more), the same shape with corners 1–9 cm off 303, a union of
generated rings 103, crossing or mixed 512, area 428.

- The near misses (same shape) have their offset corners on neighbour cutter sides; most lie exactly on the right
  line, at another position along it, so the other line through the corner is off.
- Witness 29_19 HUMANTWOSTORY 1098938, MSUR 86 and 144 under FARM 1092305 polygons 78 / 79 (about 397.17): the file
  splits along the shared side of 78 and 79 and keeps both pieces; the generator makes the same pieces and merges
  them (MSUR 86 + 144 = generated 76). The file's corner (6918.6042, 1349.5837, 395.1728) is 2.000 yd under the
  plane of the fan triangle of cutter 77 containing it (0.1 mm), 2 mm off its least-squares plane; the generator's
  corner sits 2 cm away, and with it the 1.2 mm inward bend that keeps the file's pieces apart becomes convex.
- Over every recorded corner on a neighbour cutter's 2 yd line (361) or plane (482) on the three tiles, no plane is
  exact: median residual least-squares 1.01 / 0.79 mm, Newell through vertex 0 1.41 / 0.76, first three corners
  1.21 / 0.76, containing fan triangle 0.81 / 0.57 (under 0.5 mm: 32–46%). The neighbour cutter's corners
  themselves are about 1 mm off.
- Witness 29_18 FARM 1092719, MSUR 205: its edges lie on the extensions of farm 1092737's floor sides
  (polygons 69 and 74, 407.2–407.7, up to 2 yd over the sloped receiver), on a HUMANTWOSTORY 1092736 roof edge
  (polygons 124 / 133) and on that roof's plane where it crosses the floor. The generator makes one piece there.

**Where the removal differs.** Of the recorded floor the generator covers, about 450 of 26 M samples lie 0.1–1.9 yd
under one of our neighbour cutters: the 0.1–2 yd rule holds. Of the recorded floor the generator lacks (1.18 M
samples, 4.5%), 158 k lie 0.1–2 yd under one of our neighbour cutters: the file had no cutter there. For WMO cutters
the neighbour's recorded floor is absent at that spot in 109 k of 127 k samples (while our isolated neighbour has
floor there in 101 k): the file cut the receiver with what was left of the neighbour. Sampled by model space, the
neighbour's floor there is absent on most placements of its model 3423 times (its own cut, which the generator
gets wrong), present on most 3120 (removed by another object: a cascade) and mixed 2993.

**Experiments** (`pm4gen` flags, all off; 29_19 then 32_23, which no variant changes; 29_18 where run):

| Variant | 29_19 | 29_18 |
|---|---|---|
| cutters: the neighbours' recorded polygons (oracle, diagnosis only) | +21 / −9 | +149 / −62 |
| a removed part kept by the 0.1 yd test still splits the piece (`OTHERS_SPLIT_KEPT='low'`; 'all' also below MIN_REMOVED) | +1 / −0 (+2 / −1) | |
| stage 2 does not undo the neighbour cut (`WMO_OTHERS_PROTECT` 'pieces' / 'source' / 'edges') | +1 / −14, 0 / −7, +1 / −7 | |
| neighbour cutters as triangles (`OTHERS_CUTTER_TRIS` 'refan' / 'stage1') | +3 / −12, +6 / −13 | |
| neighbour's placed stage-2 floors (`OTHERS_CUTTER_SOURCE='stage2'`, rerun) | +4 / −7 | +21 / −24 |
| neighbour cutters first cut under every other object (`OTHERS_CUTTER_CASCADE`; 'merge' re-merged) | 0 / −3 (0 / −3) | +43 / −31 (+41 / −30) |

Even exact neighbour polygons gain 87 of about 2100 placement-specific misses on 29_18: what decides those rings is
the receiver side (the pieces it is split into, the merge across mm-level bends) and the neighbour's own cut, not
the cutter outline. Next: the 41 canonical FARM / HUMANTWOSTORY rings (an own cut on two simple models, 894
instances on two tiles, and a third of the cutter area the file did not have).

## December 13 (later) — the always-missed FARM and HumanTwoStory rings

The 41 recorded rings that are missed on every placement of FARM (20) and HumanTwoStory (21) on 29_18 and 29_19
(scratch `canon3.py`, model space, isolated generator). Most are near misses: the same polygon with one corner
1–4 cm off, or one extra or missing split.

**Degenerate source triangles (working, `WMO_SOURCE_MIN_AREA`, `WMO_SOURCE_MIN_WIDTH`).** HumanTwoStory upper
floor (stage-1 ring 62, z 4.26): the file partitions it as {480, 484, 606}, {621, 622, 623, 683} and a polygon that
crosses into the neighbouring ring 63, and leaves out triangle 620, a collision-only sliver (0x08, material 255;
2 × xy area / longest edge 0.0296 yd, 0.052 yd²) that lies in no recorded ring on any placement. The generator's
pre-cut merge took 620 right after 606 and grew one polygon over the whole ring. Of 8555 recorded non-border object
floor rings on 29_18, 29_19, 32_23 and 60_1, one is thinner than 3 cm. Render faces stay floors when thin (the
Fortress keeps 1.5 cm faces 4–9 yd long; HumanTwoStory 13, 14, 477 at 3.2–3.4 cm), so the width rule takes only
collision-only faces; HumanTwoStory 15 (render, 0.0089 yd²) and the Tuskarr huts' small faces (0.001–0.004 yd², all
uncovered) go by area.

| Rule | 29_18 | 46_52 | 60_1 | 32_23 | 29_19 | Gained / lost |
|---|---|---|---|---|---|---|
| collision-only source triangles under 4 cm not floors | 2911 | 6796 | 1019 | 1042 | 427 | +27 / −0 |
| source triangles under 0.01 yd² not floors | 2916 | 6804 | 1019 | 1041 | 424 | +36 / −0 |
| both (now) | 2935 / 6091 | 6804 / 9766 | 1019 / 1062 | 1046 / 1401 | 427 / 800 | +63 / −0 |

Width: the same from 0.04 to 0.07 (0.03: only 620); on every face ('all') 0.036–0.07 gives 32_23 + 29_19 +11 and
29_18 +31 but the Fortress −2, and it drops faces the file keeps. Area: 0.008 nothing, 0.01 and 0.015 the same,
0.02 drops HumanTwoStory 14 (0.0173 yd², kept). Neither filter changes anything as an own cutter
(`WMO_CUTTER_SOURCE_FILTER`). HumanTwoStory always-missed rings 21 → 18; FARM's 20 are unchanged.

**The rest** (open):
- FARM loft (z 15.54, rings 2480, 2481, 2484, 2485 on 1092720): the file's line runs from (−0.6701, 7.3775), where
  hexagon 8's top side (y 7.37747, a 0x20 barrel top 1.09 yd up that splits the floor without removing it) meets the
  loft edge, to hexagon 7's corner (1.5568, 7.4186); the recorded corners lie where hexagon 8's slanted sides cross
  that chord. The generator splits along y = 7.3775 instead, a 4 cm sliver apart.
- FARM porch strip (z 4.1, receiver 1, normal z 0.9915): the file's line is x = −5.931 at z 4.1010 from y 1.399 to
  6.843, a level crossing; the generator's is x = −5.882 (z 4.107). No collision triangle lies at 4.1010, and the
  nearly coplanar cutters 51 and 54 tilt, so a 1 mm plane difference moves the line 8 mm.
- Own-cutter plane at recorded corners on a cutter's 0 / 2 yd line (FARM, HumanTwoStory): least-squares 0.20 /
  0.16 mm median, Newell through vertex 0 0.29, first three corners 0.23, fan triangle 0.18, raw collision triangle
  0.16; none exact (0.2 mm: 45–59%).
- Fanning the re-merged pieces from vertex 0 before each next own cutter (`WMO_FAN_EACH`): 32_23 998, 29_19 414.

## December 13 (evening) — what the misses are made of

The question: the 13% of missed-ring edges on no line the generator builds, and the 17% match rate of rings a
neighbour's cutter touches. Scratch scripts on the 0.1 yd xy grid (area-true); 29_18 unless named.

**Nothing the generator drops is needed.**
- WMO doodads (MODS/MODN/MODD, set 0 and the placement's set, M2 collision): the file's floor continues under 151 of
  188 barrels; no edge on no line lies on a doodad edge or crossing.
- Render-only WMO faces (not in `wmo_collision`; 1015 of FARM's 1847): 0.9% of the no-line edges lie on an
  extension of one, none on an edge or crossing.
- Intermediate geometry (every split result, every merge input and output, 29_19): 2.4% of no-line edges lie on an
  edge that existed at some stage, 2% on a split segment, 2% on a split line's extension; 51% end on a vertex that
  existed, 27% on nothing.
- MOPY 0x40 walkable faces without 0x08 in vanilla-era files: 3 of 177 connected groups are floors in the file
  (HumanTwoStory 4/8 and the Westfall copy's 424, 1083/1087, all nz 0.61).

The no-line edges are placement-specific: of 173 distinct model-space edges on 29_19, 7 recur on 3 or more
placements. 25–30% lie on an edge of a neighbour's recorded floor that the generated neighbour does not have.

**The misses are shapes, not floor.** Missed interior rings fully under generated floor: 29_18 78%, 29_19 81%, 32_23
84%, 46_52 75%. Of these, inside one generated ring (we split less) 32% / 38% / 38% on 29_18 / 29_19 / 32_23, a
union of 2 or 3+ generated rings (we split more) 35% / 28% / 33%, crossing 33% / 34% / 29%. The extra lines in the
unions: on 29_18 54% are stage-2 chords (on no cutter line or extension), 15% own-cut piece edges, 14% own cutter
sides, 13% stage-1 fan diagonals; on 32_23 70% own-cut piece edges. Of the unjoined pairs inside a file ring, 68%
meet at a T-junction (57% made by the cut by others) and most pairs' union is not convex.

Floor present on one side only (no other-side floor within 1.5 yd): we keep 167 yd² the file removed and miss 184
yd² it kept, of 31041 yd² kept; as much again differs only by 5–14 cm in height (planes of differently split
rings). The 184 yd² are lost at the cut by others (151), the final merge (28) and the pre-cut merge (5). Point
prediction on each WMO's own-pipeline floors, removed where another object's floor lies 0.1–2 yd above:

| the other objects' floors | kept, predicted removed | removed, predicted kept |
|---|---|---|
| uncut (the generator's cutters) | 127 yd² | 304 yd² |
| recorded (what is left of them) | 19 | 387 |
| our final floors | 32 | 406 |

What lies over the 387 yd²: another object's floor within ±0.1 yd (149), a neighbour floor 0.1–2 yd up that the
file removed (88), own steep faces within 2 yd (81), nothing (39), a neighbour floor 2–3 yd up (17).

**Coplanar floors: the higher one wins (working, `WMO_OTHERS_CUT_DZ` 0.05).** Where two objects' own-pipeline floors
lie within 0.1 yd of each other, the file keeps the higher at each point (138 yd²; the lower 10 yd²), so pairs of
copies split about evenly. The stage-2 cut's lower bound was `M2_CUT_DZ` (0.1): 0 or 0.001 gain 9 on 29_18 + 29_19,
0.01 gains 11, 0.05 gains 15 (+19 / −4).

**Thin faces do not cut (working, `WMO_CUTTER_MIN_WIDTH` 0.05).** FARM porch strip (z 4.1, under the window sill):
the file's line x = −5.931 is the edge of sill faces 203/210; the generator's x = −5.882 is the edge of render
faces 322/339 (0x20, nz 0.9995, 4.9 cm wide) merged into the same cutter. At (−5.90, 0) under 322/339 the file keeps
the porch on 36 of 43 farms, the generator on none; at −5.96 neither does. Walkable faces thinner than 5 cm
(`_thickness`) are no longer own cutters; they stay floors.

| Rule | 29_18 | 46_52 | 60_1 | 32_23 | 29_19 | Gained / lost |
|---|---|---|---|---|---|---|
| faces under 5 cm not own cutters | 2967 | 6804 | 1019 | 1046 | 430 | +37 / −2 |
| and the cut by others from 0.05 yd (now) | 2981 / 6128 | 6805 / 9764 | 1019 / 1062 | 1046 / 1401 | 431 / 813 | +57 / −6 |

Width 0.05–0.1 the same, 0.03 and 0.04 nothing, 0.15 29_18 2955 / 29_19 429.

**Ruled out here.** T-junction vertices on the stage-2 merge input (`WMO_FINAL_TJUNCTIONS`): only the corners the
cut by others made 29_18 2929 / 29_19 427, every vertex 2760 / 412 (more polygons: the inserted corners block
joins). The window sill's headroom case (the sill under the window head 1.95 yd up, removed by the file on 38 of 43
farms) is the downward-face question already open (no headroom limit separates kept from removed floor).

## December 13 (night) — cut lines extended across the stage-1 polygon

Seen on 29_18 HumanTwoStory 1092736 MSUR 366: the file's line along a neighbour cutter's edge runs on past the cutter;
ours stops at the fan triangle the cutter overlaps. On 29_18, recorded edges on a cutter edge's extension (cutter
0–2.2 yd above): 549 inside that fan triangle (268 not in our output, our final merge rejoins across them), 172
past our stage-1 polygon (104 not in our output), 28 inside the stage-1 polygon outside that triangle (21 not in
our output). Following each such chain of recorded edges to its far end: floor continues past it 341 times, the
file's floor stops there while our uncut floor goes on 198, outer edge 122. Where the end lies on one of our lines,
it is the stage-1 polygon's boundary 265 times and a fan diagonal 47: the split crosses the whole stage-1 polygon.
The reverse count: of the extension splits our cut makes, the file has 835 and lacks 1210 (we keep 990 of those);
even our cutter sides are absent from the file 1276 times of 3151 (the file cut with what was left of the
neighbours).

**Cut the stage-1 polygons (working, `WMO_OTHERS_CUT_POLYGONS='fan'`).** Stage 2 cuts the placed stage-1 polygons
by the other objects; each fan triangle of a changed polygon is then clipped to the polygon's kept pieces with
`_split` along the pieces' edges, in fan order, so the parts keep the triangle's vertex order and crossing points.
The file keeps a fan diagonal from the polygon's vertex 0 (29_19 FARM MSUR 557), so the pieces are not passed whole
(`'pieces'`: 29_18 2978, 29_19 431, −3) nor fanned from their own vertex 0 (`True`: 2964 / 427, −21). Splitting each
fan triangle by every line of the polygon's pieces (not in sequence): 2773 / 413. Of the 29_18 changes, rings whose
nearby stage-2 input has the same floor area (only the lines differ) +30 / −21; where the polygon-level cut removed
differently +18 / −18.

| Rule | 29_18 | 46_52 | 60_1 | 32_23 | 29_19 | Gained / lost |
|---|---|---|---|---|---|---|
| the cut by others on stage-1 polygons, fans clipped (now) | 2990 / 5975 | 6805 / 9763 | 1019 / 1062 | 1046 / 1401 | 431 / 803 | +50 / −41 |

After it: recorded extension edges inside the stage-1 polygon that our output lacks 21 → 14; inside the cut fan
triangle 259, past our stage-1 polygon 102. Not rejoining across cut lines was tried (`WMO_OTHERS_PROTECT`, lost);
the extensions follow the file's own stage-1 polygons, a third of which ours do not match.

## December 13 (late night) — stage-1 misses traced to the pre-cut partition

Isolated per object (no cut by others), 32_23 and 29_19. `floor_misses.py` on 32_23 now: cut corner on a generated
edge only 113, a cut corner never made 85, all cut corners made 53, uncut 52 (33 with an edge on no mesh edge); the
never-made cut corners: on an own cutter edge 51, on its extension 40, made in xy at another height 32.

**Corners of missed rings that are not our vertices, by the last stage where they were one** (32_23 / 29_19): never
made but on one of our output edges 210 / 211, never made and off our output 114 / 178, lost in the stage-2 merge
38 / 48, source vertex only 32 / 11; the own cut and the stage-1 re-merge lose under 40 together. The never-made
corners on our edges are real bends in the file's ring (over 30° for 182 / 199), so the file's boundary leaves our
edge there along a line we lack.

**Own-cut corners never made.** Of the corners on an own cutter's edge or its extension (32_23 + 29_19), almost all
lie in a pre-cut receiver that overlaps the cutter and that our cut does split; 216 are in none of our own-cut pieces.
Replaying `subtract_cut` on that receiver with that cutter alone, with the captured options and each of `faces`,
`min_removed`, `min_width`, `strip` off and all of them off, makes 6 of them. The rest lie where the cutter's line
meets a boundary the file's receiver has and ours does not (32_23 Westfall_HumanTwoStory 1113033 at local
(1.662, −4.948, −0.503): the file's diagonal is a source triangle edge our pre-cut merge joined across, and the wall
cut put the corner on it).

**The file's line at those corners** (32_23, the ring edge leaving our edge at the corner): on the line of a walkable
source triangle edge 117 (102 of them of a floor 0.05–2.1 yd above, the cutter's own partition: 15 distinct
internal edges, 73% of them folds of 5° or more against 26% of all internal walkable edges), none of ours 81.

**Ruled out here** (32_23 + 29_19 against 1046 + 431):
- Own cut along every cutter plane, not only the removed part's faces (`WMO_SUBTRACT_FACES=False`): 1030 / 424.
- Own cutters as the walkable triangles unmerged (`WMO_OWN_CUTTER_TRIS`): 975 / 376.
- The model-space merges' plane tolerance (`PLANE_TOL`, stage 2 kept at 1/6 yd): 0.05 886 / 370, 0.1 940 / 419,
  0.25 925 / 391; 1/6 yd is a sharp optimum.
- Only the own-cutter merge with a tighter plane (`WMO_CUTTER_PLANE_TOL`): 0.1 1040 / 431, 0.05 1034 / 420, 0.02
  1019 / 419.

The stage-1 misses come down to the pre-cut merge partition: which source edges the file's merge keeps, both in the
floors and in the same floors used as cutters above. No rule separates them yet.

## December 13 (pre-cut edge test set)

A test set at the level of single lines, to search merge and cut rules without whole-tile runs. Tool:
`wmo_partition_evidence.py` (source edges and cut lines, below); the search harness was a scratch script that stops
the generator after the pre-cut merge (`pm4gen._PRECUT_HOOK`), 16 s per variant for the 21 WMOs of the five tiles.

**The pre-cut merge alone cannot be scored against the file.** Labelling every internal walkable source edge from all
placements (kept: recorded edges along it; merged: inside a recorded ring; 8200 kept, 1697 merged) and scoring our
pre-cut polygons gives 758 errors (384 kept edges we merge across, 374 the other way). The wrong joins cross the
receiver's edge 0 in 59% of cases against 22% of the right ones, edge 2 14%, edge 1 9%: a triangle joined across
edge 0 or 2 makes a quad whose fan diagonal from vertex 0 is the crossed edge, and stage 2 fans every polygon from
vertex 0. A kept source edge in the file can be that diagonal. Known tile results still rank the same on this score
(base 758; `PLANE_TOL` 0.1 / 0.25 925 / 1527, `WMO_PRECUT_ORDER` 'reverse' 1401, 'zmin' 1082, `WMO_MAT_SPLIT='coll'`
990, `WMO_PRECUT_STRAIGHT='drop'` 986, `WMO_PRECUT_EPS` 1 mm / 0.05 mm 795 / 798, `WMO_SEAM_ADJACENCY` 1191), but it
cannot tell a pre-cut error from a stage-2 one.

New pre-cut rules on it, all worse (flags default off):
- A corner limit below 10 (`WMO_PRECUT_MAX_CORNERS` 5 / 6 / 7 / 8): 1035 / 830 / 795 / 767; 12: 758.
- Another edge walk (`WMO_PRECUT_EDGE_ORDER`, start edge and direction): start at edge 1 1046, edge 2 1245, the last
  edge 1166, reversed from edge 0 1316, reversed from edge 1 1108.
- Receivers in the BSP's order (`WMO_PRECUT_ORDER` 'mobr' the MOBR face list, 'mobn' the leaves depth-first from
  the root; `models.wmo_groups` now reads MOBN and MOBR): 1322 / 1254.

**Against the final output the source-edge partition is nearly right.** Per placement with its neighbours, labelled by
samples on the part of each edge that lies in floor (a mostly cut-away edge still counts), on 32_23 and 29_19: 3348
edges labelled, 88 disagree (60 merged by the file where our pre-cut keeps a boundary, 25 the other way). The 560
missed rings of those tiles are not partition errors along source edges.

**Cut lines.** At every corner of an object's own cutters (isolated), the edge split first in the cut is the one whose
line runs past the corner. File and ours agree on 336 corners and differ on 162; where both extend a line, the
direction agrees on 319 and differs on 15, so the plane order (the cutter's boundary from vertex 0) is right. The
differences are lines only we extend (101 corners, 42 of them at the cutter's vertex 0) and lines only the file extends
(37). In length (32_23 + 29_19): extensions 999 yd in both, 425 yd ours only, 141 yd the file's only. Where only we
extend past the corner, the file has no extension at all on that side in 145 of 173 cases, not one stopped at a
source edge; at 52 of them the file's ring interior covers the spot while our two polygons there do not merge to a
convex one. One case (32_23 Westfall_Barn 1113039): two narrow cutters with collinear right edges; the file split
along that shared line first and the upper cutter's bottom line crosses only the piece to its left, ours crosses the
whole floor. Edges shared by two cutter polygons are not the cause (extensions only ours 86 yd, only the file's 65 yd;
outline edges 132 / 39).

Re-checked on today's pipeline: cutting the fan triangles of the pre-cut polygons (`WMO_FAN_CUT_TRIS`) 874 / 341
against 1046 / 431 on 32_23 / 29_19.

## December 13 (pre-cut edge test set, later) — cut-line extensions

Corners of the own cutters where one output extends a cut line past the corner and the other does not (32_23 + 29_19,
isolated objects, `wmo_partition_evidence.py`): 120 only ours, 59 only the file's.

- **Removal agrees.** Floor under the cutter: removed in both at 88 of the 120 and 37 of the 59, partly in both at
  28 / 21. Two renders (32_23 Westfall_HumanTwoStory 1113033 cutter 120) were removal differences, but they are few.
- **Near-collinear lines from two cutters, 43 of the 120.** The file has a line within 3 cm of ours but not within 4 mm:
  two cutters whose edges are almost collinear (32_23 WetlandsFootbridge01 1113551, cutters 12 and 15 at the two ends of
  the deck, 18 mm apart over 6.4 yd). The file keeps the extension of the earlier cutter in our list. Ours keeps the
  later one, because the re-merge after each cutter (`WMO_REMERGE_EACH`) joins the earlier cutter's pieces again.
  Across these cases the file's line belongs to an earlier cutter 18 times and a later one 7 times.
- **The file extends neither edge, 102 corners.** At 66 of them V is not a corner of the file's floor (40 with V on this
  cutter only, so not the union of two adjacent cutters); at 36 it is, and the file's edge from V runs along a source
  edge line 34 times, elsewhere 26.
- **Split order.** Where both extend, it agrees: 319 corners against 15. A different start vertex per cutter fits no
  pattern (the mismatching cutters show scattered start offsets).

Ruled out (32_23 / 29_19 / 60_1 against 1046 / 431 / 1019):
- No re-merge between cutters (`WMO_REMERGE_EACH=False`, re-checked on today's pipeline): 1035 / 430 / 1018.
- Re-merging after each cutter only the pieces that cutter made (`WMO_REMERGE_SCOPE='new'`): 1043 / 430 / 1019.

No rule found. The differences split into small groups: competing near-collinear lines, and cut-out outlines at
the corner that differ from ours.

## December 14 — the other objects act one at a time; block cut; portals; visual review

**Order of the other objects' cutters in the WMO stage-2 cut** (`WMO_OTHERS_ORDER`, measured on today's code: the old
order against the new one on all five tiles):

| order | 32_23 | 29_18 | 29_19 | 60_1 | 46_52 |
|---|---|---|---|---|---|
| lowest first across all objects (`OTHERS_ORDER='height'`, before) | 1046 | 2990 | 433 | 1019 | 6811 |
| **per object, placement (MODF/MDDF) order, each object's cutters in its own order (`'list'`)** | **1046** | **3023** | **438** | **1019** | **6811** |

29_18 + 29_19 against the old order: placement order +40; reversed +37, objects highest first +38, lowest first +37
(the object order hardly matters); each object's cutters highest first +33 (their own order matters); highest first
across all objects (mean / top / bottom corner) +38 / +37 / +38 but more emitted. What matters is that one object's
cutters act together. M2 floors keep lowest first: highest first loses there (32_23 527 against 530, 29_18 213
against 214), so only the WMO stage 2 uses the new order.

**The block cut** (`WMO_BLOCK_CUT`): the other objects' cutters join the own ones in the model-space stage-1 cut,
with no stage-2 cut. 29_18 / 29_19 against 2990 / 431: own then others 2934 / 426, others first 2915, everything
highest first 2850 (+127 −267; FARMs lose 4–5 each, from their own cutters being reordered), own then others highest
first 2974; with the others in per-object order (against 3023 / 438) 2964 / 431, others first 2940 / 425. The
other objects' cut belongs after the own cut and re-merge, as in stage 2.

**Portals** (`models.wmo_portals` reads MOPV / MOPT / MOPR): the cases marked by hand (29_19 Farm 1092305 msur 569,
29_18 HumanTwoStory 1092736 msur 62 and 4) have no portal near the marked lines; the red outlines there are cutters.
Msur 62 and 4 are removal differences: the file keeps the strip under the other objects' cutters (blue), we remove it.
Msur 569: around the triangular hole our stage-1 polygons 43 and 54 (7 corners each, union not convex) keep source
edge (−0.11, −6.03)–(0.23, 2.2) as a boundary. The file's final polygon joins one fan triangle of each across it, a
stage-2 merge across stage-1 polygons that our order does not make.

**Near misses** (unmatched rings with a generated polygon of the same corner count): 32_23 31 within 6 mm–5 cm in xy,
29_19 49 (+5 with only the height 7–23 mm off), 60_1 1. The corner that is off is a cut corner, moved along one of
the ring's edges (29_19: 62 of 70). Both outputs put it on the same kind of plane: a cutter edge line (33 / 36) or
the clearance plane (24 / 23). At the clearance corners of the own cut the file lies 2.0027–2.0030 yd under the cutter's
fit plane (median), ours 1.9999. The own clearance at 2.002 / 2.003 / 2.005: 1045 / 1043 / 1032 on 32_23 and 443 /
438 / 423 on 29_19 (+4 / −3 / −29 against 1046 / 438): too sharp to adopt. The cutter's fan surface or Newell plane
through vertex 0 as the reference does not tighten the spread (6–18 corners per tile).

## December 14 (later) — floor the other objects' cut removes and the file keeps

Points on a 0.15 yd grid over our stage-1 polygons, per WMO placement with its neighbours (29_18 + 29_19): which of the
points our output lacks the file also lacks (right removals) or keeps (wrong removals), and the first other-object
cutter 0–2.05 yd above each point.

- **Half of it is a height artefact.** Checking our cover within 5 cm, 401 yd² on 29_18 look wrongly removed; within
  30 cm, 185 yd² on both tiles (right removals 11748 yd²). The rest is floor we have, in a ring split differently whose
  plane (the rings are not planar) lies more than 5 cm off the file's there. Four FARMs on 29_18 (1092738, 1092740,
  1092780, 1092791; msur 3072, 3205, 3985, 4135, about 21 yd² each) show it; first read as a merge across a fold, they
  are a 7 cm sliver the cut by others removes at a corner ([evening](#december-14-evening--the-four-farm-folds-the-cascade-with-the-original-floors)).
- **What is left is mostly a cascade.** Of the 185 yd², 122 lie under a cutter whose own floor the file does not have
  at that point, against 658 of the 4550 yd² of right removals with a cutter above. Placement order does not separate them
  (before / after: wrong 76 / 43, right 264 / 110), nor uid order. What lies above the missing cutter floor does,
  partly: wrong removals have a third object's floor above it (69 yd²) or the receiver's (21), right removals mostly
  nothing (255; 74 third object, 39 receiver).
- Re-checked on today's pipeline, the cutters first cut under every other object (`OTHERS_CUTTER_CASCADE`): 29_18 /
  29_19 3028 / 437 against 3023 / 438 with 186 more polygons emitted ('merge' 3026 / 437).

The removal itself is about 98.5% right by area; the remaining floor loss is mostly the partition (merges across folds)
and the cascade above.

## December 14 (evening) — the four FARM "folds"; the cascade with the original floors

**The four FARMs are not folds.** 29_18 Farm 1092738 msur 3072 (and 1092740 / 1092780 / 1092791 alike): our pre-cut
and stage-1 polygon is the file's ring exactly (roof slope, z 9–14 local). The stage-2 cut by other objects removes a
sliver at one corner, about 7 cm thick, under a 0.2 yd wide strip cutter of the neighbouring Farm 1092737 1.34 yd
above (the strip is in the file, msur 2998). The own cut skips removals thinner than 4 cm; the cut by others had no
such limit. `OTHERS_MIN_REMOVED_WIDTH` on 29_18 / 29_19 (against 3023 / 438): 0.04 3031 / 438 (+8 −0), 0.05 3032 /
438, 0.06 3031 / 437, 0.08 3027 / 434, 0.12 3001 / 432; 32_23, 60_1 and 46_52 unchanged at 0.04. Adopted at 0.04, the own
cut's value. The four FARM rings themselves (7 cm) stay missed.

**The cascade with the original floors** (29_18 / 29_19 against 3031 / 438). The other objects' floors that the file
itself lacks above a wrongly removed point are what to explain (122 yd²). Tests:
- A top-to-bottom bake, each WMO cutting with its finished floors, computed on demand
  (`OTHERS_CASCADE_FINAL=True`): 3025 / 435.
- The uncut stage-1 floors still split, the finished floors decide what goes (`'decide'`): 3027 / 434; with the spared
  part still split off (`OTHERS_CASCADE_SPLIT`): 3027 / 437.
- Oracle bound, the file's own floors as the finished floors (diagnosis only): decide 3041 / 442 (+14), decide and
  split 3020 / 439.

Even with the file's own floors the cascade is worth about 14 rings, so it is not where the losses are.

## Forge MSUR 3813 (open)

Receiver 61 (group 0 MOVI 537/538/536) covers the 3.597 yd² target before the cut; own cutters 18 (MOVI 186/187)
and 211 (MOVI 1591) take 0.035 and 0.018 yd² of it. Corners A–E from the raw MOVI 536 corner shared with 3813's
neighbour 3817: A and E are made (E where 211's side crosses 536's boundary; exact 3832 shares it), B, C, D are not
(0.046, 0.250, 0.080 yd off), already at the own cut.

- B lies on the outer MOVI 536/219 edge 1.962 yd under cutter 18's fitted plane; the 2 yd plane meets that edge
  0.046 yd away. Raw facet planes, Newell planes, refitted remnants and float32 round trips all stay 0.044–0.048
  yd off. A clearance of `2 * normal.z²` vertically (the 2 yd step taken along the cutter normal) puts B at 0.004 yd,
  and lifting the cutter-side end by `2 * (1 − normal.z)` puts the line within 0.004 / 0.001 / 0.0004 yd of B, C and
  3812's F; splitting where the line enters the 0.005 yd projected weld band of the MOVI 536/537 seam puts C at
  0.003 yd. D and 3812's G remain; neither ring is recovered.
- Splitting the receiver at raw seams or diagonals, omitting 18 or 211, or the longest-side order: no 3813; omitting
  211 loses 3832.
- Replaying 211 against earlier same-group cutters (single shared vertex with 18): Forge +11 / −1 (loses 3807), no 3813.
