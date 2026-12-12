# WMO floor control placements

Measured on 2026-12-09 against the working-tree WMO generator at `b02e9419` before the cutter-order, tile-border and identical-surface changes. Each recorded MSUR and each prediction can match once. A match requires the same winding and corner count, with every corresponding corner within 0.006 yd in 3D after a cyclic shift. Gained and lost count recorded identities, including replacements at equal total counts.

The five tiles have distinct placement keys within each tile. Only WMO floor classes matching `(cls & 0x14) == 0x10` enter the denominator. The generator uses the existing ADT placements and collision geometry for both runs.

Across 83 placements, 37 recorded rings were gained and two were lost. Emissions rose by nine. Predictions with no one-to-one recorded match fell from 7,522 to 7,496.

Run from the repository with `PM4_DATA` and `WOW_CLIENT_ROOT` set. Save the first run before changing the generator. The second command compares the same PM4 files and placements.

```powershell
python -I Tools/PM4Research/wmo_floor_compare.py 46_52 60_1 32_23 29_18 29_19 --save ../wmo-before.json
python -I Tools/PM4Research/wmo_floor_compare.py 46_52 60_1 32_23 29_18 29_19 --baseline ../wmo-before.json
```

## December 12 — Hut03 2800 and the small fan triangle

This is a collision-only trial outside the generator. The earlier saved integrated
five-tile score is the baseline. The trial reuses the ordinary export for neighboring
objects, the placed walkability screen, the area test and the XYZ scorer.

### Where the extra triangle comes from

On 46_52, placement 1414775, group 1 receiver 385 (MOVI 1126/1127), cuts
356 (854) and 357 (856/857) form the corner near (5.38302, -4.59823, 0.82659).
It is a surviving vertex of the earlier subtraction. Adjacent roof triangles
593/594/595 (3117–3119) then act on the same fragment. The first two overlaps
are too small. The third is accepted. Its surviving pentagon still has the
corner from 357 but lacks the intersection at (5.32792, -4.64856, 0.82102).
The ordinary fan gives three triangles above 0.01 yd². A blanket rule for
small pieces applied to that fan cannot recover the missing vertex.

The trial follows three same-group adjacent cutters around one common source
vertex. Two small rejected overlaps and one accepted overlap must meet there
on the same input piece. The first rejection has two outside pieces. Extend
their shared side through the unchanged survivor of the third cut, without
subtracting either rejected overlap. Start each resulting fan at its unique
new edge intersection. Both fans must have a sub-minimum triangle and a
surviving triangle. No measured coordinate enters the rule.

The common endpoint agrees in XY but differs by 0.000117 yd in height after
interpolation on the nonplanar fragment. The ordinary 3D weld admits it.
Using the plane epsilon for 3D identity misses it. Hut04 receiver 192 has
an apparent roof fan at 35/57/152, but its three overlaps are away from the
shared roof vertex. The trial leaves it alone.

| Triangle | Model area (yd²) | Placed area (yd²) | Placed normal Z | Decision |
|---|---:|---:|---:|---|
| Ear at the old 357 corner | 0.005999 | 0.006111 | 0.69291 | Drop |
| 2800 | 0.023915 | 0.024018 | 0.69408 | Keep |
| Opposite fragment | 0.013708 | 0.013516 | 0.68808 | Keep |
| Opposite ear | 0.001613 | 0.001657 | 0.72531 | Drop |

All four pass walkability. Only the two large ones reach the normal final
merge. The surviving opposite triangle is unmatched. Together these two
outputs replace one unmatched pentagon. Hut03's unmatched count stays at 417.

### What the controls establish

Rotating the two split rings one vertex forward changes the fan diagonals
and misses 2800 with 906 emissions. Turning off the placed area filter for
Hut03 recovers 2800 through another route. The ear and main triangle merge,
then the writer collapses a 0.076175 yd edge under its 0.1 yd minimum.
The resulting triangle agrees within 0.000917 yd. That control loses 2808,
2813 and 2924 and emits 904. The recorded ring cannot distinguish those
two removal stages on its own. The stronger evidence concerns the earlier
split and its fan origin. The unchanged huts and Fortress are regression
controls. Only Hut03 provides a positive example.

### Five-tile trial

The plane-epsilon control reproduced all 83 baseline placement rows. Switching
the 3D endpoint test to WELD changed only Hut03, from 488 to 489 exact and
905 to 906 emitted. Gained 2800. No losses. Hut01, Hut02, Hut04 and Fortress
kept both their matched IDs and emission counts. Both quick verifier runs
exited successfully and their logs were identical.

| Tile | Exact before → trial / recorded | Emitted |
|---|---:|---:|
| 29_18 | 2824 → 2824 / 5734 | 6269 → 6269 |
| 46_52 | 6785 → 6786 / 9189 | 9767 → 9768 |
| 60_1 | 1016 → 1016 / 1048 | 1109 → 1109 |
| 32_23 | 1022 → 1022 / 1349 | 1432 → 1432 |
| 29_19 | 423 → 423 / 766 | 826 → 826 |

```powershell
python -I ../wmo_radial_trial.py 46_52 29_18 60_1 32_23 29_19 --baseline ../subdiv-final.json --save ../ear-weld.json
python -I ../wmo_radial_trial.py verify
python -I Tools/PM4Research/verify.py --quick
```

## December 12 — Retaining intermediate collision subdivisions

The generator now keeps ordered cutter-on-cutter and cutter-on-receiver histories.
The source indices refer to collision triangles before the model merge. Each event
holds the input fragment, candidate removal, outside pieces before re-merge and
the decision. Only proposals within the height interval reach this history. A
rejection on area or width stays distinguishable from a cut continued across a
shared edge. The earlier alternate-outline pass still has its own selection.
The trace covers the original cutter pass and ordinary receiver pass. It omits
speculative replays.

The floor pass builds candidate cells before the placed fan. It accepts a unique
supported partition, installs the cells together and protects their boundaries
through the model and placed merges. The area discrepancy budget is the existing
weld distance times each cell's XY perimeter. This is an experimental geometric
test. Blizzard’s tolerance remains unknown. A changed floor uses an independent
ordinary fan when acting on other placements. This costs a second model pass
when another placement asks for the changed object's cutters.

### Integrated results

The fresh baseline matched the earlier integrated JSON byte for byte. All 83
placement rows used the same recorded files and the one-to-one 0.006 yd XYZ
loop scorer. The quick verifier exited successfully with byte-identical output.
The initial cross-group and connected-fragment run gained 75. Adding the
rim partition changed only Fortress. Unmatched predictions fell by 39.

| Tile | Exact before → after / recorded | Emitted | Gained | Lost |
|---|---:|---:|---:|---:|
| 29_18 | 2759 → 2824 / 5734 | 6234 → 6269 | 65 | 0 |
| 46_52 | 6781 → 6785 / 9189 | 9766 → 9767 | 4 | 0 |
| 60_1 | 1016 → 1016 / 1048 | 1109 → 1109 | 0 | 0 |
| 32_23 | 1022 → 1022 / 1349 | 1432 → 1432 | 0 | 0 |
| 29_19 | 414 → 423 / 766 | 823 → 826 | 9 | 0 |
| Total | 11992 → 12070 / 18086 | 19364 → 19403 | 78 | 0 |

<details>
<summary>Changed placements and hut controls</summary>

| Tile | UID | Model | Exact | Emitted | Gained MSUR | Lost MSUR |
|---|---:|---|---:|---:|---|---|
| 29_18 | 1092719 | FARM | 36 → 38 | 132 → 133 | 2206 2212 | none |
| 29_18 | 1092720 | FARM | 51 → 53 | 103 → 104 | 2477 2493 | none |
| 29_18 | 1092721 | FARM | 54 → 56 | 98 → 99 | 2542 2557 | none |
| 29_18 | 1092723 | FARM | 52 → 54 | 97 → 98 | 2616 2631 | none |
| 29_18 | 1092725 | FARM | 49 → 51 | 106 → 107 | 2688 2703 | none |
| 29_18 | 1092726 | FARM | 56 → 58 | 92 → 93 | 2753 2770 | none |
| 29_18 | 1092734 | FARM | 52 → 54 | 125 → 126 | 2834 2850 | none |
| 29_18 | 1092735 | FARM | 55 → 56 | 109 → 109 | 2915 | none |
| 29_18 | 1092737 | FARM | 49 → 51 | 115 → 116 | 2970 2987 | none |
| 29_18 | 1092738 | FARM | 46 → 48 | 118 → 119 | 3039 3054 | none |
| 29_18 | 1092739 | FARM | 51 → 53 | 102 → 103 | 3105 3121 | none |
| 29_18 | 1092740 | FARM | 45 → 47 | 102 → 103 | 3173 3188 | none |
| 29_18 | 1092741 | FARM | 56 → 58 | 115 → 116 | 3238 3253 | none |
| 29_18 | 1092743 | FARM | 27 → 29 | 141 → 142 | 3312 3317 | none |
| 29_18 | 1092744 | FARM | 42 → 44 | 130 → 131 | 3342 3357 | none |
| 29_18 | 1092757 | FARM | 46 → 48 | 137 → 138 | 2012 2014 | none |
| 29_18 | 1092758 | FARM | 58 → 60 | 110 → 111 | 3495 3512 | none |
| 29_18 | 1092776 | FARM | 42 → 44 | 97 → 98 | 3569 3578 | none |
| 29_18 | 1092759 | FARM | 51 → 52 | 112 → 113 | 3634 | none |
| 29_18 | 1092761 | FARM | 55 → 57 | 95 → 96 | 3686 3703 | none |
| 29_18 | 1092771 | FARM | 51 → 53 | 106 → 107 | 3767 3784 | none |
| 29_18 | 1092772 | FARM | 48 → 50 | 113 → 114 | 3838 3855 | none |
| 29_18 | 1092779 | FARM | 32 → 34 | 115 → 118 | 3904 3916 | none |
| 29_18 | 1092780 | FARM | 45 → 47 | 102 → 103 | 3953 3968 | none |
| 29_18 | 1092782 | FARM | 50 → 52 | 102 → 103 | 4022 4039 | none |
| 29_18 | 1092791 | FARM | 46 → 48 | 110 → 111 | 4103 4118 | none |
| 29_18 | 1092792 | FARM | 52 → 54 | 128 → 129 | 4168 4182 | none |
| 29_18 | 1092793 | FARM | 52 → 54 | 91 → 92 | 4231 4247 | none |
| 29_18 | 1092794 | FARM | 52 → 54 | 92 → 93 | 4306 4322 | none |
| 29_18 | 1092797 | FARM | 53 → 55 | 110 → 111 | 4383 4395 | none |
| 29_18 | 1092799 | FARM | 37 → 39 | 128 → 129 | 4439 4453 | none |
| 29_18 | 1092800 | FARM | 32 → 34 | 82 → 83 | 4493 4501 | none |
| 29_18 | 1092801 | FARM | 24 → 27 | 104 → 106 | 4541 4553 4554 | none |
| 46_52 | 1414776 | ND_TUSKARR_HUT04 | 404 → 404 | 620 → 620 | none | none |
| 46_52 | 1327517 | ND_TUSKARR_HUT01 | 805 → 805 | 1363 → 1363 | none | none |
| 46_52 | 1414774 | ND_TUSKARR_HUT02 | 192 → 192 | 339 → 339 | none | none |
| 46_52 | 1414775 | ND_TUSKARR_HUT03 | 487 → 488 | 905 → 905 | 2786 | none |
| 46_52 | 1327540 | ND_WINTERORC_FORTRESS | 3499 → 3502 | 4501 → 4502 | 4815 4918 5145 | none |
| 29_19 | 1092801 | FARM | 15 → 16 | 53 → 53 | 358 | none |
| 29_19 | 1092288 | FARM | 51 → 53 | 93 → 94 | 385 402 | none |
| 29_19 | 1092294 | FARM | 53 → 55 | 95 → 96 | 457 471 | none |
| 29_19 | 1092802 | FARM | 24 → 26 | 54 → 54 | 527 536 | none |
| 29_19 | 1092305 | FARM | 56 → 58 | 94 → 95 | 568 585 | none |

</details>

### Three collision cases

* **FARM** on 29_18, placement 1092720. Receiver 62 comes from group 1 MOVI
  1339/1340. Group 0 cutter 15 (142) splits cutter 24 (162). Two surviving
  pieces share a side from that earlier cut. The search follows adjacent
  clearance contours through 25 (163) and closes against 47 (group 1,
  304/305/307). Clipping against those half-spaces yields a pentagon and a
  triangle, MSUR 2477/2493. The cap chain has no fixed length. Counting a tiny
  third remnant as a second independent boundary makes this placement ambiguous.
  Both incident pieces must reach the existing minimum area.
* **Hut03** on 46_52, placement 1414775. Receiver 481 comes from group 1
  MOVI 2042–2049. Cuts 341, 519 and 520 partition it before 521 (2460/2461).
  Cutter 521 removes about 0.0292 yd² on one fragment and leaves just 0.0003 yd².
  The adjacent 0.00109 yd² removal fails on its own. Both removed regions and
  both outside pieces share positive-length sides, so the accepted cut continues
  across the old split. This recovers 2786. A point contact cannot trigger it.
* **Fortress** on 46_52, placement 1327540. Group 3 receiver 2909 is MOVI
  18866–18868. Cutter 2747 (14429) leaves a strip between its clearance
  edge and the receiver rim. The rim endpoint near (13.6489, -17.7745)
  survives 2748 (14430) on separate pieces but vanishes in their re-merge.
  After 3227 (19792/14427), adjacent cutter 3229 (19802) clips the original
  rim corner. Its clearance plane meets the first at the same cap endpoint.
  Splitting from there to the retained rim endpoint and original corner
  restores 4815 and 4918 and leaves 5145 on the adjoining piece. This adds
  about 0.0274 yd² of projected area, a discrepancy of 0.004764 yd per unit
  perimeter. Receivers 2156 and 2159 fail the same test at 0.08264 and
  0.08030 yd respectively. Restoring every such corner would overfill floors.

Independent exports agree point for point on all 99 FARM, 1126 Hut03 and
5669 Fortress loops in these three placements. Recorded coordinates enter
only the scoring and diagnostic comparisons.

### Rejected alternatives and remaining cases

The broader same-cutter rule required only contact between removed fragments.
On isolated 46_52 replays with unchanged neighbor fans it gained six and lost
17. The changes below are relative to the pre-subdivision baseline.

| Object | Gained | Lost | Emitted |
|---|---|---|---:|
| Hut01 | 1169, 1212 | 1388, 1560, 1690 | 1363 → 1361 |
| Hut02 | 2456 | 2392, 2414, 2444, 2460, 2491 | 339 → 337 |
| Hut03 | 2786, 2936, 2938 | 2696, 2775, 3035 | 905 → 898 |
| Hut04 | none | 559, 618 | 620 → 621 |
| Fortress | none | 5095, 5499, 5500, 5501 | 4501 → 4491 |

Hut03 2751 (receiver 239) and 2759 (242) already have the required points
after 169 and 29 respectively. The later splits under 170 and 30 still carry
them on outside pieces but the own-cut result loses a corner in both cases.
Check re-merge cleanup before changing clearance. For 2800 (385), the
0.00664 yd² proposal from 593 fails, followed by another rejection at 594
and an accepted cut at 595 (group 1 MOVI 3117–3119). Extending 593's seam
through the surviving piece restores the missing corner but yields a quad.
The extra ear measures 0.0060 yd² in 3D. A rule for partitioning or discarding
this ear needs independent controls. No rejected-only seam is forced here.

### Reproduction

The trace takes a tile and placement UID, followed optionally by receiver
indices. Omit the indices to dump only the changed receivers. It includes the
original source triangles, cutter parents, remnants, candidate fragments and
installed cells. It does not open a recorded PM4.

```powershell
python -I Tools/PM4Research/wmo_subdivision_trace.py 29_18 1092720 --check-export
python -I Tools/PM4Research/wmo_subdivision_trace.py 46_52 1414775 239 242 385 481 --check-export
python -I Tools/PM4Research/wmo_subdivision_trace.py 46_52 1327540 2909 2156 2159 --check-export
python -I Tools/PM4Research/wmo_floor_compare.py 29_18 46_52 60_1 32_23 29_19 --baseline ../subdiv-before.json --save ../subdiv-final.json
python -I Tools/PM4Research/verify.py --quick
```

## December 12 — Where the remaining floor corners go

The integrated generator, including the Hut03 changes, reproduced the saved matched IDs and
emissions on all 83 tile/placement rows. The two adjacent tiles share eight placement UIDs.
The scorer still requires one-to-one, cyclic, same-winding XYZ loops within 0.006 yd.
The separate Hut01 chord trial changes only one row, so it remains a local hypothesis.

The new trace collects intermediate intersections inside `_split`, including rejected cuts,
cutter-on-cutter trials and replays. It also collects the raw triangles, precut receivers,
own-cut survivors, re-merged model polygons, placed fan, final merge input and emitted rings.
The table classifies each missed ring once, using the first applicable column from left to right.
The tests allow any vertex on that placement, including vertices belonging to unrelated faces.
Raw collision vertices and points on a tile border are treated as available in the initial check.

| Tile | Exact / recorded | Missing even with temporary splits | Needs a temporary split point | Earlier vertices lost before final merge | All vertices at final merge input |
|---|---:|---:|---:|---:|---:|
| 29_18 | 2759 / 5734 | 1896 | 377 | 172 | 530 |
| 46_52 | 6781 / 9189 | 1182 | 528 | 187 | 511 |
| 60_1 | 1016 / 1048 | 10 | 6 | 4 | 12 |
| 32_23 | 1022 / 1349 | 120 | 72 | 53 | 82 |
| 29_19 | 414 / 766 | 206 | 42 | 29 | 75 |
| Total | 11992 / 18086 | 3414 | 1025 | 445 | 1210 |

This bounds what a change to the final joins alone could recover. Of 6094 misses, 4884
need at least one additional vertex at final merge input. In 200 cases an entire matching
ring exists at that input and is absent from the output. Only 116 missed rings were exact
at the model re-merge. The columns count availability, not causal attribution. Temporary
points can be on a discarded side and restoring them indiscriminately can add false geometry.

On 46_52, a second trace reproduced the own-cut output vertex for vertex and separated
839 temporary points by their furthest observed survival on the ordinary receiver path.
153 appeared on a surviving piece after a cutter step, 10 on a kept fragment before its
immediate re-merge only, and 167 on rejected candidates only among these snapshots.
The remaining 509 were confined to intermediate plane splits, alternate replays, or other
paths. Of the 528 rings in the temporary column, 71 use only the first kind of temporary
point, 114 only rejected candidates, 308 only the residual category and 35 a mixture.
This argues against fixing all temporary losses by changing immediate re-merge.

**Geometry checks.** For missed recorded rings only, measure directed edge length that
coincides with emitted edges in 3D within 0.006 yd, allowing a chain of shorter subedges.
An opposite directed segment on the same recorded object identifies a shared interval.
On 29_18 the generator covers 48.45% of shared length and 60.91% of remaining boundary
length. On 46_52 it covers 55.70% and 66.41% respectively. Both internal partitions and
exterior outlines differ despite the high sampled area coverage in the earlier audit.

For each placement, deduplicate recorded corners by exact stored XYZ. Of the 2601 distinct
29_18 points absent even from temporary splits, 1675 are on a finite cutter side or
clearance face within tolerance (940 own, 798 other, overlap allowed). On 46_52 the figures
are 908 of 1326 (906 own, 3 other). The top face is excluded because a floor can be its own
cutter. A translated control (+0.037, −0.031, +0.023 yd) gives 210 and 100 incidental hits.
These are proximity tests. A single supported plane leaves the second constraint unknown.

Intersect each cutter volume independently with all intact receiver edges, including every
alternative diagonal of the model rings at the two cut stages. Only 16 of the 2601 unseen
points on 29_18 and 14 of 1326 on 46_52 appear. They supply all previously unseen points
for just 3 and 7 missed rings respectively. These are geometric candidates before any
subtraction decision. The test does not try new merged outlines or combinations of diagonals.
Intersecting pairs of existing cutter planes with the receiver's fitted plane, allowing their
extensions within the receiver where the two cutter boxes each overlap the receiver box,
accounts for 348 and 238 points respectively. Only 17 and 33 fall in both finite volumes.
This second test is approximate on nonplanar receivers and excludes near-parallel planes.
It motivates tracing how earlier cuts supply new sides to later operations.

### FARM — a split inherited through a third roof layer

Cluster the missing points in inverse MODF coordinates at the same 0.006 yd tolerance.
Count distinct placement UIDs so a roof crossing a tile boundary is only one witness.
On 29_18, 614 of 1697 unseen FARM points recur on two or more UIDs, versus 151 of
904 on HUMANTWOSTORY. The two highest-frequency FARM points by incident missed rings
are near (−1.3190, −3.6027, 8.7829) and (−1.2723, −3.4965, 8.7894). They recur on 37
and 36 UIDs across 29_18 and 29_19. These counts include different placement rotations
of one model. They do not establish the same rule across unrelated models.

On 29_18 UID 1092720, MSUR 2477 and 2493 share the second point. The first is also on
2494. Their lower floor is receiver 62 (group 1 MOVI 1339/1340). The common line in XY
follows an edge of cutter 15 (group 0 MOVI 142), shared with 26. The ends of that edge are
about 4.01 and 4.85 yd above the fitted receiver. Direct subtraction at two yards cannot
explain the lower split. But 15 cuts the intervening panel 24 (group 0 MOVI 162) and leaves
two quads sharing a stretch of that line. Panel 24 **does** cut the lower floor. The
stock subtraction uses its original outline here. Merely substituting the trimmed pieces
introduces one clearance intersection but loses the continuation of the seam during
partitioning. The projected floor already exists under these rings.

The scratch rule examines accepted cuts across groups. It looks for a new common side of
two earlier remnants that intersects an active clearance edge. It follows that side into
the lower receiver. In this example the two consecutive sides of 47 (group 1 MOVI
304/305/307) intersect it at the two missing points. The active clearance boundaries of
24 and its edge neighbor 25 (group 0 MOVI 163), and a side of 25, close the pentagon.
The kink between the two 47 sides closes the adjoining triangle. The replay requires a
unique convex pair supported by the surviving floor within the existing weld budget.
It replaces the overlapping pieces and keeps the seams through both merges. No recorded
ring or identifier enters the selector. This tests a particular arrangement of cut faces,
not a complete model of the original subtraction algorithm.

**Counterexamples and controls.**

* Testing the intersection against the split fragments at cutting epsilon rejected the
  fitted-plane construction on FARM. Using the weld distance for containment and excluding
  original perimeter lines admitted it. The two changes were tested together.
* Reusing the new floor partition as a neighbor cutter gained 67 and lost 1114/1115 on
  29_18. Both losses were on UID 1092741. A receiver-only change there gained 3238/3253
  with no losses. Changing just the exports with the old receiver lost 1114/1115 with no
  gains. Switching only neighbor 1092744 reproduced both losses despite its unchanged 99
  exported polygons. Its footprint partition changed. Keeping the stock fanned exports
  also forgoes two incidental gains on this tile. The count alone conceals the swap.
* On 32_23, Westfall FarmB UIDs 1117457 and 1113038 each emitted two extra predictions
  with no new match. The maximum receiver deviation from its fitted plane is 0.02615 yd
  there and 0.00182 yd on FARM. Restricting this planar reconstruction to the existing
  0.005 yd weld budget provides a geometric control for that difference.

The experiment keeps the ordinary export for neighboring objects and changes the
receiver view only. This isolates the two effects. It does not prove that the original
tool stored separate meshes. A different partition or later fan could give the same result.

**Guarded receiver replay.** Across all five tiles this adds 74 matches with zero losses,
38 more predictions and 36 fewer unmatched predictions. The only changed tile/placement
rows were 33 FARM rows on 29_18 and five on 29_19. The guard and stock quick verifier
outputs were byte-identical. The full ID comparison is in `../bake-placements.csv` from
the repository root. The test does not include the separate experimental Hut01 cells.

| Tile | Integrated → trial exact / recorded | Emissions | Gained | Lost |
|---|---:|---:|---:|---:|
| 29_18 | 2759 → 2824 / 5734 | 6234 → 6269 | 65 | 0 |
| 46_52 | 6781 → 6781 / 9189 | 9766 → 9766 | 0 | 0 |
| 60_1 | 1016 → 1016 / 1048 | 1109 → 1109 | 0 | 0 |
| 32_23 | 1022 → 1022 / 1349 | 1432 → 1432 | 0 | 0 |
| 29_19 | 414 → 423 / 766 | 823 → 826 | 9 | 0 |

### Next checks and reproduction

1. Retain the identity of the receiver and the cutter on every new edge, including the
   segment where an earlier split was still shared by two surviving pieces. Test which of
   these lines extend across neighboring receiver fragments before local re-merge. The
   FARM construction predicts a specific pair of cells. A general replacement should
   reproduce the pair by ordinary splits and joins without prescribing the number of sides.
2. On 46_52, start with the 160 Fortress and 111 Hut03 misses in the temporary column.
   On Hut03, 2751/2759 have their temporary corners on retained pieces after a cutter
   step, while 2786/2800 have them on rejected candidates. Compare the next cutter's
   input and the actual discarded regions in each pair.
   The FARM test uses different groups. Earlier audits found that the major roof losses
   on the huts and Fortress are predominantly within a group.
3. Keep neighbor exports as a separate test. On 29_18 only 20 of 614 recurring unseen
   FARM corners are near a neighbor side or clearance face, compared with 382 of 1083
   single-placement points. For HUMANTWOSTORY the counts are 47 of 151 and 350 of 753.
   This diagnostic uses each local cluster mean transformed back to the placement.
   The FARM pair 1092741/1092744 is a regression control for a change to exported fans.

The scratch tools are one directory above the repository. The audit cache contains PM4
observations for diagnosis. The generator trials run directly from collision and placement
inputs. They use the integrated JSON only to compare scores.

```powershell
$tiles = '29_18','29_19','32_23','46_52','60_1'
python -I ../bake_capture.py @tiles
python -I ../bake_life.py @tiles
python -I ../bake_edges.py @tiles
python -I ../bake_planes.py @tiles
python -I ../bake_independent.py @tiles
python -I ../bake_cross.py @tiles
python -I ../bake_survival.py 46_52
python -I ../bake_survival_stats.py
python -I ../bake_total.py
python -I ../bake_report.py @tiles
python -I ../bake_ind_stats.py @tiles
python -I ../bake_families.py
python -I ../bake_repeat_planes.py
python -I ../bake_focus.py FARM 0 1
python -I ../bake_seam.py @tiles
python -I ../bake_neighbor_details.py 29_18 1092741 1114 1115
python -I ../bake_separate.py 29_18 29_19 32_23
python -I ../bake_guard.py @tiles
python -I ../bake_csv.py
python -I ../bake_guard.py verify
python -I Tools/PM4Research/verify.py --quick
```

## Five-tile generator audit

The audit reran the integrated generator on 83 placements and reproduced the exact-match and emission counts
in the integrated baseline at every placement. The separate Forge replay's 6,784/9,189 is 73.83% exact.
The integrated generator scores 6,774/9,189, or 73.72%. These counts measure one-to-one 3D corner loops.

| Tile | Exact / recorded | Emitted | Recorded area covered at 0.03 yd / 0.30 yd | Emitted area covered at 0.30 yd |
|---|---:|---:|---:|---:|
| 29_18 | 2,759 / 5,734 | 6,234 | 97.60% / 99.35% | 99.25% |
| 46_52 | 6,774 / 9,189 | 9,762 | 98.61% / 99.87% | 98.94% |
| 60_1 | 1,016 / 1,048 | 1,109 | 99.65% / 100.00% | 98.18% |
| 32_23 | 1,022 / 1,349 | 1,432 | 99.70% / 99.84% | 98.57% |
| 29_19 | 414 / 766 | 823 | 98.33% / 99.71% | 99.20% |

Area is estimated from deterministic, area-weighted samples of each ring's projected fan triangles. A point is
covered if the other set has a surface at the same XY within the stated vertical tolerance, on the same placement.
The reverse direction tests extra generated floor independently. The area metric does not test the connectivity
of edges or distinguish surfaces closer than the chosen height tolerance. The 60_1 figure rounds to 100.00%.
On 46_52, the 2,415 missed rings alone retain about 99.37% of their projected area at 0.30 yd. Of those rings,
1,878 retain at least 99% of their sampled area and 79 retain under 1%. On 29_18 the respective counts are
2,145 and 107 out of 2,975 misses. The 3813 case is representative of a missed loop with most of its floor present.

### Which stages can account for the difference

| Measure | 29_18 | 46_52 |
|---|---:|---:|
| Exact misses at 0.006 yd | 2,975 | 2,415 |
| Misses with all required corners available at final merge input | 530 | 510 |
| Misses with at least one required corner absent as a vertex at every captured stage | 2,400 | 1,731 |
| Misses with every corner at an emitted vertex or on an emitted edge | 1,256 | 1,351 |
| Exact matches with tolerance relaxed to 0.02 yd | 2,896 | 6,934 |
| Exact matches with tolerance relaxed to 0.10 yd | 3,254 | 7,267 |

Availability checks use 0.006 yd in 3D. A corner appearing anywhere on the same placement is sufficient for
the check, so the final input count is an upper bound on misses solvable by choosing different final joins with
those same vertices. A corner can also appear on an edge after its vertex is dropped. Relaxed checks keep the
same winding, corner count and one-to-one assignment, and serve as diagnostics only.

- **46_52 model-space cut and partition.** The four Tuskarr huts account for 1,107 misses, the Fortress for
  771 and the Forge for 323. Only nine missed loops acquire any new, non-collision, non-border corner for
  the first time between the placed fan and the final merge input. The first loss of 3813 is at the own cut.
  The supported Fortress cell and the Forge 3855 counterexample show why the cutter's earlier coverage and
  the current receiver partition matter. Trace the model-space cut across huts as well as fortress geometry.
- **29_18 shared model geometry and placement-dependent cuts.** FARM and HUMANTWOSTORY account for all
  2,975 misses. There are 1,044 missed rings whose same local-space loop (6 mm tolerance) is also missed in
  every observed placement among loops found on at least two distinct UIDs across 29_18 and 29_19. That is
  consistent with the shared model-space errors traced below. In another measure, 1,320 missed rings have
  at least one required new corner first present after the placed fan. Disabling the other-object cut changes
  29_18 from 2,759 to 2,511 matches (58 gained, 306 lost; 6,234 to 4,753 emissions) and 29_19 from 414 to
  374 (3 gained, 43 lost; 823 to 663 emissions). The exported WMO cutter fans currently skip the placed
  walkability gate. Adding it rejects seven fan triangles on 29_18 and none on 29_19; neither tile changes
  exact IDs or emissions. Investigate cutter outlines and which receiver fragments each neighbor cuts.
- **Model-space merge and vertex lifetime.** Near-straight corners can disappear before subtraction. An
  early join changes the receiver plane and the diagonal later chosen by its fan. DragonIsles_C 693/694 and
  the paired HumanTwoStory traces below demonstrate the failure on original collision vertices. Keeping an
  early vertex is useful only if the relevant seam survives the later joins.

### Beyond WMO rings

The 32_23 component comparison uses the recorded upstream geometry for MSCN, MSLK and MPRL. MSLK finds
4,684 of 4,698 same-tile links, with 5,644 extra candidates. MPRL finds 738 of 1,047 dry edge contacts and
proposes 249 extras. The XYZ MSCN comparison on generated exact WMO rings matches 861 of 1,022 points.
The current M2 comparison from ADT scales matches 502 of 551 reference floors. The earlier refitted-scale
diagnostic in `docs/PM4.md` reached 530, so part of that gap comes from the placement inputs.

On 46_52 the modeled object-cover cells have 0.7956 IoU even though overall terrain-cell agreement is
97.29%. The quadtree is identical when fed the recorded cell types. Improve terrain cover classification
before changing quadtree construction. A faithful PM4 output still requires link selection, contact rules,
MSUR ordering/serialization, and a writer.

```powershell
foreach ($tile in '29_18','46_52','60_1','32_23','29_19') {
    python -I ../pm4_floor_audit.py $tile --save "../pm4-audit-$tile.json"
}
foreach ($tile in '29_18','46_52') {
    python -I ../pm4_floor_audit.py $tile --attribute --save "../pm4-attribute-$tile.json"
}
python -I ../pm4_repeat_audit.py ../wmo-4827-integrated-five.json ../pm4-audit-repeat.json 29_18 29_19
python -I ../pm4_late_cut_audit.py no-late 29_18 29_19 --save ../pm4-audit-no-late.json
python -I ../pm4_late_cut_audit.py walkable-cutter-fans 29_18 29_19 --save ../pm4-audit-walkable-cutter-fans.json
python -I Tools/PM4Research/pm4diff.py 32_23
python -I Tools/PM4Research/pm4diff.py 46_52 --stage mprr
```

## Tuskarr huts and Fortress own-cut coverage

An audit tracked accepted own cuts on the ordinary subtraction path, their input pieces, fitted cutters,
collision provenance, removed regions and surviving pieces. It ranked accepted cuts by projected overlap with missed records
at the same height (0.03 yd sampling tolerance). Among these intersections, all 817 on the four Tuskarr huts
and 449 of 465 on the Fortress use a cutter from the receiver's group. This count includes tiny overlaps and
cases where another surviving polygon still covers some of the removed area. The examples below have larger
losses, and their height differences are measured directly on the intersected footprint.

| Witness | Receiver source group:MOVI | Cutter source group:MOVI | What the original cut removed | Area of original removal under the exposed cutter |
|---|---|---|---|---:|
| Hut01 11 / 144 | 0:45/46 | 0:1187/1188 | 0.701731 yd² after cutters 142 and 143, including 0.275028 yd² in MSUR 1157 | 0.285538 yd² |
| Hut01 26 / 116 | 0:109/110/165/166 | 0:957/958 | 0.701734 yd² after cutters 114 and 115, including 0.344681 yd² in MSUR 1133 | 0.285549 yd² |
| Hut04 67 / 177 | 1:200 | 1:1314/1315 | 0.197932 yd², including 0.197906 yd² in MSUR 590 | 0 yd² |
| Fortress 3946 / 4122 | 9:935/936 | 9:208/209 | 2.02653 yd² on its first cut, including 1.102476 yd² in MSUR 4849 | 0.94690 yd² |
| Fortress 3978 / 4154 | 10:935/936 | 10:208/209 | 1.98997 yd² on its first cut, including 1.080664 yd² in MSUR 4845 | 0.92981 yd² |
| Fortress 3126 / 3289 | 3:21581 | 3:21109/21142 | 1.94452 yd² on its first cut, including 1.173094 yd² in MSUR 4894 | 0.00349 yd² |

The paired Hut01 removals agree with recorded height to within about 0.001 yd. The paired Fortress group 9/10
examples agree within 0.00001 yd. Their original cutters have no earlier same-group trim, but later faces
cover them. In Hut01 those covers include collision-only MOVI 7992/7993 and 7996/7997. The corresponding
faces on its mirrored section are 8157/8158 and 8161/8162. In Fortress groups 9/10, the corresponding covers
include MOVI 632/633 and 638/639. The first removal on planar Fortress receiver 3126 also loses recorded
floor, before any earlier cut could have reshaped it. Cutter 3289 is almost fully covered there by MOVI
21115 and 21116. Hut04 shows the same geometry with earlier covers, MOVI 1084/1085 and 1097/1098.

The replay evaluates cover from all same-group cutters, including those later in source order. It retains
each original cutter's fitted plane and uses exposed outlines where the accepted overlap materially changes
beyond the existing weld budget. Equivalent local overlaps use the original outline. This test extends only
same-group receiver cuts and keeps the integrated partition on its existing receiver. No placement, group
number, MOVI number or MSUR is tested by the generation rule. The narrower variant skips an original cut
only when its exposed overlap is within the weld-area budget of zero, leaving partially exposed cuts intact.

The broad replay restores post-cut area on Hut01 receiver 8, including 0.746003 yd² on MSUR 1130 and
0.387058 yd² on 1162, both from zero. On Fortress receiver 3126, MSUR 4894 goes from 0.061604 to
1.227386 yd². These examples still miss exactly in the placed output. On receiver 3946, the replay restores
MSUR 4849 from 0.369276 to 1.521157 yd², while coverage of 5335 falls from 0.369148 to 0.000233 yd².
It also increases that receiver's surviving piece count from 7 to 15. In the trial, cutter 4124 (group 9
MOVI 212/213) leaves 1.354961 yd² of 5335 immediately after subtraction. Its immediate re-merge drops
two successive vertices 0.000251 yd apart from the same polygon. Each vertex passes the straightness
test against its own neighbors, but together they define a turn. No polygons join in that re-merge.
The dropped bend takes the survivor from 14.881943 to 10.298446 yd² in projection. A replay that lets
one of two near-coincident straight vertices represent the bend retains 14.881920 yd² on the same input.
The original ring-wide test still decides other turns. On the full receiver replay this guard keeps
1.354871 yd² of 5335 after all own cuts and retains 1.521320 yd² of 4849. It recovers 5335 exactly in
the placed output, but loses the previously exact Hut01 MSUR 1470. The net 46_52 match and emission totals
stand at the same levels as in the broad replay. The recorded IDs change (32 gained and 43 lost).

Hut03 receiver 58/cutter 31 is a counterexample to cover as a
general explanation. It removes 0.106785 yd² of MSUR 2853 at the recorded height on its first cut, and
all of the cutter's overlap remains exposed. Fortress receiver 1006/cutter 231 shows the same limitation
on MSUR 6510, with 1.070613 yd² removed and no cover. The replay leaves both cases unchanged.

The broad 46_52 replay gains 31 recorded identities and loses 42. The Fortress retains 4769 and 4827,
and the Forge retains 3855. Fortress receiver 3712 retains all 36 pieces and six protected seams in the
isolated replay, including the geometry carrying the existing 4254 cut.

| Placement | Exact before → broad | Emitted before → broad | Gained | Lost |
|---|---:|---:|---:|---:|
| Hut01 1327517 | 805 → 804 | 1363 → 1420 | 8 | 9 |
| Hut02 1414774 | 192 → 193 | 339 → 342 | 1 | 0 |
| Hut03 1414775 | 483 → 477 | 906 → 941 | 1 | 7 |
| Hut04 1414776 | 404 → 403 | 620 → 642 | 2 | 3 |
| Fortress 1327540 | 3496 → 3494 | 4496 → 4544 | 12 | 14 |
| Forge 1326674 | 757 → 753 | 1109 → 1136 | 3 | 7 |

The fully covered variant gains nine and loses eleven exact identities on 46_52, with emissions falling
from 9,762 to 9,736. The Fortress gains 5107, 6875, 6876 and 7987 and loses 5526 (3,496 → 3,499 exact,
4,496 → 4,484 emitted). The four huts gain none, lose seven, and emit ten fewer polygons in total. The
shared cover rule therefore explains several early removals but does not recover the original partitions
across both models. These variants remain scratch replays.

| Tile | Baseline exact / recorded | Broad exact, gained / lost | Fully covered exact, gained / lost | Baseline → broad → fully covered emissions |
|---|---:|---:|---:|---:|
| 29_18 | 2759 / 5734 | 2759, 0 / 0 | 2759, 0 / 0 | 6234 → 6234 → 6234 |
| 46_52 | 6774 / 9189 | 6763, 31 / 42 | 6772, 9 / 11 | 9762 → 9958 → 9736 |
| 60_1 | 1016 / 1048 | 1018, 2 / 0 | 1016, 0 / 0 | 1109 → 1110 → 1109 |
| 32_23 | 1022 / 1349 | 997, 4 / 29 | 1012, 2 / 12 | 1432 → 1438 → 1427 |
| 29_19 | 414 / 766 | 414, 0 / 0 | 414, 0 / 0 | 823 → 823 → 823 |

The verifier exits 0 on the baseline and all variants. It reports lower 32_23 WMO scores and changes
in the dependent MSCN comparison. The broad variant and the broad variant with the bend guard give the
same verifier output.

```powershell
python -I ../pm4_own_cut_audit.py 46_52 --uid 1327517 1414774 1414775 1414776 --save ../pm4-own-audit-huts.json
python -I ../pm4_own_cut_audit.py 46_52 --uid 1327540 --save ../pm4-own-audit-fortress.json
python -I ../pm4_own_cut_audit.py 46_52 --supports ../pm4-own-audit-huts.json --save ../pm4-own-support-huts.json
python -I ../pm4_own_cut_audit.py 46_52 --supports ../pm4-own-audit-fortress.json --save ../pm4-own-support-fortress.json
python -I ../pm4_partition_replay.py --witness ../pm4-own-audit-huts.json ../pm4-own-audit-fortress.json --save ../pm4-own-partition-witness.json
python -I ../pm4_partition_replay.py --witness ../pm4-own-audit-fortress.json --receiver 3946 --save ../pm4-own-5335-remerge-source.json
python -I ../pm4_partition_replay.py --keep-paired-bend --witness ../pm4-own-audit-fortress.json --receiver 3946 --save ../pm4-own-bends-witness.json
python -I ../pm4_partition_replay.py --keep-paired-bend --tiles 46_52 29_18 60_1 32_23 29_19 --save ../pm4-own-bends-complete-five.json
python -I ../pm4_partition_replay.py --tiles 46_52 29_18 60_1 32_23 29_19 --save ../pm4-own-partition-five.json
python -I ../pm4_partition_replay.py --fully-covered --tiles 46_52 29_18 60_1 32_23 29_19 --save ../pm4-own-covered-five.json
python -I ../pm4_partition_replay.py --summarize ../pm4-own-partition-five.json ../pm4-own-covered-five.json ../pm4-own-bends-complete-five.json --save ../pm4-own-partition-deltas.json
python -I ../pm4_partition_replay.py --verify
python -I ../pm4_partition_replay.py --fully-covered --verify
python -I ../pm4_partition_replay.py --keep-paired-bend --verify
python -I Tools/PM4Research/verify.py --quick
```

### Hut01 1470 and the cleanup fallback

The exposed-cutter replay matches Hut01 MSUR 1470 as emission 239. Its main own-cut piece comes from
receiver 715 (group 0 MOVI 8067/8068). Both replays produce the same four vertices for this piece, then
the same two triangles at the final merge input. Their union is the recorded 0.266003 yd² in projection.

The first local divergence is on neighboring receiver 716 (group 0 MOVI 8069/8070), at its re-merge
after cutter 147 (MOVI 1205). A survivor has two consecutive vertices, across the closing edge,
0.000549 yd apart. The straightness test marks both as straight, leaving two turns. The ordinary cleanup
uses the original quad because a two-corner result is invalid. The first guard marks one of the
pair as a turn, raising the count to three. Cleanup now returns a triangle and discards the other endpoint.
When cutter 148 (MOVI 1206) acts, the changed neighbor partition survives the re-merge and becomes
a five-corner model ring with a new edge along 1470. The model weld aligns the new edge with two
existing corners of 1470. One triangle from the neighbor then shares that full edge in the placed fan.
The final merge absorbs the triangle, producing five output corners and 0.306032 yd². All four recorded
corners are still present. The added corner is local (1.457031, 8.363281, 8.626085).

The revised replay repairs only the final straight-corner cleanup of the surviving rings within an
own-cut re-merge. It takes the original directed merge's output and the full boundary it considered for
cleanup. If that cleanup returned the complete boundary, the rule leaves it intact. If cleanup removed
vertices from a valid ring and would lose a genuine bend defined by a near-coincident pair, it retains
one of that pair. The rule leaves join eligibility and the ordinary fewer-than-three-corner fallback intact.
It uses the original straightness tolerance and collision-derived loop vertices.

On captured input pieces, Hut01 receiver 716 keeps the original three quads with the revised rule.
Fortress receiver 3946 takes the replacement on its valid 6-to-4-corner cleanup. The revised output
has five corners and restores its projected survivor area from 10.298446 to 14.881920 yd². This repair
selects cases by collision-derived loop geometry.

The revised replay matches both MSUR 1470 and MSUR 5335. Relative to the previous guard, Hut01 gains
1470 and loses no recorded IDs (803 → 804 exact, 1419 → 1421 emitted). The Fortress retains all previous
exact IDs, including 5335, with the same emission count. Forge keeps its exact IDs and emission count,
with a change in the vertex-0 statistic. The four other tiles reproduce the previous guard snapshots.
Fortress 4769/4827 and Forge 3855 remain exact. The focused 4254 check returns the same 36 pieces and six
protected seams for receiver 3712.

| Tile | Integrated exact → revised / recorded | Integrated → revised emissions | Gained | Lost |
|---|---:|---:|---:|---:|
| 29_18 | 2759 → 2759 / 5734 | 6234 → 6234 | 0 | 0 |
| 46_52 | 6774 → 6764 / 9189 | 9762 → 9960 | 32 | 42 |
| 60_1 | 1016 → 1018 / 1048 | 1109 → 1110 | 2 | 0 |
| 32_23 | 1022 → 997 / 1349 | 1432 → 1438 | 4 | 29 |
| 29_19 | 414 → 414 / 766 | 823 → 823 | 0 | 0 |

The quick verifier exits 0 with output identical to the previous guard. The adjusted cleanup remains
a scratch replay on top of the exposed-outline experiment.

```powershell
python -I ../pm4_corner_guard_trace.py --uid 1327517 --record 1470 --mode plain --save ../pm4-1470-plain.json
python -I ../pm4_corner_guard_trace.py --uid 1327517 --record 1470 --mode guard --save ../pm4-1470-guard.json
python -I ../pm4_corner_partition.py --tiles 29_18 46_52 60_1 32_23 29_19 --save ../pm4-corner-five.json
python -I ../pm4_corner_partition.py --verify
python -I ../pm4_partition_replay.py --summarize ../pm4-corner-five.json --baseline ../pm4-own-bends-complete-five.json --save ../pm4-corner-deltas-guard.json
```

### Isolating the 5335 partition

The exposed-outline replay proposed four changed cutters on Fortress receiver 3946 (group 9 MOVI
935/936). A diagnostic replay tried all subsets on that receiver, with ordinary joins and the revised
cleanup. The smallest subset reproducing the three-corner loop uses the exposed outlines of 4122,
4124 and 4125. Changing 4123 is unnecessary for the witness. The subset selection below is diagnostic.

| Exposed cutter outlines | Projected area of 5335 covered after the own cut | Exact loop at this stage |
|---|---:|---|
| Integrated | 0.369148 yd² | No |
| 4125 | 1.354652 yd² | No |
| 4122, 4125 | 1.354879 yd² | No |
| 4124, 4125 | 1.354651 yd² | No |
| 4122, 4124, 4125 | 1.354879 yd² | Yes |
| All four | 1.354871 yd² | Yes |

Cutter 4125 (MOVI 214/215) removes 0.985586 yd² of the recorded footprint over three original
removals, which accounts for almost all the footprint deficit. The changed outlines of 4122
(MOVI 208/209) and 4124 (MOVI 212/213) determine the partition of the surviving floor. The smallest
exact subset places all three local corners within 0.001051 yd of the record. The broad replay's
extra changed cutter produces other splits on the receiver. Ordinary cleanup already matches the
local loop with the three diagnostic cutters. With all four changed, it loses the paired bend and
misses the loop unless the repair runs. Forcing the three-cutter subset through the geometry gate
therefore leaves the original receiver selected, because that replay has no material bend loss.
The benchmarked selector uses the material loss in the full proposal as its collision-only trigger.
Forcing just the three diagnostic outlines with ordinary cleanup also matches 5335 after the placed
merge. That Fortress run matches 3,497 records and emits 4,500 polygons. The diagnostic IDs are not
part of the benchmarked selector.

The collision-only rule starts from the integrated own-cut result. It tests exposed outlines as a proposal,
using the same-group coverage and fit planes of the preceding experiment. It accepts a proposed receiver
only when the valid straight-corner cleanup would erase a bend whose recovered projected area exceeds
the existing weld distance times the repaired perimeter. The bend must also survive the remaining own cuts
as a vertex in the proposed receiver. Ordinary joins run before this check, and the original cleanup
fallback remains in force. If the receiver fails the test, the generator retains its original pieces and
cut order. It selects by collision geometry alone.

On the integrated benchmark, the rule changes one placement's snapshot. The Fortress gains 5335, loses
no recorded identities and emits 4,502 polygons instead of 4,496. Hut01 retains 1470 and reproduces its
integrated snapshot, including all 805 exact IDs and 1,363 emissions. Fortress 4769/4827 and Forge 3855
remain exact. Fortress receiver 3712 keeps identical 36 pieces and six protected seams in the focused
4254 check. The four control tiles reproduce the integrated snapshots.

| Tile | Integrated exact → isolated / recorded | Integrated → isolated emissions | Gained | Lost |
|---|---:|---:|---:|---:|
| 29_18 | 2759 → 2759 / 5734 | 6234 → 6234 | 0 | 0 |
| 46_52 | 6774 → 6775 / 9189 | 9762 → 9768 | 1 | 0 |
| 60_1 | 1016 → 1016 / 1048 | 1109 → 1109 | 0 | 0 |
| 32_23 | 1022 → 1022 / 1349 | 1432 → 1432 | 0 | 0 |
| 29_19 | 414 → 414 / 766 | 823 → 823 | 0 | 0 |

The production generator now includes this rule under `WMO_PARTITION_CELLS`. Its five-tile snapshot
matches the isolated replay across all placements. The quick verifier output is byte-identical to the
preceding integrated run. The focused 4254 check removes the same 29.098397 yd² in projection.

```powershell
python -I Tools/PM4Research/wmo_floor_compare.py 29_18 46_52 60_1 32_23 29_19 --baseline ../wmo-4827-integrated-five.json --save ../wmo-material-integrated-five.json
python -I Tools/PM4Research/verify.py --quick
```

The scratch commands below refer to the generator before this rule was integrated.

```powershell
python -I ../pm4_floor_cell_isolate.py --uid 1327540 --receiver 3946 --record 5335 --save ../pm4-5335-subsets-fast.json
python -I ../pm4_supported_floor_bend.py --tiles 29_18 46_52 60_1 32_23 29_19 --save ../pm4-material-five.json
python -I ../pm4_supported_floor_bend.py --verify
python -I ../pm4_partition_replay.py --summarize ../pm4-material-five.json --save ../pm4-material-deltas.json
```

### Exposed cuts on Hut03 2853 and Fortress 6510

Both upper cutters remain exposed over the disputed removals. Hut03 MOVI 4584 removes 0.012495 yd²
elsewhere on cutter 31 and has zero overlap with the disputed region. Fortress cutter 231 is untrimmed.
The recorded upper floors also confirm the exposed geometry. Hut03 MSUR 3138 covers about 2.0585 yd² of the
2.2123 yd² cutter, and Fortress MSUR 6016 covers 46.1823 yd² of the 47.6277 yd² cutter in projection.
These comparisons diagnose the outline and do not enter the generation rule.

| Witness | Receiver source group:MOVI | Exposed cutter source group:MOVI | Cut overlap with target |
|---|---|---|---:|
| Hut03 58 / 31 | 0:693, 4782, 4783, 4786 | 0:378 | 0.106785 yd² |
| Fortress 1006 / 231 | 0:8215/8216 | 0:2064/2065 | 1.070613 yd² |

Both discrepancies start at the first accepted cut. Each removal contacts two adjacent receiver sides,
one along a substantial edge and one for less than 0.007 yd. The contact spans are 3.744048 and 0.006409 yd
on Hut03, and 5.466551 and 0.005015 yd on Fortress. Each upper footprint contributes just one corner
inside the lower outline. Neither ring's centroid is inside the other outline. No original receiver
corner is inside the strict clearance band. On Fortress the receiver corner at the end of the cut is
within the upper footprint but 2.040 yd below its fitted plane. The existing thin-strip rule extends
the cut to that corner. Hut03's cut is inside the clearance band across the removed region.

Omitting cutter 231 for receiver 1006 restores its original quad. That quad passes through the model
re-merge, placed fan, other-object cut and final merge and matches 6510. Omitting cutter 31 on Hut03
restores almost all of 2853's 12.353045 yd² but leaves two emitted rings. After accepted cuts by 46 and
53, cutter 228 (group 0 MOVI 4554) leaves the missing boundary on the extension of a long supported
side. Its first supported side is 0.052538 yd long on the removal, and the next side is 3.549486 yd long.
The ordinary subtraction splits the first side across the receiver before following the longer side.
Processing the longer side first makes the 2853 corner where it meets the lower boundary.

The scratch rule skips the first accepted same-group cut when the disputed removal remains fully exposed,
the overlap meets the two-side and vertex conditions above, and just one of the two receiver contact
spans is shorter than the existing output edge minimum. It also requires the overlap to extend less
far inward than its longer contact runs along the receiver edge. Affected receivers use the longest supported
vertical side first on a later same-group cut only when its first support is shorter than that same
minimum. Height and the area removed still use the existing cut tests. The replay starts with the
integrated partition and retains receivers already changed by it. The geometry rule uses no recorded
coordinates or object and polygon identifiers.

The first version, which did not compare inward depth with contact length, gained Hut03 2853 and
Fortress 6510/7800, but lost Fortress 4831/4832. It also skipped cutter 3824 (group 7 MOVI 329) on
receiver 3768 (group 7 MOVI 1096). That removal reached 1.711731 yd inward from its 1.591602 yd
contact, while Hut03 58/31 reached 0.048687 yd inward along 3.744048 yd and Fortress 1006/231
reached 0.387594 yd along 5.466551 yd. Skipping 3824 changed the later partition even though its
removed region has zero projected overlap with either lost record. At the end of the own cut the
4831 footprint was divided across two pieces. A second counterexample is choosing the longest
support for every later cut. On receiver 58 that changed other splits and still missed 2853.

The final replay recovers 2853 on Hut03, and 6510 and 7800 on the Fortress. Hut03 emits 906 polygons
in both runs. The Fortress emits 4,501 instead of 4,502. Fortress 4831/4832, 5335, 4769/4827 and
Hut01 1470 stay exact. The focused 4254 check returns the same 36 pieces and six protected seams.

| Tile | Integrated exact → replay / recorded | Integrated → replay emissions | Gained | Lost |
|---|---:|---:|---:|---:|
| 29_18 | 2759 → 2759 / 5734 | 6234 → 6234 | 0 | 0 |
| 46_52 | 6775 → 6778 / 9189 | 9768 → 9767 | 3 | 0 |
| 60_1 | 1016 → 1016 / 1048 | 1109 → 1109 | 0 | 0 |
| 32_23 | 1022 → 1022 / 1349 | 1432 → 1432 | 0 | 0 |
| 29_19 | 414 → 414 / 766 | 823 → 823 | 0 | 0 |

The production generator now includes this rule under `WMO_PARTITION_CELLS`. Its five-tile snapshot
matches the scratch replay across all placements. The other 81 placements reproduce their complete
baseline snapshots. The quick verifier exits 0 with byte-identical output to the preceding integrated run.

```powershell
python -I Tools/PM4Research/wmo_floor_compare.py 29_18 46_52 60_1 32_23 29_19 --baseline ../wmo-material-integrated-five.json --save ../wmo-perimeter-integrated-five.json
python -I Tools/PM4Research/verify.py --quick
```

The scratch commands below refer to the generator before this rule was integrated.

```powershell
python -I ../pm4_exposed_cuts.py --uid 1414775 --receiver 58 --cutter 31 --record 2853 --save ../pm4-exposed-2853-base.json
python -I ../pm4_exposed_cuts.py --uid 1414775 --receiver 58 --cutter 31 --record 2853 --omit --save ../pm4-exposed-2853-omit.json
python -I ../pm4_exposed_cuts.py --uid 1327540 --receiver 1006 --cutter 231 --record 6510 --save ../pm4-exposed-6510-base.json
python -I ../pm4_exposed_cuts.py --uid 1327540 --receiver 1006 --cutter 231 --record 6510 --omit --save ../pm4-exposed-6510-omit.json
python -I ../pm4_perimeter_cut_replay.py --uid 1414775 --receiver 58 --cutter 31 --record 2853 --save ../pm4-exposed-2853-short-side.json
python -I ../pm4_perimeter_cut_replay.py --tiles 29_18 46_52 60_1 32_23 29_19 --save ../pm4-perimeter-five.json
python -I ../pm4_perimeter_cut_replay.py --verify
python -I ../pm4_partition_replay.py --summarize ../pm4-perimeter-five.json --baseline ../wmo-material-integrated-five.json --save ../pm4-perimeter-deltas.json
```

### Remaining Hut01 and Hut03 own cuts

The fresh audit keeps the production replay callbacks active. It ranks ordinary own-cut events
by their overlap with missed floor at the recorded height that still has no emitted coverage
within 0.03 yd. Cut area and missing area are in XY. An ordinary removal is counted only where
it overlaps the recorded floor. Summing areas across records is a diagnostic, as adjacent or
overlapping records can refer to the same floor.

**Hut01.** The largest remaining recurring loss by area is a run of partly covered roof cuts.
Receiver 8 (group 0 MOVI 38) has about 0.874 yd² of missing floor from cutter 146 (MOVI 1203/1204),
over MSUR 1130, 1160 and 1302. One accepted removal from that cutter takes 1.585271 yd² in XY
after earlier cuts. Only 0.432985 yd² remains under the exposed cutter after later same-group cover from MOVI
7996/7997, 8067/8068 and 8071/8072.
The mirrored receivers 11/26 lose 0.710669/0.710894 yd² to cutters 144/116 (MOVI 1187/1188 and
957/958). MSUR 1130 has 0.746382 yd² of same-height coverage at the pre-cut stage and none after
the own cut. Omitting cutter 146 on receiver 8 restores 0.406624 yd² through the model re-merge
and about 0.406672 yd² in the finished placement. Cutters 144, 145 and 148 still remove other
parts of that ring. The omission emits 1,362 instead of 1,363 and keeps all 805 exact identities.
The earliest divergence is within the roof-cut sequence, and the exposed outline of one cutter
alone leaves the receiver partition unresolved.

**Hut03.** The largest individual remaining removal is 0.105590 yd² of MSUR 2729 by cutter 34
(group 0 MOVI 408) on receiver 57 (MOVI 642/4781/4778/4779). Its projected contact spans are
3.744017 and 0.006408 yd on two adjacent receiver sides, with only 0.048696 yd of inward depth
from the long side. The entire removal is exposed. It mirrors the integrated correction for 2853,
but happens after earlier cutters 23 and 30. The same geometry test passes on both the original
receiver and the actual piece. Omitting 34 on the witness restores final coverage from 1.541034
to 1.647434 yd² and matches 2729 with no losses.

The later-graze replay extends the existing exposed-corner test when the original receiver and the
current piece both qualify, every removal by the cutter qualifies, and the overlap remains exposed.
It preserves receivers that the integrated partition has already changed. Replaying all five tiles
gains Hut03 2729 alone, keeps 2853, loses zero exact IDs and leaves emissions unchanged. Hut01,
Hut02, Hut04 and the Fortress reproduce all their current exact identities and counts.

**Shared collision rim.** Another recurring loss is where two downward-facing raw collision triangles
share an edge, with one joined to the receiver and one to the upper cutter. Their projected union
covers almost all of the disputed removal. The Hut01 examples are receiver 589/cutter 598 (MOVI
7508 and 7572/7573, connected by 7551/7550) and the opposite receiver 588/cutter 602 (7504 and
7586, connected by 7547/7548). They remove 0.119048 and 0.113678 yd² of MSUR 1553 and 1554,
respectively. Both recorded rings retain a small trim, so simply leaving the raw triangle intact
does not reproduce them. Hut03 receiver 603/cutter 613 (MOVI 3176 and 3207/3217/3208, connected
by 3198/3197) removes 0.077331 yd² of MSUR 3500. Receiver 606/cutter 609 (MOVI 3185 and
3193/3195/3194, connected by 3243/3242) removes 0.061995 yd² of MSUR 3501. Those two recorded
rings agree with the untrimmed collision triangles to within a millimeter.

Skipping all cuts covered by the connected rim is too broad. It loses Hut01 1415, 1555, 1556,
1636, 1637, 1737, 1741 and 1756. On Hut04 it loses 689, 789 and 790. On the Fortress it gains
6657/6658 and loses 12 identities. Restricting the replay to pristine raw triangles still loses
Hut01 1737 and Hut04 789/790, though it gains Hut03 3500/3501. The narrower hypothesis spares
an overlap only if both down-facing triangles are in the same collision group, cover it within
the existing weld area budget, and its maximum vertical gap is below the existing 0.1 yd M2 gap
guard. This uses a height bound on the rim case, with ordinary WMO clearance unchanged elsewhere.
The Hut03 removals for 3500/3501 have maxima of about 0.0806 and 0.0795 yd. Hut04's corresponding
larger receiver 412/cutter 423 has a maximum of 0.1042 yd. The lower and upper collision outlines
fit a single reflected 1.292483× scale transform with a maximum corner error of 0.0000011 yd.
They isolate the distinction made by the absolute height guard. Omitting that one Hut04 cut
independently changes no exact identities or emissions, so the three losses from the broad
Hut04 replay come from other omissions or their interaction. Hut01's two illustrated rim cuts
are roughly 0.16–0.24 yd deep and stay active.

An isolated omission confirms one genuine Hut04 cut. Skipping cutter 162 (group 1 MOVI 1163/1164)
on receiver 53 (MOVI 123) loses MSUR 790 by itself, with no emission-count change. Its removal is
0.579–0.631 yd below the cutter. This is a counterexample to using the downward connector by itself.

The two trials are independent. In each, collision and placement data alone select the geometry
change. The PM4 score is computed afterward. On 46_52, the shallow-rim rule gains 3500 and 3501 on
Hut03 and loses no existing recorded identity. The other nine placements have identical snapshots.

| Placement | Integrated exact / emitted | Later exposed graze exact / emitted | Shallow rim exact / emitted |
|---|---:|---:|---:|
| Hut01 | 805 / 1363 | 805 / 1363 | 805 / 1363 |
| Hut02 | 192 / 339 | 192 / 339 | 192 / 339 |
| Hut03 | 484 / 906 | 485 / 906 | 486 / 905 |
| Hut04 | 404 / 620 | 404 / 620 | 404 / 620 |
| Fortress | 3499 / 4501 | 3499 / 4501 | 3499 / 4501 |

Hut03 is the only changed placement in either five-tile replay. All other 82 placement snapshots
are identical, including emissions and vertex-zero counts. Neither replay loses a recorded ID.

| Tile | Baseline exact / recorded | Later graze exact / emitted | Shallow rim exact / emitted |
|---|---:|---:|---:|
| 29_18 | 2759 / 5734 | 2759 / 6234 | 2759 / 6234 |
| 46_52 | 6778 / 9189 | 6779 / 9767 | 6780 / 9766 |
| 60_1 | 1016 / 1048 | 1016 / 1109 | 1016 / 1109 |
| 32_23 | 1022 / 1349 | 1022 / 1432 | 1022 / 1432 |
| 29_19 | 414 / 766 | 414 / 823 | 414 / 823 |

The baseline and the two replay runs of `verify.py --quick` have byte-identical output.
The following independent replays used the generator before the combined integration.

```powershell
python -I ../pm4_huts_cut_audit.py 46_52 --uid 1327517 1414775 1414774 1414776 1327540 --save ../wmo-huts-shared-audit.json
python -I ../pm4_huts_later_graze.py --tiles 46_52 29_18 60_1 32_23 29_19 --save ../wmo-huts-later-graze-five.json
python -I ../pm4_huts_later_graze.py --verify
python -I ../pm4_huts_rim_replay.py --uid 1327517 1414775 1414774 1414776 1327540 --mode shallow-rim --save ../wmo-huts-rim-shallow-controls.json
python -I ../pm4_huts_rim_replay.py --tiles 46_52 29_18 60_1 32_23 29_19 --mode shallow-rim --save ../wmo-huts-rim-shallow-five.json
python -I ../pm4_huts_rim_replay.py --verify --mode shallow-rim
python -I Tools/PM4Research/verify.py --quick
```

### Combined Hut03 rules

The combined replay ran the shallow-rim check before subtraction, then tested later grazes on
the surviving partition. It gained Hut03 MSUR 2729, 3500 and 3501 with zero lost identities.
Receiver 57 accounts for 2729 and receivers 603 and 606 account for 3500 and 3501.
The other 82 placements kept identical scores, matched IDs, emissions and vertex-zero counts.

In `pm4gen.py` the rim check uses the unextended intersection before strip handling. Expanded
cutters refer back to the original cutter's collision edges and plane. The two downward triangles
must share a full edge, attach to opposite outlines and have disjoint projected interiors.
The implementation requires positive projected coverage even when the weld budget exceeds
the area of the intersection. Cutter exposure still comes from cutter-on-cutter subtraction.
The later replay checks every accepted removal from a cutter against both the receiver and
the surviving fragment, keeping any receiver changed by the bend or first-graze replay.
The broad rim counterexamples above and the unresolved Hut01 roof cuts still apply.

The integrated snapshot matched the combined replay for all 83 placements. Hut03 moved from
484 to 487 exact out of 826 and from 906 to 905 emitted. Quick verification exited successfully
with byte-identical output to the pre-integration run.

| Tile | Exact before → after / recorded | Emitted before → after | Gained MSUR | Lost MSUR |
|---|---:|---:|---|---|
| 29_18 | 2759 → 2759 / 5734 | 6234 → 6234 | none | none |
| 46_52 | 6778 → 6781 / 9189 | 9767 → 9766 | 2729, 3500, 3501 | none |
| 60_1 | 1016 → 1016 / 1048 | 1109 → 1109 | none | none |
| 32_23 | 1022 → 1022 / 1349 | 1432 → 1432 | none | none |
| 29_19 | 414 → 414 / 766 | 823 → 823 | none | none |

```powershell
python -I Tools/PM4Research/wmo_floor_compare.py 29_18 46_52 60_1 32_23 29_19 --baseline ../wmo-huts-shared-before.json --save ../wmo-combined-integrated.json
python -I Tools/PM4Research/verify.py --quick
```

### Hut01 roof panels and clearance intersections

The starting snapshot here includes the combined Hut03 rules. The trace uses model coordinates
and the ordinary accepted cuts, with the integrated replay callbacks retained. Areas are projected
yd². For each principal cutter, the last column intersects the actual removals with its own
surviving pieces. The difference measures how much the original outline overstates visible cover.

| Receiver / group 0 MOVI | Principal cutter / MOVI | Earlier accepted cutters | Removed | Still under exposed pieces |
|---|---|---|---:|---:|
| 8 / 38 | 146 / 1203,1204 | 144,145 | 1.916874 | 0.602325 |
| 11 / 45,46 | 144 / 1187,1188 | 142,143 | 1.193519 | 0.420817 |
| 26 / 109,110,165,166 | 116 / 957,958 | 114,115 | 1.193526 | 0.420843 |

All three target rings lie on receiver 8. Receivers 11 and 26 test the recurring pattern.
On 8, cutter 144 takes 0.091046 of 1130, 145 takes 0.059137, 146 takes 0.010420 and
0.396204 on two fragments, and 148 takes 0.189287. For 1302, 146 takes 0.216993 and
0.248936 and 148 takes 0.059734. For 1160, the main losses are 700 (0.010475) and
715 (0.008993), after small overlaps with 144 and 146. No later merge can recover the
missing corners from existing vertices. The largest nearest-corner errors at final merge
input are 0.7204, 0.1123 and 0.6588 yd for 1130, 1160 and 1302 respectively.

**Exposed outlines.** The first replay selects crossing cutters that trim each other and
share a cover with a cutter left with a short edge. It collapses the latter toward the
original collision corner. On 8 and 11, cutter 705 (7996/7997) trims 700 (7975/7976)
to a pentagon with a 0.08387 yd edge. On 26 the counterparts are 732 and 728. This replay
raises own-cut coverage from 0 to 0.746003 of 0.746382 for 1130, from 0.493125 to
0.505263 of 0.514595 for 1160, and from 0 to 0.425667 of 0.525663 for 1302.
Coverage of 1157 on 11 rises from 0.278463 to 0.935199, and 1133 on 26 goes from
0.385733 to 0.959713. The replay gains no exact IDs and loses 1271 on mirrored
receiver 31 (MOVI 160). Adding the triangle below to this replay gains 1302 but still
loses 1271. Hut01 emissions go from 1363 to 1387 and 1388 respectively.

**Clearance triangle.** On the receiver plane, intersect the two vertical-clearance limits
of adjacent triangular cutters 147 and 148 (1205 and 1206) at their shared edge. Intersect
147's limit with 715's (8067/8068), then 715's with the vertical side shared by 148 and
146. The three predicted corners are within 0.0008, 0.0035 and 0.0035 yd of MSUR 1302.
The first edge extends a clearance line outside the finite 147 footprint. The triangle has
zero projected area inside 147. This supports an intermediate partition hypothesis, and
does not establish that Blizzard extends clearance planes generally.

The stock pieces have no positive-area intersection with this cell. Replacing only overlapping
pieces fails. Restoring the cell on its original receiver and retaining its seams through the
model merge succeeds. The symmetric construction on 31 also emits a triangle, without a
corresponding recorded match. The narrower trial requires the two panels sharing the side
to have already been trimmed by a common cover before both cut and are cut by the crossing
panel. On 8, 705 trims 146 and 148 before 715. On 31, 686 trims 118 and 120 before 732.
This distinction removes the extra prediction. It is supported by one mirrored pair only.

**Remaining edges.** In recorded cyclic order, the 1130 boundary test uses the receiver
side, 706's clearance and side (7999), the 705 side, the shared 146/148 edge, the opposite
146 side and the extended 147 clearance. The 3D corner errors are 0.0009, 0.0008,
0.0148, 0.0008 and 0.0006 yd. The third corner on the 705 side is at local XY
(1.2566, 8.8794) instead of (1.2559, 8.8672). The analogous 1160 construction uses
the simplified 700 edge, the receiver side, 147 clearance, the 146 side and the nearer
715 side. Its errors are 0.0731, 0.0013, 0.0006 and 0.0077 yd. Both fail the 0.006 yd
test before placement. After MODF placement and float32 snapping the corresponding
residuals are 0.0143 yd on 1130 C and 0.0728 and 0.0074 yd on 1160 A and D.
The simple side intersections leave 1130 B–C and 1160 D–A
unexplained. The remaining question is how the crossing panels are clipped or simplified
before the lower receiver is partitioned.

**Five-tile result.** The narrower trial gains 1302 and loses no ID. Hut01 moves from
805 to 806 of 1258 and from 1363 to 1364 emitted. All other 82 placement rows are
identical. Both the replay and direct quick verification passed with byte-identical
output to the combined Hut03 baseline. This remains a scratch experiment.

| Tile | Exact before → trial / recorded | Emitted before → trial |
|---|---:|---:|
| 29_18 | 2759 → 2759 / 5734 | 6234 → 6234 |
| 46_52 | 6781 → 6782 / 9189 | 9766 → 9767 |
| 60_1 | 1016 → 1016 / 1048 | 1109 → 1109 |
| 32_23 | 1022 → 1022 / 1349 | 1432 → 1432 |
| 29_19 | 414 → 414 / 766 | 823 → 823 |

Scratch reruns from the repository root use the combined Hut03 snapshot. The edge probe's
arguments select a diagnostic example. The five-tile generator uses only collision and
placement data. The comparison reads the recorded rings after generation.

```powershell
python -I ../roof_cache.py
python -I ../roof_diag.py
python -I ../roof_edges.py 8 147 148 146 715 705 706 700 1130 1160
python -I ../roof_prior.py 46_52 29_18 60_1 32_23 29_19
python -I ../roof_compare.py
python -I ../roof_prior.py verify
python -I Tools/PM4Research/verify.py --quick
```

### Hut01 edges before the placed fan

The next scratch replay starts from the common earlier cover test for 1302 above. It constructs
two adjacent cells on the original lower triangle (receiver 8, group 0 MOVI 38). All coordinates
below are local XY in yards. Every new point gets its Z from the receiver plane. Letters follow
the recorded loop order for diagnosis only. The rule selects panels by shared collision edges,
accepted cuts, their order and the existence of a single short edge on the trimmed shoulder.

**1130 B–C.** B comes from the intersection of 706's side with its two-yard clearance
on the receiver. C lies on the outer side of 705 (7996/7997). Intersecting that side directly
with the 146/148 seam misses C by 0.0148 yd. Instead, follow the cut of 148 (1206) by
715 (8067/8068). Its removal touches the seam at two points. The end nearer 705 is
(1.8054, 8.7362). Draw a line from the far endpoint (0.1542, 9.1289) of the collision edge
shared by 705 and 706 (7999) to this point. It crosses the side of 705 at (1.255812, 8.866919).
Connecting B (1.083738, 8.634047) to that intersection produces the missing edge.

**1160 D–A.** Find the corner of 715 nearest the vertex where the two cells meet the
receiver boundary. That cutter corner is (1.5226, 9.7291). Draw a line from the new C through it.
Intersect the line with the opposite side of 146 (1203/1204) to get D (1.419542, 9.396092).
For A, use the other endpoint of the 705/706 edge (1.2470, 8.7312) and the near endpoint
of the 715/716 edge (1.1742, 8.5197, with 716 from 8069/8070). Extend their line to the
simplified edge of 700 described above. This gives A (1.599945, 9.757141). The direct
715-side construction previously missed D by 0.0077 and A by 0.0731 yd.

The initial cells overlap by 0.000238 yd². Applying the existing cell replacement to the
quadrilateral after the pentagon clips that overlap to zero and moves 1130 D from
(1.29272, 9.43229) to (1.29268, 9.4317) approximately. The replay keeps the cell boundaries
through both merges. The maximum nearest-vertex 3D errors below are in yards. The pentagon
and quadrilateral are whole matching rings both after the own cut and after the model merge.
The fan then splits them into triangles. Their corners survive to the final merge, which
reconstructs both loops. The shared receiver-side corner moves slightly at the model weld.

| MSUR | Own cut | Model merge | Final merge input | Emitted |
|---|---:|---:|---:|---:|
| 1130 | 0.000930 | 0.003049 | 0.002514 | 0.002514 |
| 1160 | 0.001331 | 0.003049 | 0.002514 | 0.002514 |
| 1302 | 0.003513 | 0.003513 | 0.004087 | 0.004087 |
| 1271 | 0.000888 | 0.000888 | 0 | 0 |

These are fitted hypotheses for the construction of the edges. Several lines through
intermediate collision points pass near C. This witness cannot uniquely identify which line
Blizzard used. The recorded coordinates were used to diagnose the alternatives and score
the output. No recorded vertex, record ID or model identifier enters generation.

**Controls on Hut01.** Both adjacent cells use the same construction. Each can be emitted
independently. Dropping the requirement that the common cover trim both panels before
their crossing, with the mirrored winding normalized, admits the corresponding cells on
receiver 31. Its proposed quadrilateral overlaps 0.101104 yd² of 1271, which then fails.

| Replay on Hut01 | Exact / 1258 | Emitted | Gained from stock | Lost |
|---|---:|---:|---|---|
| Stock | 805 | 1363 | none | none |
| Triangle only | 806 | 1364 | 1302 | none |
| Triangle and pentagon | 807 | 1365 | 1130, 1302 | none |
| Triangle and quadrilateral | 807 | 1362 | 1160, 1302 | none |
| All three with earlier cover | 808 | 1363 | 1130, 1160, 1302 | none |
| All three with any common cover | 807 | 1364 | 1130, 1160, 1302 | 1271 |

**Five-tile trial.** Only Hut01 changed among 83 placements. Relative to the earlier triangle
trial, the replay adds 1130 and 1160, keeps 1302 and 1271, and emits one fewer polygon.
Relative to the integrated generator, all emission counts are unchanged and there are no
lost matches. Quick verification with and without the replay produced byte-identical output.

| Tile | Integrated → trial exact / recorded | Emitted before → after |
|---|---:|---:|
| 29_18 | 2759 → 2759 / 5734 | 6234 → 6234 |
| 46_52 | 6781 → 6784 / 9189 | 9766 → 9766 |
| 60_1 | 1016 → 1016 / 1048 | 1109 → 1109 |
| 32_23 | 1022 → 1022 / 1349 | 1432 → 1432 |
| 29_19 | 414 → 414 / 766 | 823 → 823 |

Scratch reruns from the repository root use the integrated Hut03 snapshot as the baseline.

```powershell
python -I ../roof_chord_trace.py 46_52 1327517 1130 1160 1302 1271
python -I ../roof_chord_controls.py 46_52 1327517
python -I ../roof_chords.py 46_52 29_18 60_1 32_23 29_19
python -I ../roof_compare.py
python -I ../roof_chords.py verify
python -I Tools/PM4Research/verify.py --quick
```

## Local diagnostic replays

The scratch scripts used for the wall and fragment experiments are in the shared workspace, one directory above this repository. These commands start from the repository root.

```powershell
python -I ../scratch_winter_wall.py --include-self --uid 1326674 --limit 2 --omit 1326674 186 114 --omit 1326674 744 334
python -I ../scratch_winter_wall.py --include-self --uid 1327540 --limit 4 --omit 1327540 3712 3800 --omit 1327540 3712 4254
python -I ../scratch_60_1_partition.py --include-self --cross-hinge 0.006 --trace 798 799 693 694
python -I ../scratch_60_1_partition.py --include-self --tile 46_52 --uid 1327540 --cross-hinge 0.006
python -I ../dec9_self_trace.py 1326674
python -I ../dec9_self_trace.py 1414775
python -I ../dec9_recovered_cover.py 1326674
python -I ../dec9_lone_border.py 60_1 --border
```

In the fortress, omitting cutter 3800 on source 3712 removes one prediction. Omitting cutter 4254 on the same source adds three. Both runs preserve the same 3,480 recorded matches. In the Forge, omitting cutter 334 on source 744 costs MSUR 4010 with no change in emitted count. Comparing only totals would miss the difference between these cuts.

The Forge has four quadrilaterals that cut their own surface. Each had already split into two pieces when its own cutter was visited. For source 34 the two removed areas were 19.334 and 3.148 yd², with mean gaps of 0.0325 and 0.0509 yd below its fitted plane. Skipping the identical surface recovers nine MSUR rings, including 3653 and 4203. Hut03 gives an independent check where the array indices differ. Source 623 and cutter 622 have the same five vertices, as do source 631 and cutter 630. Each lost 1.534 yd² before the correction.

On the Forge, 38 old predictions disappear and 49 different predictions take their place. Nine of those 49 match recorded rings exactly. Of the 40 remaining, 31 have recorded floor within 0.04 yd in height at every fan-triangle centroid, one has it at some centroids and eight have it at none. Fifteen of the 31 have no previous prediction at any sampled centroid. That separates restored floor with the wrong partition from the eight cases that still lack evidence of floor at the samples. On Hut03 exactly two predictions change, and both replacements match.

## MSCN points on matched floor rings

These counts hold the final ring matches fixed and compare the old and new graph-point formulas. The 3D tolerances are 0.003 yd for triangles and 0.006 yd for other polygons. The new calculation respects the measured border planes and the parts of each fan that survive the later cut.

| Tile | Matched rings | Points within tolerance before → after | Gained | Lost |
|---|---:|---:|---:|---:|
| 46_52 | 6,703 | 5,914 → 5,921 | 7 | 0 |
| 60_1 | 1,016 | 919 → 935 | 16 | 0 |
| 32_23 | 1,014 | 855 → 855 | 0 | 0 |
| 29_18 | 2,758 | 2,367 → 2,480 | 113 | 0 |
| 29_19 | 414 | 357 → 372 | 15 | 0 |

## Tile 46_52

| Placement | UID | Recorded | Matches before → after | Gained | Lost | Emitted before → after |
|---|---:|---:|---:|---:|---:|---:|
| ND_WINTERORC_TOWER | 1327518 | 503 | 335 → 338 | 3 | 0 | 566 → 565 |
| ND_TUSKARR_HUT04 | 1414776 | 596 | 398 → 399 | 1 | 0 | 623 → 623 |
| ND_TUSKARR_HUT01 | 1327517 | 1,258 | 793 → 791 | 0 | 2 | 1,367 → 1,367 |
| ND_TUSKARR_HUT02 | 1414774 | 311 | 188 → 188 | 0 | 0 | 340 → 340 |
| ND_TUSKARR_HUT03 | 1414775 | 826 | 464 → 466 | 2 | 0 | 912 → 912 |
| ND_IRONDWARF_ROUNDBUILDING | 1326672 | 137 | 113 → 117 | 4 | 0 | 141 → 141 |
| ND_WINTERORC_FORGE | 1326674 | 1,080 | 742 → 751 | 9 | 0 | 1,098 → 1,109 |
| ND_WINTERORC_FORTRESS | 1327540 | 4,267 | 3,476 → 3,480 | 4 | 0 | 4,511 → 4,512 |
| ND_WINTERORC_HOVEL | 1327519 | 205 | 169 → 169 | 0 | 0 | 219 → 219 |
| ND_WINTERORC_STABLES | 1340415 | 6 | 4 → 4 | 0 | 0 | 7 → 7 |
| **Tile total** |  | 9,189 | 6,682 → 6,703 | 23 | 2 | 9,784 → 9,795 |

## Tile 60_1

| Placement | UID | Recorded | Matches before → after | Gained | Lost | Emitted before → after |
|---|---:|---:|---:|---:|---:|---:|
| DRAGONISLES_D | 392057 | 10 | 6 → 6 | 0 | 0 | 8 → 8 |
| DRAGONISLES_C | 392056 | 1,034 | 1,001 → 1,009 | 8 | 0 | 1,099 → 1,098 |
| DRAGONISLES_B | 392431 | 4 | 1 → 1 | 0 | 0 | 3 → 3 |
| **Tile total** |  | 1,048 | 1,008 → 1,016 | 8 | 0 | 1,110 → 1,109 |

## Tile 32_23

| Placement | UID | Recorded | Matches before → after | Gained | Lost | Emitted before → after |
|---|---:|---:|---:|---:|---:|---:|
| BLEACHERSWOOD02 | 4014309 | 0 | 0 → 0 | 0 | 0 | 0 → 0 |
| BLEACHERSWOOD02 | 4014310 | 0 | 0 → 0 | 0 | 0 | 0 → 0 |
| WESTFALL_BARN | 1113039 | 124 | 108 → 108 | 0 | 0 | 129 → 129 |
| WESTFALL_STABLE | 1103922 | 193 | 170 → 172 | 2 | 0 | 202 → 202 |
| WESTFALL_HUMANTWOSTORY | 1113033 | 206 | 166 → 168 | 2 | 0 | 216 → 216 |
| WESTFALL_HUMANTWOSTORY | 1106934 | 202 | 165 → 167 | 2 | 0 | 214 → 213 |
| WESTFALL_HUMAN_FARM | 1113212 | 134 | 100 → 100 | 0 | 0 | 141 → 141 |
| WESTFALL_HUMAN_FARM | 1113040 | 134 | 100 → 100 | 0 | 0 | 141 → 141 |
| WETLANDSFOOTBRIDGE01 | 1113551 | 93 | 42 → 42 | 0 | 0 | 108 → 108 |
| WETLANDSFOOTBRIDGE01 | 1113552 | 93 | 43 → 43 | 0 | 0 | 107 → 107 |
| WESTFALL_HUMAN_FARMB | 1117457 | 85 | 58 → 58 | 0 | 0 | 90 → 90 |
| WESTFALL_HUMAN_FARMB | 1113038 | 85 | 56 → 56 | 0 | 0 | 90 → 90 |
| **Tile total** |  | 1,349 | 1,008 → 1,014 | 6 | 0 | 1,438 → 1,437 |

## Tile 29_18

| Placement | UID | Recorded | Matches before → after | Gained | Lost | Emitted before → after |
|---|---:|---:|---:|---:|---:|---:|
| FARM | 1092719 | 116 | 36 → 36 | 0 | 0 | 132 → 132 |
| FARM | 1092720 | 88 | 51 → 51 | 0 | 0 | 103 → 103 |
| FARM | 1092721 | 85 | 54 → 54 | 0 | 0 | 98 → 98 |
| FARM | 1092723 | 89 | 52 → 52 | 0 | 0 | 97 → 97 |
| FARM | 1092725 | 91 | 49 → 49 | 0 | 0 | 106 → 106 |
| FARM | 1092726 | 82 | 56 → 56 | 0 | 0 | 92 → 92 |
| FARM | 1092734 | 107 | 52 → 52 | 0 | 0 | 125 → 125 |
| FARM | 1092735 | 100 | 55 → 55 | 0 | 0 | 109 → 109 |
| FARM | 1092737 | 100 | 49 → 49 | 0 | 0 | 115 → 115 |
| FARM | 1092738 | 113 | 46 → 46 | 0 | 0 | 118 → 118 |
| FARM | 1092739 | 92 | 51 → 51 | 0 | 0 | 102 → 102 |
| FARM | 1092740 | 92 | 45 → 45 | 0 | 0 | 102 → 102 |
| FARM | 1092741 | 102 | 56 → 56 | 0 | 0 | 115 → 115 |
| FARM | 1092743 | 128 | 27 → 27 | 0 | 0 | 141 → 141 |
| FARM | 1092744 | 117 | 42 → 42 | 0 | 0 | 130 → 130 |
| FARM | 1092755 | 109 | 29 → 29 | 0 | 0 | 119 → 119 |
| FARM | 1092757 | 114 | 46 → 46 | 0 | 0 | 137 → 137 |
| FARM | 1092758 | 99 | 58 → 58 | 0 | 0 | 110 → 110 |
| FARM | 1092776 | 90 | 42 → 42 | 0 | 0 | 97 → 97 |
| FARM | 1092759 | 97 | 51 → 51 | 0 | 0 | 112 → 112 |
| FARM | 1092761 | 82 | 55 → 55 | 0 | 0 | 95 → 95 |
| FARM | 1092771 | 90 | 51 → 51 | 0 | 0 | 106 → 106 |
| FARM | 1092772 | 95 | 48 → 48 | 0 | 0 | 113 → 113 |
| FARM | 1092779 | 111 | 32 → 32 | 0 | 0 | 115 → 115 |
| FARM | 1092780 | 91 | 45 → 45 | 0 | 0 | 102 → 102 |
| FARM | 1092782 | 82 | 50 → 50 | 0 | 0 | 102 → 102 |
| FARM | 1092791 | 104 | 46 → 46 | 0 | 0 | 110 → 110 |
| FARM | 1092792 | 116 | 52 → 52 | 0 | 0 | 128 → 128 |
| FARM | 1092793 | 79 | 52 → 52 | 0 | 0 | 91 → 91 |
| FARM | 1092794 | 81 | 52 → 52 | 0 | 0 | 92 → 92 |
| FARM | 1092797 | 101 | 53 → 53 | 0 | 0 | 110 → 110 |
| FARM | 1092799 | 109 | 37 → 37 | 0 | 0 | 128 → 128 |
| FARM | 1092800 | 75 | 32 → 32 | 0 | 0 | 82 → 82 |
| FARM | 1092801 | 97 | 24 → 24 | 0 | 0 | 104 → 104 |
| FARM | 1092288 | 7 | 5 → 5 | 0 | 0 | 9 → 9 |
| FARM | 1092802 | 49 | 25 → 25 | 0 | 0 | 49 → 49 |
| HUMANTWOSTORY | 1092722 | 225 | 112 → 112 | 0 | 0 | 232 → 232 |
| HUMANTWOSTORY | 1092724 | 239 | 109 → 109 | 0 | 0 | 261 → 261 |
| HUMANTWOSTORY | 1092736 | 261 | 113 → 113 | 0 | 0 | 251 → 251 |
| HUMANTWOSTORY | 1092742 | 242 | 117 → 117 | 0 | 0 | 240 → 240 |
| HUMANTWOSTORY | 1092777 | 204 | 106 → 106 | 0 | 0 | 208 → 208 |
| HUMANTWOSTORY | 1092760 | 203 | 106 → 106 | 0 | 0 | 222 → 222 |
| HUMANTWOSTORY | 1092778 | 198 | 110 → 110 | 0 | 0 | 204 → 204 |
| HUMANTWOSTORY | 1092781 | 217 | 115 → 115 | 0 | 0 | 230 → 230 |
| HUMANTWOSTORY | 1092790 | 224 | 105 → 105 | 0 | 0 | 245 → 245 |
| HUMANTWOSTORY | 1092798 | 214 | 85 → 85 | 0 | 0 | 217 → 217 |
| HUMANTWOSTORY | 1098938 | 72 | 44 → 44 | 0 | 0 | 78 → 78 |
| HUMANTWOSTORY | 1092293 | 55 | 30 → 30 | 0 | 0 | 53 → 53 |
| **Tile total** |  | 5,734 | 2,758 → 2,758 | 0 | 0 | 6,237 → 6,237 |

## Tile 29_19

| Placement | UID | Recorded | Matches before → after | Gained | Lost | Emitted before → after |
|---|---:|---:|---:|---:|---:|---:|
| FARM | 1092797 | 8 | 5 → 5 | 0 | 0 | 8 → 8 |
| FARM | 1092800 | 41 | 18 → 18 | 0 | 0 | 45 → 45 |
| FARM | 1092801 | 50 | 15 → 15 | 0 | 0 | 53 → 53 |
| FARM | 1092288 | 85 | 51 → 51 | 0 | 0 | 93 → 93 |
| FARM | 1092294 | 84 | 53 → 53 | 0 | 0 | 95 → 95 |
| FARM | 1092802 | 50 | 24 → 24 | 0 | 0 | 54 → 54 |
| FARM | 1092305 | 84 | 56 → 56 | 0 | 0 | 94 → 94 |
| HUMANTWOSTORY | 1092798 | 44 | 30 → 30 | 0 | 0 | 49 → 49 |
| HUMANTWOSTORY | 1098938 | 106 | 65 → 65 | 0 | 0 | 118 → 118 |
| HUMANTWOSTORY | 1092293 | 214 | 97 → 97 | 0 | 0 | 214 → 214 |
| **Tile total** |  | 766 | 414 → 414 | 0 | 0 | 823 → 823 |

## 2026-12-10 floor partition and cut traces

The fresh handoff baseline reproduces the [walkability totals](#2026-12-10-walkability-after-fanning) on all five tiles. The trials below change geometry only in a local replay. MSUR numbers are tile-local observations, and MOVI numbers are group-local collision faces. The one-to-one scorer, placed fan walkability check and finished floor check are active in every trial.

### Repeated buildings on 29_18 and 29_19

FARM accounts for 1,774 missed records and 2,190 unmatched predictions on 29_18. HUMANTWOSTORY accounts for the other 1,201 and 1,285. The largest individual miss counts are 148 for 1092736, 130 for 1092724 and 129 for 1092798. The largest unmatched prediction counts are 151 for 1092724, 140 for 1092790 and 137 for 1092736. The full ranking is printed by `handoff_2918.py`.

- **HUMANTWOSTORY 1092736 and 1092293.** Undoing the ADT placements gives 73 matching recorded local loops, with 11 missed at both placements. All six corners of MSUR 4915 and its counterpart 777 lie within 0.001 yd of raw collision vertices. In group 2, MOVI 14 absorbs 53 and drops the corner near local `(6.180127, -4.242476, 4.261222)`. The receiver 14/53/16/15 then absorbs 19 and drops the corner near `(6.180127, -0.244106, 4.261229)`. The own cut leaves the resulting source 25 intact. It becomes stage-1 ring 65, whose placed fan and final output still lack both corners. The other-object cut changes none of the relevant pieces. For the matched control, MSUR 4925/790 comes from group 3 MOVI 517/526/1136. Source 41 passes unchanged through the own cut and re-merge as ring 76, survives as a single placed triangle and matches at emission.
- **FARM 1092743 and 1092294.** There are 26 matching recorded local loops, with 12 missed at both placements. For MSUR 3318/474 the shared receiver comes from group 0 MOVI 237/238. The own roof cutters, MOVI 135–137 and 155, introduce the required cut corner and split the east edge at local y = −0.603714. The two surviving quadrilaterals leave about 0.0044 yd² of the recorded triangle uncovered in XY on both placements. They pass the re-merge intact, become four placed fan triangles and survive the other-object cut unchanged. The final merge emits the two quadrilaterals again. The matched neighbor MSUR 3316/470 comes from MOVI 322/323 with own cutters 133 and 160. Its cut quadrilateral contains all three required corners and fans to the recorded triangle, which survives both the other-object cut and final merge. This puts the first demonstrated partition error for 3318/474 in model space at the own cut. Which stage-1 receiver or cutter partition produces the recorded ring remains open.

Both HUMANTWOSTORY corners are incident to steep collision in group 0. A replay refuses a receiver join in either model-space merge if the join would discard a straight corner within the existing weld distance of a below-walkability face vertex in another group. Both original corners reach the placed fan, but the changed model merge lets MOVI 15/19/173 absorb 77 and drop a third required corner. MSUR 4915/777 still miss. The same previously matched local ring, MSUR 4911/774, is lost at both placements. The rule also fails on 3318/474, where the cut makes all three corners but removes part of the target. On the independent Westfall Stable and Barn it changes no scores. On the distinct Westfall HumanTwoStory model it gains five and loses one, while Westfall Human Farm loses one and emits an extra ring. The receiver partition across the collision seam remains unresolved.

| Tile | Placement UID | Matched before → trial | Emitted before → trial | MSUR gained | MSUR lost |
|---|---:|---:|---:|---|---|
| 29_18 | 1092736 | 113 → 113 | 250 → 251 | 4910 | 4911 |
| 29_19 | 1092293 | 97 → 100 | 214 → 220 | 778, 779, 780, 781 | 774 |
| 29_18 | 1092743 | 27 → 28 | 141 → 143 | 3333 | — |
| 29_19 | 1092294 | 53 → 52 | 95 → 96 | — | 521 |
| 32_23 | 1103922 | 172 → 172 | 202 → 202 | — | — |
| 32_23 | 1113039 | 108 → 108 | 129 → 129 | — | — |
| 32_23 | 1113033 | 168 → 172 | 216 → 221 | 1, 1042, 1043, 1045, 1054 | 1036 |
| 32_23 | 1113212 | 104 → 103 | 140 → 141 | — | 1400 |

```powershell
python -I ../handoff_2918.py --wall-corners --a 29 18 1092736 --b 29 19 1092293 --trace-a 4915 4925 --trace-b 777 790
python -I ../handoff_2918.py --wall-corners --a 29 18 1092743 --b 29 19 1092294 --trace-a 3318 3316 --trace-b 474 470
python -I ../handoff_2918.py --wall-corners --a 32 23 1103922 --b 32 23 1113039
python -I ../handoff_2918.py --wall-corners --a 32 23 1113033 --b 32 23 1113212
```

### DragonIsles_C stage order

Group 2 MOVI 1437 joins 1434/1436/1435 and removes the required corner for MSUR 693/694 before source 913 enters the own cut. That cut leaves the receiver untouched. Refusing only the first join in a diagnostic replay postpones the loss to the model-space re-merge. Refusing both joins preserves the corner in stage-1 rings 968/969 and final merge inputs 899–901. The corner then disappears from the emitted rings. Both replays produce 1,009 matches out of 1,034 and 1,098 emissions, with zero gained or lost identities. The baseline final merge has no vertex to preserve, and restoring one during the model-space merges is insufficient on its own. The collision vertex is already registered at the observed position.

```powershell
python -I ../next_corner.py
python -I ../handoff_dragon_corner.py precut
python -I ../handoff_dragon_corner.py both
```

### Own-floor subtraction on 46_52

The pairwise replays dump the full local XYZ rings of the original merged receiver, its piece immediately before the cut, the cutter, the removal and each survivor. The areas in the table are in yd². A recorded floor at a probe means there is floor at the removed region's XY and within 0.04 yd in height.

| Placement and cut | Receiver MOVI | Cutter MOVI | Immediate receiver and cutter corners | Removed area | Surviving area and recorded floor |
|---|---|---|---:|---:|---|
| Forge 1326674, 186 / 114 | Group 0 1436/1437 | Group 0 797 | 5 / 3 | 5.076228, all 6 probes under 4143 | 9.720181 and 2.694054, under 4144/4145 |
| Forge 1326674, 744 / 334 | Group 1 7288–7290 | Group 0 2475/2476 | 4 / 4 | 10.240386, no floor at 5 probes | 26.311934, MSUR 4010 |
| Fortress 1327540, 3712 / 3800 | Group 7 981/982 | Group 6 1273/1274 | 5 / 4 | 2.156378, all 5 probes under 4769/4827 | 0.479096 and 2.028943, under 4769/4827 |
| Fortress 1327540, 3712 / 4254 | Group 7 981/982 | Group 11 922/923 | 3–6 / 4 | 29.151485 over five removals, no floor at 24 probes | Four pieces, including 3.552258 under 4830 |

For Forge cutter 114 the outline is one collision triangle. Two corners of MSUR 4143 are within 0.0005 yd in XY of one of its sides. Fortress cutter 3800's fitted height agrees with its own raw faces within 0.000025 yd at all five removed probes, and MSUR 4827 has a corner within 0.0006 yd of a projected cutter corner. The projected removals in the four cases lie in both raw source footprints to within 0.000001 yd². At the five Fortress probes under cutter 3800 the recorded receiver agrees with the interpolated pre-subtraction piece to about 0.00001 yd. Its raw faces are 0.0091–0.0114 yd higher. The earliest directly observed disagreement for that pair is accepting removal of the shared-height region. Receiver extent or earlier partition still could change which piece is submitted to the decision. For Forge 4143, the recorded floor sits another 0.0062–0.0094 yd below the interpolated piece, so a different receiver partition remains plausible there as well.

MSUR 4769/4827 cover 2.144767 of the disputed Fortress removal's 2.151683 yd² in projection. The interpolated pre-subtraction receiver agrees with them within 0.000019 yd at the two overlap centroids. Forge 4143 covers 87% of its disputed removal in projection. On the upper surface, all four probes on cutter 114 hit MSUR 4168, which the baseline matches exactly. Five probes on cutter 334 hit 3894/3895, and the baseline matches 3895.

Asking for a raw receiver/cutter pair within the existing clearance range at any inward probe accepts both false cuts and both genuine cuts. On the Fortress, this test suppresses one unrelated pair (3137/3334) and adds one emission. It changes no other scores or emissions in the raw gap tests below. Asking that at least one removal probe agree with a raw receiver triangle within the existing weld distance rejects both false pairs and preserves both genuine cuts. It also loses recorded rings in both placements and on independent Tuskarr huts. The near-exact match to the interpolated receiver on the Fortress is direct evidence against requiring the unmerged source plane.

The raw receiver rule also rejects Forge 61/259 (cutter group 0 MOVI 1906/1907). Its baseline cut removes 1.724872 yd² with no recorded floor at five probes, and the next piece has five probes on MSUR 3832, exact baseline emission 65. The trial loses 3832 with several cuts on source 61 suppressed.

The current Forge emissions 77 and 79 both descend from original receiver 61 (group 0 MOVI 537/538/536), which covers 3.596118 of the target's 3.596734 yd² in projection. Own cutter 18 (group 0 MOVI 186/187) first splits receiver 61. One branch becomes emission 79 through stage-1 ring 85. Cutter 211 (group 0 MOVI 1591) splits the other branch, which gives emission 77 through ring 83 and straddling emission 76. The first two removed regions overlap the target by 0.035138 and 0.017765 yd² in projection. Emissions 77 and 79 share just one vertex at stored `(28140.255859, 24836.617188, 11.537013)`, and their overlap with MSUR 3813 totals 3.371317 yd². Emission 76 covers another 0.17134 yd² inside the target. The remaining 0.054077 yd² is close to the total already removed by the two own cuts. These survivors cannot reconstruct the target in another final merge.

| Placement | Trial | Matched before → trial | Emitted before → trial | MSUR gained | MSUR lost |
|---|---|---:|---:|---|---|
| Forge 1326674 | Omit 186 / 114 | 757 → 757 | 1,109 → 1,109 | — | — |
| Forge 1326674 | Omit 744 / 334 | 757 → 756 | 1,109 → 1,109 | — | 4010 |
| Fortress 1327540 | Omit 3712 / 3800 | 3,492 → 3,492 | 4,503 → 4,502 | — | — |
| Fortress 1327540 | Omit 3712 / 4254 | 3,492 → 3,492 | 4,503 → 4,506 | — | — |
| Forge 1326674 | Raw gap | 757 → 757 | 1,109 → 1,109 | — | — |
| Fortress 1327540 | Raw gap | 3,492 → 3,492 | 4,503 → 4,504 | — | — |
| Forge 1326674 | Raw receiver | 757 → 740 | 1,109 → 1,069 | 4072 | 3653, 3654, 3657, 3665, 3678, 3689, 3728, 3738, 3802, 3804, 3832, 3995, 4001, 4006, 4028, 4070, 4085, 4203 |
| Fortress 1327540 | Raw receiver | 3,492 → 3,466 | 4,503 → 4,427 | 5567 | 4869, 4870, 4954, 5008, 5209, 5255, 5258, 5357, 5430, 5432, 5433, 5480, 5487, 5523, 5527, 5528, 5609, 5767, 5768, 5788, 5790, 5807, 5855, 5859, 6852, 7805, 7806 |
| Westfall Barn 1113039 | Raw gap or raw receiver | 108 → 108 | 129 → 129 | — | — |
| Westfall FarmB 1113038 | Raw gap | 56 → 56 | 90 → 90 | — | — |
| Westfall FarmB 1113038 | Raw receiver | 56 → 56 | 90 → 89 | — | — |
| Tuskarr Hut03 1414775 | Raw gap | 483 → 483 | 906 → 906 | — | — |
| Tuskarr Hut01 1327517 | Raw receiver | 805 → 776 | 1,363 → 1,338 | 2273 | 1150, 1175, 1250, 1336, 1337, 1338, 1344, 1351, 1369, 1391, 1424, 1430, 1472, 1473, 1486, 1487, 1489, 1551, 1552, 1599, 1620, 1622, 1624, 1673, 1703, 1714, 1746, 1747, 2157, 2275 |
| Tuskarr Hut03 1414775 | Raw receiver | 483 → 460 | 906 → 905 | 3072, 3375 | 2727, 2728, 2780, 2792, 2793, 2809, 2814, 2815, 2850, 2852, 2860, 2866, 2880, 2921, 2949, 2980, 3009, 3010, 3058, 3060, 3111, 3112, 3122, 3150, 3465 |

```powershell
python -I ../handoff_4652.py --omit --output ../handoff_4652_trace.json
python -I ../handoff_4652.py --source --output ../handoff_4652_source.json
python -I ../handoff_4652.py --receiver --output ../handoff_4652_receiver.json
python -I ../handoff_4652.py --tile 32_23 --uid 1113039 --uid 1113038 --source --output ../handoff_4652_westfall.json
python -I ../handoff_4652.py --tile 46_52 --uid 1414775 --source --output ../handoff_4652_tuskarr.json
python -I ../handoff_4652.py --tile 32_23 --uid 1113039 --uid 1113038 --receiver --output ../handoff_4652_westfall_receiver.json
python -I ../handoff_4652.py --tile 46_52 --uid 1414775 --uid 1327517 --receiver --output ../handoff_4652_tuskarr_receiver.json
```

### Five-tile rerun

The two benchmark snapshots are byte-identical across all 83 placements. Both proposed rules remain diagnostic replays. The comparison log gives before and after counts and zero identities gained and lost for every placement.

`verify.py --quick` exits successfully. It reports 1,022/1,349 WMO and 530/551 M2 floor matches on 32_23, 214/232 reference M2 matches on 29_18 and 82/82 on 29_19. Its terrain and contact checks report 394,293/394,405 cells at the expected quadrant slope class, 2,530/2,575 dry contact positions following the expected leaf rule and 1,091/1,788 measured interior contacts within 0.01 yd of the ADT surface.

| Tile | Exact / recorded | Emitted before → after | MSUR gained | MSUR lost |
|---|---:|---:|---:|---:|
| 29_18 | 2,759 / 5,734 | 6,234 → 6,234 | 0 | 0 |
| 46_52 | 6,770 / 9,189 | 9,769 → 9,769 | 0 | 0 |
| 60_1 | 1,016 / 1,048 | 1,109 → 1,109 | 0 | 0 |
| 32_23 | 1,022 / 1,349 | 1,432 → 1,432 | 0 | 0 |
| 29_19 | 414 / 766 | 823 → 823 | 0 | 0 |

```powershell
python -I Tools/PM4Research/wmo_floor_compare.py 29_18 46_52 60_1 32_23 29_19 --save ../wmo-handoff-before.json
python -I Tools/PM4Research/wmo_floor_compare.py 29_18 46_52 60_1 32_23 29_19 --baseline ../wmo-handoff-before.json --save ../wmo-handoff-after.json
python -I Tools/PM4Research/verify.py --quick
```

## Fortress receiver 3712 before cutter 3800

Receiver 3712 starts as the 407.017931 yd² group 7 quad formed from MOVI 981/982. Ten group 6 cutters make 13 successful subtractions before cutter 3800 reaches it. The cut history below follows the direct ancestor of the 4.664418 yd² piece submitted to 3800. The sibling branches are in `wmo-3712-trace.json`.

| Cutter | Group 6 MOVI | Immediate receiver area | Removed area | Surviving branch area |
|---:|---|---:|---:|---:|
| 3624 | 12 | 407.017931 | 1.425578 | 41.223293 |
| 3634 | 52/53 | 41.223293 | 0.251986 | 32.874074 |
| 3798 | 1263/1264 | 32.874074 | 1.171436 | 5.525177 |
| 3799 | 1271 | 5.525177 | 0.245214 | 4.664418 |
| 3800 | 1273/1274 | 4.664418 | 2.156378 | 0.479096 and 2.028943 |

The other earlier cutters are 3627 (MOVI 22), 3628 (26), 3637 (66/67), 3653 (133), 3795 (1246) and 3796 (1248/1249). Cutter 3795 establishes one observed edge of MSUR 4827. Before cutter 3800 acts, 3798 removes 0.210970 yd² inside 4769 and 3799 removes 0.218347 yd² inside 4827 in projection. The removed pieces agree with the recorded heights within 0.000032 yd at the respective overlap centroids. Cutter 3653 also clips 0.003810 yd² from 4827. Cutter 3799's other 0.122637 yd² removal has no recorded floor at four probes. One edge of 4827 follows the extension of a side of 3799 to within 0.001 yd in XY.

The cutter replay first trims each cutter under earlier cutters in its own group using the existing own-cut tests. When it cuts a receiver in another group it uses the remaining outlines and the original fitted plane. Same-group receivers still use the original outlines. The earlier group 6 cutter 3638 (MOVI 68/69) overlaps 2.076736 of cutter 3800's 2.151683 yd² footprint in XY. Cutter 3650 (MOVI 112/113) overlaps a further 0.066867 yd². After trimming, cutter 3800 has just 0.008081 yd² of projected area and takes nothing from receiver 3712. Cutter 4254 still makes five removals, totaling 29.151473 yd² against 29.151485 yd² at baseline.

The table measures coverage by the pieces from 3712 immediately after the own cut. All entries use projected area in yd². The recorded rings are used for measurement.

| Replay | MSUR 4769, of 2.099666 | MSUR 4827, of 9.239262 |
|---|---:|---:|
| Baseline | 0.477262 | 8.283470 |
| Omit 3800 | 1.888696 | 9.016803 |
| Omit 3799 and 3800 | 1.888696 | 9.235150 |
| Trim the cutters using earlier same-group floors | 2.099658 | 9.225225 |

The trimmed cutters leave one quad covering almost all of 4769. Its edges follow cutter 3798 and the cover boundary from 3638. Extending an intact original side of the partly covered cutter 3799 across that quad separates a model-space triangle within 0.001 yd of all three corners of 4769. The original source interval of the side survives in the trimmed cutter. The seam replay uses that geometric criterion and keeps both sides of the split. The ordinary model re-merge immediately reunites the pieces and discards two required corners. Blocking joins across the new seams lets 4769 pass the model re-merge, placed fan and final merge. This gains one exact Fortress ring.

MSUR 4827 still misses. The remaining loss of projected coverage comes chiefly from 0.010133 yd² removed by the trimmed cutter 3799 and 0.003810 yd² removed by 3653. Its far corner has floor at the expected height within 0.000060 yd, inside a piece and 0.755 yd from its nearest post-cut vertex. Extending the 3653 clearance plane to the 3799 side creates a nearby vertex 0.007161 yd from that corner, just outside the 0.006 yd scorer. It supplies neither of the other unresolved corners. The edge from the corner near cutter 3798 to the side of 3795 aligns with no local raw collision edge or clearance line in the trace. The remaining receiver partition and the source of that edge are open.

On the Forge, all three trial variants keep the exact 4010 comparison ring, lose 3855 and leave 3813 and 4143 unmatched. Trimming alone, or also splitting the seams before the ordinary re-merge, sends the Forge from 757/1,109 matched/emitted to 756/1,115. Protection through both merges gives 756/1,117. On the Fortress, the two unprotected variants give 3,492/4,495 against 3,492/4,503 at baseline. Protection gives 3,493/4,497 with MSUR 4769 gained and no loss. The production generator retains its original behavior.

| Tile | Exact / recorded with protected seams | Emitted before → trial | MSUR gained | MSUR lost |
|---|---:|---:|---|---|
| 29_18 | 2,759 / 5,734 | 6,234 → 6,270 | — | — |
| 46_52 | 6,770 / 9,189 | 9,769 → 9,771 | Fortress 4769 | Forge 3855 |
| 60_1 | 1,016 / 1,048 | 1,109 → 1,109 | — | — |
| 32_23 | 1,022 / 1,349 | 1,432 → 1,432 | — | — |
| 29_19 | 414 / 766 | 823 → 828 | — | — |

```powershell
python -I ../handoff_3712.py --trace ../wmo-3712-trace.json
python -I ../handoff_3712.py --capture ../wmo-3712-collision.json
python -I ../handoff_3712.py --isolate ../wmo-3712-collision.json ../wmo-3712-trace.json ../wmo-3712-isolated.json
python -I ../handoff_3712.py --edges ../wmo-3712-isolated.json ../wmo-3712-trace.json
python -I ../handoff_3712.py --shadow ../wmo-3712-shadow-five.json --tiles 29_18 46_52 60_1 32_23 29_19 --baseline ../wmo-handoff-before.json
python -I ../handoff_3712.py --shadow ../wmo-3712-seams-five.json --keep-seams --tiles 29_18 46_52 60_1 32_23 29_19 --baseline ../wmo-handoff-before.json
python -I ../handoff_3712.py --shadow ../wmo-3712-protected-five.json --protect-seams --tiles 29_18 46_52 60_1 32_23 29_19 --baseline ../wmo-handoff-before.json
python -I ../handoff_3712.py --shadow ../wmo-3712-protected-winter.json --protect-seams --track-winter
```

## Fortress 4827 and Forge 3855

**Fortress MSUR 4827.** Its previously unexplained edge joins local `(243.103471, -308.189836, 94.816434)` to `(244.006340, -306.932636, 94.903783)`. It lies 0.000425 and 0.000209 yd from the short diagonal of cutter 3799 after the group 6 cover trims it from a triangle to a quad. The diagonal joins its original vertex 1 to new clip vertex 3 and extends to the side of cutter 3795. The same end corner occurs on neighboring MSUR 4826. The edge has no exact neighbor link, but samples across it find 4826 at the same floor height. The ring is more than 31 yd from the tile boundary and no other placement supplies collision triangles in its footprint and clearance band. The raw collision edges, untrimmed cutter outlines and traced baseline fan edges do not supply that diagonal.

The other three sides are the intact side of 3799, a side of 3795 supported by its removal, and the 3653 clearance plane displaced along its unit normal by the existing 0.005 yd weld distance. The four intersections fall within 0.000984 yd of the recorded vertices when lifted onto the receiver's cut faces. The unshifted clearance plane leaves two corners more than 0.006 yd off. Cutting with the two triangles of the trimmed 3799 quad alone still misses 4827.

**Forge MSUR 3855.** Source 113 is group 0 MOVI 796. Cutter 687 (group 1 MOVI 6786) produces the same two pieces in both runs. The first divergence is cutter 753 (group 1 MOVI 7345). Earlier cutters 620 and 622 (group 1 MOVI 6423 and 6426/6429) trim its outline. Cutter 620 supplies a new side that reaches the overlap on receiver 113. Removed area changes from 0.415802 to 0.415787 yd², with the original removed corners at most 0.004511 yd from the trimmed vertices. The new side nevertheless extends through the kept floor and splits the baseline survivor of 7.309815 yd² into pieces of 4.953267 and 2.356563 yd². After fanning and re-merging, the area lies in three emissions instead of the exact 3855 ring. On a receiver piece where one trimmed overlap contains the original overlap to within the existing weld budget, the replay uses the original cutter's support planes. That restores 3855 and keeps the separate genuine-cut control 4010.

**Collision-only replay.** For each receiver, the test looks for a used triangle cutter trimmed to a quad. It extends the shorter diagonal from its original endpoint, pairs the intact side at that endpoint with a side of an earlier partially trimmed cutter, and closes the cell against a still earlier supported clearance side from the same group. The cell must be convex and walkable, with each corner supported by the receiver and its projected coverage deficit within the weld distance times its perimeter. The replay inserts the cell only when this produces a single candidate on that receiver. Cutter and placement IDs are reported after selection. The rule selects cutters 3799, 3795 and 3653 on receiver 3712 without a placement filter. Protecting the resulting cell sides through the merges recovers 4827 and retains 4769. The 4254 removal occupies the same 29.098397 yd² in projection as baseline, although the cut now returns six removed fragments instead of five. Its 3D area is 29.151485 yd² in both runs, and the new cell has zero projected overlap with that cutter.

The narrower replay (`--cell-only`) evaluates the same geometric proposals. It uses the original own-cut pieces whenever a receiver has no unique cell. This separates the measured cell partition from the wider changes to cutter outlines.

The broad five-tile replay gains Fortress MSUR 4768, 4769, 4826 and 4827 and loses no recorded IDs. It emits seven fewer pieces on the Fortress and seven more on the Forge. It also emits 36 more on 29_18 and five more on 29_19 without changing the recorded matches on either tile. Forge 3855 is a recovery relative to the preceding protected-seam replay and an existing match in the original baseline.

The narrower replay selects one cell across all 83 placements. It gains the same four Fortress records and emits 4,496 on that placement, down from 4,503. The Forge keeps every originally matched ID and all 1,109 emissions, and no other placement changes its matched IDs or emission count. Relative to the preceding protected-seam replay, the narrower run gains 4768, 4826 and 4827 on the Fortress and restores Forge 3855, with zero losses on either placement. These are scratch replays of the generator.

| Tile | Exact / recorded with `--cell-only` | Emitted before → trial | MSUR gained from original baseline | MSUR lost |
|---|---:|---:|---|---|
| 29_18 | 2,759 / 5,734 | 6,234 → 6,234 | — | — |
| 46_52 | 6,774 / 9,189 | 9,769 → 9,762 | Fortress 4768, 4769, 4826, 4827 | — |
| 60_1 | 1,016 / 1,048 | 1,109 → 1,109 | — | — |
| 32_23 | 1,022 / 1,349 | 1,432 → 1,432 | — | — |
| 29_19 | 414 / 766 | 823 → 823 | — | — |

### Integrated generator

`pm4gen.WMO_PARTITION_CELLS` enables the narrow partition by default. It runs in model space after the own cut and
preserves the resulting seams in the model and placed merges. The generator uses collision and placement data.
The focused check against the integrated generator measures the same projected footprint for cutter 4254 on both
sides of the change, with a symmetric difference below 0.000001 yd². `verify.py --quick` produces the same output
as the pre-integration run. The integrated five-tile snapshot is byte-identical to the `--cell-only` replay in
the table above.

```powershell
python -I Tools/PM4Research/wmo_floor_compare.py 29_18 46_52 60_1 32_23 29_19 --baseline ../wmo-handoff-before.json --save ../wmo-4827-integrated-five.json
python -I ../wmo_cells_check.py
python -I Tools/PM4Research/verify.py --quick
```

The scratch commands below refer to the pre-integration generator source. They instrument the historical cut
pipeline for the traces above.

```powershell
python -I ../handoff_4827.py --forge ../wmo-3855-base-trace.json
python -I ../handoff_4827.py --forge ../wmo-3855-shadow-trace.json --shadow
python -I ../handoff_4827.py --forge-collision ../wmo-3855-collision.json
python -I ../handoff_4827.py --forge-mask ../wmo-3855-collision.json ../wmo-3855-base-trace.json ../wmo-3855-shadow-trace.json
python -I ../handoff_3712.py --isolate ../wmo-3712-collision.json ../wmo-3712-trace.json ../wmo-4827-equivalent-isolated.json --match-untrimmed
python -I ../handoff_4827.py --fortress-edge ../wmo-3712-collision.json ../wmo-3712-trace.json ../wmo-4827-equivalent-isolated.json ../wmo-4827-edges.json
python -I ../handoff_4827.py --candidate-inventory ../wmo-3712-collision.json ../wmo-3712-trace.json ../wmo-4827-equivalent-isolated.json ../wmo-4827-candidates.json
python -I ../handoff_4827.py --compare-cut ../wmo-4827-equivalent-isolated.json 4254
python -I ../handoff_4827.py --geometry-replay ../wmo-4827-general-five.json --tiles 29_18 46_52 60_1 32_23 29_19 --baseline ../wmo-handoff-before.json
python -I ../handoff_4827.py --geometry-replay ../wmo-4827-cell-only-five.json --cell-only --tiles 29_18 46_52 60_1 32_23 29_19 --baseline ../wmo-handoff-before.json
```

## Forge MSUR 3813 through receiver 61

Receiver 61 merges group 0 MOVI 537/538/536 into a quad. Before subtraction it covers 3.596118 of the
record's 3.596734 yd² in projection. The first loss is own cutter 18 (group 0 MOVI 186/187). It removes
0.035138 yd² inside the target and leaves two branches. One reaches emission 79 through model ring 85.
Own cutter 211 (group 0 MOVI 1591) takes another 0.017765 yd² inside the target from the other branch.
Two of its survivors reach emissions 76 and 77 through rings 82 and 83. The three same-height emissions
cover 3.542657 yd² inside the target. Emissions 77 and 79 share one vertex. Emission 164 crosses the
footprint roughly 2.22 yd higher. No other placement supplies collision in the clearance envelope.

| Own cutter | Full 3D area removed (yd²) | Projected area removed inside 3813 (yd²) | Immediate survivor areas (yd²) |
|---|---:|---:|---|
| 18 | 1.974325 | 0.035138 | 25.718306, 4.187891 |
| 211 | 1.030097 | 0.017765 | 22.565338, 1.263436, 0.780951, 0.082282 |

Number the five target corners A through E starting at the raw MOVI 536 corner shared with MSUR 3817.
A–B and E–A follow the receiver boundary. D–E follows a side of cutter 211 in projection, and 3832
shares E. Neighbor 3812 extends B–C beyond C. The closest emitted line to B–C is the cutter 18 edge on
emission 79, off by up to 0.030815 yd in projection. The vertical gaps to cutter 18 at B and C are
1.962274 and 1.980171 yd. The gaps to 211 at C and D are 2.035300 and 1.924499 yd. The corresponding
recorded upper floors 3822/4211 and 3787/3788 give similar gaps. The original source surface and the
quad's fitted plane also give different results at C and D. These comparisons rule out a single clearance
translation for either cutter. The construction of B–C and C–D at subtraction remains unresolved.

The scratch trial considers a merged receiver with an identical same-group cutter outline. It replays a
later accepted cutter against earlier cutters in its own group when the later cutter shares a single vertex
with an earlier accepted cutter. If the receiver trims that later cutter, the trial substitutes the surviving
outlines at their original height plane. On receiver 61 the rule substitutes the remnants of 211. It drops
the isolated survivor count from 17 to 16, leaves the overlap at 3.543215 yd² before the merges, and leaves
the nearest B/C/D vertices 0.046091, 0.249556 and 0.079963 yd away. Cutting the three source triangles
individually as a counterexample leaves only 1.871931 yd² of overlap. Allowing later same-group geometry
to trim both cutters changes their outlines, including cuts by 153 and 157 on cutter 18, but reproduces
all three corner errors and the same pre-merge overlap. The trial uses collision geometry for generation.
Recorded PM4 rings serve as diagnostics and exact-match targets. The generator retains its existing partition.

On 46_52, the trial keeps Forge 3855 and Fortress 4769/4827. All 36 pieces and six protected seams of
Fortress receiver 3712 are identical to the integrated run. The focused 4254 check removes 29.098397 yd²
in projection. The Forge gains 11 other exact records and loses 3807. The tower emits one more polygon.

| 46_52 placement | Exact before → trial | Emitted before → trial | MSUR gained | MSUR lost |
|---|---:|---:|---|---|
| Forge 1326674 | 757 → 767 | 1109 → 1113 | 3649, 3669, 3692, 3700, 3701, 3800, 3811, 3873, 3886, 3890, 4195 | 3807 |
| Fortress 1327540 | 3496 → 3496 | 4496 → 4496 | | |
| Tower 1327518 | 344 → 344 | 562 → 563 | | |

| Tile | Exact before → trial / recorded | Emitted before → trial | Gained | Lost |
|---|---:|---:|---:|---:|
| 29_18 | 2759 → 2759 / 5734 | 6234 → 6234 | 0 | 0 |
| 46_52 | 6774 → 6784 / 9189 | 9762 → 9767 | 11 | 1 |
| 60_1 | 1016 → 1016 / 1048 | 1109 → 1109 | 0 | 0 |
| 32_23 | 1022 → 1022 / 1349 | 1432 → 1432 | 0 | 0 |
| 29_19 | 414 → 414 / 766 | 823 → 823 | 0 | 0 |

The other 81 placements keep the same exact IDs and emission counts. Both quick verifier runs exit 0
with identical output. The five-tile comparison supplies the Forge-specific exact-match check.

```powershell
python -I ../handoff_3813.py --trace ../wmo-3813-trace.json
python -I ../handoff_4827.py --forge-collision ../wmo-3855-collision.json
python -I ../handoff_3813.py --pair-test ../wmo-3855-collision.json ../wmo-3813-trace.json ../wmo-3813-isolated.json
python -I ../handoff_3813.py --all-cover-test ../wmo-3855-collision.json ../wmo-3813-trace.json
python -I ../handoff_3813.py --trimmed-support-diagnosis ../wmo-3855-collision.json ../wmo-3813-trace.json
python -I ../handoff_3813.py --trial ../wmo-3813-reciprocal-five.json --tiles 29_18 46_52 60_1 32_23 29_19
python -I ../handoff_3813.py --fortress-control
python -I ../handoff_3813.py --verify-trial
python -I Tools/PM4Research/verify.py --quick
```

### Forge 3813 with the integrated exposed-cut rule

The current own-cut trace still removes the same 0.035138 and 0.017765 yd² of 3813 at cutters 18
and 211. The removed footprints are fully exposed over 1.340451 and 0.719993 yd², respectively.
The first cutter contacts two receiver sides for 0.571858 and 2.335070 yd, both longer than the
0.1 yd output edge minimum, and reaches a receiver corner 1.312570 yd below its plane. Cutter 211
contacts neither an original receiver side nor a side of the immediate surviving piece it cuts.
These results rule out the existing shallow perimeter exception on this receiver.

Cutter 18 has one supported vertical side of 0.650406 yd. Cutter 211 has supported vertical sides
of 1.522723 and 1.310188 yd, starting with the longer one. The exposed-cut side ordering finds no
short leading edge to defer. In isolate tests, requesting it on every same-group cut produces the
same geometry around 3813, including in combination with the omissions below.

| Diagnostic on receiver 61 | Projected area of 3813 covered immediately after the own cut | Exact ring |
|---|---:|---|
| Integrated | 3.543215 yd² | No |
| Omit 18 | 3.578814 yd² | No |
| Omit 211 | 3.560979 yd² | No |
| Omit both | 3.596118 yd² | No |

Omitting both gets within 0.000616 yd² of the recorded footprint, but the four non-anchor target
corners are then 0.791–2.062 yd from their nearest generated vertices. The missing corner geometry
already precedes the placed fan. The omission tests use explicit witness selectors only to diagnose
the branch. No such selectors enter generation.

| Forge placement replay | Exact hits | Emissions | Gained | Lost |
|---|---:|---:|---|---|
| Integrated | 757 | 1109 | | |
| Force the existing long-side preference on receiver 61 | 757 | 1109 | | |
| Omit 18 | 757 | 1108 | | |
| Omit 211 | 756 | 1106 | | 3832 |
| Omit both and request the long-side preference | 756 | 1105 | | 3832 |

None of the placement variants recovers 3813. In the baseline, 3832 matches exactly and shares 3813's
corner on the side of cutter 211. Omitting that cutter removes the shared corner from the local
partition and loses 3832. The forced side preference reproduces the original rings in the traced
stages and keeps 3855. The integrated generator keeps its exposed-cut rule. The five-tile rerun
reproduces all 83 placement snapshots, with zero gains or losses. The quick verifier exits 0 and
its output is byte-identical to the preceding integrated run.

```powershell
python -I ../pm4_forge_exposed_check.py --uid 1326674 --receiver 61 --cutter 18 211 --record 3813 --save ../wmo-3813-exposed-local.json
python -I ../pm4_exposed_cuts.py --uid 1326674 --receiver 61 --cutter 18 --record 3813 --omit-cutters 18 211 --prioritize-side --save ../wmo-3813-exposed-omit-both.json
python -I Tools/PM4Research/wmo_floor_compare.py 29_18 46_52 60_1 32_23 29_19 --baseline ../wmo-perimeter-integrated-five.json --save ../wmo-3813-revisit-five.json
python -I Tools/PM4Research/verify.py --quick
```

### Forge 3813 before the placed fan

Receiver 61's initial model merge drops the internal edges of group 0 MOVI 536/537/538. Its own-cut
output already lacks B, C and D. The closest surviving model vertices are 0.046091, 0.249556 and
0.079963 yd away in 3D, respectively. The model re-merge repeats those distances. After the placed fan
they are 0.046225, 0.249755 and 0.080315 yd, and the final merge preserves them. A is the original
MOVI 536 corner, and E is produced where cutter 211's projected side crosses 536's flat bottom boundary.
The placed fan carries A and E to the recorded grid. Exact MSUR 3832 shares E and missed MSUR 3812
shares C.

| Missing corner | Collision support before the fan | Constraint still missing |
|---|---|---|
| B | Within 0.000316 yd in XY of the outer MOVI 536/219 edge and within 0.000336 yd of the height of 536 | The boundary point sits 1.962274 yd below cutter 18. The current 2 yd plane intersects the same receiver edge 0.046091 yd away in 3D. |
| C | Projects within 0.004899 yd of the finite MOVI 536/537 shared edge | The seam is 0.053048 yd away in 3D, and the nearest side of cutter 18 is 0.236236 yd away in XY. Preserving the raw seam alone cannot supply its height. |
| D | Within 0.000511 yd in XY of the cutter 211 side shared by MOVI 1591/172 | D is 1.924499 yd below cutter 211 and 0.017367 yd below raw receiver face 536. The cutter side survives, but its intersection with the current height plane lies elsewhere. |

The downward face MOVI 6 lies almost the same height over B and C, at 0.952131 and 0.951681 yd.
C projects 0.754473 yd outside its finite footprint, so its plane alone gives no local cutter for B–C.
Matched upper floors 3822 and 4211 sit within 0.0014 yd vertically of the existing cutter 18 plane,
and matched upper floor 3787 sits within 0.001 yd of cutter 211. That locates the discrepancy in the
derived lower boundary even where the upper source registers to the recorded PM4.

The isolated replay retains the raw receiver faces, either diagonal of the merged quad, or a projected
side of group 0 MOVI 1590. The steep 1590 triangle shares a full edge with each cutter and the cutters
share just one vertex. The replay uses the ordinary cut planes and settings and carries the source
outline exclusion through the partition so the nonplanar receiver cannot cut its own descendants.
PM4 enters only the corner measurements and scoring. Coverage is projected area inside the target
from pieces within 0.03 yd of the target at the overlap centroid.

| Partition before initial own subtraction | Survivors | Target coverage (yd²) | Closest B/C/D vertices (yd) |
|---|---:|---:|---|
| Integrated merged receiver | 17 | 3.543215 | 0.046091 / 0.249556 / 0.079963 |
| Three raw receiver faces | 21 | 3.298365 | 0.046091 / 0.237341 / 0.084923 |
| Diagonal from merged corner 0 | 22 | 3.346355 | 0.046091 / 0.259371 / 0.072962 |
| Diagonal from merged corner 1 | 20 | 3.298367 | 0.046091 / 0.237366 / 0.084921 |
| MOVI 1590 side 0 | 18 | 3.543215 | 0.046091 / 0.249556 / 0.079963 |
| MOVI 1590 side 1 | 17 | 3.544646 | 0.046091 / 0.249923 / 0.079963 |
| MOVI 1590 side 2 | 17 | 3.543215 | 0.046091 / 0.249556 / 0.079963 |

The whole-placement replay projects each raw internal seam onto the merged receiver. It compares
splitting before cutter 18 with splitting only the surviving branch about to be cut by 211, after 18
has acted. The diagnostic scopes the replay to receiver 61. The cuts, seams and descendant
source exclusion use collision geometry. Each pair of timings gives the same finished counts.

| Forge replay on receiver 61 | Exact | Emitted | 3813 | 3832 | 3855 | IDs gained | IDs lost |
|---|---:|---:|---|---|---|---|---|
| Integrated | 757 | 1109 | Miss | Match | Match | | |
| MOVI 537/538 seam, before 18 or before 211 | 755 | 1109 | Miss | Match | Match | | 3678, 3689 |
| MOVI 536/537 seam, before 18 or before 211 | 755 | 1110 | Miss | Miss | Match | | 3689, 3832 |

Each isolated partition leaves B at the original clearance intersection. The earliest demonstrated
failure is cutter 18's own subtraction, where its clearance plane meets the intact outer receiver edge.
The remaining explanation to distinguish is a different effective cutter volume or an earlier partition
using a modified supporting surface that constructs B before the current clearance test. The tests
above preserve the collision heights and do not establish which of those produces the recorded ring.

The production rerun matches all 83 placement snapshots, including exact IDs, per-placement emissions
and vertex-zero counts. Forge stays at 757 of 1,080 with 1,109 emitted. It keeps 3832 and 3855 and
misses 3813. The quick verifier exits 0 with byte-identical output to the integrated run.

| Tile | Exact / recorded | Emitted before → after | IDs gained | IDs lost |
|---|---:|---:|---:|---:|
| 29_18 | 2759 / 5734 | 6234 → 6234 | 0 | 0 |
| 46_52 | 6778 / 9189 | 9767 → 9767 | 0 | 0 |
| 60_1 | 1016 / 1048 | 1109 → 1109 | 0 | 0 |
| 32_23 | 1022 / 1349 | 1432 → 1432 | 0 | 0 |
| 29_19 | 414 / 766 | 823 → 823 | 0 | 0 |

```powershell
python -I ../pm4_forge_receiver_partition.py --uid 1326674 --receiver 61 --cutter 18 211 --record 3813 --controls 3832 3855 --save ../wmo-3813-prefan-support.json
python -I Tools/PM4Research/wmo_floor_compare.py 29_18 46_52 60_1 32_23 29_19 --baseline ../wmo-perimeter-integrated-five.json --save ../wmo-3813-prefan-five.json
python -I Tools/PM4Research/verify.py --quick
```

### Forge cutter 18's clearance plane at B

Cutter 18 is the merged outline of group 0 MOVI 186/187. The own cut fits a height plane to its
four vertices, with unit normal `(0.092288, -0.092866, 0.991392)`. The lower boundary of the cutting
volume is this plane displaced vertically by 2 yd. It intersects the MOVI 536/219 edge at local
`(-15.302889, 14.360582, 12.967113)`, 0.046091 yd from 3813's B. B lies inside the finite footprint of
raw MOVI 187. Its roof clearance is 1.961409 yd on that triangle and 1.962274 yd on the merged fit.
The raw face is 0.038591 yd below B plus 2 yd. The next collision face over the same XY, steep
MOVI 1137, is another 0.768560 yd above B plus 2 yd. A vertical 2 yd ray therefore finds no alternate
local raw roof face that can supply B.

The raw planes of 186/187 give edge intersections 0.048372 and 0.047098 yd from B. The Newell plane
through the first vertex gives 0.044413 yd. The placement is yaw only at unit scale. Fitting after a
round trip through the float32 placed grid moves the generated intersection by 0.000577 yd and leaves
B 0.046424 yd away. Those comparisons locate the error in the effective lower clipping boundary,
at the first own cut.

The isolated cutter replays use collision geometry for outlines, upper planes and clearance. For roof
continuation, the candidate facet is the upward same-group neighbor that shares an outline edge and
has the closest normal. It adds MOVI 184 to cutter 18's fit and MOVI 1592 to cutter 211's fit. The
original side outlines stay in use. The projected headroom test projects the existing vertical
2 yd displacement onto the cutter normal, then takes its vertical component. This gives
`2 * normal.z²` of vertical headroom. It leaves the upper plane and cutter outline fixed.

| Own-cut replay | Closest B/C/D vertices (yd) | 3813 area removed by 18 / 211 (yd² XY) |
|---|---|---|
| Ordinary | 0.046091 / 0.249556 / 0.079963 | 0.035138 / 0.017765 |
| Cut against MOVI 186/187 separately | 0.047098 / 0.249537 / 0.079963 | 0.052591 / 0.017765 |
| Refit exposed remnants for both cutters | 0.045654 / 0.249644 / 0.079963 | 0.034443 / 0.017765 |
| Fit across the adjacent roof facet for both cutters | 0.063480 / 0.277955 / 0.083718 | 0 / 0.014673 |
| Project headroom for 18 | 0.004336 / 0.259157 / 0.079963 | 0.000340 / 0.017765 |
| Project headroom for 18 and 211 | 0.004336 / 0.259157 / 0.316462 | 0.000340 / 0 |

Projecting headroom for 18 gives 1.965718 yd and puts B within the 0.006 yd scorer tolerance
before the fan. In the finished placement B is 0.004106 yd from a generated corner, but C and D
are still 0.258288 and 0.080315 yd away. Clearances at B and C differ by 0.017897 yd. Any cap
parallel to 18's upper plane must miss at least one of them by 0.008872 yd perpendicular to the
plane, outside the scorer tolerance. The extension from C to the next corner of MSUR 3812 stays
within 0.000867 yd of the line through B and C. Applying the normal projection to the next cutter
reduces its clearance to 0.798910 yd and eliminates the 211 removal that reaches the recorded
footprint. The B–C boundary and the next partition remain unresolved.

For the finished placement, each replay is scoped to the named receiver to isolate its downstream
effects. All five replays keep 3832 and 3855 and miss 3813. Projecting 211 retains a cut on the
receiver outside the 3813 footprint, so removing its overlap with 3813 does not by itself lose
3832. Only splitting 18 into its raw facets changes the number of predictions.

| Forge placement replay | Exact | Emitted | IDs gained | IDs lost |
|---|---:|---:|---:|---:|
| Integrated | 757 | 1109 | 0 | 0 |
| Raw facets for 18 | 757 | 1111 | 0 | 0 |
| Refit exposed remnants for both cutters | 757 | 1109 | 0 | 0 |
| Fit across the adjacent roof facet for both cutters | 757 | 1109 | 0 | 0 |
| Project headroom for 18 | 757 | 1109 | 0 | 0 |
| Project headroom for 18 and 211 | 757 | 1109 | 0 | 0 |

No replay enters the production generator. The five-tile rerun reproduces all 83 placement snapshots
from the pre-fan investigation, including recorded IDs and emissions. The quick verifier exits 0
with byte-identical output. The earliest remaining constraint is the construction of the lower
cutter cap and its intersection through the B–C edge, given that its raw upper surface already
registers to collision. The separately tested second cut still needs to explain C–D.

| Tile | Exact / recorded | Emitted before → after | IDs gained | IDs lost |
|---|---:|---:|---:|---:|
| 29_18 | 2759 / 5734 | 6234 → 6234 | 0 | 0 |
| 46_52 | 6778 / 9189 | 9767 → 9767 | 0 | 0 |
| 60_1 | 1016 / 1048 | 1109 → 1109 | 0 | 0 |
| 32_23 | 1022 / 1349 | 1432 → 1432 | 0 | 0 |
| 29_19 | 414 / 766 | 823 → 823 | 0 | 0 |

```powershell
python -I ../pm4_forge_cutter_clearance.py --uid 1326674 --receiver 61 --cutters 18 211 --record 3813 --controls 3832 3855 --placement --save ../wmo-3813-cutter-results.json
python -I Tools/PM4Research/wmo_floor_compare.py 29_18 46_52 60_1 32_23 29_19 --baseline ../wmo-3813-prefan-five.json --save ../wmo-3813-cutter-five.json
python -I Tools/PM4Research/verify.py --quick
```

### Forge 3813 B–C and the 3812 continuation

MSUR 3813 has B at MSVT 8767 and C at 8763. MSUR 3812 has vertices 8763, 8764 and 8765. The
records share C only, and 3812 has no MSLK entries. Its next vertex, F (8764), lies 0.000867 yd
from the 3D line through B–C. The continuation C–F extends away from B along that line. Its third
vertex G (8765) is shared with MSUR 3833 and is within 0.0000062 yd in XY of the finite projected
side of cutter 211 nearest G. C and F are outside that side by 0.659297 and 0.535286 yd.

The closest corresponding edge in the generator is produced by cutter 18's first own subtraction
from receiver 61 (group 0 MOVI 537/538/536). Both generated edge endpoints lie on the lower
clearance plane of cutter 18 (group 0 MOVI 186/187). The edge runs from the MOVI 536/219 outer
receiver edge to projected side 0 of cutter 18. Its line misses B, C and F by 0.045708, 0.019731 and
0.018119 yd in 3D. It survives through model ring 85, placed fan triangle 154 and final emission 79
with only float32 rounding. In the collision replays, omitting 18 removes this counterpart and
moves the nearest final line to 0.872221 yd from the B–C–F probes at worst. Omitting 211 leaves
the counterpart in place with the original 0.045718 yd maximum error.

Extending recorded B–C beyond F reaches cutter 18's finite side 0 at local
`(-13.383827, 15.547273, 12.917235)`. This endpoint is inferred, and F ends 0.084946 yd before it.
The generated endpoint on side 0 is `(-13.384540, 15.547859, 12.899749)`, just 0.000923 yd away
in XY and 0.017486 yd lower. Both the shared outer receiver edge at B and this projected cutter-side
endpoint support a clearance edge created in cutter 18's own cut.

The projected MOVI 536/537 seam crosses the extrapolated line 0.018349 yd past C. At that
crossing the physical seam is 0.050514 yd above the line. The two triangulations of the merged
receiver quad give C heights 0.042551 yd below and 0.050056 yd above the recorded point.
C therefore does not come straight from the raw seam or from either uncut quad triangulation.
The 3812 replay traces its footprint to two receiver 61 branches, model rings 82/85 and finished
emissions 76/79. These cover 0.034631 of the 0.035067 yd² footprint with heights about 0.020 yd
below its recorded surface at the overlap centroids. Cutter 18 removes about 0.000425 yd² in that
footprint, while cutter 211 removes none there.

The cutter 18 clearance edge is the demonstrated origin of the generator's counterpart. The
recorded line's 3D lift and the split at C remain unresolved. The near-exact side-0 endpoint in
projection narrows the difference to the pre-fan construction of that lower cut edge and the
receiver surface used to lift it.

```powershell
python -I ../pm4_exposed_cuts.py --tile 46_52 --uid 1326674 --receiver 61 --cutter 18 --record 3812 --save ../wmo-3812-edge-trace.json
python -I ../pm4_forge_bc_trace.py --uid 1326674 --receiver 61 --cutter 18 --follow 211 --record 3813 --neighbor 3812 --trace ../wmo-3813-exposed-live-trace.json --neighbor-trace ../wmo-3812-edge-trace.json --omission ../wmo-3813-exposed-omit18.json ../wmo-3813-exposed-omit211.json --save ../wmo-3813-bc-trace.json
```

### Forge 3813 and 3812 side lift and split at C

At the cutter-side end of cutter 18's clearance edge, the inferred target height is 0.017486 yd
above the generated height at almost the same XY. The cutter unit normal has Z 0.991392366.
Replacing a vertical 2 yd drop by the vertical component of a 2 yd normal step lifts that side
endpoint by `2 * (1 - 0.991392366) = 0.017215 yd`. Keeping the existing cutter-side XY gives
local `(-13.384540, 15.547859, 12.916964)`, within 0.000962 yd of the inferred endpoint in 3D.
The receiver-side endpoint comes from intersecting the original receiver edge with the
twice-projected vertical clearance `2 * normal.z²` tested previously. The line between those
two collision-derived contacts misses recorded B, C and F by 0.004329, 0.001264 and 0.000380 yd,
respectively. This reproduces the observed lift without a recorded corner as input. The original
bake's choice of the two projections has not been established.

The projected MOVI 536/537 edge is the nearest finite raw seam crossing that reconstructed line.
Its crossing misses C by 0.022367 yd. C is 0.004899 yd from the seam in XY, close to the existing
0.005 yd weld distance. In the late-split replay the line travels from the outer receiver boundary
toward the cutter side. It splits where it first enters the projected weld band of that finite
source seam. The new corner is 0.003881 yd from C in model space and 0.002854 yd away in the
finished placement. The physical seam is higher than C, so this is a split in projection. The
current 3D weld does not establish that the recorded bake used this projected-band construction.

The late split leaves cutter 211's accepted removal byte-for-byte unchanged. That cut acts on the
other branch of cutter 18's split, and that branch contains neither of the lifted endpoints. Splitting
both branches before cutter 211 instead changes its removal from one polygon to two. The candidate
C is present before the re-merge immediately after 211 and is gone afterward. At that stage its
nearest surviving corner is 0.244633 yd away.

| Forge geometry replay | Closest to B | Closest to C | Closest to 3813 D | Closest to 3812 F / G |
|---|---:|---:|---:|---:|
| Integrated | 0.046225 | 0.249755 | 0.080315 | 0.087268 / 0.101599 |
| Lift endpoints only | 0.004106 | 0.248505 | 0.080315 | 0.084866 / 0.101599 |
| Lift and split at raw seam centerline | 0.004106 | 0.022819 | 0.080315 | 0.108119 / 0.101599 |
| Lift and split at projected weld band after 211 | 0.004106 | 0.002854 | 0.080315 | 0.113133 / 0.101599 |
| Lift and split siblings at the projected weld band before 211 | 0.004106 | 0.248505 | 0.081570 | 0.084866 / 0.102767 |

The distances are in yards to finished vertices. Putting B and C in tolerance supplies two missing
corners but does not recover the rings. F lies on the reconstructed line, which still lacks a vertex
there. The nearest finite raw crossings are farther away. D and G remain separate constraints on
the partition near cutter 211. No experimental change enters the production generator.

The finished placement experiments were scoped to receiver 61. All five retain exact 3832 and 3855
and miss 3813 and 3812. Forge stays at 757 of 1,080 with 1,109 emitted in every replay. The
five-tile production rerun reproduces all 83 placement snapshots with no gains or losses, and
`verify.py --quick` exits 0 with byte-identical output.

| Tile | Exact / recorded | Emitted before → after |
|---|---:|---:|
| 29_18 | 2759 / 5734 | 6234 → 6234 |
| 46_52 | 6778 / 9189 | 9767 → 9767 |
| 60_1 | 1016 / 1048 | 1109 → 1109 |
| 32_23 | 1022 / 1349 | 1432 → 1432 |
| 29_19 | 414 / 766 | 823 → 823 |

```powershell
python -I ../pm4_forge_lifted_edge.py --uid 1326674 --receiver 61 --records 3813 3812 3832 3855 --placement --save ../wmo-3813-lift-replay.json
python -I Tools/PM4Research/wmo_floor_compare.py 29_18 46_52 60_1 32_23 29_19 --baseline ../wmo-3813-cutter-five.json --save ../wmo-3813-lift-five.json
python -I Tools/PM4Research/verify.py --quick
```

## 2026-12-10 walkability after fanning

The baseline is the December 9 generator with the identical-surface check already in place. Both runs use the same one-to-one 3D corner-loop scorer and the same recorded MSUR identities. Across 83 placements, the placed fan and finished-floor walkability checks gain 76 rings and lose zero. Unmatched predictions fall from 7,496 to 7,386.

The two Westfall farms on 32_23 each gain four rings and emit one fewer prediction. The Forge gains MSUR 4110, 4300, 4306, 4312, 4333 and 4685. On 46_52, filtering only the finished polygons removes 28 predictions and gains zero. Testing the fan immediately before the other-object cut or after tile clipping gives identical matched IDs, emissions and vertex-0 counts for every placement on all five tiles. The generator uses the earlier check.

When part of a fan fails walkability, its MSCN point uses the surviving pieces. Holding the final ring matches fixed, this changes 32 points on 46_52 and six on 32_23. Seven and four respectively move inside the 3D tolerance, with zero losses. The other three tiles have identical points. The comparison uses 0.003 yd on triangles and 0.006 yd on other polygons.

### Counterexamples

- **Forge MSUR 3813.** In the December 9 output, candidate pieces 77 and 79 share vertex 206 and no edge. Together they cover 3.39624 yd² in projection against a 3.59673 yd² target. Pieces 76 and 164 straddle the target boundary. No exact union of output polygons explains any of the 40 unmatched predictions introduced by the identical-surface fix. A second final merge preserves all 751 matches and 1,109 emissions. Inserting T-junctions before that merge gains one record and loses 51, emitting 1,222 predictions. Inserting them afterward gains MSUR 4076 at the original emission count. The fan slope change recovers six other Forge records.
- **DragonIsles_C MSUR 693 and 694.** The missing vertex is present in MOVI and disappears when group 2 triangle 1437 joins 1434/1436/1435. Source 913 stays intact through the own-object cut. Stage 2 receives the long edge without that corner. Replacing the inward-distance gate with a signed turn-area cutoff of 0.001 yd² leaves 60_1 unchanged and gains one but loses nine on 29_19.
- **Cutter slopes.** Applying the same fan walkability check to a WMO acting as a cutter for another placement leaves every matched ID and emission count unchanged on 29_18, 29_19 and 32_23. These controls demonstrate the receiver-side effect only.
- **Merge plane.** In the December 9 generator, testing convexity and straightness in the final receiver's plane gains three rings and loses one on 60_1. It gains 21 and loses 142 on 46_52, and gains two and loses 29 on 32_23.
- **Joining partial edges after the slope fix.** Splitting T-junctions after stage 2 and merging a second time gains one on the Forge at 1,109 emissions. The fortress loses two and emits 4,501. Across 46_52 it gains two and loses eight at 9,767 emissions. On 32_23 it gains two and loses four at 1,434 emissions. On 29_19 it gains three and loses four at 824 emissions. All three 60_1 placements retain their scores and emission counts.

From the repository root with the two data directories set, the benchmark and the local diagnostic scripts can be run with the following commands. The comparison snapshots are kept in the shared workspace. The corner and Forge probes identify the inputs to the December 9 partition.

```powershell
python -I Tools/PM4Research/wmo_floor_compare.py 46_52 --baseline ../dec9_shipped_46_52.json
python -I Tools/PM4Research/wmo_floor_compare.py 60_1 32_23 --baseline ../dec9_shipped_60_1.json
python -I Tools/PM4Research/wmo_floor_compare.py 29_18 29_19 --baseline ../dec9_shipped_29_18.json
python -I Tools/PM4Research/verify.py --quick
python -I ../next_corner.py
python -I ../next_forge.py
python -I ../dec10_fan_mscn.py 46_52 60_1 32_23 29_18 29_19
python -I ../dec10_late_tjunction.py 46_52 60_1 32_23 29_19
```

### 46_52 — walkability

| Model | Placement UID | Recorded | Matched before → after | Gained | Lost | Emitted before → after |
|---|---:|---:|---:|---:|---:|---:|
| ND_WINTERORC_TOWER | 1327518 | 503 | 338 → 344 | 6 | 0 | 565 → 562 |
| ND_TUSKARR_HUT04 | 1414776 | 596 | 399 → 404 | 5 | 0 | 623 → 620 |
| ND_TUSKARR_HUT01 | 1327517 | 1258 | 791 → 805 | 14 | 0 | 1367 → 1363 |
| ND_TUSKARR_HUT02 | 1414774 | 311 | 188 → 192 | 4 | 0 | 340 → 339 |
| ND_TUSKARR_HUT03 | 1414775 | 826 | 466 → 483 | 17 | 0 | 912 → 906 |
| ND_IRONDWARF_ROUNDBUILDING | 1326672 | 137 | 117 → 117 | 0 | 0 | 141 → 141 |
| ND_WINTERORC_FORGE | 1326674 | 1080 | 751 → 757 | 6 | 0 | 1109 → 1109 |
| ND_WINTERORC_FORTRESS | 1327540 | 4267 | 3480 → 3492 | 12 | 0 | 4512 → 4503 |
| ND_WINTERORC_HOVEL | 1327519 | 205 | 169 → 172 | 3 | 0 | 219 → 219 |
| ND_WINTERORC_STABLES | 1340415 | 6 | 4 → 4 | 0 | 0 | 7 → 7 |
| **Tile total** |  | 9189 | 6703 → 6770 | 67 | 0 | 9795 → 9769 |

### 60_1 — walkability

| Model | Placement UID | Recorded | Matched before → after | Gained | Lost | Emitted before → after |
|---|---:|---:|---:|---:|---:|---:|
| DRAGONISLES_D | 392057 | 10 | 6 → 6 | 0 | 0 | 8 → 8 |
| DRAGONISLES_C | 392056 | 1034 | 1009 → 1009 | 0 | 0 | 1098 → 1098 |
| DRAGONISLES_B | 392431 | 4 | 1 → 1 | 0 | 0 | 3 → 3 |
| **Tile total** |  | 1048 | 1016 → 1016 | 0 | 0 | 1109 → 1109 |

### 32_23 — walkability

| Model | Placement UID | Recorded | Matched before → after | Gained | Lost | Emitted before → after |
|---|---:|---:|---:|---:|---:|---:|
| BLEACHERSWOOD02 | 4014309 | 0 | 0 → 0 | 0 | 0 | 0 → 0 |
| BLEACHERSWOOD02 | 4014310 | 0 | 0 → 0 | 0 | 0 | 0 → 0 |
| WESTFALL_BARN | 1113039 | 124 | 108 → 108 | 0 | 0 | 129 → 129 |
| WESTFALL_STABLE | 1103922 | 193 | 172 → 172 | 0 | 0 | 202 → 202 |
| WESTFALL_HUMANTWOSTORY | 1113033 | 206 | 168 → 168 | 0 | 0 | 216 → 216 |
| WESTFALL_HUMANTWOSTORY | 1106934 | 202 | 167 → 167 | 0 | 0 | 213 → 212 |
| WESTFALL_HUMAN_FARM | 1113212 | 134 | 100 → 104 | 4 | 0 | 141 → 140 |
| WESTFALL_HUMAN_FARM | 1113040 | 134 | 100 → 104 | 4 | 0 | 141 → 140 |
| WETLANDSFOOTBRIDGE01 | 1113551 | 93 | 42 → 42 | 0 | 0 | 108 → 107 |
| WETLANDSFOOTBRIDGE01 | 1113552 | 93 | 43 → 43 | 0 | 0 | 107 → 106 |
| WESTFALL_HUMAN_FARMB | 1117457 | 85 | 58 → 58 | 0 | 0 | 90 → 90 |
| WESTFALL_HUMAN_FARMB | 1113038 | 85 | 56 → 56 | 0 | 0 | 90 → 90 |
| **Tile total** |  | 1349 | 1014 → 1022 | 8 | 0 | 1437 → 1432 |

### 29_18 — walkability

| Model | Placement UID | Recorded | Matched before → after | Gained | Lost | Emitted before → after |
|---|---:|---:|---:|---:|---:|---:|
| FARM | 1092719 | 116 | 36 → 36 | 0 | 0 | 132 → 132 |
| FARM | 1092720 | 88 | 51 → 51 | 0 | 0 | 103 → 103 |
| FARM | 1092721 | 85 | 54 → 54 | 0 | 0 | 98 → 98 |
| FARM | 1092723 | 89 | 52 → 52 | 0 | 0 | 97 → 97 |
| FARM | 1092725 | 91 | 49 → 49 | 0 | 0 | 106 → 106 |
| FARM | 1092726 | 82 | 56 → 56 | 0 | 0 | 92 → 92 |
| FARM | 1092734 | 107 | 52 → 52 | 0 | 0 | 125 → 125 |
| FARM | 1092735 | 100 | 55 → 55 | 0 | 0 | 109 → 109 |
| FARM | 1092737 | 100 | 49 → 49 | 0 | 0 | 115 → 115 |
| FARM | 1092738 | 113 | 46 → 46 | 0 | 0 | 118 → 118 |
| FARM | 1092739 | 92 | 51 → 51 | 0 | 0 | 102 → 102 |
| FARM | 1092740 | 92 | 45 → 45 | 0 | 0 | 102 → 102 |
| FARM | 1092741 | 102 | 56 → 56 | 0 | 0 | 115 → 115 |
| FARM | 1092743 | 128 | 27 → 27 | 0 | 0 | 141 → 141 |
| FARM | 1092744 | 117 | 42 → 42 | 0 | 0 | 130 → 130 |
| FARM | 1092755 | 109 | 29 → 29 | 0 | 0 | 119 → 119 |
| FARM | 1092757 | 114 | 46 → 46 | 0 | 0 | 137 → 137 |
| FARM | 1092758 | 99 | 58 → 58 | 0 | 0 | 110 → 110 |
| FARM | 1092776 | 90 | 42 → 42 | 0 | 0 | 97 → 97 |
| FARM | 1092759 | 97 | 51 → 51 | 0 | 0 | 112 → 112 |
| FARM | 1092761 | 82 | 55 → 55 | 0 | 0 | 95 → 95 |
| FARM | 1092771 | 90 | 51 → 51 | 0 | 0 | 106 → 106 |
| FARM | 1092772 | 95 | 48 → 48 | 0 | 0 | 113 → 113 |
| FARM | 1092779 | 111 | 32 → 32 | 0 | 0 | 115 → 115 |
| FARM | 1092780 | 91 | 45 → 45 | 0 | 0 | 102 → 102 |
| FARM | 1092782 | 82 | 50 → 50 | 0 | 0 | 102 → 102 |
| FARM | 1092791 | 104 | 46 → 46 | 0 | 0 | 110 → 110 |
| FARM | 1092792 | 116 | 52 → 52 | 0 | 0 | 128 → 128 |
| FARM | 1092793 | 79 | 52 → 52 | 0 | 0 | 91 → 91 |
| FARM | 1092794 | 81 | 52 → 52 | 0 | 0 | 92 → 92 |
| FARM | 1092797 | 101 | 53 → 53 | 0 | 0 | 110 → 110 |
| FARM | 1092799 | 109 | 37 → 37 | 0 | 0 | 128 → 128 |
| FARM | 1092800 | 75 | 32 → 32 | 0 | 0 | 82 → 82 |
| FARM | 1092801 | 97 | 24 → 24 | 0 | 0 | 104 → 104 |
| FARM | 1092288 | 7 | 5 → 5 | 0 | 0 | 9 → 9 |
| FARM | 1092802 | 49 | 25 → 25 | 0 | 0 | 49 → 49 |
| HUMANTWOSTORY | 1092722 | 225 | 112 → 112 | 0 | 0 | 232 → 232 |
| HUMANTWOSTORY | 1092724 | 239 | 109 → 109 | 0 | 0 | 261 → 260 |
| HUMANTWOSTORY | 1092736 | 261 | 113 → 113 | 0 | 0 | 251 → 250 |
| HUMANTWOSTORY | 1092742 | 242 | 117 → 117 | 0 | 0 | 240 → 240 |
| HUMANTWOSTORY | 1092777 | 204 | 106 → 107 | 1 | 0 | 208 → 208 |
| HUMANTWOSTORY | 1092760 | 203 | 106 → 106 | 0 | 0 | 222 → 222 |
| HUMANTWOSTORY | 1092778 | 198 | 110 → 110 | 0 | 0 | 204 → 204 |
| HUMANTWOSTORY | 1092781 | 217 | 115 → 115 | 0 | 0 | 230 → 229 |
| HUMANTWOSTORY | 1092790 | 224 | 105 → 105 | 0 | 0 | 245 → 245 |
| HUMANTWOSTORY | 1092798 | 214 | 85 → 85 | 0 | 0 | 217 → 217 |
| HUMANTWOSTORY | 1098938 | 72 | 44 → 44 | 0 | 0 | 78 → 78 |
| HUMANTWOSTORY | 1092293 | 55 | 30 → 30 | 0 | 0 | 53 → 53 |
| **Tile total** |  | 5734 | 2758 → 2759 | 1 | 0 | 6237 → 6234 |

### 29_19 — walkability

| Model | Placement UID | Recorded | Matched before → after | Gained | Lost | Emitted before → after |
|---|---:|---:|---:|---:|---:|---:|
| FARM | 1092797 | 8 | 5 → 5 | 0 | 0 | 8 → 8 |
| FARM | 1092800 | 41 | 18 → 18 | 0 | 0 | 45 → 45 |
| FARM | 1092801 | 50 | 15 → 15 | 0 | 0 | 53 → 53 |
| FARM | 1092288 | 85 | 51 → 51 | 0 | 0 | 93 → 93 |
| FARM | 1092294 | 84 | 53 → 53 | 0 | 0 | 95 → 95 |
| FARM | 1092802 | 50 | 24 → 24 | 0 | 0 | 54 → 54 |
| FARM | 1092305 | 84 | 56 → 56 | 0 | 0 | 94 → 94 |
| HUMANTWOSTORY | 1092798 | 44 | 30 → 30 | 0 | 0 | 49 → 49 |
| HUMANTWOSTORY | 1098938 | 106 | 65 → 65 | 0 | 0 | 118 → 118 |
| HUMANTWOSTORY | 1092293 | 214 | 97 → 97 | 0 | 0 | 214 → 214 |
| **Tile total** |  | 766 | 414 → 414 | 0 | 0 | 823 → 823 |
