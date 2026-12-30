# WMO floor history

Measurements, rules and witnesses that a later rule of `docs/PM4.md` replaced, moved here unchanged on 2026-12-22. **Nothing here describes the generator as it is now**: read PM4.md first and
come here for the figures behind an old test, or for a witness polygon. "Now", "the rule" and "open" in this file mean the day an entry was written. MSUR numbers and world positions stay valid.
Script names marked scratch are not in the repository.

1. [How the generator was built, step by step](#how-the-generator-was-built-step-by-step)
2. [Rules replaced on 2026-12-22](#rules-replaced-on-2026-12-22): removed floor, merging, cuts, M2 floors
3. [Generator versions by tile](#generator-versions-by-tile)
4. [What was left](#what-was-left): miss analyses up to 2026-12-22
5. [Ruled out on older pipelines](#ruled-out-on-older-pipelines)
6. [The controls](#the-controls): the witnesses behind each own-cut rule, [own cut: what is still wrong](#own-cut-what-is-still-wrong), [the cut by other objects](#the-cut-by-other-objects), diagnostics

## How the generator was built, step by step

A reconstruction from the evidence (2026-12-07), each step tested against the files. Scores are matched WMO polygons
(32_23 / 29_18 / 29_19 / 46_52 / 60_1; the file has 1349 / 5734 / 766 / 9189 / 1048).

**One merge, one cut, two stages.** The tool has one directed merge (convex, up to 10 corners, receivers in list order,
straight corners dropped, one [corner test](#join-corners), plane tolerance 1/6 yd) and one cut
([one polygon clip](#the-cut)). They run in two stages:

1. **Per model, in model coordinates, WMOs only** (once, shared by every placement): merge the kept walkable triangles
   per surface class, cut the merged polygons under the WMO's own merged floors, one group after the other, merge the pieces.
2. **Per placement, in float32 world coordinates, every object**: a triangle list is cut under the object's own merged
   floors (M2s; a WMO did that in stage 1) and under the other objects' merged floors, clipped to the tile and merged.
   For an M2 the list is its walkable triangles of 1 yd² or more. For a WMO, fan the stage-1 polygons from vertex 0
   and keep the placed triangles whose upward normal meets the 53° walkability limit. Check the finished WMO floor again.

This explains why WMO polygons look merged twice with a fan in between, why M2s show no fan (fanning their merged
floors loses: 32_23 527, 29_18 203 against 530 / 213), and the quads the 3.3.5 mesh splits along the other diagonal
(Westfall_Barn uid 1113039, polygons 596/597 at (4497.3, −88.0, 273.34): the first merge makes a quad, its fan from
vertex 0 has the other diagonal, and the second merge joins one fan triangle to the strip). Each step, clean runs:

| step | 32_23 | 29_18 | 29_19 | 46_52 | 60_1 |
|---|---|---|---|---|---|
| cut triangles (no merge before the cut) | 716 | | | 5374 | 981 |
| merge, cut, merge again | 737 | 1708 | 254 | 5623 | 984 |
| fan and merge after stage 1 (model coordinates) | 860 | 1953 | 292 | 5873 | 1003 |
| the stage-2 merge is the M2 merge (0.2 mm) | 865 | 1974 | 293 | 5874 | 1003 |
| the stage-1 merges are the M2 merge too | 863 | 1980 | 290 | 5884 | 1003 |
| the fan triangles clipped to the tile before the merge | 860 | 1959 | 290 | 5875 | 1005 |
| all of these, placed in float32 | 876 | 2025 | 291 | 5923 | 1001 |
| and cut by the other objects' merged floors | 876 | 2199 | 326 | 5926 | 1001 |
| and a 0.01 yd² minimum in the stage-1 cut | 892 | 2258 | 332 | 6104 | 1002 |
| and output edges under 0.1 yd collapsed | 899 | 2321 | 340 | 6178 | 1003 |
| and both WMO cuts split only along the removed part's faces | 922 | 2411 | 347 | 6255 | 1008 |
| and the removed part bounded by the cutter's own plane, centroid 0.03 yd down, re-merge per cutter | 932 | 2431 | 351 | 6499 | 1008 |
| and corners within 7 mm of straight dropped in the stage-1 merges | 971 | 2574 | 387 | 6557 | 1008 |
| and in the stage-2 merge | 976 | 2605 | 390 | 6566 | 1008 |
| and stage-2 input triangles under 0.01 yd² dropped | 978 | 2612 | 398 | 6580 | 1008 |
| and cut-piece vertices welded within 5 mm (2 before) | 980 | 2612 | 399 | 6582 | 1008 |
| and stage-1 cuts skipped when the removed part is thinner than 4 cm | 984 | 2658 | 407 | 6611 | 1008 |
| and a thin strip beyond the 2 yd line, inside the cutter, goes with a removed part of 0.3 yd² or more | 990 | 2667 | 409 | 6611 | 1008 |
| and the re-merge after the cut takes the cut pieces first (in cut order) | 1000 | 2712 | 410 | 6668 | 1008 |
| and the cut pieces ordered by the first cutter that cut their polygon | 1008 | 2712 | 410 | 6682 | 1008 |
| and a WMO cuts other objects with its stage-1 polygons, fanned and merged again, not its uncut floors | 1008 | 2758 | 414 | 6682 | 1008 |
| and last cutter breaks ties in first-cutter order | 1014 | 2758 | 414 | 6684 | 1009 |
| and float32 tile width is multiplied by tile index for border clipping | 1014 | 2758 | 414 | 6692 | 1016 |
| and an identical 3D ring cannot cut itself in stage 1 | 1014 | 2758 | 414 | 6703 | 1016 |
| and the placed fan triangles and finished WMO floor must be walkable | 1022 | 2759 | 414 | 6770 | 1016 |
| and the own cut keeps a uniquely supported floor cell through both merges | 1022 | 2759 | 414 | 6774 | 1016 |
| and the same-group own cut preserves a material bend through cleanup | 1022 | 2759 | 414 | 6775 | 1016 |
| and the own cut preserves shallow exposed corner overlaps and splits along the longer supported side | 1022 | 2759 | 414 | 6778 | 1016 |
| and it spares later exposed grazes and shallow overlaps joined by a collision rim | 1022 | 2759 | 414 | 6781 | 1016 |
| and the own cut keeps the cells traced from its cut history (cross-group seams, rim splits, cuts continued across a split) | 1022 | 2824 | 423 | 6785 | 1016 |
| and the own cutters merged as the floors (strict, 7 mm straight) | 1022 | 2844 | 427 | 6796 | 1016 |
| and walkable MOPY 0x40 faces without 0x08 neither floors nor cutters in files without MOHD flag 0x2 | 1037 | 2892 | 424 | 6796 | 1019 |
| and source faces under 0.01 yd², or collision-only and thinner than 4 cm, not floors | 1046 | 2935 | 427 | 6804 | 1019 |
| and faces under 5 cm not own cutters; the cut by other objects from 0.05 yd above | 1046 | 2981 | 431 | 6805 | 1019 |
| and the cut by other objects on the stage-1 polygons, their fan triangles clipped to the pieces | 1046 | 2990 | 431 | 6805 | 1019 |
| and the writer's finish on the stage-1 polygons (stage 1 read back from a PD4) | 1046 | 2990 | 433 | 6811 | 1019 |
| and the other objects' cutters one object at a time, in placement order | 1046 | 3023 | 438 | 6811 | 1019 |
| and removed parts thinner than 4 cm stay in the cut by others | 1046 | 3031 | 438 | 6811 | 1019 |
| and the own cut's crossing points within 5 cm of a floor vertex moved onto it (older tiles) | 1054 | 3029 | 441 | 6811 | 1019 |
| and parts split off thinner than 4 cm go with the removed part | 1060 | 3029 | 441 | 6812 | 1019 |
| and the own cut skips a removed part by its width alone: under 5 cm, no area minimum | 1062 | 3042 | 441 | 6829 | 1019 |
| and the own cut's corners within 2.5 cm of a height plane on it, split along the removed part's edges | 1067 | 3096 | 449 | 6838 | 1019 |
| and the own cut's corners within 5 cm of any cutting plane on it (replaces both the snap and the 2.5 cm) | 1071 | 3237 | 465 | 7012 | 1019 |
| and the rules of 2026-12-15 / 16 (the cut by others on whole merged polygons, earlier groups' finished cutters, no cutters under 0.01 yd²; [What is left](../../../docs/PM4.md#what-is-left)) | 1071 | 3544 | 487 | 7023 | 1019 |
| and the removed part's edges in the ring order of the clipped cutter outline | 1071 | 3569 | 491 | 7076 | 1024 |
| and corners with \|cross product\|² under 0.001 dropped from the stage-1 polygons and the own cutters | 1081 | 3609 | 493 | 7134 | 1024 |
| and source faces under 0.01581 yd² (the same \|cross product\|² < 0.001) neither floors nor cutters | 1085 | 3629 | 494 | 7136 | 1024 |
| and the removed part's width measured as its smallest width, 5 cm in both WMO cuts | 1084 | 3629 | 494 | 7141 | 1024 |
| both WMO cuts as [one polygon clip](#the-cut), every special case of the old cut dropped | 1104 | 3757 | 505 | 7409 | 1025 |
| and a neighbour's [cutters](#neighbour-cutters): unjoined polygons before joined ones, float32 corners; a cut polygon's pieces merge only among themselves | 1103 | 3891 | 528 | 7410 | 1025 |
| and [the cut](#the-cut)'s parts finished before they are stored, merged once at the end, a clip with no corner in front empty; M2s cut the same way | 1117 | 3965 | 534 | 7497 | 1025 |
| and the cut by other objects (and the M2s') in [float32](#cut-float32); a cut polygon's pieces merge with any polygon of the group again | 1117 | 4006 | 534 | 7495 | 1025 |
| every merge tests a join by the [cross product at its two corners](#join-corners); WMO merges by surface class, not by group | 1175 | 4305 | 569 | 7589 | 1030 |
| and a WMO's own cut goes group by group, [each a list of floors cut in passes](#own-cut-passes) | 1194 | 4544 | 591 | 8001 | 1037 |
| and the cut by other objects keeps a floor's parts [in the order they are made](#neighbour-passes) | 1194 | 4556 | 596 | 8001 | 1037 |
| and the cut by other objects is [one list over the tile](#tile-list): every WMO floor cuts and is cut, in passes | 1194 | 4918 | 621 | 8003 | 1037 |
| and corners within 10 mm of an earlier one [become that one](#corner-pool), over the whole tile | **1194** | **4978** | **622** | **8042** | **1037** |

The last row is the generator now; each row's rule is a `pm4gen` flag whose default turns it on
(`pm4gen.changed_flags()` lists flags set away from their defaults, `pm4gen.reset_flags()` restores them). Of note: the cutter-plane bound alone takes 46_52 from 6270 to 6497 (the tower's roofs cross the roofs
over them); the 0.01 yd² stage-1 minimum is the PM4 polygon floor (0.005–0.02 all lose); the other-object cut gains
where FARM and HumanTwoStory placements stand close together (29_18: 36 of 42 placements).

**Stage 1 is per model, kept in memory (working, 2026-12-14).** Stage 1 runs once per WMO model, in model space: its
rings recur at the same model-space place on most placements whatever the neighbours and the tile. Stage 2 takes the
stage-1 polygons as triangle lists (each fanned from its vertex 0). The writer's finish runs on the stage-1 polygons
that become the object's own floors (`WMO_STAGE1_FINISH`: 29_19 +2, 46_52 +6, 32_23 and 29_18 one ring traded each,
5 tiles +26 / −18; the edge limit peaks at the writer's own 0.1 yd: 46_52 0.05 6804, 0.08 6808, 0.1 6811, 0.12 6734,
0.15 6638), but not on the copies the neighbours cut with: collapsing those edges too costs 29_19 438 → 435 and 29_18
3023 → 3017, while dropping their polygons under 0.01 yd² changes nothing. So the baker does not read each WMO back
from one finished per-WMO file (a PD4, known only from a 2014 client): it keeps the raw stage-1 polygons for cutting
and emits a finished copy as the object's floors. M2s get no stage 1 (fanning their merged floors loses,
[M2 floors](#m2-floors)).

**Open in this picture:** the trims along walls and the step-group rule belong to stage 1; the MSUR prefix and WMO head
rule.

What it resembles: greedy merging of triangles into convex polygons, as in the navigation meshes of the time (Snook,
Game Programming Gems 1, 2000; Tozour, AI Game Programming Wisdom, 2002), with Newell normals and floors clipped where
other walkable floors pass over them. **It is not built on the Quake BSP-compiler routines** (qbsp: `TryMergeWinding`,
`MergeFaceToList`, `MergeNodeFaces`, `ClipWindingEpsilon`, `SubtractBrush`), whose cut-by-every-side and vertex-0 habits
it shares in outline: each routine, put in place of the fitted one (`pm4qbsp.py`), loses on the controls
([Ruled out](../../../docs/PM4.md#ruled-out-do-not-retry), "qbsp routines"). The directed merge, the receiver's vertex 0 kept and the
fragments in plane order are the bake's own.

How Tozour's recipe maps onto WoW's data (`pm4navmesh.py`): the floor is the walkable collision faces (WMO `F_COLLISION`
or render without detail, M2 collision of 1 yd² or more; 53°); the obstacles are not wall footprints but the walkable
faces less than 2 yd overhead, subtracted in xy (an agent's height), since WoW's collision has no closed solids to test
against (the inside-solid rule is ruled out); the regions are the WMO groups, so polygons stop at portals; the merge
order is the exporter's MOVI order; the tile is the ADT, clipped with Sutherland–Hodgman. His greedy merge is
pm4gen's: rerun on its own output it joins nothing more (one pair on 29_19). His second pass, the 3→2 merge, is not
in the bake ([Ruled out](../../../docs/PM4.md#ruled-out-do-not-retry)).

## Rules replaced on 2026-12-22

### Frames, links and the cut's arithmetic, as recorded before the bit-exact rules (2026-12-22)

Replaced by the frame routine, the portal algorithm and the exact placement (docs/PM4.md, "MSUR", "MSLK", "MSPV, MSPI").

**MSUR.** 0x04 | f32[3] | unit normal: the polygon's **Newell normal** | Verified: 99.8% within 0.5°; 0x10 | f32 | plane distance through **vertex 0** (d = −n·v0) | Verified: 48315/48316 within 0.01 yd (polygons are not exactly planar)

**Which links exist (flags 1, 2, A solved; 4, C partly; `pm4gen.link_floors`).** For polygon A's edge e and another polygon B:

1. **Walls.** Every floor edge carries a vertical wall, 2 yd high. Only B's edge f most opposed to e counts.
2. **Portal.** f's wall is clipped to e's ends and to 0–1.0 yd in front of e, and laid on e's plane; the portal quad is what both walls cover: its bottom the higher
   floor edge, its top the lower one + 2 yd (hence no link over a step of 2 yd or more at either end). Spans agree with the recorded quads within 1 cm on 89–100% per flag and tile. Two edges that
   open from a common corner (wedge links) come out of this.
3. **Flags.** 1 a complete shared edge; 2 both ends of f within 0.1 yd of e's plane; else 4; + 8 when B is more than 0.5 yd higher. An edge with a flag-1 link takes no other link, and a pair has one link each way.
4. **Line of sight.** Links other than flag 1 need a clear line from both polygons' centres (MSCN), **1/3 yd up**, to the middle of the portal quad, for the portal of
   each direction. Collision faces block from both sides; terrain does not block. On 18 WMO models 0 of 6191 recorded pairs are blocked at 1/3 yd; at 0.30 / 0.32 / 0.35 / 0.36 yd 74 / 24 / 5 / 9 are.
5. **Cover (stands in for a rule we lack).** A gap link (4) is refused when its portal's middle lies in the portal of a collinear link on the same edge, on either side: 5994 wrong and 46 right ones go.

Fed with the file's polygons, polygon points and all objects' collision, whole tiles (directed links, right / recorded, then right / predicted; `link_score.py` scratch, `pm4diff.py --stage mslk`; fitted on 18 models of these tiles):

| tile | flag 1 | flags 2, A | flags 4, C |
|---|---|---|---|
| 32_23 | 2730 / 2730, 2730 / 2730 | 1707 / 1723, 1711 / 1752 | 231 / 245, 227 / 260 |
| 29_18 | 5232 / 5232, 5234 / 5234 | 9411 / 9431, 9426 / 9636 | 479 / 497, 462 / 646 |
| 29_19 | 754 / 754, 752 / 752 | 1217 / 1222, 1222 / 1241 | 43 / 46, 40 / 71 |
| 46_52 | 11746 / 11746, 11748 / 11756 | 9326 / 9399, 9331 / 9509 | 1358 / 1453, 1351 / 2269 |
| 60_1 | 2192 / 2192, 2192 / 2192 | 165 / 165, 165 / 176 | 69 / 73, 69 / 78 |

- **The same links decide which floors stay:** [no link, no floor](../../../docs/PM4.md#removed-floor).
- The centre is the recorded one: with exact centres (without the triangles' 0.33333 shift) the precision of flags 2 and A on 46_52 falls from 0.981 to 0.903. The floor drop runs earlier, in model space, where there is no shift.
- **Open:** a third of the predicted gap links are wrong. Best witness: the footbridges 32_23 uid 1113551 and 1113552, identical polygons, different links (positions in the object's MSUR list: 29–66 and 50–66 only on the second, 29–84
  only on the first, 53–84 on both; `link_h10.py`, `link_h11.py` scratch). About 2% of the predicted collinear ones are wrong too.

**Order and ids (verified).** In a polygon's window the flag-1 links come first, then the others by edge index (95.7%);
connection ids are numbered in order of first use along MSLK (309/309).

#### MSPV, MSPI

Portal quad vertices and u32 indices: vertical 2-yard quads on the shared part of an edge, where the crossing is not a
clean shared edge (partial edge, step, non-collinear edge). Not collision.

#### MSCN: path graph points

Count = `len(MSUR) + number of MSLK connection ids` (309/309).

- `MSCN[len(MSUR) + id]`: the connection's portal centre, within 0.001 yd (32538/32538).
- `MSCN[i]`, `i < len(MSUR)`: polygon i's centroid, on the final polygon:
  - **triangles:** `(a + b + c) × 0.33333` (xyz), which scales the stored coordinates by 1 − 10⁻⁵ (the "shift": −0.0054
    yd per tile index); the **exact mean for a triangle made by a cut** (M2s: 32_23 152 of 154, 29_18 114/114, 29_19
    50/51 within 0.003 yd; `verify.py`). WMO triangles with a cut corner use either: WMO floors are cut at two stages and
    the exact mean marks pieces of the later one. In the generator, a corner introduced by another object's cut must
    survive the tile clip, weld and short-edge collapse. On 29_18 this recovers 82 triangle points and on 29_19 11.
    Marking every touched triangle as cut loses two points on each tile.
  - **4 or more corners:** the centroid of the triangles the merge joined, weighted by their 3D areas (not the outline's
    area centroid): xy within 0.006 yd on 46_52 1541 of 1730, 32_23 290/335; z 81–83% at best. A stage-2 polygon takes
    the stage-1 polygons wholly inside it as sources (32_23 436 of 515). If another object trims or removes any fan
    triangle, the centroid uses the surviving pieces of that ring. This recovers 31 points on 29_18 and four on 29_19
    within 0.006 yd. For 29_19 MSUR 100 the error falls from 0.932 to 0.001 yd. Some points are 0.01–0.02 yd off; a few outliers
    reach 10–28 yd (`docs/PM4-odd-cases.md`).

**It runs in float32 stored coordinates (stage 2).** Every operation is rounded: an edge's plane is its perpendicular times
the reciprocal of its length, through the edge's **first** corner, distance (nx x + ny y) − d; a crossing is p + (q − p) t with t = sp / (sp − sq); the floor's plane is the
Newell normal of the corners relative to vertex 0, the clearance plane that plane through vertex 0 raised 2 yd straight up.
**Order of the sums (`PLANE_DOT_ORDER`):** n · q = (nx x + nz z) + ny y, |n|² = (z² + y²) + x². MSUR's stored distances and normals have it too: bit for bit 1685 of 1900 and 2728 of 3000 polygons, against
1549 and 2329 with x, y, z in order. 29_18 +62 / −36, 29_19 +8 / −7.

- On the first cuts of the [tile list](../../../docs/PM4.md#tile-list) (29_18) 1002 of 1817 new corners equal the file's bit for bit and 1668 are within 3 mm; no other form of any step scores higher (41 variants, `bits7.py`
  scratch).
- By line (cuts from original vertices only): a cutter side with both ends original corners 80% exact, one end 61–66%, none 58%, a level line (0 or 2 yd) 40%, a corner that
  coincides with a corner of the clipped cutter 12% (`bits6.py`). So the open part is the clipped cutter's own corners and the height planes.
- The own cut in float32 model coordinates (`WMO_CLIP_F32`) changes next to nothing (29_18 +2, 46_52 +4 / −4); not adopted.

**MSCN points**
- 4+ corners: the outline's area centroid (float64, float32 shoelace or fan sums), the vertex mean, untrimmed source
  triangles; weights by xy area (46_52 1404 against 1541), the outline's fan with 3D areas (1444); a float32 sum (no
  change). z: the plane at the centroid 72%, the vertex mean 52–78%, the 3D area centroid 80% (best: the fan weighted by
  xy area, 81–83%).

### Small corners and the polygon order, as recorded before

<a id="small-corners"></a>**WMO polygons lose their small corners: |a × b|² < 0.001 (verified in the files; `pm4gen.EAR_MIN_CROSS2`,
`WMO_EAR_DROP`).** a and b are the corner's two edges in 3D, so the corner's triangle is under √0.001 / 2 = 0.01581 yd².
Over the corpus without 22_18, WMO polygons of 4 or more corners have about 4 corners per 5e-5 yd² below that and about 20
right above it (bins from 0.01575: 6, 10, 18, 22, 22, 22), while whole triangles go on down to 0.01 yd² and M2 polygons
show no step. Tile 22_18 has three quarters of the exceptions (1,196 of 1,620 under 0.016 yd²; unexplained). The generator does it in
stage 1, after the short edges are collapsed, the smallest corner first, while more than 3 are left, and on the own cutters
before the cut; stage 2 does not do it: small corners made there stay (29_18 polygons 681, 656, 527 and 1636, the same 5-gon with a
0.012 yd² corner; 948, 1825, 166). 32_23 1081 (+11 / -1), 29_18 3609 (+44 / -4), 29_19 493 (+4 / -2), 46_52 7134 (+63 / -5),
60_1 1024. The same limit holds for the source faces: walkable triangles under it are neither floors nor cutters (`WMO_SOURCE_MIN_AREA`; 0.01 before:
+27 / -0 over the five tiles; 0.0145-0.0165 the same, 0.0175 -14). Against it: one HumanTwoStory triangle (29_18 polygon 4630, model (8.157, 4.606) (8.157, 7.155) (8.068, 4.953); 7
placements), which contains the small corner of our stage-1 polygon.

**MSUR order (working).** A short prefix, then the main body. Within an object, MSUR follows the merge's seed order.

- **The prefix holds re-cut polygons:** all 16 prefix polygons of 32_23 have a corner off their own model's vertices
  (the body: 507 of 1882), most lie against or link to another object (the sheds and wagons against the houses). On
  29_18 and 29_19 it is the start of the [cut list](#corner-pool); 32_23's prefix is not checked against it.
- **The M2 section is a deque.** On 32_23 the M2 polygons run in descending MDDF order (rows 67, 65, 63, 24, then
  11 down to 1), then ascending (rows 0 to 81), then the WMOs in MODF order. The descending head holds exactly the
  polygons the cut changed (37 of 37 generated head polygons come from cut floors, the 469 body ones from uncut floors;
  `verify.py`), each object's in reverse generation order: the writer appended uncut polygons and pushed each cut piece
  onto the front. 29_18 and 29_19 put the WMOs first in the same shape (a descending head, then ascending), with the M2
  deque after them. On 29_18 the WMO head is what other objects cut: 1496 of 1497 matched
  cut polygons are in it ([the cut list as it ends](#corner-pool)).

### The recipe before the rewrite

The recipe as far as the files pin it down; the subsections give the evidence.

1. **WMO floors** (per model, then per placement, [How the generator was built](../../../docs/PM4.md#how-the-generator-was-built)):
   1. take the collidable faces (`F_COLLISION`, or `F_RENDER` without `F_DETAIL`) and keep the walkable ones; under
      the group's own liquid also faces more than about 1.5 yd down (bit 0x04); in a file whose MOHD flags lack 0x2
      (the vanilla-era files) a walkable face with MOPY 0x40 and without 0x08 is neither floor nor cutter; a face under
      0.01581 yd² (|cross product|² < 0.001, as for [small corners](#small-corners)), or a collision-only face (no 0x20) thinner than 4 cm (2 × xy
      area / longest edge), is neither floor nor cutter;
   2. merge them into convex polygons, only faces of the same surface class (interior or exterior group, MOGP 0x8000), a join tested
      by the [cross product at its two corners](#join-corners) ([Merging](#merging));
   3. cut each merged polygon under the WMO's own merged floors ([the cut](#the-cut)): its walkable faces 5 cm wide or more, merged
      as in step 2, a merged cutter under 0.01 yd² not cutting. One WMO group after the other, each
      [a list of floors cut in passes](#own-cut-passes).
      Then merge all pieces again, in the order that list ends in; drop step groups the merge makes into a single polygon ([Removed floor](#removed-floor));
      then the writer's finish on each polygon (edges under 0.1 yd collapsed, small corners dropped, polygons under 0.01 yd² dropped;
      [Small corners](#small-corners)), as if
      stage 1 were written to a per-WMO file and read back ([How the generator was built](../../../docs/PM4.md#how-the-generator-was-built));
   4. per placement: fan each polygon from vertex 0, place in float32, merge the fan triangles again (the same shapes the
      WMO cuts other objects with), [in passes over one list for the whole tile](#tile-list) cut those polygons whole under the other objects' floors with [the same cut](#the-cut), one
      object at a time in placement order (a WMO cuts with its stage-1 polygons, float32, fanned and merged again,
      [the ones that merge did not join first](#neighbour-cutters), an M2 with
      its merged triangles; of two coincident floors the higher stays); a cut polygon's pieces whole and the uncut fan
      triangles: clip to the tile, drop pieces under 0.01 yd², merge as in step 2; collapse edges
      under 0.1 yd, drop polygons under 0.01 yd²; last, over the whole tile, [one corner per 10 mm](#corner-pool).

   Placement: `world = Rz(rot[1] + 180°) · local + position`. The WMO's own doodads (MODD) are not used, in any doodad
   set.
2. **M2 floors.** The walkable collision triangles of the MDDF placements (full rotation, float32 stored coordinates)
   of at least 1 yd², as class 3 with key 0; clipped to the tile and merged; [the same cut](#the-cut) under one another, then under the other
   objects' merged floors lowest first; merged again;
   edges under 0.1 yd collapsed and polygons under 0.01 yd² dropped; lone polygons kept ([M2 floors](#m2-floors)). Cut pieces go to the front of the
   list.
3. **Plane.** Newell normal, d through vertex 0.
4. **Adjacency.** MSLK per edge (flags from geometry), portals on partial or stepped edges, connection ids shared by
   both directions, across objects, states and tiles. Which candidates become links is open.
5. **Graph points.** MSCN: centroids (triangles × 0.33333, exact for cut pieces; others the 3D-area centroid of the
   merged triangles), then portal centres in id order.
6. **Terrain.** Per 1.04-yard cell: slope (per 2 × 2 square, 53°), MH2O liquid and depth, object cover (2 yd band or
   inside; ADT holes), objects in water (0x20); a minimal quadtree per chunk, written root-first then depth-first.
7. **Contacts.** MPRL: per walkable leaf and polygon within reach, one point (nearest cell to the MSCN point; inside, or
   the foot on the furthest-outside edge line), kept within the height bands above; leaves in depth-first order.

### Removed floor

Some walkable collision floor gets no polygon (4–5% on the Westfall buildings). Three rules:

**1. Covered floor (verified; the cut: working).** Floor with a **walkable face 0.1–2 yd above it** is removed; only
walkable faces count. In the generator this is the cut ([Cuts inside floors](#cuts-inside-floors)), with the object's
own merged floors as cutters at their least-squares planes. Floor edges follow the line exactly 2 yd under a sloping
walkable face, the side with more room kept.

**2. Inside solids (not used).** An 8-ray inside test flags much of the remaining removed floor (under walls, benches),
but once rule 1 cuts exactly, dropping or cutting by it costs more than it gains (32_23 692 / 664–679 against 716), and
across objects it fails (the roof of WestfallShed 1113214 runs through a wall and is kept). Left out.

**3. Lone polygons (working; `walk_groups.py`, `verify.py`).** Join an object's walkable pieces into **step groups**: a
point of one within **0.5 yd** in xy of the other, at most **1.6 yd** higher or lower, with no collidable face across
a level segment 0.6 yd above the higher point; the terrain is one more node. **A group the merge makes into a single
polygon is removed** (125 of 129 one-polygon groups dropped; 315 of 319 larger groups kept). Measured limits: step
1.59–1.62 yd (the barracks battlements: outer squares 1.62 yd above the floor dropped, inner ones kept; Human_Barracks
48_37 uid 1138381, dropped (−3113.1, −8888.2, 194.8), kept (−3114.7, −8875.9, 194.8)), gap 0.25–0.70 yd. Exceptions:
GuardTower's two 9.2 yd² tops kept, WG_Gate01's ramps dropped.

**Still open:**

- **MOPY 0x40 (working, by file).** The client ignores 0x40 faces in walkable-only queries. In the vanilla-era files
  (MOHD flags 0) walkable 0x60 faces are almost never floor (lone 0x60 triangles: 2 of 443 under a recorded ring); in
  the Northrend files of 46_52 (MOHD 0x3 / 0x7 / 0xF) they are (471 of 774). The generator leaves them out as floors
  and cutters where MOHD lacks 0x2 (+154 / −56 with the cutter merge, 329 fewer polygons); collision-only 0x48 faces
  stay floors (10 of 17). Exceptions: HumanTwoStory's three walkable 0x60 triangles are floor and cut in the file
  (about −20 over its placements); ND_WinterOrc_Stables has MOHD 0 and no change. [Controls](#cutters-merged-as-floors-mopy-0x40-by-file-era-december-13).
- **Narrow and low pieces.** The barracks' ground-floor strips, peg and post tops. A clean pair on
  Westfall_HumanTwoStory (32_23 uid 1113033, `camGoto 4612.0 -362.0 287 0 -60`): two ledges at z 277.87 along the
  same wall; the file keeps t1782 + t1783 (polygon 1049, 0.33 yd wide, MOPY 0x08) and drops t541 + t707 and
  t558 + t559 (0.23 and 0.30 yd wide, MOPY 0x20); the generator keeps both.

What was tried for whole pieces and failed: [Ruled out](../../../docs/PM4.md#ruled-out-do-not-retry).

### Merging

**The directed merge (working).** For a convex pair of adjacent triangles, each far corner's distance to the other's
plane: merged pairs have the smaller distance at most 1/6 yd (1,860 of 1,862), separate pairs exceed it (all 1,351).
The simulation:

- visits faces in **MOVI order**; WMO faces join only faces of the same **surface class**: interior or exterior group (MOGP 0x8) and
  MOGP 0x8000, the two bits MSUR stores per polygon (`WMO_MERGE_CLASS`; per WMO group before: with the corner test below 32_23 1156,
  29_19 549 against 1176, 561). 29_18's file joins floors of different groups; M2s are one class;
- tries the receiving polygon's edges in cyclic order from vertex 0; earlier polygons stay available to be absorbed;
  the receiver keeps its order after the splice;
- requires every donor corner within 1/6 yd of the receiver's Newell plane through vertex 0;
- requires at most 10 corners and tests the **two corners a join makes**<a id="join-corners"></a> by one number (2026-12-22, `MERGE_CROSS`,
  `pm4gen._join_turns`): the cross product a × b of the corner's two edges, both laid straight down on the receiver's plane. Under
  **−0.001 yd²** the corner bends inward and the join is refused; under **√0.001 = 0.0316 yd²** (|a × b|² < 0.001, the
  [small corner](#small-corners) limit) it is straight and dropped; the other corners are not looked at again. T-junctions are not kept
  (MSLK's partial links cover them). One rule for every merge, WMO and M2; it replaces the 0.2 mm inward limit (`STRICT_EPS`) and the
  7 mm (WMO) and 1 mm (M2, own cutters) straight tolerances, and the small-corner pass over the own cutters. 32_23 1117 -> 1156 (+39 / -0), 29_19
  534 -> 549 (+21 / -6). Both limits are sharp (32_23 / 29_19 / Hut03 + Hut04 + Tower, 1176 / 561 / 1464 with the class rule): inward 0.0001 1139 / 537 / 1464,
  0.0005 1156 / 554 / 1467, 0.002 1148 / 534 / 1447, 0.003 1132 / 530 / 1438; straight 0.01 1134 / 539 / 1443, 0.02 1146 / 548 / 1457, 0.028 1162 / 561 / 1464, 0.035
  1173 / 561 / 1417, 0.045 1147 / 561 / 1385. It also gives the three stage-1 polygons of the HumanTwoStory bench (t448 + t450 + t451 + t453, t452 alone,
  t438 + t446 + t447 + t449; `verify.py`), which the 0.2 mm limit did not. An example of a dropped corner: Westfall_Barn 32_23 uid 1113039, local
  (−4.124, −9.996, 1.861), world (4498.93, −93.19, 270.27) (`camGoto 4498.9 -93.2 295 0 -60`), 4.5 mm outside the line from (−0.020,
  −9.992) to (−4.815, −9.991): the file's polygon 602 has the other fan of the triangle left after dropping it, and no
  file polygon covers the 0.0116 yd² sliver. Over the corpus, WMO polygon corners 0–5 mm from straight are rare (72
  per mm against 231 per mm at 10–20 mm, rising smoothly in between), M2 corners are not (54 against 56; `verify.py`);
- in stage 2, drops input triangles (fan triangles after the cut and the tile clip) under 0.01 yd² before merging
  (`WMO_FAN_MIN_AREA`; Barn polygon 601: the 0.0036 yd² first fan triangle of t22 + t23 stays out);
- joins across render seams: adjacency is by position, not by MOVT index (refusing edges whose two triangles use
  different MOVT vertices, `WMO_SEAM_ADJACENCY`: 32_23 878, 29_19 322, 60_1 999 against 932 / 351 / 1008). The bake
  worked on position-welded geometry, not on the exported render vertices.

Found on the three barracks (48_18, 48_37, 50_29): the same rooms in different triangle orders give PM4 floors that
differ exactly where the orders differ. Global orders (longest edge, largest area), breadth/depth-first growth,
normal-angle limits, ear clipping and Hertel–Mehlhorn do worse.

A match requires the same corner count, winding and every XYZ corner within 0.006 yd, one-to-one.

**No merge pass after the last merge (verified, `python -I pm4navmesh.py 32_23 29_19`).** The file is not merge-maximal:
89 pairs of floor polygons of one object (32_23; 29_19 36) share a full edge and would pass the merge test. pm4gen's
output has as many (88; 38) and leaves the same pairs apart: of the file's pairs whose two polygons it reproduces, 81 of
81 (29_19 20 of 20). They are pairs that become joinable only after the merge (cuts by other objects, the tile clip,
the edge collapse) or that stand in different WMO groups, so the bake ran no clean-up merge, 3→2 merge or second pass
at the end.

**Lead: mixed materials (open; `material_mix.py`).** Missed file polygons over 5 or more triangles lie on two or more
MOPY materials far more often than matched ones (32_23 57% of 35 against 29% of 24; 29_19 65% of 26 against 15% of 20);
at 2–4 triangles there is no difference. Almost all are a render material plus 0xFF, the collision-only faces, which
the 3.3.5 exporter puts in one block at the end of MOVI (13 of 13 groups on 32_23). On these floors the render faces are
thin strips along the walls early in MOVI and the interior is a collision-only fan (HumanTwoStory group 3, z 4.26: render
t1555–t1566 at MOVI 14–173, collision-only from 1371), so the misses sit where a few render strips seed polygons that
swallow long collision-only fans; the material is a marker of that shape, not a merge rule. Their merge order, their
connection, merging per material, 0xFF faces alone and one-way donor rules all lose (Ruled out); the 0.6 models have the
0xFF faces too. `python -I material_mix.py 32_23 --list` gives the cases with `camGoto` lines; HumanTwoStory 1113033
polygons 1042 and 1053 (11 and 9 triangles, material 8 + 0xFF) are the clearest: the file's 1042 is a fan of one stage-1
polygon with vertex 0 at local (19.688, −7.751, 4.261), the first corner of t1561, t1562 and t1728, while the generator's
polygon there grows from t1560's strip.

**The re-merge after the stage-1 cut takes the cut pieces first (working, 2026-12-08; `WMO_CUT_PIECES_FIRST`).** The
pieces go into the merge with every cut piece ahead of the uncut polygons, the cut pieces ordered by the first own
cutter that cut their source polygon, then by the last cutter in ascending order, stable within ties. The M2 section of MSUR puts cut
polygons in front. Found on the stage-2 joins of the uncut misses (32_23: 29 of 75 are a union of the generator's own
stage-2 inputs, 20 of them over-joined): on Westfall_Human_FarmB 32_23 uid 1113038 (polygon 1859 at
(4523.4, −169.1, 270.8), `camGoto 4523.4 -169.1 295 0 -60`) the file keeps fan triangle 0 of the big floor polygon
alone and gives triangle 1 to a neighbouring cut polygon, which needs that polygon to come first. The rule makes
1859, 1861, 1862 and 1863 (1857 and 1858 still miss); 32_23 gains 19 and loses 1 (Westfall_Stable 1103922 polygon
857). Against the first-cutter order alone, breaking ties by last cutter gains 11 recorded rings and loses two across
the five controls. Both losses are Tuskarr Hut01 polygons 1758 and 1759 on 46_52. [Placement counts](#the-controls)

**One generator (2026-12-07).** A second WMO pipeline was built independently (deleted after 66b12542:
`wmo_floor_merge.py --overlap`, `wmo_placement_fan.py`, `scratch_*.py`) and folded into `pm4gen`. That covers the
0.1 yd edge collapse, supported sides, the removed part bounded by the cutter's own plane (46_52 6270 → 6497), the
0.03 yd gap guard as the stage-1 lower bound, and the re-merge after each cutter.

| WMO floors | 32_23 | 29_19 | 46_52 | 60_1 |
|---|---|---|---|---|
| the other pipeline (`--other-objects --plane-epsilon .01`) | 903 | 342 | **6515** | **1009** |
| `pm4gen` | **1008** | **414** | **6682** | 1008 |

Its remaining parts made no difference in `pm4gen`:
- protect-cuts (`WMO_PROTECT_CUTS`);
- the 0.01 yd plane snap (`CUT_EPS`);
- vertex-0 anchoring (`WMO_ANCHOR_V0`);
- cutter planes through vertex 0 (`WMO_CUT_PLANE`, which lost);
- its edge-walk order, which `pm4gen._split` already does;
- its blocker gate (a minimum gap under 1.9 yd), which was a diagnostic only.

Its 16-polygon lead on 46_52 is gone since the 7 mm straight tolerance.

### Cuts inside floors

- **The ADT tile border (verified).** Sutherland–Hodgman clipping of the placed outline against the tile, height
  interpolated along crossed edges. The clip walks each edge from its start vertex so a piece's vertex 0 stays first
  (`pm4gen.tile_clip_ordered`), and runs **before the merge** (IronStump04, 29_19 uid 1099041: the clipped triangle's
  far corner is 0.1696 yd from the receiver's plane, over 1/6, so it stays apart as in the file).
  The stored clip plane is `float32(index * float32(1600 / 3))`. The two rounding steps reproduce all 48 measured
  WMO boundary edges at index 61 on 60_1 and all 30 at index 52 on 46_52. Rounding only the product shifts each
  plane by 0.001953125 yd. At the shallow crossing shared by DragonIsles_C polygons 517 and 518, that changes the
  corner error from 0.000017 to 0.006957 yd. Correcting the plane alone gains seven rings on 60_1 and eight on 46_52,
  at the same prediction counts.
<a id="neighbour-cutters"></a>
- **The order of a neighbour's cutters (2026-12-22; `OTHERS_CUTTER_JOINED_LAST`, `OTHERS_CUTTER_SNAP32`, `OTHERS_MERGED_KEY`).** The
  cutters of one object act in the order of the list its last merge leaves: the polygons that merge did not join, then the
  joined ones, each half in seed order. 29_18 3757 -> 3891 (+211 / -77), 29_19 505 -> 528 (+25 / -2), 46_52 +1, 32_23 -1,
  60_1 0. Without it 3782 / 515, without the float32 corners 3883 / 521, without the separate merge of a cut polygon's
  pieces 3871 / 525. 29_18 emits 5970 polygons (5791 before; file 5734). Evidence:
  - on the verified stage-1 polygons under up to five acting cutters, the best of all orders gives about 160 of 351 recorded
    rings, seed order 115 (`perm.py` scratch); where an order gives every ring of a polygon, the pairs do not contradict
    each other (about 25 pairs, few seen twice), as one list per object would give;
  - other orders, with the float32 or stage-2 cutter shapes and the separate merge (3786 / 518 in seed order): area ascending
    3861 / 522, corner count 3853 / 522, uncut polygons first / last 3793 / 517, 3793 / 519, joined then by corner count
    3853 / 522; by the part over the receiver (area, height, distance, share) 3723-3775. Reversing it for the stage-1
    polygons before the fan loses 62 on 29_18. The order of the objects still hardly matters.
  - M2 floors 530 -> 528 on 32_23: two corners of shed 1113214 the M2 cut had 4 mm off are now 11 mm off.
  - Open: 29_18 msur 6, 174, 177, 774, 795, 970, 1462, 1463 and 1979 have an edge where the receiver crosses the
    **whole** cutter's plane (Newell normal through vertex 0, within 2 mm; the plane of its part over the receiver is 3-9 cm off).
    None is matched.
  - The separate merge of a cut polygon's pieces (`OTHERS_MERGED_KEY='poly'`) is off again: it stood in for the missing float32
    corners (next entry).
<a id="cut-float32"></a>
- **The cut runs in float32 stored coordinates (2026-12-22; `OTHERS_CLIP_F32`, `M2_CLIP_F32`).** Every operation rounded: an edge's
  plane is its perpendicular times the reciprocal of its length, through the edge's **first** corner, distance (nx x + ny y) - d;
  a crossing is p + (q - p) t with t = sp / (sp - sq); the floor's plane is the Newell normal of the corners relative to vertex 0, the
  clearance plane that plane through vertex 0 raised 2 yd straight up. 29_18 3965 -> 4006 (+117 / -76), 46_52 7497 -> 7495 (+1 / -3),
  29_19 +8 / -8, 32_23 and 60_1 0; M2 floors 32_23 527 -> 534, 29_18 222 -> 218. Evidence:
  - new corners of 29_18 floors with one acting cutter, equal to the file's bit for bit (`bits3.py`, `bitclean.py` scratch): exact
    arithmetic 64 of 432, float32 173 of 431; with receiver and cutter made of original model vertices only 24 and 84 of
    184. Lower: world coordinates, the edge's second corner, dividing by the length, sums kept in double (109 or less), the two other
    crossing forms, the height planes clipped first.
  - the file merges pieces of different floors: of the settled pairs our merge would join, 34 are one file polygon and 7 are two, and at all 7
    a shared corner bends 0.3 to 6.7 mm inward in the file, where exact arithmetic puts it on the line.
  - Open: over half of the new corners are not bit exact yet, mostly one float32 step in xy. A WMO's own cut in float32 model
    coordinates (`WMO_CLIP_F32`): 29_18 +2, 46_52 +4 / -4, 32_23 and 60_1 0; not adopted.
<a id="the-cut"></a>
- **The cut is one polygon clip (2026-12-22; `pm4gen.clip_cut`, `WMO_CLIP_CUT`, `OTHERS_CLIP_CUT`).** For a floor polygon P and a
  cutter C, both as 3D rings:
  1. clip **C** by the vertical planes through P's edges in ring order, then by P's plane (Newell normal through vertex 0; keep
     what is above) and by that plane moved up 2 yd (keep what is below): Sutherland-Hodgman, C's own corner heights,
     distances along the plane's normal, a corner within **0.05 yd** of a plane on it (`CLIP_EPS`);
  2. a clip that leaves no corner more than 0.05 yd in front of the plane leaves nothing, also when every corner is on it: no cut;
  3. split P by the vertical plane through each edge of what is left, in that ring's order, with the same 0.05 yd; the outer
     part goes through the writer's finish (3D edges under 0.1 yd, area under 0.01 yd²) and is kept, what is inside all the
     edges is removed (`CLIP_FINISH`);
  4. the parts of one floor merge once, after its last cutter (`CLIP_REMERGE='end'`). A cutter the finish would drop does not
     cut, nor does one whose corners are all corners of P.

  Steps 2 (second half), the finish and 4 came second (2026-12-22): 32_23 1103 -> 1117 (+20 / -6), 29_18 3891 -> 3965 (+88 / -14),
  29_19 528 -> 534 (+7 / -1), 46_52 7410 -> 7497 (+108 / -21), 60_1 0. In the replay 8325 -> 8384; without the empty clip in the
  clip / in the splits 8345 / 8351, without the dropped cutter 8364, 0.105 yd instead of 0.1 in the finish 8352. They replace the
  mean-height test (0.01 yd) of the first version, whose numbers follow.

  One tolerance replaces what had been fitted separately: the 5 cm removed width, the 4 cm rest width, the strip beyond the
  2 yd line, the splits along the removed part's supported sides only, the clipped-outline split order, the cutter's
  least-squares plane, and every traced special case (cells, bends, corner grazes, rims, cap points). Before, the cut found the removed part
  by clipping P by the cutter's sides. Evidence:
  - five tiles: 32_23 1104 (+28 / -8), 29_18 3757 (+236 / -108), 29_19 505 (+23 / -12), 46_52 7409 (+356 / -88), 60_1 1025
    (+2 / -1); the own cut alone 32_23 1104, 29_18 3631, 29_19 493;
  - the constants became sharp. Replay of every own cut on its captured inputs (`rpcap.py`, `rpscr.py` scratch: 11001 receivers in
    6 s; recorded rings made, 8315 with the 0.03 yd height test): clearance 1.99 / 1.995 / 2.005 / 2.01 yd 8113 / 8164 / 8167 / 8106 (the old cut was flat from 1.9 to 2.05);
    `CLIP_EPS` 0.048 / 0.052 8301 / 8276, in the clip alone 0.04 / 0.06 and in the splits alone 0.04 / 0.06 lose too;
  - the ring order is C's as clipped, from its first corner left: starting one edge later or earlier 7108 / 7088 against 8261,
    reversed 6917 (before the last two steps below).

  Steps of the replay, each on top of the last: the old cut 8075; C clipped by P instead of P by C 8122; C's real corners instead
  of its fit plane 8191, without the strip and rest-width rules 8197; P's Newell plane through vertex 0 instead of its fit plane 8261; heights along the normal 8278; split
  along every edge of the clipped ring, not only those on a side or height of C 8315; the height test at 0.01 yd instead of 0.03 8333; no 5 cm width 8325.
- **M2 floors use the same cut (2026-12-22; `M2_CLIP_CUT`).** The placement's walkable triangles of 1 yd² or more, clipped to the tile, merge
  first; those polygons cut one another, then the other objects' floors cut them, lowest first. 29_18 214 -> 222 / 232 (232
  polygons emitted, 244 before), 32_23 528 -> 527, 29_19 82 / 82. The 0.005 yd² minimum, the 4 cm width and the 0.1 yd depth
  of the older cut (`subtract_cut`) are gone. Open: shed 1113214 (none of its 6 checked polygons), beam post 2216.
  Losers (sum of the three tiles; this rule 830 before the finish was added, the older cut 826): the triangles cut unmerged 807,
  with a 0.05 yd height minimum 809; `subtract_cut` on the merged polygons 830 (239 emitted); polygons cutting themselves without
  step 2 756; own cutters before the tile clip 828; `CLIP_EPS` 0.04 / 0.06 829 / 832; other cutter orders 828-831.
<a id="own-cut-passes"></a>
- **A WMO's own cut goes in passes over one list (2026-12-22; `WMO_OWN_INPLACE='passes'`, `pm4gen._own_cut_passes`).** One WMO group after the
  other. A group's merged floors are one list in seed order, and each both cuts and is cut:
  1. a pass walks the list; a floor that an entry cuts leaves it, and its parts go to the **front**, where this pass does not look
     again: one cutter per floor and pass. Passes repeat until nothing cuts;
  2. the first entry that cuts wins: the finished floors of the earlier groups, then the uncut polygons, those the merge never joined
     before the joined ones (as for [a neighbour's cutters](#neighbour-cutters)), then the parts in the order they were made;
  3. a finished group's floors are merged (input by polygon; one polygon's parts by the first of its corners they hold) and cut the
     later groups' floors as merged, the ones never joined first.

  The merge after the cut takes the list as it ends (front pieces first), so no separate order of the cut pieces is needed. Gain over
  the merge rules alone: 32_23 1175 -> 1194, 29_18 4305 -> 4544, 29_19 569 -> 591, 46_52 7589 -> 8001, 60_1 1030 -> 1037; both steps
  together 32_23 +93 / -16, 29_18 +568 / -30, 29_19 +63 / -6, 46_52 +631 / -125, 60_1 +13 / -1. Without any ring score: our output then follows the file's MSUR order in 0.980 of the
  neighbouring steps on 32_23 (0.864 before) and 0.951 on Hut01, Hut04 and Tower (0.764) (`ordck.py` scratch). It replaces the cut by group
  with finished cutters (`WMO_OWN_INPLACE='group'`) and the order by first and last cutter (`WMO_CUT_PIECES_FIRST='first_last'`).
  Every part is needed; each changed alone (32_23 / 29_19 / Hut03 + Hut04 + Tower against 1195 / 583 / 1619, before the float32 cut by others):
  - parts visited in the same pass 1184 / 561 / 1576; every cutter in one pass 1173 / 554 / 1565; parts left in the floor's place 1161 / 570 / 1534;
  - cutters as they stood when the pass began 1191 / 583 / 1532; uncut cutters 1172 / 583 / 1505;
  - no groups (one list per WMO) 1183 / 554 / 1619 and 29_18 4142 of 4449 (+0 / -307), its parts ordered by group 1195 / 554 / 1619, 4152; finished floors not merged 1195 / 565 / 1619 and 29_18 4247 of 4449; not unjoined first 1195 / 557,
    29_18 4173; the parts in list or seed order 572, 29_18 4354.
  - Unjoined, joined, then parts is the order in which a program would create them if each join and each cut makes a new polygon at the end of one
    pool (working). Slots freed by a cut are not used again: taking them last, first or lowest freed first, freed before or after the parts are made,
    32_23 1194-1196 and 29_19 591 (1194, 591 without), Hut03 + Hut04 + Tower 1544-1555 against 1619.
  - Open: WetlandsFootbridge01 (32_23 uid 1113551, 1113552) alone wants the parts before the uncut polygons (+9 / -3 on each; no other model of
    32_23 or 29_19 changes). The 46_52 models without the Fortress lose with it, 3812 against 4000 of 4779. Parts before the joined polygons: 1194 / 591 / 1560.
<a id="tile-list"></a>
- **The cut by other objects is one list over the tile (2026-12-22; `OTHERS_CUT_LIST`, `pm4gen._tile_cut_list`).** The placed floors of all
  WMOs, in object order, are one list; each both cuts and is cut, never by its own object:
  1. a pass walks the list; a floor that an entry cuts leaves it, and its parts go to the front, the last made first, not looked at again in that
     pass: one cutter per floor and pass, until nothing cuts;
  2. the first entry that cuts wins, in the order the entries were made: every object's uncut floors in object order
     ([unjoined before joined](#neighbour-cutters)), then all parts of all objects. A part cuts from the moment it is made;
  3. the last merge takes a floor's pieces in the order they were made, in the floor's place.

  29_18 4556 -> 4918 (+421 / -59), 29_19 596 -> 621 (+26 / -1), 46_52 +3 / -1, 32_23 and 60_1 0. M2 polygons only cut. Evidence and tests (29_18 / 29_19):
  - floors under one cutter: 13 corners where a bent cutter's own plane (Newell, vertex 0) meets the floor's edge, 27-157 mm from the crossing with
    the cutter's ring; all 13 cutters belong to an earlier object. The floor had cut the cutter first. Of the nine msur
    [listed for that plane](#neighbour-cutters) 1462, 1463 and 1979 now match, the other six do not;
  - earlier objects cutting as already cut by all others, parts last 4668 / 617; those parts reversed 4329 / 575; after every object's uncut floors
    4714 / 617; later objects instead of earlier ones 4498 / 589; with their finished, merged floors 4656 / 613;
  - in the list: passes over one object after the other 4729 / 615; parts visited in the order made 4815 / 618; unjoined first over all objects
    4925 / 621 (undecided); parts of one object cutting each other 0; M2s cut in the list too 4920 / 621; the last merge with the list's end order
    4910 / 618, only inside a floor 4927 / 616.
  - Cutter order now: floors under two to five acting cutters, replayed in every order (`order4.py` scratch): 29_18 602 of 887 rings, best order 665, random 438
    (before the list 503, 627, 398 of 923; not the same floors). With two cutters it is the best order on 48 of 51 floors where it matters, with five on 17 of 32.
    An isolated WMO's own cut had no better order on any of the 9 floors tested.
  - Left on 29_18: 816 rings, 669 of them where a neighbour cuts; there 238 miss one corner, 283 several, and 148 have every corner but another partition.
    166 generated polygons have no recorded floor at their centre, 158 of those share no complete edge.
<a id="corner-pool"></a>
- **Corners closer than 10 mm on every axis are one, over the whole tile (2026-12-22; `TILE_WELD`, `pm4gen._tile_floors`).** The last step: polygons in
  file order, each corner replaced by the first earlier one within 0.01 yd on all three axes. 29_18 4918 -> 4978 (+69 / -9), 29_19 621 -> 622 (+4 / -3), 46_52
  8003 -> 8042 (+53 / -14), 32_23 and 60_1 0; M2 floors 32_23 534 -> 538. Evidence:
  - in 614 of the 616 recorded files no two different corners are closer: the closest pairs are 10.01 mm apart on their largest axis, and pairs become common
    just above; WMO, M2 and mixed pairs alike (`closepairs.py` scratch). The exceptions, unexplained: 42_49 (2 M2 pairs) and 22_18 (15,841, nearly all in one object). A 10 mm distance instead of the three axes 4964 on 29_18, 8031 on 46_52;
  - where our cuts make several versions of a corner within 20 mm, the file has the last made 553 times, the first 196, one between 7;
  - the radius is sharp: 7.5 / 10 / 12.5 / 15 mm 29_18 4940 / 4978 / 4963 / 4942, 46_52 8021 / 8042 / 8027 / 8005; the order backwards 4857 / 7961.
- **MSUR order is [the tile's cut list](#tile-list) as it ends (WMO part, 29_18 and 29_19).** The cut parts, newest first, then the uncut floors by object.
  29_18: 1496 of 1497 matched cut polygons lie before msur 2213, 3394 of 3421 uncut ones after; the uncut ones are in our order in 0.997 of pairs, the unmerged cut
  ones in 0.929 of neighbouring steps and 0.970 of pairs (29_19 0.877, 0.909). A merged polygon stands where its first member does. The M2 part has the same shape. The steps
  that go the wrong way show where our cutter order differs. Open: why 32_23 has the M2s first.
- **The [clip arithmetic](#cut-float32) is confirmed on the tile list's cuts:** 1002 of 1817 new corners of first cuts (29_18) equal the file bit for bit, 1668 within 3 mm; each step
  varied alone (41 variants, `bits7.py`) gives at most as many. Of 74 inexact corners on floors cut once, 16 are the neighbouring floor's version, which led to the corner pool.
- Left of the 148 missed polygons whose corners all exist (29_18, under a neighbour): 93. The largest group, 50, are pieces we leave apart; 36 of them fail
  the [corner test](#join-corners), 32 of them by less than 0.005 yd2.
<a id="neighbour-passes"></a>
- **Before the tile list: the cut by other objects in passes (2026-12-22; `OTHERS_CUT_PASSES`).** One cutter per piece and pass; a part starts again at the first
  cutter, and the parts of a floor stay in the order they were made, in the floor's place in the list the last merge walks. 29_18 4544 ->
  4556 (+21 / -9), 29_19 591 -> 596 (+6 / -1), the other three tiles 0. Unlike the own cut, the parts do not go to the front of
  the list: 4527 / 591, also with the last floor's parts first 4522 / 593; only inside their floor 4552 / 591; at the end of the list 4555 / 592.
<a id="cutter-tree"></a>
- **The WMO files' own trees (verified).** The 0.5.3 builder in `WoW/Common/AaBspBuild.cpp` (`CAaBsp`, planes at whole yards) with 32 faces
  per leaf and depth 9 makes every MOBN node of 51 groups, 17903 of 17903 (`aabsp.py`, `aabspfit.py` scratch). A lookup in such a tree does
  not order the cutters ([Ruled out](../../../docs/PM4.md#ruled-out-do-not-retry)).

- **WMOs: merged before the cut.** Cutting the merged polygons instead of the triangles gains everywhere (32_23 716 →
  737, 46_52 5374 → 5623). M2s cut triangles: their cut pieces keep the vertex 0 of the triangle they came from (11
  windmill polygons lose it with the polygon cut).
- **A merged WMO polygon skips its own surface (working, 2026-12-09).** A nonplanar ring can extend more than
  0.03 yd below its own fitted plane. Comparing exact 3D corner sets before subtracting prevents that self-cut,
  even if the two rings start at different corners. The Forge recovers nine recorded rings (742 → 751, 1098 → 1109
  emitted), and Tuskarr Hut03 recovers two (464 → 466, 912 emitted in both runs). The fortress emits one extra.
  No recorded ring is lost on the five controls. Merely sharing a MOVI triangle would also skip a different upper
  ring on the round building, recovering MSUR 3516 at a cost of three additional predictions there.
- **Walkability after fanning (2026-12-10).** A new diagonal across a nonplanar stage-1 ring can produce a steep
  or downward face even when every input collision triangle passed the 53° limit. Rejecting these placed faces
  before cutting and merging recovers 76 recorded rings across the five controls. Every finished ring on these
  controls then passes the same limit. Checking only the finished polygon recovers zero. On 46_52 the output-only check removes 28 predictions. Screening both stages
  recovers 67 rings and emits 26 fewer predictions on that tile. All 333,388 ordinary WMO floor records across
  the 202 PM4 files have stored normal z of at least 0.60181540. A 50° cutoff would discard genuine floors:
  624 exact matches on 46_52 fall below its required normal z. The control results include every placement in the
  [WMO floor benchmark](#walkability-after-fanning-december-10).
- **Other objects' cuts.** Floors under another object's floors are cut the same way, cutters **lowest first**
  (mean corner height) under an M2; under a WMO **one object at a time** in placement order, each object's cutters in
  its own order (any object order is within 3 rings; mixing the objects' cutters by height loses 38,
  [controls](#the-cut-by-other-objects)). The other object's faces may cross the floor, so it is also split along their plane (WestfallShed
  1113211 under WestfallChurch 1113034: the part above the church roof stays). WMO cutters are placed in float64, not
  rounded. **A WMO cuts with its stage-1 polygons, fanned and merged again (working, 2026-12-08;
  `OTHERS_CUTTER_SOURCE='fanned'`)**, not with its walkable triangles merged without cuts: 29_19 410 → 414, 29_18
  2712 → 2758, the rest and the M2s unchanged. Found on 29_19, where 70 never-made cut corners fitted no category:
  34 lie on an edge of another object's *file* polygon 0.1–2.3 yd above, and cutting with the other WMOs' file
  polygons (an oracle) gives 431. The HumanTwoStory placements next to the farms gain most (29_19 uid 1092293 at
  (6920, 1465, 424), `camGoto 6920.0 1465.0 450 0 -60`, and 1098938). Variants: the stage-1 polygons unfanned 413 /
  2743; the other WMO's placed, clipped stage-2 floors 410 / 2758; its finished floors (cut by the others too) 410;
  objects in MODF order cutting later ones with their finished floors 411, reversed 409; the merge mode 'drop' 413 /
  2761.
- **Trims along walls are mostly the 2 yd cut (working, 2026-12-07).** Floor edges along walls are cut lines under the
  walkable tops of those walls, benches and beams, not a separate wall rule: of the 196 cut corners of missed 32_23
  polygons that the generator never makes, 69 lie on an edge of one of the WMO's own cutters 0.05–2.1 yd above, 45 on
  the extension of such an edge (the split of a whole piece along a plane of the removed part), 8 on a 2 yd line, 67
  are made in xy at another height, 1 lies on another object's cutter, and only 6 on none of these
  (`floor_misses.py --corners`). No other object is near 191 of them. So the misses come from the cut being applied to
  different pieces, not from a missing kind of cut.
- **The file cut different pre-cut polygons (working).** Westfall_HumanTwoStory (32_23 uid 1113033, file polygons 879
  and 880 by the bench at local (18.1, −2.9, −0.2), `camGoto 4624.4 -364.4 282 0 -60`): the generator makes 880's corners
  in xy, but two heights are off by 0.4 and 1.9 cm. They come out exactly (to 1 mm) when the cut is applied to one
  polygon made of the ramp triangles t448, t453, t451 **and** the flat t450, t452, with the corner (17.901, −2.876, −0.205)
  kept although it is straight in top view (it bends in 3D): the split points are interpolated along that polygon's
  edges. Measured more closely: the slope polygon must end at (17.901, −2.876), so it is t448 + t450 + t451 + t453, the
  flat one t446 + t447 + t449 + t452 (t452 lies 0.21 yd off the slope polygon's plane, over 1/6), and after the cut a
  slope piece and a flat piece merge into 879.
  **What keeps t450 out (2026-12-07):** forward MOVI order makes the file's stage-1 polygons exactly when the flat
  receiver t446 cannot take t452: v369 (17.9014664, 0.2291226, −0.2036) lies 0.135 mm inside the line v353–v371 (x
  17.9013309, z 1.1 mm lower; v352 is the same kind of vertex), so t452 would make an inward bend. The flat polygon then
  stops at v369 (t438 + t446 + t447 + t449), t448's polygon takes t453, t451 and t450, and t452 stays alone (its far
  corner is 0.18–0.19 yd off the slope polygon's plane). With these three polygons forced (a test hook), 879 comes out
  exactly once t452's cut piece re-merges with the slope piece rather than the flat one; 880 still lacks a 0.004 yd²
  sliver at the bench corner (18.075, −2.898), where the file follows the bench triangle's edge. Refusing every
  inward bend reproduces the three polygons but loses over the tiles, and no bend limit separates the merges the file
  makes from those it refuses (`WMO_PRECUT_EPS`, Ruled out). Open: which test refuses t452 but accepts the other
  sub-millimetre bends; the re-merge order that gives t452's piece to the slope; the sliver.
- **Missing WMO vertices.** A few walkable vertices vanish, their area split along another diagonal (5 of 164 on
  WG_Wall01C). Most are explained by the fan between the two merges.
- **Near misses (2026-12-08).** 36 missed file polygons on 32_23 have one unmatched generated polygon with the
  same corner count and every corner within 0.1 yd. None comes from the 0.1 yd edge collapse or the weld: the two
  differ in which floor is kept. Where the generator keeps floor the file drops, a downward face lies over it (beam
  undersides 1.3–1.8 yd up, a leaning wall 0.8 yd) and no walkable face within 2 yd. Two kinds:
  - **Strips beyond the 2 yd line under a beam.** Westfall_Human_Farm 32_23 uid 1113040, polygon 1437 at world
    (4564.4, −264.0, 270.5) (`camGoto 4564.4 -264.0 295 0 -60`): the beam top (own cutter, z 6.01–6.23 local) crosses
    the 2 yd line 27–63 mm inside its edge; the file cuts along the edge (the strip lies 2.016–2.036 yd under it) and
    keeps no polygon over the strip. **Rule (working):** the stage-1 cut does not split at the 2 yd plane when the part
    inside the cutter's outline beyond it is thin (2 × area / longest edge under 0.1) and the removed part is at least
    0.3 yd² (`WMO_CLEARANCE_STRIP`, `STRIP_MIN_R`; only where the cut happens anyway): 32_23 990, 29_19 409, 29_18
    2667, 46_52 6611, 60_1 1008 (+6 / +2 / +9 / 0 / 0; on 32_23 the farms, FarmB and both HumanTwoStory placements,
    nothing lost). Without the area condition 46_52 drops to 6602: on ND_WinterOrc_Forge 46_52 uid 1326674 (polygon
    4135 at (−11069.7, −7740.6, 16.0), `camGoto -11069.7 -7740.6 40 0 -60`) the file keeps 8 such strips (0.079, 0.039 yd²)
    as their own polygons, next to removed parts of only 0.051 yd² (farm: strip 0.12 yd², removed part 0.71; house
    0.06 / 1.34 and 0.06 / 0.66). The 0.3 yd² is fitted (0.1–0.6 the same, 0.06: 46_52 6609); why the size of the
    removed part decides is open.
  - **A strip under a leaning wall.** The same farm, polygon 1531 at (4559.6, −272.0, 271.8): the slope t859 + t860 ends
    at the fold to the 9.6 cm flat strip t750 + t751 (local x −6.172 to −6.076, z 5.533); the file has no polygon on
    the strip, under wall t918 (MOPY 0x60, nz −0.05, 0.82 yd up). The generator merges strip and slope (the fold
    corners are straight in xy) and keeps it. The narrow-pieces case of [Removed floor](#removed-floor).

  The others: the footbridge deck (8, [The footbridge](#cuts-inside-floors)), and floor the generator cuts that the
  file keeps under a solid 0–0.1 yd up (Barn 1113039 polygons 565/589, Farm 1310/1443). Those are stage-1 partition
  misses: every corner of Farm 1113040 polygon 1443 (`camGoto 4570.3 -263.1 295 0 -60`) is a mesh vertex, so the
  file's stage-1 polygon ends at the mesh edge 1.9 cm from the ledge cutter's edge (1.35 yd up) and its removed wedge
  is under 4 cm (skipped); the generator's stage-1 polygon reaches further and loses the wedge to a larger cut.
- **The footbridge (open).** WetlandsFootbridge01 (32_23 uid 1113551, `camGoto 4741.4 -197.5 284 0 -60`): the file's
  deck panel 1579 is the deck triangles t75–t78 as one quad trimmed along both long sides; the generator splits it
  along the extended edges of the rail-end tops (0.28 yd², MOPY 0x60, 1.9 yd up). Leaving the vanilla-era 0x60 faces out
  of the cutters (MOPY 0x40, above) takes the footbridges from 42 / 43 to 51 / 51 without touching 46_52; the deck's
  handrail-end chord stays open (controls). The deck is an arch folded at z 274.151; the two dark
  strips seen in the editor are the drawn polygon running under the planks, not holes.

### M2 floors

Class 3 polygons (key 0) on the M2 placements' collision. Unlike WMO floors they keep lone polygons (tree tops have no
link at all).

**The rules (working; `pm4gen.m2_floors`, `verify.py`).**

1. The collision mesh placed with the full rotation and **rounded to float32 in the stored frame** (993 of 1115 uncut
   corners on 32_23 bit for bit, the rest one ulp off). Bind pose: M2 collision has no bones.
2. Walkable triangles of at least **1 yd²** (kept ones down to 1.035, dropped up to 0.918; the filter acts on triangles,
   not merged polygons: windmill t9 is lone because its neighbour t8 was dropped).
3. The triangles are clipped to the tile, vertices within 5 mm welded (2 mm gives the same M2 scores), and merged as one class.
4. **[The cut](#the-cut)**, in [float32](#cut-float32): those polygons under one another, then under the other objects' merged floors, lowest first
   (an M2's triangles of 1 yd² or more merged, a WMO's stage-1 polygons fanned and merged again, placed; with its uncut merged floors the M2 scores are the same).
5. The directed merge with its [corner test](#join-corners). On all 11 windmills merging t210 makes a corner exactly straight in the
   model, bent inward 0.26–0.63 mm in float32 on the three copies whose file keeps t210 alone, convex or under 0.2 mm on the
   eight that merge it.
6. Polygons under 0.01 yd² dropped. No inside rule and no lone-polygon rule.

| tile | file M2 polygons | full rotation | `--refit-scale` | own cut | + other objects | now |
|---|---|---|---|---|---|---|
| 32_23 | 551 | 453 | 469 | 520 | 527 (triangle cutters) | **530** (551 generated) |
| 29_18 | 232 | 114 | 202 | 210 | 209 | **214** (255; 213 before the 4 cm rule) |
| 29_19 | 82 | 47 | 77 | 81 | 82 | **82** (82) |

(references only; 29_18 without the ExcavationRopes.)

**What is left** (with places to look at):

- **Float32 crossings (13 on 32_23, not reproducible).** On 6 of the 11 windmills the lower walkway strip's piece of
  t153 stays apart from t154's (uid 1103917, polygons 72/74, `camGoto 4751.4 -112.6 301 0 -60`); on the other 5 they
  are one (polygon 40 on 1113215). The cut corner was computed in float32 on the placed copy (1–31 ulps off the exact
  crossing); no float32 formula tested then reproduced the stored crossings bit for bit ([the one found later](#cut-float32) was
  not yet checked on these 13).
- **WestfallShed 1113214 against Westfall_HumanTwoStory 1113033** (32_23, `camGoto 4607.4 -360.4 287 0 -60`; 3 of 6).
  The shed roof runs through the house wall; the file removes only the strip under the wall-top ledge (house polygon
  1049) and keeps the roof inside the wall on both sides. Polygons 5 and 7 (the ridge strip) need house polygon 993
  (1.5 yd up) to cut before 1049, which is lower; no simple order does that. Polygon 20 needs the house to drop its
  beam-top ledge (the narrow-pieces case in [Removed floor](#removed-floor)).
- **WestfallShed 1113213** against the farmhouse (`camGoto 4631.3 -314.2 284 0 -60`, 1 of 2) and the church 1113034
  (1 of 4).
- **RedridgeDocksPlank01 1098341** (29_18, `camGoto 6993.0 1461.0 411 0 -60`, 1 of 9): it is cut where the boardwalks'
  *file* polygons lie 0.1–2 yd above, so it needs the boardwalks' cut floors, and the boardwalks are not right yet
  (1098166 28 of 31, 1098167 23 of 29). Processing M2s in MDDF order with already-finished cutters gains nothing.
- **Boardwalk slivers.** 10 extra generated polygons, 1.4–3.1 cm wide, on the 29_18 boardwalks (e.g. 1098167,
  `camGoto 6988.7 1461.8 412 0 -60`); the file's narrowest M2 polygon there is 3.6 cm, but a width limit is not the rule
  (45 corpus M2 polygons are under 3 cm). The wedge-shaped gap between planks 2350 and 2353
  (`camGoto 7042.4 1408.6 400 0 -60`) is open.
- **A post through the boardwalk end** (1098167 polygon 2217 under RedridgeDocksBeam01 1098339,
  `camGoto 6985.9 1459.6 414 0 -60`): the file cuts off the corner with one straight edge (1.98 and 2.01 yd under the
  beam at its ends), not the 2 yd line the generator cuts 6 cm closer to the corner.

## Replaced by the link rule

Text PM4.md held until 2026-12-22, before the line of sight and the link drop (`WMO_LINK_DROP`, `WMO_SOURCE_MIN_EDGE`) were found.

A linker on these rules (`pm4gen.link_candidates`), fed with the file's polygons, finds 4684 of 4698 same-tile links of
32_23 with the flags right on 4662, and proposes 5644 links the file lacks. **Which candidates become links is open**:
collinear candidates are 76% real (a level segment 0.6 yd above the higher side that hits collision marks most false
ones); flag-4 candidates are mostly false, and offset, overlap, step, edge length, nearest candidate, mutual nearest and
mesh topology do not split them. The links were not taken from the mesh adjacency.

**3. Lone polygons (working; `walk_groups.py`, `verify.py`).** Join an object's walkable pieces into **step groups**: a
point of one within **0.5 yd** in xy of the other, at most **1.6 yd** higher or lower, with no collidable face across
a level segment 0.6 yd above the higher point; the terrain is one more node. **A group the merge makes into a single
polygon is removed** (125 of 129 one-polygon groups dropped; 315 of 319 larger groups kept). Measured limits: step
1.59–1.62 yd (the barracks battlements: outer squares 1.62 yd above the floor dropped, inner ones kept; Human_Barracks
48_37 uid 1138381, dropped (−3113.1, −8888.2, 194.8), kept (−3114.7, −8875.9, 194.8)), gap 0.25–0.70 yd. Exceptions:
GuardTower's two 9.2 yd² tops kept, WG_Gate01's ramps dropped.

**The file drops more, by a rule we lack:** [dropped polygons](../../../docs/PM4.md#dropped-polygons).

**Where the misses are.** 2213 of the 18086 recorded rings are missed (`rcdump2.py`, `recount2.py`, `recur2.py` scratch; one class per ring):

| Cause | 32_23 | 29_18 | 29_19 | 46_52 | 60_1 | all |
|---|---|---|---|---|---|---|
| own cut (own cutters over the uncut polygon, no change by a neighbour) | 131 | 42 | 6 | 881 | 0 | 1060 |
| the other objects or the corner pool changed our floor there | 7 | 596 | 61 | 108 | 0 | 772 |
| neither (no cutter 0.03–2.05 yd over) | 17 | 60 | 13 | 106 | 4 | 200 |
| a corner on the tile border | 0 | 58 | 64 | 52 | 7 | 181 |

- **By model** (missed of recorded): FARM 445 of 3782, HumanTwoStory 455 of 2718 (29_18 + 29_19); on 46_52 Fortress 390 of 4267, the four Tuskarr huts 519 of 2991, Forge 168 of 1080,
  Tower 53 of 503; on 32_23 the footbridges 58 of 186.
- **By own cutters over the uncut polygon:** none 889 of 12467 (7%), one 241 / 1665 (14%), two 282 / 2014 (14%), 3–5 438 / 1338 (33%), 6 or more 363 / 602 (60%).
- **Shape:** the ring crosses ours 757, lies inside one of ours 741, ours is larger or smaller by a part 499, a union of ours 126, no floor of ours there 90.
- **Near misses:** 1127 have a generated ring with the same corner count and all corners right but one or two; 431 of them within 5 cm, 269 within 2 cm.

**The file drops whole polygons by a rule we lack (2026-12-22, open).** Where the generator keeps too much floor on 46_52, the cut is mostly not the
reason: of 317 yd² kept wrongly (without the Fortress) 237 have no own cutter 0–2 yd over them. 942 generated polygons of the five tiles (generator fa93eb0b) have no recorded floor in their
place (32_23 78, 29_18 144, 29_19 22, 46_52 675, 60_1 23), most of the surplus of 9914 generated against 9189 recorded on 46_52. (Scratch `keep46.py`, `lone3.py`, `pre46.py`, `lonef.py`.)
**Now (c6dbaf72): 987 generated polygons have recorded floor under less than half of them (32_23 80, 29_18 162, 29_19 23, 46_52 699, 60_1 23), and 945 of those share no complete edge in their object**
(`lonenow.py` scratch). The other counts here were made on fa93eb0b, before the [tile list](#tile-list) and the [corner pool](#corner-pool), and need redoing.

- **They share no complete edge with another polygon: 917 of 942** (32_23 78 / 78, 29_18 141 / 144, 29_19 22 / 22, 46_52 653 / 675, 60_1 23 / 23). Necessary, not sufficient:
  the generator also makes 4015 matched polygons that share none, and nearly all of those (3951) share none in the file either.
- Two kinds on 46_52: floors alone before the cut and wholly missing (140 of the 511 uncut polygons without an edge neighbour; 60_1 16 of 30, no cutters
  involved), and parts left beside a cut (400 on floors the file keeps some of).
- Clean cases: Hut01 uncut polygons 0 and 17 (mirror images, model (-14.76, ∓9.73, 9.93)) and 16, where the file has nothing and we keep 4.2, 4.1 and 3.1 yd²;
  the Fortress ledges 1177, 1199, 1210, 1211 (one shape four times, all dropped); DragonIsles_C 1080 and 1118 (335 yd² each).
- It is geometric (mirrored copies agree) and by model: Fortress 59 of 138 lone uncut floors, DragonIsles_C 16 of 29, Tower 11 of 28, Forge 0 of 20, Hut02 0 of 9.
- **A floor with a link is kept (working); the drop looks like "no link, no floor".** Of the lone uncut floors with no own cutter over them the file keeps, 13 of 13 on 60_1, 176 of 199 on
  46_52 and 49 of 50 on 32_23 have an MSLK link. Our matched polygons that have no link and share no edge, against the dropped ones: 60_1 0 / 23, 32_23 5 / 78, 46_52 180 / 675;
  with four or more corners on 46_52 21 / 277, so the exceptions there are mostly triangles (159 of 180). On the farm tiles unlinked polygons are common (29_18 277), more
  so where a neighbour cut them (96 of 688 lone ones, 78 of 1187 the building makes alone): the drop would come before that cut. Scratch `lk.py`, `skip.py`, `unl.py`.
- Predicting the links is what is missing. Several kept floors hang on one **wedge** link (flag 4 or 0xC): the two polygons share only a corner and their edges open from it (DragonIsles_C
  uncut 19, 141, 416, 783, 786, 1007); `link_candidates` proposes one of these six. Edge length near another floor (gap 0.5 yd, step 1.6 yd, 0.6 yd clear above, at least
  0.1 yd) tells 263 of 349 linked or dropped floors right, all kept 239; no limit is sharp (`wedge.py`). Many dropped floors have a face 0.4–1.4 yd over them.
- What does not decide it is under [Ruled out](../../../docs/PM4.md#ruled-out-do-not-retry), "Dropped polygons".

**Dropped polygons** (2026-12-22; [the open rule](../../../docs/PM4.md#dropped-polygons). Lone = shares no complete edge. 387 distinct lone uncut floors with no own cutter over them, 110 of them missing in the file)
- The 2 yd clearance along the floor's normal: recorded floor has its step at 2.0 yd straight up on every slope (normal z 0.6–0.7: 5% kept at 1.9–2.0 yd, 42% at 2.0–2.1), none along the normal.
- Dropping every unlinked polygon at the very end: 27814 of the corpus' 333388 WMO polygons have no link (178 of those have a ground contact). An earlier drop fits, see [the open rule](../../../docs/PM4.md#dropped-polygons).
- A list walked while entries are deleted from it, skipping the next one: a kept unlinked polygon follows a dropped one in 17 of 180 cases (46_52).
- Rule 3's step groups over the finished polygons instead of the uncut floors: 22 of 530 missing ones (46_52 and 32_23, no Fortress) are in groups of five or fewer, with 222 matched ones. Its limits over the
  lone floors, isolated missing / kept: now (0.5 yd, 1.6 yd, walls 0.6 yd up) 12 / 0; walls at 1.0 yd 14 / 0; gap 0.25 yd 35 / 19; no limit is sharp.
- No single feature splits them (chance 0.50): area 0.59, smallest width 0.58, slope 0.46, shortest edge 0.62, corner count 0.43, exterior group 0.49, MOPY flags, neighbour faces' slope 0.38–0.40,
  headroom under the first face 0.36, under a back face 0.61, height over the terrain 0.56. Closest: level rays meeting a back face 0.71, a wall within 1 yd 0.68.

## Replaced by the grid, the one list and the release rule

The text of PM4.md until the evening of 2026-12-22, unchanged. Scores in it are of that time.

### The own cut's 2 yd cells in x, y, z loops (until the octree)

2. the cutters come out of a **uniform 2 yd grid in model space**, corner at 0, 0, 0. A polygon is in every cell its box touches; the cells of the floor's box (2 yd more on top) are read in ascending order, x outermost, then y, z;
3. in a cell the polygons stand in creation order: the ones the merge never joined, the joined ones, then the parts as they were made. The first one that cuts wins.

- **Scores:** 32_23 +77 / −18, 29_18 +49 / −36, 29_19 +5 / −3, 46_52 +533 / −165, 60_1 +3 / −0. It needs no WMO groups and no merged finished floors, which the list per group before it had, and settled that rule's exception (the footbridge).
- **On models it was not found on** (112 WMOs of other tiles, `s1bench.py` scratch): +772 / −296 of 24470 rings.
- **Without rings:** where the file decides which of two cutters came first the grid is right on 311 of 360 pairs, creation order alone on 266. The [polygon order](../../../docs/PM4.md#msvt-msvi) follows the file better on every tile.
- **The size and the corner:** 1 / 1.5 / 1.9 / 1.98 / 2.02 / 2.1 / 3 / 4 yd make 20649 / 20608 / 20575 / 20660 / 20704 / 20694 / 20710 / 20720 rings of the 26 largest models, 2 yd 20786. The corner moved half a yard 20677–20750, one yard
  in x or z 20761 / 20735, in y 20803.
- **Open:** 48 of the 360 pairs contradict it; in half of them creation order is right, as if both cutters shared a cell. x or y outermost is a tie (z outermost loses). A few models want edges on odd yards (Dark Iron tower 269 → 303, Dwarven snow tower
  305 → 329); nothing found predicts which.

<a id="cutter-order-before-the-tree"></a>
### Cutter order before the tree

The text of `docs/PM4.md` until 2026-12-23, when the [tree](../../../docs/PM4.md#yard-tree) replaced the 2 yd octree of the own cut and the creation order of the cut over the tile. Scores then: 1300 / 5540 / 738 / 8548 / 1042.

**The own cut**

> **A WMO's own cut goes in passes over one list, its cutters out of an octree (`pm4gen._own_cut_passes`, `OWN_CUT_GRID`).** The merged floors of all its groups are one list in seed order, and each both cuts
> and is cut:
>
> 1. a pass walks the list; a floor that an entry cuts leaves it, and its parts go to the **front**, where this pass does not look
>    again: one cutter per floor and pass. Passes repeat until nothing cuts;
> 2. the cutters come out of an **octree in model space, centred on 0, 0, 0, with 2 yd leaves**. A polygon is in every leaf its box touches; the leaves of the floor's box (2 yd more on top) are read down the tree, the low
>    child first on x, then on height, then on y (`_cell`);
> 3. in a leaf the polygons stand in creation order: the ones the merge never joined, the joined ones, then the parts as they were made. The first one that cuts wins.
>
> - **Scores** of the 2 yd cells, read in x, y, z loops, against the list per group before: 32_23 +77 / −18, 29_18 +49 / −36, 29_19 +5 / −3, 46_52 +533 / −165, 60_1 +3 / −0. They need no WMO groups and no merged finished floors.
>   **The octree against the loops** (`OWN_CUT_OCTREE`): 32_23 +15 / −0, 46_52 +50 / −47, the other three 0. All six orders of its axes beat the loops on the models of other tiles
>   (20887–20901 of 22224 different rings against 20862).
> - **On models it was not found on** (111 WMOs of other tiles, `s1bench.py` scratch): 22653 of 24011 rings; without it +286 / −791.
> - **Without rings:** the [polygon order](../../../docs/PM4.md#msvt-msvi) follows the file better on every tile, with the octree again on 32_23 (0.955 → 0.963) and 46_52. On 159 floors of other models only one first cutter can make all of the file's
>   rings (`first.py` scratch): it is the octree's on 123, creation order's on 100. Where the start alone separates two cutters, 2 yd cells with the corner at 0 are right on 167 of 192 pairs, a random corner on 141, any other size
>   (1.5–4 yd) on 135–152.
> - **The size**, the same 111 WMOs: leaves of 1 / 1.5 / 1.9 / 2.1 / 2.5 / 3 / 4 yd 22464 / 22454 / 22515 / 22469 / 22555 / 22535 / 22575 against 22653.
> - **Open: which cells.** Over the whole corpus 2433 pairs of cutters are decided by the file's corners (compared to one float32 step in x and y and 0.00004 yd in z; `b2.py`, `w_dec4.py` scratch). The octree is right on 2138, creation order alone on 1710.
>   - No whole yard between the two starts: creation order wins 97–99%. One whole yard between: 53%; two: 19%; three or more: under 4%. So there are borders at whole yards, 2 or 3 yd apart.
>   - A border belongs to (model, axis, whole yard): 71 of 76 pairs of floors agree on it, on every tile and at every angle. An even yard has one 53% of the time, an odd one 27%, but which ones differs from model to model: STORMWINDHARBOR 78 of 81 pairs
>     right, BIGWALL 80 / 85, FORTRESS 113 / 125, but WINTERORC_STABLES 85 / 109, WINTERTAUREN_INN 36 / 49, TUSKARR_LOFT 20 / 27.
>   - What makes them is not known; what was tried is in [Ruled out](#cutter-order-before-the-tree).

**The cut over the tile**

> **Open: one cutter out of turn** (`w_v1.py`, `w_v11.py`, `w_z2.py` scratch). On 232 floors of 29_18 and 29_19 the file's corners decide which cutter came first; it is ours on 214. On the other 18, one joined polygon cut before all others, uncut ones that
> nothing was joined to included, and the rest follow in our order: HumanTwoStory 1092790 roof 112 was cut by Farm 1092791's polygon 71 first (27 of the file's corners exactly right, against at most 4 with any other first cutter). These floors are nearly all large sloped
> roofs and hold 80 of the 218 rings 29_18 misses. The same polygons cut in their normal turn on other floors ([what was tried](#cutter-order-before-the-tree)).

**Tests of the order**

> **The own cut's octree** (2026-12-22, night). The counts are rings of 111 WMOs of other tiles (of 24011; "different": 22224 different rings), first cutters on 159 floors, pairs of cutters that are never cut (263).
> - The order of the leaves, x height y adopted: x y z 32_23 +5 / −0, 46_52 +41 / −35; y x height +5 / −0, +55 / −65; y height x +3 / −4, +59 / −66; height x y +13 / −4, +52 / −48; height y x +13 / −4, +64 / −78; 29_18, 29_19, 60_1 0.
>   Loops in any order of the axes are a tie (32610–32686 rings, the largest models included).
> - The root elsewhere, the split planes rounded or not: the middle of the model's box cut to whole yards 22886 against 22838 for loops, but 32_23 +16 / −35, 46_52 +172 / −336; its lowest corner 22690–22813; the middle of the walkable,
>   collidable, MOHD or MOGI box 22759–22854; k-d trees over the box 22636–22795.
> - A polygon only in the smallest node that holds it, before or after the children: 92–105 of 159 first cutters (its leaves 123); the leaf of its centre 105, of its own start 106.
> - Adaptive trees over the polygons, the walkable or all triangles, per WMO or group (15 split rules, 8 roots, `CAaBsp`; every leaf count, depth and smallest size): 230 of 263 pairs at best, the loops 219. No cell of N parts of a model box
>   gets more than 229.
> - The corner of the cells per model: swept in 0.1 yd steps on each axis 22817 at 0 and less elsewhere (x 0.5 22641, height 0.8 22653, y flat); the corner at floor / ceil / middle of any box of the model at best x +19, y +45, height 0.
>   The best corner per model gains 221, as much as for any wrong size: fitting noise.
> - **Cells from the floor's own low corner** (rounded down, 2 yd, y x height): the best of 15400 variants without rings (132 of 159, 239 of 263 pairs; the loops 121 and 219), but 32_23 +26 / −36, 29_19 0 / −59, 46_52 +213 / −246; cut to
>   integers toward zero 130, +24 / −36, 0 / −9, +211 / −249; from the first floor's corner for its parts too +14 / −40, 0 / −10, +198 / −230; not rounded 123. Only for whole floors, for parts, for small or for wide floors: none gains.
>   Other corners (vertices, centre, source triangles, group, model: 60) 109–129.
> - Boxes grown: the cutter's by 0.02 / 0.1 / 0.25 / 0.5 / 1 yd −6 / −56 / −172 / −186 / −128, by −0.1 −89; the floor's by 0.02 to 1 yd −6 to −199, its start 0.15 yd later +72 / −39 but 1 yd +235 / −264. Cells modulo 4 / 8 / 10 / 16
>   −322 / −106 / −53 / −15. The exact polygon instead of the floor's box +31 / −56, of the cutter's +25 / −80, of both +49 / −107.
> - Source triangles instead of polygons in the cells, on either side: 117–123 of 159. A sort by one number that calls differences under a yard equal (`(int)(a - b)`; 200 numbers): 125 at best. Creation order among all cutters within
>   1.25 yd of the lowest start 124.
> - Whether a cutter is cut itself before its turn: it is behind 16 of 27 pairs both the cells and creation order get wrong; the passes already do this.
> - Halving the model's box in whole numbers (`w_r1.py` scratch; 52,200 variants: 5 boxes, 5 roundings, its own size, a cube or a power of two, offsets −4 to 4, leaves of 1–4 yd): the best has 256 of 353 facts of the polygon order, the 2 yd cells at 0 have 248,
>   the mean is 201 with a spread of 20: no better than chance.
>
> **The own cut's cells, on the 2433 decided pairs** (2026-12-23; the 2 yd octree at 0: 2138, creation order 1710; on the 2225 of them without the biggest models 1945):
> - Cells of 1 / 1.95 / 2.05 / 3 / 4 yd 1871 / 1845 / 1833 / 1858 / 1878; the corner moved by 0.1 to 1 yd on any axis lower; x, y, z loops at best 1926, the other axis orders of the octree 1922–1945; the cutter's or the floor's box grown: no gain.
> - The exact polygon instead of its box in the cells (2206 pairs, boxes 1897): the cutter 1859, the floor 1886; without the 2 yd over the floor 1828.
> - The cells' corner from 42 points of the model (best: 0). Regular cells fitted to a box of the model, 43,200 combinations of box, rounding, padding and count: 251 of 353 known borders against 248 for the 2 yd cells at 0.
> - Trees: octree or k-d, halving one of five boxes of the model with every rounding, limits of 2–4 yd, 27,000 combinations: 1955 of 2220 pairs against 1956 for the cells; node boxes shrunk to their polygons or triangles, any count limit: 2020 of 2301 against 2034;
>   `CAaBsp` lookups over the merged, walkable or all triangles: 2041 of 2433.
> - An order without the floor: the files' own `MOBN` walked from its root 1136 of 1550 pairs of uncut cutters (cells 1382, creation order 1087), its face list 790. A part in the place of the polygon it was cut from 127 of 198 (ours 174); parts first: lower.
>
> **The order in the cut over the tile** (2026-12-23; 952 pairs of cutters on 29_18 and 29_19, creation order 836):
> - Cells of any size from 1 to 128 yd or a fraction of the tile, corner at the tile, at 0 or in world coordinates: at best 840 (96 yd), 2 yd 572, 4.17 yd 628, 33.33 yd 802. Any spacing and corner on one axis: 211 of 222 floors at best, creation order 208.
> - Trees over the tile's list (814 pairs, creation order 735): `CAaBsp` 730, quadtree and octree by count 720. Cells in the cutter's own model space lower at every size (537 pairs: 443 against 496).
> - The cutter that cut the polygon before is tried first: right on 2 floors, wrong on 31. Cutters by the floor's first fan triangle they touch: 198 of 232 floors against 214. A floor that was cut stays a cutter to the end of the pass: 29_18 +18 / −437, 29_19 +2 / −27.
> - One fixed other order for the whole tile: no, the polygons that come first here come after others on other floors. The polygons that lose their turn are whole in the file too. Size, height over the floor, edges crossed, the cutter's own cuts: none tells the 16 from 576 others.

**Tests around the grid**

> - Grid, on the 93 to 112 WMOs of other tiles (gained / lost rings): the floor's box 2 yd wider in xy −8 to −119 net, cutter boxes 2 yd further down +24 / −17 to a loss, the grid's corner at the model's box +98 / −163, cells truncated toward zero +28 / −19
>   (undecided, floor kept), x and y only +27 / −47, descending x / y / z +101 / −448, +48 / −304, +29 / −66; cells by the exact polygon instead of its box 219 of 299 pairs against 227; group by group 46_52 8430 against 8436, 32_23 1266 against 1268.
>   Order inside a cell: seed order +21 / −133, by last triangle −47, by member count −40, joined first +21 / −162, reversed +30 / −470, by area −256 / −365.
> - A corner of the grid per model (centred on the model's box, `int((width + 1.58) / 2)` cells): fitted on 93 models +78, on 14 held-out ones a coin flip (−6). About 1500 formulas for the corner were tried.
> - Trees instead of the grid, on 360 pairs (grid 311, creation order 266): `CAaBsp` per group or model, 88 leaf and depth settings, best 298; k-d, octree and bounding-volume trees 290 or less; the files' MOBN 246 of 299 (grid 263).

**The misses then**

> **Where the misses are.** 918 of the 18086 recorded rings are missed (`rcdump3.py`, `recount3.py` scratch; one class per ring):
>
> | Cause | 32_23 | 29_18 | 29_19 | 46_52 | 60_1 | all |
> |---|---|---|---|---|---|---|
> | own cut (own cutters over the uncut polygon, no change by a neighbour) | 48 | 1 | 1 | 559 | 0 | 609 |
> | the other objects or the corner pool changed our floor there | 0 | 185 | 14 | 0 | 0 | 199 |
> | neither (no cutter 0.03–2.05 yd over) | 1 | 4 | 0 | 54 | 0 | 59 |
> | a corner on the tile border | 0 | 4 | 13 | 28 | 6 | 51 |
>
> - **By model** (missed of recorded): on 46_52 Fortress 236 of 4267, the four Tuskarr huts 289 of 2991, Forge 88 of 1080, Tower 25 of 503; FARM 123 of 3782, HumanTwoStory 99 of 2718 (29_18 + 29_19); on 32_23 the footbridges 19 of 186.
> - **By own cutters over the uncut polygon:** none 280 of 12446 (2%), one 104 / 1685 (6%), two 110 / 2022 (5%), 3–5 181 / 1335 (14%), 6 or more 243 / 598 (41%).
> - **Shape:** the ring crosses ours 329, lies inside one of ours 305, ours is larger or smaller by a part 197, a union of ours 32, no floor of ours there 55.
> - **Near misses:** 456 have a generated ring with the same corner count and all corners right but one or two; 180 of them within 5 cm, 134 within 2 cm.
> - **Other tiles** (111 WMO models with rings on two or more placements, without neighbours; `s1bench.py` scratch): 22690 of 24011 rings (94%), the models unchanged since the release 96%. A few of these misses are joins that miss a limit
>   only at the place the test puts the model (float32).
> - **Order or not** (floors of other models under 2–6 cutters, `bound.py` scratch): 1675 of 2102 rings are right; on the floors with at most 5 cutters 1269 of 1473, the best order of the cutters 1395. So the order of the cutters is most of
>   what is left there.

<a id="border-joins"></a><a id="first-merge-tests"></a>
### Joins on the tile border, before the merge ran in float32 (until 2026-12-23)

Explained by the [plane and corner tests in float32](../../../docs/PM4.md#merge-f32). What was known and tried before:

> - **Open: joins on the border the file does not make** (17 pairs on the five tiles). Two neighbouring triangles that the border cuts, joined by our rule and by the file's own two polygons, stay apart in the file. Over the corpus 6245 such pairs:
>   of the 3906 our rule joins the file joins 3838 and keeps 68 apart; away from the borders 17 of 267,100. What is known:
>   - it is no noise: two copies of HIGHELF_SMALLHOUSE01 (32_37, 35_37) that lie alike on their tiles refuse the same two joins; the crossing has the same bits in both pieces (the file's normals and d prove it);
>   - nearly level floors are free of it (normal z over 0.999: 1 of 1795), of the steeper ones about 5%; it grows with the height range along the border: under 0.3 yd 0.3%, 1.6–4 yd about 12%;
>   - on the five tiles the crossing corner lies 1.5–123 mm under the line between its neighbours (a valley), but most such joins are made. [What was tried](#first-merge-tests).
>
> **The first merge on the tile** (2026-12-23): rules that would keep the [pairs on the border](#border-joins) apart (counts on the first eight found). None holds elsewhere:
> - decided on the whole triangles, the corners from the clipped ones: 29_19 +3 / −20, 60_1 0; the plane test on the whole donor 29_19 +4 / −9, both ways +4 / −14, 32_23 0 / −24. 18 of 274 joins on the border that the file confirms would fail on the whole triangles, by up to 2.85 yd;
> - clipped to a tile that is larger by 0.05–1000 yd, the exact clip after the first merge, after the cut or last: 29_19 at best +5 / −68, 60_1 +4 / −7;
> - a crossing that differs between the two triangles in its last bits: it is the same on all 8 pairs in double precision and on 7 in float32;
> - the clipped pieces fanned again: 29_19 +2 / −35, 60_1 0 / −9; only their small end corners dropped: +3 / −2;
> - of 34 measures of the pair (distances from either plane with their sign, angle, slope, areas, lengths, the corner's depth, corner counts) no two leave fewer than 9 confirmed joins on the wrong side; what was tested and refused before, the order of the two and where the corner stands in the rings do not tell them either;
> - over the corpus' 6245 pairs none of these tells the 68 from the 3838: the crossing snapped to an end (`TILE_CLIP_SNAP`, 0 on all five tiles), which border, corner order, one or two stage-1 polygons, the sign of the 3D turn, a terrain crossing, floors over or under, other border corners of the object, stored fields, links;
> - merged before the clip to the tile 29_18 −66, 29_19 +2 / −41; with the triangles outside the tile 0 / −85, +2 / −57; the plane test both ways 29_19 +8 / −78, 32_23 +1 / −83, only between different stage-1 polygons +4 / −64, only between two clipped pieces +5 / −11;
> - a corner counts as straight by |a × b|² < 0.001 in 3D: 29_19 +3 / −46, 32_23 0 / −106 (only in this merge +3 / −34, 0 / −9). The file drops the corners that are straight on the polygon's plane however far they are off in height (660 against 4);
>   the turn as (a × b) · normal instead of laid on the plane: 29_19 +3 / −108, 29_18 +15 / −780; corners matched exactly instead of within 5 mm: 0.

<a id="merge-limits-before-float32"></a>
### The merge's limits before it ran in float32 (until 2026-12-23)

> - requires every donor corner within **1/6 yd** of the receiver's Newell plane through vertex 0 (merged pairs 1,860 of 1,862 within it, separate pairs all 1,351 over it);
> - tests the **two corners a join makes** by one number (`MERGE_CROSS`, `pm4gen._join_turns`): the cross product a × b of the corner's two
>   edges, laid straight down on the receiver's plane. Under **−0.001 yd²** the corner bends inward and the join is refused; under **√0.001 = 0.0316
>   yd²** it is straight;
> - accepts the join ... Both limits are sharp
>   (32_23 / 29_19 / Hut03 + Hut04 + Tower, 1176 / 561 / 1464 here): inward 0.0001 1139 / 537 / 1464, 0.0005 1156 / 554 / 1467, 0.002 1148 / 534 / 1447, 0.003
>   1132 / 530 / 1438; straight 0.01 1134 / 539 / 1443, 0.02 1146 / 548 / 1457, 0.028 1162 / 561 / 1464, 0.035 1173 / 561 / 1417, 0.045 1147 / 561 / 1385;
> - on 116 WMOs with the walk (29449 different rings): inward 0.0008 / 0.0009 / 0.00095 / 0.00105 / 0.0012 −33 / −30 / −1 / −7 / −19, straight² 0.0008 / 0.0009 / 0.0011 −85 / −34 / −32;

### The contacts before the box (until 2026-12-23)

Replaced by the [contact rule as it is now](../../../docs/PM4.md#contact-rule).

> - **Interior point:** the ground lies 0 to 1 yd over the polygon. All 558 recorded ones of 60_1, 32_23, 46_52 and 20_38 whose cell's centre is inside the polygon, and 3 others; 19 more are recorded as interior where our reading gives an edge point.
> - **Edge point:** plane and ground at the point at most **1.5 yd** apart (98% of the 2048); the point at most 1.5 yd over the ground of the leaf's cell; not past the end of the edge (0.05 yd, 97%); and a **line of sight**: from 1/3 yd over the ground of the leaf's cell to 1 yd over the point no
>   collision triangle is in the way. The line refuses 0 of 775 recorded points on unlinked edges of 32_23 and 429 of 700 others.
> **Open: what refuses the others.** With the limits alone 1947 of the 2048 recorded edge points are found, and 1980 others. The generator refuses the points farther than 2.65 yd from the cell's centre and those with another polygon on the straight way; both stand in for the
> rule. Found of recorded, too many, fed with the file's polygons and leaves:
>
> | | 32_23 | 60_1 | 46_52 | 20_38 | 31_22 |
> |---|---|---|---|---|---|
> | interior, dry | 95 / 99, 0 | 204 / 206, 1 | 107 / 110, 1 | 151 / 162, 1 | 201 / 214, 0 |
> | edge, dry | 823 / 1047, 79 | 81 / 183, 9 | 596 / 810, 105 | 1251 / 1598, 155 | 86 / 157, 31 |
> | in liquid leaves | – | – | – | 946 / 967, 713 | 154 / 230, 81 |
>
> 60_1 shows it best: every one of the 56 candidates with nothing in between is recorded; of the 123 where only another polygon lies in between, at an edge the two share, 49 are. [What was tried](../../../docs/PM4.md#contact-tests).

### The links before the ordered cover (until 2026-12-23)

Replaced by the [link rule as it is now](../../../docs/PM4.md#link-rule).

> **Which links exist (flags 1, 2, A solved; 4, C partly; `pm4gen.link_floors`).** Three passes: shared edges, then collinear links, then links over a gap. For polygon A's edge e and another polygon B:
>
> 1. **Shared edge (1).** Both ends of B's edge are e's ends, reversed, within 10 mm on every axis (the pool's "same point"). No portal. The edge, and the pair of polygons, take no other link.
> 2. **Collinear (2).** Both ends of B's edge f lie within 0.1 yd of e's plane and f runs against e. **3. Over a gap (4).** f is B's edge most opposed to e.
> 4. The link needs [a portal](../../../docs/PM4.md#portals) of 4 corners or more. Of several edges the first e that sees its portal counts, and there the f with the largest portal.
> 5. **Line of sight.** The middle of each portal (A's and B's) must be in clear sight of **both** polygons' graph points, **1/3 yd up**. Collision faces block from both sides; terrain does not. Blocked: 1 of 21,925 recorded
>    collinear links and 1 of 2,233 over a gap, 151 and 59 of the wrong ones. The heights 0.30 / 0.32 / 0.35 / 0.36 yd block 74 / 24 / 5 / 9 of 6191 recorded pairs, 1/3 none.
> 6. Both directions must have a link; one can be 2 and the other 4.
> 7. **Cover (stands in for a rule we lack).** A gap link is refused when its portal's middle lies in the portal of a collinear link on the same edge, on either side, or when the pair has a collinear portal that is out of sight.
>
> Fed with the file's polygons and points and all objects' collision, whole tiles (directed links: recorded, generated, right; `pm4diff.py --stage mslk`):
>
> | tile | flag 1 | flags 2, A | flags 4, C |
> |---|---|---|---|
> | 32_23 | 2730, 2730, 2730 | 1723, 1770, 1723 | 245, 268, 235 |
> | 29_18 | 5232, 5232, 5232 | 9431, 9631, 9429 | 497, 693, 485 |
> | 29_19 | 754, 754, 754 | 1222, 1241, 1222 | 46, 79, 46 |
> | 46_52 | 11746, 11754, 11746 | 9399, 9539, 9390 | 1453, 2191, 1426 |
> | 60_1 | 2192, 2192, 2192 | 165, 176, 165 | 73, 74, 71 |
>
> The flag byte is right on all flag 1 and 2 links and on 99% of the others (bit 0x10 does not occur on these tiles); of 54 gap pairs with 8 on both directions, 25 have it on the side without a step (unexplained). The edge index is
> right on 99.9%, the portal within 1 cm on 99%.
>
> - **The same links decide which floors stay:** [no link, no floor](../../../docs/PM4.md#removed-floor).
> - **Open:** a third of the generated gap links and 2% of the collinear ones are not in the file. Best witness: the footbridges 32_23 uid 1113551 and 1113552, identical polygons, different links (positions in the object's MSUR list:
>   29–66 and 50–66 only on the second, 29–84 only on the first, 53–84 on both). [What does not explain them](../../../docs/PM4.md#ruled-links).
>
> **Order and ids (verified).** In a polygon's window shared edges come first, then the collinear links, then those over a gap, each by edge index (every window of 32_23 and 46_52). Several links on one edge: the lower target first in about
> 70% of the windows, open. Connection ids are numbered in order of first use along MSLK (309/309).

### The corner pool with the first pooled corner (until 2026-12-23)

Replaced by the [pool as it is now](../../../docs/PM4.md#corner-pool), which compares with the corners as they came in, the newest first. Scores then: 1340 / 5688 / 749 / 9064 / 1042.

> Each corner replaced by the first earlier one within 0.01 yd on all three axes. 29_18 4918 -> 4978 (+69 / −9), 29_19 621 -> 622 (+4 / −3), 46_52 8003 -> 8042 (+53 / −14), the others 0; M2 floors 32_23 534 -> 538.
> A 10 mm distance instead of the three axes 4964 on 29_18, 8031 on 46_52. Where our cuts make several versions of a corner within 20 mm, the file has the last made 553 times, the first 196, one between 7.
> The radius is sharp: 7.5 / 10 / 12.5 / 15 mm 29_18 4940 / 4978 / 4963 / 4942, 46_52 8021 / 8042 / 8027 / 8005; the order backwards 4857 / 7961.

The eight joins on the border, as first described: of the 4973 joins of the first merge that the file confirms or refutes it refutes these 8 (`w_c8.py`, `w_c15.py` scratch; 16 rings: 60_1 6, 29_19 8, 29_18 2), all across an edge the border cuts, where the crossing corner lies
straight between its neighbours seen from above, 1.5–123 mm under the line between them. Of the joins with the corner 1 mm or more under it 26 are made, with the corner over it all 17, with it on the line all 65.

### Small corners, the smallest first (until the end triangles of the fan)

**WMO polygons lose their small corners: |a × b|² < 0.001 (verified in the files; `pm4gen.EAR_MIN_CROSS2`,
`WMO_EAR_DROP`).** a and b are the corner's two edges in 3D, so the corner's triangle is under √0.001 / 2 = 0.01581 yd².
Over the corpus without 22_18, WMO polygons of 4 or more corners have about 4 corners per 5e-5 yd² below that and about 20
right above it, while whole triangles go on down to 0.01 yd² and M2 polygons show no step. Tile 22_18 has three quarters of
the exceptions (unexplained). The generator does it in stage 1, after the short edges are collapsed, the smallest corner first, while
more than 3 are left; stage 2 does not do it: small corners made there stay (29_18 polygons 681, 656, 527 and 1636, the same
5-gon with a 0.012 yd² corner). The same limit holds for the source faces: walkable triangles under it are neither floors nor
cutters (`WMO_SOURCE_MIN_AREA`; 0.0145–0.0165 the same, 0.0175 loses). Against it: one HumanTwoStory triangle (29_18
polygon 4630, model (8.157, 4.606) (8.157, 7.155) (8.068, 4.953); 7 placements).

### MSUR order

**MSUR order (working).** The polygons stand as the cutting left them: a list whose cut parts were pushed onto the front and
whose uncut floors stayed in place.

- **WMO part, 29_18 and 29_19: [the tile's cut list](../../../docs/PM4.md#tile-list) as it ends.** The cut parts, newest first, then the uncut floors object by
  object, each object in the merge's seed order. 29_18: 1496 of 1497 matched cut polygons lie before msur 2213, 3394 of 3421
  uncut ones after; the uncut ones are in our order in 0.997 of pairs, the unmerged cut ones in 0.929 of neighbouring steps and 0.970
  of pairs (29_19 0.877 and 0.909). A merged polygon stands where its first member does. The steps that go the wrong way show where our
  cutter order differs from the file's.
- **The M2 part has the same shape.** On 32_23 the M2 polygons run in descending MDDF order (rows 67, 65, 63, 24, then
  11 down to 1), then ascending (rows 0 to 81). The descending head holds exactly the polygons the cut changed (`verify.py`),
  each object's in reverse generation order.
- On 29_18 and 29_19 the WMOs come first and the M2s after them; on 32_23 the M2s come before the WMOs, which stand in MODF order, after a prefix of
  16 re-cut polygons. **Open:** why, and whether 32_23's prefix follows the cut list too.

### The recipe before the one list

1. **WMO floors, stage 1: per model, in model space, once.**
   1. Take the collidable faces (`F_COLLISION`, or `F_RENDER` without `F_DETAIL`) and keep the walkable ones, normal z ≥ cos 53°.
      Neither floor nor cutter: a face the [finish](../../../docs/PM4.md#finish) would not leave (an edge under 0.1 yd, or under 0.01581 yd² as for [small corners](../../../docs/PM4.md#small-corners)); a walkable face with MOPY 0x40 and without 0x08 [in vanilla-era files](../../../docs/PM4.md#removed-floor).
      Under the group's own liquid, faces more than about 1.5 yd down are floor even when steep ([bit 0x04](../../../docs/PM4.md#msur-polygons)).
   2. [Merge](../../../docs/PM4.md#merging) them into convex polygons, only faces of the same surface class.
   3. [Cut](../../../docs/PM4.md#the-cut) those polygons under the WMO's own merged floors, one WMO group after the other, [in passes over one list](../../../docs/PM4.md#own-cut-passes).
   4. Merge all pieces again, in the order that list ends in. Drop every polygon without a [link](../../../docs/PM4.md#link-rule) to another one of the model ([Removed floor](../../../docs/PM4.md#removed-floor)).
   5. [Finish](../../../docs/PM4.md#finish) each polygon.
2. **WMO floors, stage 2: per placement, in float32 stored coordinates.**
   1. Fan each stage-1 polygon from vertex 0, place it, drop triangles that are no longer walkable, merge the fan triangles again.
   2. Cut those polygons under the other objects' floors, [one list over the whole tile](../../../docs/PM4.md#tile-list).
   3. Clip to the tile, drop pieces under 0.01 yd², merge once more, finish.
   4. Over the whole tile, [one corner per 10 mm](../../../docs/PM4.md#corner-pool).

   Placement: `world = Rz(rot[1] + 180°) · local + position`. The WMO's own doodads (MODD) are not used, in any doodad set.
3. **[M2 floors](../../../docs/PM4.md#m2-floors).** One stage: the walkable collision triangles of at least 1 yd² of each MDDF placement (full rotation, float32), as class 3 with key 0;
   clip to the tile, merge, cut under one another, then under the other objects' merged floors lowest first, merge again, finish. Lone polygons stay.

### MOPY 0x40 by file era

**MOPY 0x40 (working, by file era).** The client ignores 0x40 faces in walkable-only queries. In the vanilla-era files (MOHD flags without 0x2)
walkable 0x60 faces are almost never floor (lone 0x60 triangles: 2 of 443 under a recorded ring); in the Northrend files of 46_52 (MOHD 0x3 / 0x7 / 0xF)
they are (471 of 774). The generator leaves them out as floors and cutters on an older tile in a file without 0x2 (`WMO_FLOOR_SKIP_RENDER40`,
`WMO_CUTTER_SKIP_RENDER40` = `'tile2'`, `_older_logic`); a tile is newer when it holds a WMO whose path is under Northrend or expansion02 (`_newer_tile`; M2s do not count). Checked on 18 tiles:
best or tied on all but 45_42. Collision-only 0x48 faces stay floors (10 of 17). Exceptions: HumanTwoStory's three walkable 0x60 triangles are floor and cut in the
file; ND_WinterOrc_Stables has MOHD 0 and no change. [Per-tile scores](#generator-versions-by-tile).

### A WMO's own cut group by group, and the list of the WMOs

**A WMO's own cut goes in passes over one list (`WMO_OWN_INPLACE='passes'`, `pm4gen._own_cut_passes`).** One WMO group after the other. A group's merged floors are one
list in seed order, and each both cuts and is cut:

1. a pass walks the list; a floor that an entry cuts leaves it, and its parts go to the **front**, where this pass does not look
   again: one cutter per floor and pass. Passes repeat until nothing cuts;
2. the first entry that cuts wins: the finished floors of the earlier groups, then the uncut polygons, those the merge never joined
   before the joined ones, then the parts in the order they were made;
3. a finished group's floors are merged (input by polygon; one polygon's parts by the first of its corners they hold) and cut the
   later groups' floors as merged, the ones never joined first.

The merge after the cut takes the list as it ends (front pieces first). The five tiles went from 1175 / 4305 / 569 / 7589 / 1030 to 1194 / 4544 / 591 / 8001 / 1037. Without any ring score:
our output then follows the file's MSUR order in 0.980 of the neighbouring steps on 32_23 (0.864 before). Every part is needed; each changed alone (32_23 / 29_19 / Hut03 + Hut04 + Tower
against 1195 / 583 / 1619):

- parts visited in the same pass 1184 / 561 / 1576; every cutter in one pass 1173 / 554 / 1565; parts left in the floor's place 1161 / 570 / 1534;
- cutters as they stood when the pass began 1191 / 583 / 1532; uncut cutters 1172 / 583 / 1505;
- no groups (one list per WMO) 1183 / 554 / 1619 and 29_18 4142 of 4449; finished floors not merged 1195 / 565 / 1619 and 29_18 4247 of 4449; not unjoined first 1195 / 557, 29_18 4173;
- **"Unjoined, joined, then parts" is creation order** if each join and each cut makes a new polygon at the end of one pool (working). Slots freed by a cut are not used again (every way of reusing them:
  huts 1544–1555 against 1619).
- Open: WetlandsFootbridge01 (32_23 uid 1113551, 1113552) alone wants the parts before the uncut polygons (+9 / −3 on each); the 46_52 models without the Fortress lose with it, 3812 against 4000 of 4779.

**The cut by other objects is one list over the tile (`OTHERS_CUT_LIST`, `pm4gen._tile_cut_list`).** The placed floors of all WMOs, in object order, are one list; each both cuts and
is cut, never by its own object:

1. a pass walks the list; a floor that an entry cuts leaves it, and its parts go to the front, the last made first, not looked at again in that
   pass: one cutter per floor and pass, until nothing cuts;
2. the first entry that cuts wins, in the order the entries were made: every object's uncut floors in object order (unjoined before joined,
   `OTHERS_CUTTER_JOINED_LAST`), then all parts of all objects. A part cuts from the moment it is made;
3. the last merge takes a floor's pieces in the order they were made, in the floor's place.

M2 polygons only cut. A WMO cuts with its stage-1 polygons, float32, fanned and merged again (`OTHERS_CUTTER_SOURCE='fanned'`, `OTHERS_CUTTER_SNAP32`). 29_18 4556 -> 4918 (+421 / −59), 29_19
596 -> 621 (+26 / −1), 46_52 +3 / −1, the others 0. Evidence and tests (29_18 / 29_19):

- floors under one cutter: 13 corners where a bent cutter's own plane (Newell, vertex 0) meets the floor's edge, 27–157 mm from the crossing with
  the cutter's ring; all 13 cutters belong to an earlier object: the floor had cut the cutter first. Still unmatched of that kind: 29_18 msur 6, 174, 177, 774, 795, 970;
- earlier objects cutting as already cut by all others, parts last 4668 / 617; those parts reversed 4329 / 575; after every object's uncut floors
  4714 / 617; later objects instead of earlier ones 4498 / 589; with their finished, merged floors 4656 / 613;
- in the list: passes over one object after the other 4729 / 615; parts visited in the order made 4815 / 618; unjoined first over all objects
  4925 / 621 (undecided); parts of one object cutting each other 0; M2s cut in the list too 4920 / 621; the last merge with the list's end order 4910 / 618, only inside a floor 4927 / 616;
- **cutter order:** floors under two to five acting cutters, replayed in every order (`order4.py` scratch): 602 of 887 rings, best order 665, random 438. With two cutters it is the best order on 48 of 51
  floors where it matters, with five on 17 of 32. An isolated WMO's own cut had no better order on any of the 9 floors tested.

### M2 floors before the one list

Class 3 polygons (key 0) on the M2 placements' collision. Unlike WMO floors they have one stage and keep lone polygons (tree tops have no
link at all).

**The rules (working; `pm4gen.m2_floors`, `verify.py`).**

1. The collision mesh placed with the full rotation and **rounded to float32 in the stored frame** (993 of 1115 uncut
   corners on 32_23 bit for bit, the rest one ulp off). Bind pose: M2 collision has no bones.
2. Walkable triangles of at least **1 yd²** (kept ones down to 1.035, dropped up to 0.918; the filter acts on triangles,
   not merged polygons: windmill t9 is lone because its neighbour t8 was dropped).
3. Clipped to the tile, vertices within 5 mm welded, and [merged](../../../docs/PM4.md#merging) as one class.
4. [The cut](../../../docs/PM4.md#the-cut) in [float32](../../../docs/PM4.md#cut-float32): those polygons under one another, then under the other objects' merged floors, lowest first
   (an M2's triangles of 1 yd² or more merged, a WMO's as in the [tile list](../../../docs/PM4.md#tile-list)).
5. Merged again, [finished](../../../docs/PM4.md#finish), and part of the [corner pool](../../../docs/PM4.md#corner-pool). No inside rule and no lone-polygon rule.

Exact polygons on the references: 32_23 539 / 551, 29_18 219 / 232 (without the ExcavationRopes), 29_19 82 / 82.

**What is left** (with places to look at; the shed and boardwalk details were measured on earlier versions of the cut):

- **WestfallShed 1113214 against Westfall_HumanTwoStory 1113033** (32_23, `camGoto 4607.4 -360.4 287 0 -60`; 1 of 6, 3 of 6 with the old cut).
  The shed roof runs through the house wall; the file removes only the strip under the wall-top ledge (house polygon
  1049) and keeps the roof inside the wall on both sides. Polygons 5 and 7 (the ridge strip) need house polygon 993
  (1.5 yd up) to cut before 1049, which is lower; no simple order does that. Polygon 20 needs the house to drop its
  beam-top ledge (the narrow pieces in [Removed floor](../../../docs/PM4.md#removed-floor)).
- **WestfallShed 1113213** against the farmhouse (`camGoto 4631.3 -314.2 284 0 -60`) and the church 1113034.
- **Float32 crossings.** On 6 of the 11 windmills of 32_23 the lower walkway strip's piece of t153 stays apart from t154's (uid 1103917, polygons 72/74,
  `camGoto 4751.4 -112.6 301 0 -60`); on the other 5 they are one (polygon 40 on 1113215): the cut corner's rounding on the placed copy decides. Not checked yet with the
  [float32 formula](../../../docs/PM4.md#cut-float32) found later.
- **RedridgeDocksPlank01 1098341** (29_18, `camGoto 6993.0 1461.0 411 0 -60`): it is cut where the boardwalks'
  *file* polygons lie 0.1–2 yd above, so it needs the boardwalks' cut floors, and the boardwalks (1098166, 1098167) are not right yet.
- **Boardwalk slivers**, 1.4–3.1 cm wide, on 29_18 (e.g. 1098167, `camGoto 6988.7 1461.8 412 0 -60`); a width limit is not the rule
  (45 corpus M2 polygons are under 3 cm). The wedge-shaped gap between planks 2350 and 2353 (`camGoto 7042.4 1408.6 400 0 -60`) is open.
- **A post through the boardwalk end** (1098167 polygon 2217 under RedridgeDocksBeam01 1098339,
  `camGoto 6985.9 1459.6 414 0 -60`): the file cuts off the corner with one straight edge (1.98 and 2.01 yd under the
  beam at its ends), not the 2 yd line the generator cuts 6 cm closer to the corner.

### What was left before the one list

**Scores (2026-12-22, the link rule; exact rings).** The PM4 writer is not built.

| | 32_23 | 29_18 | 29_19 | 46_52 | 60_1 |
|---|---|---|---|---|---|
| WMO floors | 1209 / 1349 (90%) | 5124 / 5734 (89%) | 645 / 766 (84%) | 8068 / 9189 (88%) | 1037 / 1048 (99%) |
| generated | 1331 | 5789 | 759 | 9280 | 1048 |
| M2 floors | 539 / 551 | 219 / 232 | 82 / 82 | | |

**Where the misses are.** 2003 of the 18086 recorded rings are missed (`rcdump3.py`, `recount3.py` scratch; one class per ring):

| Cause | 32_23 | 29_18 | 29_19 | 46_52 | 60_1 | all |
|---|---|---|---|---|---|---|
| own cut (own cutters over the uncut polygon, no change by a neighbour) | 121 | 41 | 6 | 866 | 0 | 1034 |
| the other objects or the corner pool changed our floor there | 7 | 472 | 44 | 98 | 0 | 621 |
| neither (no cutter 0.03–2.05 yd over) | 12 | 40 | 7 | 105 | 4 | 168 |
| a corner on the tile border | 0 | 57 | 64 | 52 | 7 | 180 |

- **By model** (missed of recorded): FARM 390 of 3782, HumanTwoStory 341 of 2718 (29_18 + 29_19); on 46_52 Fortress 392 of 4267, the four Tuskarr huts 497 of 2991, Forge 168 of 1080,
  Tower 48 of 503; on 32_23 the footbridges 58 of 186.
- **By own cutters over the uncut polygon:** none 741 of 12473 (6%), one 218 / 1657 (13%), two 268 / 2022 (13%), 3–5 429 / 1335 (32%), 6 or more 347 / 599 (58%).
- **Shape:** the ring crosses ours 648, lies inside one of ours 643, ours is larger or smaller by a part 479, a union of ours 120, no floor of ours there 113.
- **Near misses:** 1028 have a generated ring with the same corner count and all corners right but one or two; 416 of them within 5 cm, 263 within 2 cm.
- **Farm tiles: stage 1 is right, the neighbour cut is what is left** (counts before the link rule). 775 of the 900 FARM and HumanTwoStory misses are rings recorded on a single placement. Of the rings on 10 or more
  placements, our buildings without neighbours make 79 of 80 (FARM) and 99 of 104 (HumanTwoStory). Missed on every copy (model space): FARM (−0.87, −4.76, 8.71), 31 copies, one corner 25 mm off
  under four cutters; HumanTwoStory (5.21, 4.32, −0.54), (5.10, 6.40, −0.54), (3.15, 4.06, 1.26), 12 copies each, (6.46, −0.91, 4.25), 11, (8.13, 5.57, −0.44) and (−6.00, 3.09, −0.47), 7.
- **Every corner made, another division:** 93 rings on 29_18 under a neighbour. In 50 we leave pieces apart that the file joins; at 36 of those the [corner test](../../../docs/PM4.md#join-corners) refuses the join, 32 of
  them by less than 0.005 yd². Loosening the test loses, so the corners that go into it are probably still slightly off.
- **The lines are there; another one wins** (measured before the tile list). Of 1039 corners 4–100 mm off ours (32_23, 46_52, 60_1), 315 slide along an uncut polygon's edge; there the file's corner is on the side of an own
  cutter or its extension in 173, ours in 167, a mirrored corner (chance) in 37. So most are a choice between cutters (order, or how far a line runs), not a displaced line.

**The work, in order of payoff:**

1. **The own cut under three or more cutters** (46_52, 32_23): which cutter's line wins.
2. **The cut by other objects** on 29_18 (472 misses). The [polygon order](../../../docs/PM4.md#msvt-msvi) is a free check: the places where the file's order of cut parts differs from our list
   show where our cutter order goes wrong, without using the rings.
3. **The gap links** ([the link rule](../../../docs/PM4.md#link-rule)): what refuses the third of them the file lacks. The 125 floors 46_52 keeps too many may hang on them.
4. **The clipped cutter's corners and the level lines** in [float32](../../../docs/PM4.md#cut-float32): 80% exact against 40% and 12%.
5. The rings FARM and HumanTwoStory miss on every copy ([misses](../../../docs/PM4.md#misses)).
6. The [M2 cases](../../../docs/PM4.md#m2-floors) (12 polygons on 32_23, 13 on 29_18).
7. The polygon order on 32_23, then MSLK, MPRL and MSCN, then the writer.

Single cases worth a look: DragonIsles_C MSUR 693 / 694 (60_1) need the placed WMO vertex at stored (868.824585, 32511.080078, 8.536629), which the group 2 merge of MOVI 1437 with
1434 / 1436 / 1435 drops on a 74.952 yd edge, 0.0000137 yd inward. The footbridge 32_23 uid 1113551 (`camGoto 4741.4 -197.5 284 0 -60`): the file splits the deck along the handrail end.
More witnesses with coordinates: [history](#own-cut-what-is-still-wrong).

<a id="small-corners-before-the-walk"></a>
### Small corners before the walk

Replaced on 2026-12-23 by the walk over the joined ring ([merging](../../../docs/PM4.md#merge-walk)). `WMO_EAR_DROP=('placed',)`, `MERGE_WALK=False` and `WMO_SOURCE_MIN_AREA=0.01581` bring it back.

**WMO polygons lose the small end triangles of their fan: |a × b|² < 0.001 (verified in the files; `pm4gen._drop_ears`, `EAR_MIN_CROSS2`,
`WMO_EAR_DROP`).** a and b are the corner's two edges in 3D, so the corner's triangle is under √0.001 / 2 = 0.01581 yd². It happens at the start of stage 2, on the placed polygon in float32 stored coordinates, before
the fan from corner 0, while more than 3 corners are left:

1. an end triangle of the fan under 0.01 yd² goes ([the area limit of every merge](../../../docs/PM4.md#merging));
2. then corner 1 while its triangle is small, then the last corner, unless the corner before it is small too. Corner 0 and the inner corners are never tested here: the merge of the fan drops those that are
   [straight](../../../docs/PM4.md#join-corners).

- **Scores** against the smallest corner first, any corner, in model space: 46_52 +16 / −1, the other four tiles 0; 116 WMOs with rings on two or more placements (`s1bench.py --max 2900`) +43 / −1 of 31346 different rings. No corner dropped:
  32_23 +1 / −5, 46_52 +2 / −20, 29_18 +5 / −5, 29_19 +2 / −0, the 116 WMOs +7 / −53. The limit: 0.0008 / 0.0009 / 0.00095 / 0.00105 / 0.0011 / 0.00125 +2 / −20, 0 / −11, 0 / −3, +2 / −6, +4 / −12, +5 / −30.
- **On the placed polygon:** two corners lie so near the limit (0.988 and 1.002 e-3 in model space) that the tiles disagree. |a × b|² of the float32 stored corners is under the limit on exactly the placements where the file
  lacks the corner, 7 of 7: 0.970, 0.975, 0.987, 0.993 gone, 1.009, 1.018, 1.043 kept (`earplace3.py` scratch).
- **Which corner:** every choice for each of 222 polygons with a small corner, run through stage 2 (`earopt.py` scratch): where the file decides, a drop is needed at corner 1 or the last one only (48 corners), never at
  corner 0 or an inner one, and 7 polygons need an inner small corner kept.
- **Open:** 4 end corners the file keeps (MD_GoldMine_VariantB, Duskwood_TownHall_NoWall, HuRuinedBuildingsBig03, ND_Tuskarr_Hut01); a neighbour along the triangle's edge does not explain them (11 dropped ones have one too).
- Small corners made by a cut in stage 2 stay (29_18 polygons 681, 656, 527 and 1636, the same 5-gon with a 0.012 yd² corner), and M2 polygons show no limit. Over the corpus without 22_18, WMO polygons of 4 or more corners have about
  4 corners per 5e-5 yd² below it and about 20 right above, while whole triangles go on down to 0.01 yd². Tile 22_18 has three quarters of the exceptions (unexplained).
- The same limit holds for the source faces: walkable triangles under it are neither floors nor cutters (`WMO_SOURCE_MIN_AREA`; 0.0145–0.0165 the same, 0.0175 loses). Against it: one HumanTwoStory triangle (29_18
  polygon 4630, model (8.157, 4.606) (8.157, 7.155) (8.068, 4.953); 7 placements).

**Which [small corners](../../../docs/PM4.md#small-corners) go, and when** (2026-12-22, night; different rings of 116 WMOs)
- Any corner, in model space, against the smallest first (29343 of 31346): from corner 1 to the last, then 0 +27 / −4, from corner 0 +13 / −10, backwards +14 / −8 (46_52 +5 / −1); starting over after a drop or not, the same.
- The rest against corner 1 to the last, then 0. The end triangles of the fan under 0.01 yd² dropped first +8 / −0 (0.009 / 0.011 / 0.0125 yd² +4 / −0, +8 / −1, +5 / −1). With that: on every cut piece before the merge +3 / −6; without corner 0
  +3 / −0; only corner 1 and the last +12 / −6 (the last kept after a small corner: +12 / −0, adopted), the last one first +12 / −10, corner 1 alone +15 / −19, the inner ones first +3 / −16.
- After the fan has merged on the tile instead of before it: +13 / −26, 32_23 +1 / −1, 29_19 +3 / −0, 46_52 +4 / −10, 29_18 +6 / −7; at both places 0, on the tiles 29_19 +1 / −0, 46_52 +1 / −1, 29_18 +1 / −2.
- What else could decide it: another polygon at the corner or along its edges (the file keeps 50 of 139 small corners with one, 41 of 99 without); the turn laid on the polygon's plane instead of |a × b| explains 4 of 11 corners kept against
  the loop, but keeps one that the file drops.

## Generator versions by tile

**Generator versions by tile (2026-12-14).** The snap is a property of the
tile, not of the model. Scored on and off on 13 more tiles with Cataclysm `_obj0` placements (`runw.py` scratch, WMO
floors only), split by where each model is stored in the stock 3.3.5 client (hash lookup in common / common-2 /
expansion / lichking / patch MPQs): on 54_22 and 45_42, which hold Wrath WMOs, the snap loses on their *vanilla*
models too (54_22 vanilla +8 / −23, 45_42 +4 / −11); on 49_28 and 49_51, which hold none, it gains (+3 / −0, +1 / −0),
as on the original 32_23, 29_18, 29_19. The snap only changes an object's own cut, so neighbours cannot carry it.
Rule: a tile is newer when it holds a WMO whose path is under Northrend or expansion02 (`_newer_tile`). (2026-12-15: the
snap is superseded by the 5 cm on-tolerance, which gains on every tile, 46_52 included; the era split now holds only for
the 0x40 faces.) M2s do not
count: 49_51 has only Northrend M2s (Dragonblight shards) and behaves old; 45_42 has a single Northrend WMO in 17
and behaves new. With the rule, every one of the 18 scored tiles takes its better side (or ties) (54_22 2801, 45_42 1645,
49_28 785, 49_51 664). The model's MOHD flags (0x2) are a worse marker: 46 Wrath files under Northrend have 0
(Wintergrasp walls, ND_WinterOrc_Stables), and the vanilla ND_Necropolis01 and UndeadZiggurat have 0x2.
Path and archive agree except two Wrath files outside the Northrend folder (ND_NerubianEntrance01, the Nexus
platform).

**The MOPY 0x40 rules by tile too (2026-12-14).** `WMO_FLOOR_SKIP_RENDER40` / `WMO_CUTTER_SKIP_RENDER40` applied by
the model's MOHD flag (0x2: newer file) against by tile, on 46_52 and the 13 mixed tiles (`runw.py` scratch, WMO
floors): by MOHD 36629 matched, by tile 38027, by model path 37681. By tile gains on every newer tile (34_43
3699 → 4194, 47_52 4069 → 4308, 54_22 2799 → 2999, 35_43 1446 → 1629) but loses 15 on each older tile that holds the
vanilla-path ND_Necropolis01 / UndeadZiggurat (MOHD 0x2: 49_28, 49_51). So the older behaviour applies on an older tile
to a file without 0x2 (`'tile2'`, `_older_logic`): best or tied on every tile but 45_42 (1613 against 1644, three
TaurenHutD placements that also gain with `SPLIT_SNAP`: on that tile one model behaves older on both rules while
TaurenHutB behaves newer). The five benchmark tiles are unchanged. Both rules are stage-1 (per model) rules, so the
version may follow a per-model stage-1 result rebuilt at different times rather than the tile; too few models sit
on both kinds of tile to tell.

**The newer tiles keep the same pipeline and thresholds (2026-12-14).** Each own-cut and stage-1 setting moved
once on 46_52 (isolated: 6807) and 47_52 (with neighbours: 4308): partition cells off, clearance strip off, no re-merge
per cutter, removed width 0 / 0.08, rest width 0 / 0.08, cut dz 0 / 0.1, minimum cut 0.005 / 0.02, no own-plane
bound, uncut pieces first, no stage-1 finish, straight limits 1 / 15 mm (model, cutter, stage 2), no cutter or
source width filter, every cutter plane, Newell plane, height order, strip triangulation, strip area 0, clearance
1.95 / 2.05. None gains on both (best 47_52 +8 with removed width 0.08, 46_52 −38). Nor does any snap on 46_52: onto
any edge end 5 / 2 / 1 cm 6648 / 6716 / 6772, the vertex pool 6734, `ON_EPSILON` 1 cm 6709. The versions differ so
far only in the snap (old only) and the 0x40 faces (old only); the 46_52 small shifts are not either.

## What was left

Scores and recount on generator fa93eb0b, then the older analyses.

Scores now (exact rings): WMO floors 32_23 1194 / 1349 (89%), 29_18 4978 / 5734 (87%), 29_19 622 / 766 (81%), 46_52 8042 / 9189
(87%), 60_1 1037 / 1048 (99%); M2 floors 538 / 551, 219 / 232, 82 / 82; MPRR cell types 99.64%, nodes identical; MSLK flags 99.5%
(from the file's polygons). The PM4 writer is not built.

<a id="misses"></a>**Where the misses are (recount 2026-12-22, generator fa93eb0b).** 2702 of the 18086 recorded rings of the five tiles are missed
(scratch `rcdump.py`, `recount.py`, `recur.py`, `recv46.py`, `slide.py`; one class per ring):

| Cause | 32_23 | 29_18 | 29_19 | 46_52 | 60_1 | all |
|---|---|---|---|---|---|---|
| own cut (own cutters over the uncut polygon, no neighbour's cut there) | 137 | 62 | 6 | 996 | 0 | 1201 |
| a neighbour's cut changed our floor there | 1 | 942 | 87 | 7 | 0 | 1037 |
| neither (no cutter 0.03–2.05 yd over) | 17 | 116 | 13 | 131 | 4 | 281 |
| a corner on the tile border | 0 | 58 | 64 | 54 | 7 | 183 |

- By model: FARM 681 of 3782 and HumanTwoStory 667 of 2718 (29_18 + 29_19); on 46_52 Fortress 398 of 4267, the four Tuskarr huts 542 of 2991,
  Forge 173 of 1080, Tower 56 of 503; on 32_23 the footbridge 58 of 186. Near the border 183 of 593 are missed, elsewhere 14%.
- **Stage 1 is right on the farm tiles; the neighbour cut is what is left.** Of the rings recorded on 10 or more placements FARM alone (no neighbours)
  makes 79 of 80 and HumanTwoStory 99 of 104 (60 of 92 and 113 of 164 on 3 or more on 2026-12-14). 1202 of the 1348 misses are rings recorded on a single placement.
  Still wrong on every copy (model space): FARM ring at (-0.87, -4.76, 8.71), 31 copies, one corner 25 mm off under four cutters;
  HumanTwoStory (5.21, 4.32, -0.54), (5.10, 6.40, -0.54), (3.15, 4.06, 1.26), 12 copies each, and (6.46, -0.91, 4.25), 11.
- Missed / recorded by the number of own cutters over the uncut polygon: none 1258 / 12467 (10%), one 300 / 1665 (18%), two 313 / 2014 (16%), 3–5 468 / 1338
  (35%), 6 or more 363 / 602 (60%).
- 46_52, by uncut polygon: 584 missed rings lie on polygons where file and generator keep the same area and cut it along other lines, 418 where the
  generator keeps more, 181 where the file does, 3 where only the pieces join differently. With three or more cutters the generator keeps more on 102 polygons, the file on 23.
- Shape: the ring crosses ours 884, lies inside one of ours 832, ours is larger or smaller by a part 670, no floor of ours there 194, a union of ours 122.
- **Near misses:** 1355 (50%) have a generated ring with the same corner count and all corners right but one or two; 563 of them within 5 cm, 371 within 2 cm.
- **The lines are there; another one wins.** Of the 1039 corners 4–100 mm off ours (32_23, 46_52, 60_1), 315 slide along an uncut polygon's edge. The file's corner
  is on the side of an own cutter or its extension in 173, ours in 167, the corner mirrored about ours (chance) in 37; on no line of the model 26 / 23 / 113. A 2 yd level alone
  explains 5 of the file's and 11 of ours. So most are a choice between cutters (order, or how far a line runs), not a displaced line.

**The dated measurements from here on predate the rules of 2026-12-22**: [the cut](#the-cut), its [float32](#cut-float32), the [corner test](#join-corners) and the
[passes](#own-cut-passes) took the five tiles from 13372 to 15384 recorded rings.

**The file splits finer than the generator (2026-12-14, `uncutcls.py` scratch).** Missed file rings against the
generated rings at the same height (xy overlap): a generated ring contains the file ring 32_23 108, 29_19 101, 60_1 13;
the file ring is a union of generated rings 20 / 11 / 2; crossing 66 / 96 / 6. Of the file's edges inside a
generated ring (32_23 138, 46_52 huts 475), most lie on no source edge, cutter side or 2 yd line (58 and 266; the
32_23 footbridges hold 16 of these 58), then a cutter side's extension (29 and 67), a stage-1 fan diagonal (13 and 21); half of the
unexplained ones bound floor the file removes and the generator keeps.

**Order effects are small; the misses are systematic (2026-12-14, `mirror.py` scratch).** The Tuskarr huts are
mirror-symmetric about y = 0 in model space in large parts (35% of Hut01's vertices have a mirror vertex). Of our
ring pairs that are mirror images, both halves match the file in 178 / 145 (Hut01 / Hut03), one half in 17 / 18 (the
file breaks the symmetry: an order effect we lack) and neither in 49 / 41 (the same error on both sides). Of the file's
mirror pairs we break 14 / 28. Rings without a mirror twin in the file match far less (Hut01 440 of 863 against 361
of 382). So most misses come from a rule applied the same way on both halves, not from triangle, vertex or cutter
order; this agrees with the stage-2 order oracle (+4 on 32_23, +17 on 46_52).

**Where the lines are missing (2026-12-14, oracle runs; scratch `ceil2.py`, `lineclass.py`, `o29b.py`).**
- A missed ring is a union of our stage-2 merge inputs (fan triangles after the cut by others, the clip and the
  area filter) on 32_23 in 43 of 287, 29_19 40 / 325, 60_1 9 / 29, 46_52 (isolated) 237 / 2365, 29_18 237 / 2692; our
  inputs cross its boundary in 191 / 217 / 16 / 1651 / 1798 (matched rings: 1061 of 1062 are such unions). The
  merges are not the lever; the lines are.
- With no re-merge at all (`WMO_REMERGE_EACH=False`, `WMO_FAN_AFTER='pieces'`: our finest stage-1 partition) 32_23
  still crosses 186 of the 287: the file has lines our cut never makes. File edges through the interior of these
  finest pieces (32_23 / 46_52, one placement per model): in a cutter's plane but on no cutter side or model edge
  49 / 643, other 61 / 433, a cutter side's line 46 / 106 (on 32_23 30 run partly past the cutter), a model floor
  edge 32 / 199, a line through two source vertices of one cutter 17 / 23. On 32_23 62 of the 110 in-plane and other
  lines end on none of our piece vertices: our lines displaced (the near misses), not chords between our vertices.
- Near-miss corners on a cutter side (46_52, one placement per model, 584): the file's corner lies on the same
  vertical side line in 281 (1 mm; moved to the cutter plane along the floor's or the cutter's normal 102 / 99). The
  side lines are right; the other line through the corner differs (in 106 ours is the cutter-plane crossing).
- Receivers cut by one own cutter (46_52, one placement per model): file rings inside them 629 matched, 493 missed.
  Accepted own cuts agree with the file's removal (`rejected.py`: file removes 7671, keeps 0, mixed 318).
- **29_19: the cut by other objects is wrong in itself.** Each FARM / HumanTwoStory placement given the model's
  consensus file rings (model space, recorded on 2 or more placements, non-overlapping) as its stage-1 polygons
  (`pm4gen._STAGE1_REPLACE_HOOK`): consensus rings 348 / 374 (base 294); rings cut by a neighbour inside a consensus
  ring 56 / 120 (base 48), with the file's neighbour floors as cutters too 59 / 120, and then the cut on whole
  pieces / fanned pieces / per fan triangle / along every plane 61 / 58 / 52 / 55; other rings 91 / 272 (base 99).
  Right stage-1 polygons are worth at most about +54 on 29_19; the neighbour cut loses half its rings even with
  the file's input and cutters. Of the oracle's failures with no neighbour cutter over them, all are tile-border rings
  (placements 1092797, 1092800, 1092801): the file keeps clipped fan triangles apart where we merge them, or has a
  corner 5 cm inside the border (msur 232: (10133.387, 15665.268) where our clip has two border points 0.10 yd apart).
- Tile-border rings (a corner on the border), matched / recorded: 29_18 67 / 138, 29_19 68 / 143, 46_52 187 / 251,
  60_1 52 / 61 (other rings 2975 / 5596, 373 / 623, 6642 / 8938, 967 / 987).
- **29_18, the neighbour cut on placements off the tile border** (scratch `s2clean.py`, `ptagree.py`): stage-1
  polygons whose file rings all match on every placement where nothing cuts them ("verified"), on the placements
  where a neighbour cuts them: 207 of 725 file rings matched (uncut on other placements 1145 / 1145). With the file's
  neighbour floors as cutters 228 / 758; those only for objects earlier in placement order / later / by uid either
  way 222 / 206 / 217 / 211. Cutters reaching below the receiver ("crossing") hold 608 of the 725 (163 matched).
- The region is right; the lines are not. Sample points under a neighbour cutter (29_18 inner placements, 11884):
  file and ours disagree on 438 (file keeps, we remove 371); with the file's neighbour floors as cutters 492;
  file floors only for earlier objects 398, later 534. Where the kept region agrees (to 0.5% of the polygon), our
  ring holds several file rings 117 times, a file ring holds several of ours 8, and the two cross 56; most are
  corners off by 1 to 5 cm on the 2 yd and crossing lines.
- Lines of missed file rings inside verified polygons: collinear with our cutters' sides (and the neighbour's file
  ring and triangle) 711, only a neighbour's file ring edge 188, nothing 337. A file corner off a line of ours
  (6 mm to 10 cm) lies on a cutter side 57+, at 2 yd 12+, on nothing found 217 of 528.
- Those lines (29_18, verified polygons, `lines2.py`): on a cutter side's line we have too 522; of the ones we lack,
  on a side's line 112 (< 3 mm), parallel to a side 3-46 mm inside it most of the rest; vertical side planes fit
  them (along the cutter's normal 121 of 633 only where h is 0). Of the unexplained edges, 195 border removed floor
  (115 with our cutter at 0-2 yd on both sides: the file's cutter there is a polygon we do not have; on no level
  line of any cutter triangle) and 107 are T-junction seams. No vertex chord, no collision triangle's 0 / 2 yd level.
- **Most 29_18 misses are model-wide (stage 1).** Rings recorded on 3+ placements of a model (`consmodel.py`): FARM
  92 (we make 60; 1536 of 2182 occurrences), HumanTwoStory 164 (113; 993 of 1315). About 20 FARM rings on 19-33 of
  the 36 farms each, also in 29_19's file, are not ours on any placement: ~970 ring occurrences on 29_18. Of the
  missed occurrences 401 cross our stage-1 polygons, ~340 lie inside one: the file has own-cut lines we lack. Those
  lines (`ownlines*.py`) are on no own cutter side, no 0 / 2 yd level of any own cutter or collision triangle, no model
  edge (FARM 621, HumanTwoStory 299 occurrences).
- **The FARM porch is cut by the stair as the stair's own cut left it.** Porch rings 28 / 29 / 30 / 31 (z 8.65, 25-33
  placements) have corners on the upper floor's triangle edges at exactly 2 yd above the porch and at the stair's cut
  corner (2.598, -5.715, 10.659), which the upper floor (12.665) made: with the stair's finished floors as cutters
  (`WMO_OWN_CASCADE='replace'`) our porch gets the file's lines (2.778, -3.361), (2.059, -4.487), (2.109, -4.598).
  The mirrored left porch then takes the left stair's cut outline, which the file does not have there. Cascading
  only FARM cutter 20 (right stair, upper triangle): +93 occurrences, no loss; left stair 24 / 25: -58 each; any
  single HumanTwoStory cutter: no change. Our stair cut corners there are 0.9-2 cm off the file's, which sits on the
  upper floor's vertex xy.
- The FARM porch's kept region is the plain one (29_18, 0.05 yd grid over the porch, `porchgrid.py`): removed by
  the file and within 2 yd of a raw own cutter and of a finished floor 3310, kept by all 11731; removed with only the
  raw cutter in 2 yd 36, only a finished floor 43, neither 262 (bottom-left, under roof 27 at 2.0-2.3 yd, inside the 2 yd
  of roof 24's plane extended). What the cascade changes there is the split lines: each file line inside the kept
  porch extends a side of a cut roof piece through a reflex corner of the removed region (the dormer edge's line, the
  roof creases 30/31 and 20/30).
- With the 2.5 cm rule the cascade (`WMO_OWN_CASCADE='replace'`) reproduces the whole right porch (FARM rings #1-#5,
  29_18 recurring-ring screen 2867 against 2793 without it, 2731 before the rule), but not the left (#44 / #55 lost) nor
  the ground floor #17; one file corner left on the right is the porch's model vertex (6.049, -6.026), 6 cm from our 2 yd
  line of the finished roof (its fit plane 1.978 yd over that corner). Five tiles: 32_23 1047 (+21 / -36 against the
  baseline before the rule; Westfall_Stable 1103922 +2 / -18: the file keeps the raw cutter's x = 1.802 line where our
  finished floor ends at 1.998), 29_18 3164 (+223 / -101), 29_19 451 (+23 / -13), 46_52 6785 (+173 / -217), 60_1 1021
  (+2 / -0).
- Cascade variants with the 2.5 cm rule (29_18 + 29_19 recurring-ring screen, 2793 without a cascade, 2867 with
  'replace'): finished floors first and the raw cutters after them (`'addfirst'`) 2867, five tiles 32_23 1061 (+14 / -20;
  Westfall_Stable -8), 29_18 3164 (+168 / -100: FARM +161 / -100, the left porch #44 / #55 and ground floor #17 on every
  farm), 29_19 451 (+15 / -13), 60_1 1021; the finished floors reordered (`WMO_OWN_CASCADE_ORDER` reverse / zmean / zdesc /
  area / by source cutter): 2254 / 2483 / 2502 / 2303 / 2731; fanned from vertex 0 and merged again first
  (`WMO_OWN_CASCADE_FAN`) 2672 (the right porch needs the roof's stage-1 crease edge, which the fanned roof lacks);
  only the cutters their own cut changed, replaced in place 2731. Leaving out one finished floor at a time (FARM,
  `casdrop.py`): only the left dormer roof's stage-1 polygon (-3.402, -8.346) (-0.312, -8.204) (-1.549, -4.874)
  (-2.246, -5.715) changes the left porch (+58, #44 / #55, no loss): its edge on the 24 / 25 crease splits the porch
  where the file has no line, while its mirror's edge on the 30 / 31 crease is a file line on the right.
- With the 5 cm on-tolerance (2026-12-15): the cascade finished floors first (`'addfirst'`) 32_23 1071 (+16 / -16),
  29_18 3269 (+135 / -103), 29_19 465 (+12 / -12), 46_52 7017 (+215 / -210), 60_1 1021 (+2 / -0): +39, no tile lower,
  but it trades about 380 rings for 340, so which finished floors cut is not understood; not adopted. The
  on-tolerance in the WMOs' stage-2 cut by other objects too (`OTHERS_SPLIT_ON`): 1 / 3 / 5 cm 29_18 3245 / 3243 / 3270
  (+78 / -45 at 5 cm), 29_19 466 / 466 / 462; 32_23 and 46_52 unchanged; the edge splits alone change nothing.

- **The neighbour cut works on the fanned and merged polygons (2026-12-15; `WMO_OTHERS_CUT_POLYGONS='merged'`,
  `OTHERS_MERGED_FAN='whole'`, `OTHERS_SPLIT_ON` 0.05).** Each placement's fan triangles are merged again (as the
  object's cutter shapes, `OTHERS_CUTTER_SOURCE='fanned'`) and those polygons are cut whole, with the own cut's 5 cm
  on-tolerance and splits along the removed part's edges; a changed polygon's pieces go whole into the stage-2 merge.
  29_18 3237 -> 3377 (+197 / -57; FARM +142 / -15, HumanTwoStory +55 / -42), 29_19 465 -> 474 (+18 / -9), 32_23,
  46_52, 60_1 unchanged; 29_18 emits 5787 polygons against 5859 (file 5734). Without the on-tolerance +94 / -81;
  pieces fanned from their vertex 0 3294, the polygon's fan triangles clipped to the pieces 3323. Before it, on
  29_18 (`s2clean.py`): stage-1 polygons verified uncut, file rings on the placements where neighbours cut them 215 / 788;
  of 2497 missed rings 1774 are placement-specific (crossing ours 672, inside one of ours 533, one of ours inside 329,
  not covered 160, a union of ours 80; `misscls.py`), and only 263 have a ring of ours with the same corner count within
  5 cm (`nearall.py`). File edges inside one of our rings (1254, `insidelines.py`): on no stage-1 edge, fan diagonal or
  neighbour side 596, a stage-1 edge 312, a neighbour cutter side 244, a stage-1 fan diagonal 99. Placements are exact
  (corner offsets on matched rings 0.01 mm, `placeerr.py`), M2 corners too but the boardwalk (1.4 mm, `m2err.py`).
- Recurring-ring screen for the 46_52 own cut (`MINC=1 MODELS=HUT,TOWER consfast.py 46_52`, about 1 min): 2339 of
  3494 (Tuskarr huts and tower, one placement each).

**WMO floor misses, by kind** (`python -I floor_misses.py 32_23`, 2026-12-13):

| kind of miss | 32_23 | 29_19 | what it needs |
|---|---|---|---|
| cut: a cut corner the generator never makes | 97 | 145 | the cut applied to other pieces (below) |
| cut: a cut corner only on a generated edge | 118 | 105 | the cut line is there; the pieces are split or merged differently |
| cut: every cut corner made | 53 | 38 | the partition of the cut pieces |
| uncut: an edge along no mesh edge | 33 | 46 | a fan diagonal kept, or another vertex 0 (below) |
| uncut: every edge on mesh edges | 26 | 9 | merge order |
| generated, no file floor at its centre | 75 (115 yd²) | 53 (25 yd²) | removal (small) |

The generator has floor under almost every missed file polygon: what is wrong is the shapes, not which floor exists.
Single-case replays of the own cut (the Fortress receiver 3712, Forge 3855, Fortress 5335, Hut03 2853) gave the
partition-cell, bend and graze rules of the recipe; their traces are in the controls
([floor partition](#floor-partition-and-cut-traces)). Uncut misses with an edge on no mesh edge are
mostly fan diagonals from vertex 0 of our stage-1 polygons; the 0.6 models score worse and 1.12 equals 3.3.5, so the
baked models were the 3.3.5 ones: work on the algorithm, not on guessing other model data.

**The cut by other objects (29_18 / 29_19).** On FARM and HumanTwoStory, rings that recur at the same model-space
place on most placements match 69% / 80%, placement-specific rings (shaped by a neighbour) 13% / 17%
([controls](#the-cut-by-other-objects)). The removal is right: of the floor the cut
by others removes on the two tiles, 185 yd² is kept by the file against 11748 yd² removed by both. Two thirds of that
lies under a neighbour floor the file itself lacks there, but cutting with what is left of the neighbours gains at most
14 rings even with the file's own floors as the oracle ([controls](#the-cut-by-other-objects)).
What differs is the partition. The file cuts by one neighbour at a time in placement order, splits the whole stage-1
polygon along a cutter's lines and leaves removals under 4 cm; neighbour cutter corners lie about 1 mm off the file's
(no plane choice is exact), which moves corners on sloped floors by centimetres, and our merge still rejoins 259 file
lines and misses 102 past our stage-1 polygon. A final polygon of the file can also join fan triangles of two stage-1
polygons whose union is not convex (29_19 Farm 1092305 msur 569, [controls](#the-cut-by-other-objects)).
Missed rings that our floor covers but 5–15 cm off in height are non-planar rings split differently, not missing floor.

**The own cut.** Against the final output the partition along source edges is nearly right (88 of 3348 internal
source edges differ on 32_23 + 29_19, `wmo_partition_evidence.py`); the pre-cut merge cannot be scored on its own,
because a join across a triangle's edge 0 or 2 comes back as the stage-2 fan diagonal
([test set](#own-cut-what-is-still-wrong)). The split order agrees with the file at 319 of 334 cutter
corners; how far the lines run does not: 425 yd of extensions only ours, 141 yd only the file's. 43 of the 120
corners only we extend are two near-collinear cutters, where the file keeps the earlier cutter's line and our
re-merge after each cutter keeps the later one ([extensions](#own-cut-what-is-still-wrong)).
This is the several-cutter loss in the table above, and with the near misses most of what is left.

**One model at a time (2026-12-15).** The own cut is the same on every placement of a model, so a stage-1 miss on
an isolated placement repeats on all of them: on 29_18 FARM loses 471 recurring occurrences and HumanTwoStory 310 this
way. Until the [passes](#own-cut-passes) of 2026-12-22 the own cut went by WMO group like this (`WMO_OWN_INPLACE='group'`): a cutter of an earlier group cuts with its
finished stage-1 floors in their output order, one of the same group with its outline (FARM's roof, group 0, cuts the
upper floor, group 1, as its finished pieces; the Westfall stable, one group, cuts its ground with the raw stair).
29_18 3377 -> 3448 (+138 / -67), 29_19 474 -> 477, 46_52 7012 -> 7019 (+8 / -1), 32_23 and 60_1 unchanged; the
isolated FARM 68 -> 70 of 82. The left half of FARM's upper strip is still wrong: it needs the roof 24 2 yd line run
past the roof's outline (Ruled out, the own cut). A non-flat finished floor cuts as its fan triangles, each on its own
plane (`WMO_OWN_INPLACE_FIN_SPLIT='fan'`): FARM's east roof quad joins two roof faces, and the file's floor corner at
(6.049, -6.026) and line end at (3.675, -5.679) are exactly the 2 yd line of its fan triangle (v0, v2, v3) (1.966 yd at the
corner; the quad's least-squares plane puts the line end at (3.838, -5.790)). Flat floors stay whole: fanning them too
adds a kink where a fan diagonal crosses the 2 yd line. 29_18 3448 -> 3478 (+31 / -1), 29_19 477 -> 480, 46_52 7019 ->
7021 (+3 / -1); isolated FARM 71 of 82. The own cut is cached per model and inputs (`OWN_CUT_CACHE`), and the group
batches get only the cutters near their receivers (`INPLACE_PREFILTER`), with identical output: 46_52 1190 s -> 259 s,
60_1 641 s -> 122 s, 29_18 108 s -> 51 s. Among the finished floors of one cutter, the piece holding the cutter's
earliest vertex cuts first (`WMO_OWN_INPLACE_FIN_POS='rawvertex'`): roof 24 = (v0 (-7.465, -8.533), v1 (-0.312,
-8.204), v2) splits into Q = (v0, (-3.402, -8.346), (-2.247, -5.715), (-2.162, -4.878)) and the piece holding v1; Q
cutting first runs its edge line on to the beam (2770, 2750 exact); on the mirrored right half, roof 30 = (v0, v1, v2)
holds v1 in the piece the floor's line comes from, and that piece cuts first there. 29_18 3478 -> 3544 (+66 / -0), 29_19
480 -> 487 (+7), 46_52 7021 (+1 / -1), 32_23 and 60_1 unchanged; isolated FARM 73 of 82, Stable 167.

**The work, in order of payoff:**

1. The cut by other objects on dense tiles (1037 [missed rings](#misses), 942 on 29_18): the objects' own floors are right there, the cut is not.
2. The [polygons the file drops](../../../docs/PM4.md#dropped-polygons) (942 we make and it lacks), then which cutter's line wins under three or more cutters (46_52, 32_23). Then the five
   rings FARM and HumanTwoStory still miss on every copy ([misses](#misses)).
3. The partition of cut pieces (171 rings on 32_23 with cut corners on generated vertices or edges) and the uncut
   partition (59). On 60_1, the corner needed by DragonIsles_C MSUR 693 and 694 is a placed WMO vertex at
   stored (868.824585, 32511.080078, 8.536629). In group 2 the model-space merge joins MOVI 1437 to
   1434/1436/1435, then drops this vertex on a 74.952 yd edge with a 0.00001366 yd inward offset. Source polygon
   913 survives the cut intact and stage-1 ring 968 passes the long edge to the fan. Changing the final fragment
   order cannot restore that vertex. A signed turn-area cutoff of 0.001 yd² before and after the own-object cut
   also leaves both records unmatched. The unresolved question is which model-space join preserves the corner.
4. The M2 cases in [M2 floors](#m2-floors) (21 polygons on 32_23, 19 on 29_18).
5. MSUR order (32_23's prefix; 29_18/29_19 follow [the cut list](#corner-pool)), then the writer.
6. The rest of the open questions below.

### Open questions then

1. MSHD a/b/c.
2. MSUR class bit 0x01; MPRR types 0x20/0x29 and 0x19 (not reproduced).
3. MSLK: which candidates become links (it also decides [which floors are dropped](../../../docs/PM4.md#dropped-polygons)), with wedge links at a shared corner; flag 4's partner choice; bit 0x10.
4. MPRL edge points: which (polygon, leaf) pairs get one (best Jaccard 0.56).
5. MSCN: the 4+ corner polygons 0.01–0.02 yd off; their z; the 10–28 yd outliers.
6. Object cover on 46_52's big WMOs (IoU 0.80).
7. The swim depth for 0x09 and the exact 1.45–1.61 yd limit for bit 0x04 floors.
8. WMO floors: the near-miss corner shifts; the footbridge, whose cut parts act before the uncut
   cutters ([passes](#own-cut-passes)); the other-diagonal quads.
9. M2 floors: the order of other objects' cutters (WestfallShed 1113214), the 29_18 plank and boardwalks, the float32
   crossings (M2s have no stage 1: no per-model file, [How the generator was built](../../../docs/PM4.md#how-the-generator-was-built)).
10. MSUR order: 32_23's prefix, and the steps where the [cut list](#corner-pool) and the file disagree on 29_18/29_19.
11. Why the bake's M2 scales differ from the `_obj0`'s, and why the fences, giant barrels and ExcavationRopes were not
    baked.

## Ruled out on older pipelines

In PM4.md these stand as names only. Scores are matched polygons (32_23 unless noted; M2 scores 32_23 / 29_18 / 29_19).

**Merge** (the directed merge: receivers in MOVI order, edges from vertex 0, lowest-index donor, convex ≤ 10 corners,
1/6 yd plane; the entries before 2026-12-22 were tested with a 0.2 mm inward bend and 7 mm straight, now [one corner test](#join-corners))
- A cross product as the straightness test alone and merging across all groups lost before (entries below). Flipped: the cross product now decides both
  the inward and the straight side, only at a join's two corners, and the merge crosses groups only within one surface class.
- Orders: global (longest shared edge, largest area), breadth/depth-first, lowest index first, by distance to the seed
  plane or height, normal-angle limits 5–45°, ear clipping, Hertel–Mehlhorn. Receivers (`WMO_PRECUT_ORDER`): reverse 676,
  lowest corner 811, mean height 740, highest 760 (MOVI 922); BSP order 'mobr' / 'mobn' and NvTriStrip seeds 'nvseed' /
  'open_first' / 'open_last' / 'coll_first' / 'coll_cyclic' all worse. Another edge walk (`WMO_PRECUT_EDGE_ORDER`),
  a corner limit below 10 (`WMO_PRECUT_MAX_CORNERS`): worse.
- Plane tolerance (`PLANE_TOL`) other than 1/6 yd: 0.05 / 0.1 / 0.15 / 0.18 / 0.25 all worse (sharp optimum); the
  own-cutter merge alone tighter (`WMO_CUTTER_PLANE_TOL`); the stage-2 one (`WMO_FINAL_PLANE_TOL` 0.05–0.25).
- Convexity: a 0.001 sine tolerance, sign only (M2 505), refusing every straight corner ('reject'); inward-bend limits
  (`WMO_PRECUT_EPS`, `WMO_REMERGE_EPS`, `WMO_FINAL_EPS`) 0–1 mm: 0.2 mm is right (11 windmills; gaining and losing
  merges on HumanTwoStory overlap at 0.002–0.157 mm).
- Straightness measured otherwise (`STRAIGHT_MODE`: 3D distance, turn sine, span ratio, cross product) or at 1–20 mm;
  one tolerance for every merge (`STRAIGHT_TOL`); keeping straight corners ('keep', `WMO_PRECUT_STRAIGHT`, `WMO_MODEL_STRAIGHT`);
  never dropping vertex 0 (`MERGE_KEEP_V0`); folded straight corners refused (`FOLD_TOL` 1–20 mm: folds merge almost
  everywhere).
- Stage 2 refusing a join that makes a corner straight (`WMO_FINAL_REFUSE_STRAIGHT` 0.1–7 mm, with `REFUSE_STRAIGHT_DZ`
  / `REFUSE_STRAIGHT_MIN`), or drops a straight corner another polygon uses (`WMO_FINAL_REFUSE_TJ`): the file refuses some flat
  near-straight joins (Westfall_Stable 1103922 polygons 874/875, FarmB 1774/1775/1857) but no threshold separates
  them; list stage-2 joins with `pm4gen._STAGE2_LOG` / `_JOIN_LOG`.
- Material rules (`WMO_MAT_SPLIT`, `WMO_MAT_DONOR`, any stage): 893–928 (932 then). Render seams as merge boundaries
  (`WMO_SEAM_ADJACENCY`): worse (the bake welded by position).
- Fan passes: before the cut (`WMO_FAN_REMERGE`), on the cutters (`WMO_FAN_CUTTERS`), on own-cut pieces before each
  next cutter (`WMO_FAN_EACH`); fan orders (`WMO_FAN_ORDER`), lone triangles kept out (`WMO_FAN_SKIP_TRIANGLES`);
  strips instead of fans (`WMO_TRIANGULATION`); fans after the last merge are the rule.
- Splitting at reflex corners, Schroeder decimation, Delaunay flips; qbsp's routines (`pm4qbsp.install`: TryMergeWinding's
  vertex 0, MergeFaceToList / MergeNodeFaces, the far-point metric, `CONTINUOUS_EPSILON`) 643–1030 against 1046; Tozour's
  3→2 merge and restarting loop (`pm4navmesh.install`) 781–914 / no change.
- Stage 1 in float32 world coordinates: 46_52 −32; the stage-2 tests before float32 rounding (`WMO_FINAL_TEST_FRAME`,
  `WMO_FINAL_SNAP32=False`): −11. Stage-2 input minimum area (`WMO_FAN_MIN_AREA`) 0.005–0.02 (0.01 rule). Refusing a final merge across a tile-border height bend: 60_1 +5/−2, 46_52 net −2.
- The HumanTwoStory bench (t452 at v369; solved by the [corner test](#join-corners)): refusing a dropped corner backed by downward faces gives the bench but
  32_23 +6/−4, 29_19 +1/−9.
- Stage-2 merge order: fans of cut polygons first/last (`WMO_FAN_CUT_FIRST`), pieces cut by others first
  (`WMO_FINAL_CUT_FIRST`), across groups (`WMO_FINAL_GROUPS=False`), every cut-piece order (`WMO_CUT_PIECES_FIRST`
  'rev', 'revsrc', 'srcrev', 'wasc', 'wdesc', 'w1desc', by area or corner count; first in cut order is the rule).

**Own cut** (stage 1, model space). Results dated before 2026-12-22 were measured on the old cut (`subtract_cut`): they rule out changes
to it, not to [the polygon clip](#the-cut) that replaced it.
- Cutters: the floor's own triangles, unmerged walkable triangles (`WMO_OWN_CUTTER_TRIS` 975), only kept triangles
  (`WMO_CUTTERS_KEPT`), only floors the file keeps (oracle, `WMO_OWN_CUTTER_FILTER`: dropped floors do cut), small
  merged cutters out (`WMO_CUTTER_MIN_POLY`), MOPY 0x40 out (`WMO_CUTTER_SKIP_FLAGS`: 46_52 −105; of the floors
  `WMO_FLOOR_SKIP_FLAGS`), the width filter on every cutter face (`WMO_SOURCE_MIN_WIDTH_FACES`), a steeper slope
  (`WMO_CUTTER_MIN_NZ`), walls, every crossing wall, every overhead triangle, doodads (the floor continues under 151 of
  188 barrels), portals (none near the marked cases), the cutters' own stage-1 floors iterated (+10/−28).
- Planes: Newell through a corner or the mean (`WMO_CUT_PLANE='newell0'`) instead of least squares; the cutter's sides
  along its normal; the 2 yd measured along the cutter or floor normal (vertical fits 38% within 3 mm; Forge 3813).
- Thresholds: lower bound (`WMO_CUT_DZ`) 0–0.1 (0.03 rule); clearance (`WMO_CLEARANCE`) 1.98–2.1 and 2.002–2.005
  (+4 / −3 / −29: no constant offset); minimum cut (`WMO_MIN_REMOVED`) 0–0.02 (0.01 rule); removed width
  (`WMO_MIN_REMOVED_WIDTH`) 0.01–0.15 (then 0.04 with the 0.01 yd² minimum; now 0.05 alone); rest width (`WMO_MIN_REST_WIDTH`; 0.05 / 0.03 with the 5 cm rule: 32_23 1062 / 1062, 46_52 three models 1650 against 1652); 2 yd as a
  test only (`WMO_SPLIT_CLEARANCE=False` −16); the thin-strip rule variants (`STRIP_ANY`, `STRIP_WIDTH`, `STRIP_PLANES`,
  `STRIP_MAX_RATIO`, `STRIP_MIN_R`).
- Splits: along every cutter plane (`WMO_SUBTRACT_FACES=False` 1030; on M2 cuts `SUBTRACT_FACES` 528), splitting then undoing, T-junction vertices before
  the merge (`TJUNCTIONS`) or before the stage-2 fan (`WMO_STAGE1_TJ` net 0), snap distances (`CUT_EPS`,
  `SPLIT_ON_EPS`, snap to any vertex or by edge fraction), welds 7–25 mm (`WELD`), float32 crossings (1–2 of 26 bit
  exact), qbsp's ClipWindingEpsilon / `ON_EPSILON` / SubtractBrush fragments (≤ 1045); corners snapped to a floor
  vertex after the cut (`WMO_CUT_SNAP` 3–9 cm; the rule snaps in the split, `SPLIT_SNAP`); the split point welded to
  any model floor vertex within 3 / 5 cm, as qbsp's vertex pool (`SPLIT_SNAP_POOL` 1048 / 1046, 29_19 437 / 439 against
  1054 / 441); a crossing snapped onto a piece vertex lying under an own cutter's vertex (`SPLIT_SNAP_CUTTER_XY`, 29_18
  FARM recurring occurrences 1536 -> 1431, the dormer roof rings lost: the snapped corner sits 5 mm off the 2 yd plane, the
  supported-face test drops the plane; with `CUT_FACE_EPS` 1 cm: no change), onto any piece vertex (`SPLIT_SNAP_MODEL`
  False) or the same cutter's crossing (`SNAP_SAME_CUTTER` 5 / 3 cm) on the 29_18 + 29_19 recurring-ring screen: 2679 /
  2656 / 2590 against 2731; the cutter's outline clipped at 2 yd with its corners within 1 cm on the bound
  (`CHORD_CLIP` lsq + `CHORD_EPS` 0.01: FARM 1532, gains the dormer rings #10 / #52, loses porch #44 / #55; screen
  2718, 0.5 / 2 cm 2665 / 2718, plain `CHORD_CLIP` lsq FARM 1455; with the cascade 2857);
  the own cut's cutter side planes shared per model when nearly equal (qbsp's FindFloatPlane;
  `PLANE_SHARE` 1e-5 / 1 cm to 5e-4 / 4 cm: 32_23 1052–1014, 29_19 436–432 against 1060 / 441) or snapped onto a model axis
  (qbsp's SnapVector; `PLANE_AXIS` 0.06° / 0.3° / 1.1°: 1060 / 1058 / 1034, 46_52 0.3° 6797 against 6812); slivers by qbsp's WindingIsTiny instead of the 4 cm width (`REST_TINY` 0.05: same WMO score, M2
  530 → 528; 0.1 / 0.2 worse); inside tests on cut pieces (parity, eight rays).
- Cut order: own cutters by height (29_18 −200), highest, smallest first, reversed (`WMO_OWN_ORDER`); planes in the
  removed part's boundary order (46_52 +73/−309); re-merge between cutters off (`WMO_REMERGE_EACH=False` −13) or only
  the cutter's own pieces (`WMO_REMERGE_SCOPE='new'` −4); pieces of one source only (`WMO_PROTECT_CUTS`).
- 46_52 small shifts (2026-12-14, no neighbours; six models Tower, Hut01–04, Hovel: 2420 / 3699): a cutter's side
  planes in another order (`CUTTER_EDGE_ORDER` reverse / rot1 / rot2 / longest / shortest: 1379 / 1469 / 1472 / 1494 /
  1474 against 1609 without Hut01); a cut's supported planes shortest chord first (`CUT_CHORD_ORDER='short'` 2219, gives
  Hut01 1169 exactly; 'long' 2118); T-junction vertices in the re-merge after each cutter (`REMERGE_TJ` 5 mm: 2420,
  +4 / −4); `WMO_OWN_ORDER` 'highest' / 'height' 2355 / 2388; `WMO_MIN_REST_WIDTH` 0: 2421 (+3 / −2). The file's off
  corners lie on our receiver edge (median 0.8 mm) but on no other cutter plane: least squares over the source
  vertices, area-weighted normal, Newell, largest or first triangle, float32 (147 corners on plane or clearance lines,
  median 1.4 cm off, single-triangle cutters too); cutter outlines with the writer's 0.1 yd collapse explain 1 of 433;
  side planes tilted along the cutter normal (offset / height not constant); 280 of 433 file corners lie on no side,
  plane or clearance line of a cutter over them, nor of our stage-1 pieces, within 3 mm.
- 46_52 extensions under a neighbouring cutter (Hut01 1169, Tower 188; same six models, 2420): a side whose extension
  lies under another cutter applied last (`CUT_DEFER_COVERED` any / all / mid: 2365 / 2401 / 2368; 1169's extension
  lies just outside 215, so it never fires); thin removals still made when the same cutter removes an accepted part
  of the receiver (`CUT_SIZE_PER_RECEIVER`: with rest width 0 2414, +10 / −16, gives 1169; rest 0.04 2411; width test
  only 2420; only on pieces under 4 cm (`'sliver'`) 2422, on the five tiles 32_23 1054 (the footbridges −6), 29_18
  3029, 29_19 441, 46_52 6812 (+4 / −4), 60_1 1019); a crossing snapped onto the same cutter's earlier crossing on
  that edge (`SNAP_SAME_CUTTER` 5 / 2 cm: 2359 / 2397); `WMO_MIN_REST_WIDTH` 0 on the five tiles 32_23 1054, 29_18
  3029, 29_19 441, 46_52 6811, 60_1 1019.
- Cut lines and reference planes (2026-12-14; 32_23 isolated 1058, 46_52 Tower + Hut01 + Hut03 isolated 1644):
  planes within 5 / 10 / 20 / 30 / 50 mm of a piece corner count as through it (`SPLIT_ON_ALL`: 32_23 1046 / 1042 /
  1038 / 1029 / 1015; the six 46_52 models 2390 / 2368 / 2336 / 2310 against 2420); the removed part bounded by the
  cutter's 3D outline clipped at 2 yd over the piece's plane (`CHORD_CLIP` newell0 / lsq / orig 1052 / 1048 / 1048,
  sides last (`CHORD_ORDER='last'`) 1050 / 1046, no lower clip 1046); the 2 yd and crossing bounds as vertical lines
  where the cutter plane meets the piece's plane (`CLEAR_REF` newell0 / lsq / orig 1054 / 1052 / 1054; on 46_52
  1643 / 1640 / 1645, the crossing bound only (`CLEAR_REF_PART='zero'`) 1641 / 1640 / 1643: Hut01 1364 made by
  'orig', +7 / −7); `WMO_CUT_PLANE='newell0'` again 1054, with `CLEAR_REF` 1054. Vertex recall within 3 mm (2737 of
  3110 file corners) drops with each. Of 106 file corners on a clearance line on 32_23, 47 fit any plane choice of
  cutter and floor, none dominant.
- The stage-2 merge order as an oracle (the stage-1 polygons fanned in the file's MSUR order of the cut rings): 32_23
  1058 → 1062, 46_52 isolated 6807 → 6824; other oracle orders lose (1021–1047). The order is a small lever.
- Folds kept in the own cutters only (`WMO_CUTTER_FOLD_TOL` 2 / 5 / 10 / 15 mm, a join refused when a dropped straight
  corner bends more in height): 32_23 1044 / 1044 / 1044 / 1050 against 1060, 29_19 440 / 440 / 440 / 441. Witness:
  Farm 1113212 MSUR 1313 / 1399; the file's line x = −6.172 is the fold between the flat strip t750 + t751 and the slope
  t859 + t860 inside cutter 97 (exactly straight in xy, 1.6 cm fold), run 5.6 yd past the cutter, and the file's floor
  stops there too. Not made either way.
- The writer's short-edge collapse over the object's shared vertex pool (every polygon moves with the dropped vertex,
  shortest edge first; `WMO_FINISH_POOL` 'start' / 'old', the older vertex kept): 32_23 1047 / 1049, 29_19 437 / 441,
  46_52 three models 1582 / 1608 against 1644. Of the near-miss corners shifted 6 mm–10 cm, 23 of 139 (32_23 + 29_19)
  and 135 of 709 (46_52) sit on a vertex of another generated ring.
- Per receiver, the own cutters in another order (`CUT_RECV_ORDER` 'area' / 'area_asc' / 'h' / 'h_desc' / 'dist': xy
  overlap largest / smallest first, mean height over the receiver lowest / highest first, overlap nearest the
  receiver's vertex 0): 32_23 1048 / 1036 / 1046 / 1034 / 1050 against 1060; 46_52 three models 1600 / 1614 / 1610 /
  1599 / 1599 against 1644. The cutter list order stands.
- After the 5 cm removal rule (32_23 1062, 29_18 3042, 29_19 441; 46_52 Tower + Hut01 + Hut03 isolated 1652): merged
  own cutters under an area (`WMO_CUTTER_MIN_POLY` 0.03 / 0.05 / 0.07 / 0.1: 32_23 1062 / 1062 / 1053, 46_52 1653 /
  1655 / 1653 / 1641); the own crossing bound as the chord where the cutter's outline meets the piece's plane
  (`CHORD_ZERO` newell0 / lsq / orig: 32_23 1062, 46_52 1652 / 1647 / 1654); the neighbours' fanned cutters rounded to
  float32 stored coordinates (`OTHERS_CUTTER_SNAP32`: 29_19 447, 29_18 3035); the stage-2 cut by width alone
  (`OTHERS_MIN_REMOVED` 0 with 4 / 5 cm: 29_18 3037 / 3042, 0.005 with 5 cm 3043; 29_19 441); the M2 cut by width
  alone (`MIN_REMOVED` 0, `M2_MIN_REMOVED_WIDTH` 0.05: M2 530 / 82 / 213 against 214, WMO 1061 / 441 / 3037).
- The removal decision by the removed part's size alone (32_23 + 46_52 huts, our decisions where they decide the
  outcome, against the file): the best single threshold of each measure is right on 491–492 of 514 (32_23) and on
  3923–3967 of 4207 (46_52): xy width (2 × area / longest edge) 4.8 cm, 3D width 4.4 cm, minimum width 2.8 cm,
  2 × area / perimeter 1.9 cm, area 0.0027 yd². On 46_52 159 cuts the file does not make remain (their cutters are
  smaller, median 0.34 against 0.72 yd², same flags, present in the file's floor as often: 32_23 12 / 4 against 459 /
  18) and 84 thin parts it removes. Parts wholly in the last 10 cm under the 2 yd line: the file keeps 6 and removes
  22 (32_23), 6 / 25 (46_52).
- The file's lines inside our rings that follow nothing (46_52 huts, 266): 63 follow a level line of a cutter that does
  not lie in the floor (38 at its plane, 11 at 0.03 yd, 1 at 2 yd; the rest have no cutter over them); 112 run between
  two points on cutter sides (chords), 41 from a cutter side to a model vertex.
- The 2 yd line under the collision triangle above instead of the merged cutter's least-squares plane (Hut01 isolated,
  file corners that are no model vertex, 1.9–2.1 yd under some cutter): within 0.5 / 1 / 2 mm of the triangle's 2 yd
  30 / 55 / 70 of 152, of the plane's 20 / 40 / 54 (ours by construction 101 / 134 / 151 on the plane). Witness: Hut01
  MSUR 1428 under roof cutter 11 (±8 mm off its plane): the file's corners lie 2.000 / 1.999 under triangles 46 / 38
  and 2.004 / 2.006 under the plane; ours 1.995 under triangle 46. Neither surface explains most corners.
- The re-merge after each own cutter (`_REMERGE_LOG`): of the lines it joins across, the file has no line on 39 of 46
  (32_23) and 367 of 415 (46_52 huts), and keeps 6 / 40 that we erase.
- Lines carried into a neighbouring receiver: of the file's edges inside our rings that follow a cutter side's
  extension, 30 of 30 (32_23) and 76 of 77 (46_52 huts) lie in a pre-cut polygon that the same cutter overlaps, so a
  cutter-major cut with a re-merge across receivers would not make them.
- Cutting triangles instead of merged polygons (716 / 737); cutting the pre-cut polygons' fan triangles
  (`WMO_FAN_CUT_TRIS` re-checked 874); rule 3 left out (`WMO_RULES=('cut',)`: little, but the battlements need it);
  the stage-1 finish before neighbours take the stage-1 polygons (29_19 −7); stage-1 pieces under 0.01 yd² dropped
  (`WMO_PIECE_MIN_AREA`: no change); a wall backing the upper floor edge as a cut condition (Forge 186/114 against
  744/334, Fortress 3712 under 3800 and 4254: no separation).

- The own cut's kept part as one polygon (boolean difference), ear-clipped and convexified by the re-merge after the
  cutter, instead of the split along the removed part's planes (`REST_TRIANGULATE` 'ear' / 'ear0' / 'convex'): 32_23
  915 / 913 / 935 (+12 / −139 for 'convex'), 29_19 377. The file extends the cutter sides as we do.
- A piece still split when its removed part stays (`WMO_SPLIT_KEPT` 'shallow' / 'deep' / 'size' / 'every'): 32_23
  1064 / 1062 / 1050 / 1052, 29_19 440 / 441 / 436 / 435.
- Own-cut plane order (`WMO_OWN_PLANE_ORDER`): supported planes, heights first ('heights') 32_23 1036, 29_19 407;
  every plane, heights first 1010 / 400; the cutter's own plane first ('p0first') no change.
- 2 yd corners on a model edge (32_23, 65): within 1 mm of the fit plane's line 22, the exact triangle surface 24,
  heights at the edge's ends interpolated (cutter triangles / cutter fan) 22 / 22, Newell plane through vertex 0 22,
  through the mean 24.

- The stage-2 merge's edge walk (`WMO_FINAL_EDGE_ORDER`): reversed / from edge 1 / from edge 2 / edge 0 then
  reversed: 29_18 2551 / 2667 / 2558 / 2869, 32_23 929 / 973 / 945 / 1008, 29_19 382 / 398 / 385 / 421.
- Own cutters as the model's finished stage-1 floors (`WMO_OWN_CASCADE`): 'replace' 29_18 3044 (+102 / -100, all
  FARM), 29_19 437, 32_23 1044 (Westfall_Stable -16), 60_1 1021, 46_52 6777 (+159 / -211); the own cut's merged raw
  pieces ('piecesmerge') 3043 / 437 / 1030 / 1021; each cutter first cut by the others ('self', 'selfmerge') and the
  raw pieces ('pieces'): recurring-ring screen 2666 / 2666 / 2637 against 2731 (29_18 + 29_19). With the file's
  recurring rings as cutters (oracle) FARM 1264 against 1536.

- After the 5 cm on-tolerance (2026-12-15; screens: FARM / HumanTwoStory recurring 2941, 46_52 huts + tower 2339):
  cutters replaced in place, once their receiver with the same corners is cut, by its pieces for the receivers after
  it (an in-place loop over the receiver list; code not kept) 2908 / 2343, with `WMO_CUT_PLANE='tri0'` 2908 / 2346;
  `CLEAR_REF` newell0 / lsq / orig / origlsq (the source polygon's fit plane) 2866 / 2339, 2866 / 2327, 2866 / 2341,
  2866 / 2323, the crossing bound only (`CLEAR_REF_PART='zero'`) 2941 / 2337, 2941 / 2332, 2941 / 2339, 2941 / 2327;
  `WMO_CUT_PLANE` 'tri0' / 'newell0' 2941 / 2350 both, 'tri0' on the five tiles 32_23 1075 (+4 / -0), 29_18 3237,
  29_19 465, 46_52 7014 (+49 / -47), 60_1 1019; `WMO_OWN_CUTTER_TRIS` 2382 / 2182; `WMO_REMERGE_EACH=False` 2941 /
  2326, `WMO_REMERGE_SCOPE='new'` 2941 / 2330, `WMO_SPLIT_KEPT='shallow'` 2941 / 2338; `WMO_OWN_CASCADE` replace / add /
  addfirst 2979 / 2339, 2941 / 2333, 2979 / 2338. Witness for the plane: Hut01 (46_52) rings 115 / 380, two roof
  strips that cut each other (cutters 145 and 704): the file has one shared xy line (z 1.3-3.5 cm apart) where each of
  our cuts makes its own; with 'tri0' 115 matches, 380 not. `WMO_OWN_CASCADE` addfirst / replace with 'tri0': 2877 / 2269,
  2877 / 2275; with addfirst 380 matches (its line is the side of the finished 145 piece) and 115 not. The shared line
  fits one strip cut by the raw cutter and the other by the first one's finished piece (an order effect), which the
  in-place loop above did not reproduce over the models.
- Adjacent stage-1 polygons of FARM / HumanTwoStory (29_18 recurring rings, 65 pairs, `s1join.py`): the file keeps the
  shared edge on 20 and joins across it on 45; neither the planes' angle (under 0.5 degrees: 11 kept, 29 joined), the
  corner deviation, nor whether the polygons were cut separates them.
- Fan passes in the own cut after the 5 cm rule (screens 2941 / 2339): before the cut (`WMO_FAN_REMERGE` 1) 2685 / 2241,
  on the cutters (`WMO_FAN_CUTTERS`) 2762 / 2322, both 2637 / 2238. The 46_52 huts + tower misses (1153, `misscls.py`):
  crossing ours 474, inside one of ours 389, one of ours inside 201, not covered 58, a union of ours 31; file edges
  inside one of our rings (543, `insidelines.py`): on a stage-1 edge that is a model mesh edge 180 (a cut line 25), on
  no stage-1 edge or fan diagonal 295, a fan diagonal 42: the stage-2 merge joins across stage-1 edges the file keeps.
- One model at a time (2026-12-15, scratch `onemodel.py`, `lever.py`, `localcmp.py`). FARM 29_18 uid 1092726 has no
  neighbour cutter and scores 68 / 82 isolated (corners 288 / 312): its 14 misses are stage 1 and repeat on every FARM.
  Recurring rings (count >= 3) our isolated stage 1 misses: FARM 26 of 92 (471 of 2182 occurrences), HumanTwoStory 50
  of 164 (310 of 1315). Eight FARM rings of the upper floor strip (z 8.6-8.8, y -6.0 to -2.7, 234 occurrences) are one
  case: the roof over the strip is mirror-symmetric about x 0.176, the file's partition of the strip is not. Its lines
  are the roof's stage-1 pieces: the dormer edge (-2.247, -5.715)-(0.176, -0.199) (mesh t142) splits roof 24 and the
  floor carries the same line (2747 / 2751 on the right; on the left 2771 runs it on to the beam at (-1.319, -3.603));
  the left corner goes along roof 24's 2 yd line extended past the roof's outline to the floor's edge ((-5.699, -5.596):
  1.98 yd under 24's plane, 2.32 under roof 27 above it).
- `WMO_OWN_CASCADE='replace'` after the merged-receiver stage 2: isolated FARM 69 / 82 (corners 295), the strip's right
  half exact (2747, 2748, 2749, 2751), the left half and ground ring 2784 lost (+4 / -3 on every FARM placement). Five
  tiles 32_23 1058 (+18 / -31), 29_18 3410 (+33), 29_19 473, 46_52 7012 (about +240 / -240), 60_1 1022. Westfall_Stable
  32_23 uid 1103922 -17 (isolated 167 to 152): its ground rings 730 / 732 are split by stair cutter 155 (y -7.996, 0.8 yd
  up) as the raw cutter, while its finished floor, cut by 156 above it, ends at y -7.749. Roof 24 cutting floor 57 as
  its finished pieces and stair 155 cutting ground 70 raw both fit an in-place cut in list order (receivers and own
  cutters are the same list). Cutters before the receiver cut with their finished stage-1 floors, the others raw
  (`WMO_OWN_CASCADE='before'`, both shapes in the list, filtered per receiver in subtract_cut): FARM 67, Stable 166; the
  later ones finished 67 / 153; all but the receiver's own finished 66 / 152; the receiver's own raw 66 / 152. The
  last two should equal 'replace' (69 / 152): the raw outlines left in the list change the cell, rim and bend passes
  (`_subtract_wmo_cells`), so the list order is not settled by this test.
- The own cut with a cutter list per receiver (`WMO_OWN_INPLACE`, `_own_cut_inplace`; 'control' equals the shared list
  on every screen). Isolated FARM / Stable (68 / 167 before): in list order with each receiver's cut pieces ('before')
  67 / 166, the same as the filtered list above, so the cell passes were not the cause; every cutter as its finished
  stage-1 floors in cutter order ('all') 66 / 157, finished first / last 66 / 155, 66 / 157, in stage-1 output order
  69 / 157; earlier groups finished in cutter order / first / last 67 / 167 each, in stage-1 output order 70 / 167
  (adopted), other groups (either side) 70, later groups 68. Screens (FARM + HumanTwoStory / huts, 2941 / 2339): earlier
  groups 3008 / 2339, other groups 3008 / 2339, `WMO_OWN_CASCADE='replace'` 2979 / 2339. In-place pieces lack the
  stage-1 merge across receivers (FARM roof 30 with 31: the vertex (1.852, -4.812) the floor's line runs through).
- Finished cutters, after the group rule (isolated FARM / Stable 70 / 167): every finished floor of an earlier group
  first instead of that group's outlines (`WMO_OWN_INPLACE='groupall'`) 70 / 167, last 68 / 167; finished floors split
  into their parts over the uncut cutters, each on that cutter's plane (`WMO_OWN_INPLACE_FIN_SPLIT=True`) 70 / 167;
  every finished floor fanned (flat ones too) 70 (the right corner exact, a kink at (2.815, -5.720) on the flat roof
  piece); `WMO_CUT_PLANE` tri0 / newell0 with finished cutters 70 / 70 (corners 298); flatness limit 1 / 5 / 20 mm the
  same (71); every cutter, uncut ones too, in the stage-1 order of its finished floors ('allstage1') 71 / 164; straight
  corners kept before the cut (`WMO_PRECUT_STRAIGHT='keep'`, which until now still dropped them at the end of the merge)
  71 / 165, with the cutter merge too 61 / 167: the re-merge after each cutter drops them again before the cut uses them
  (the right ground strip's mesh vertex (6.339, 1.313) is 3.9 cm from the sill cutter's edge line, inside the 5 cm rule).
- Uncut own cutters that are not flat cut as their fan triangles too (`WMO_OWN_RAW_FAN`, after the finished-floor fan
  rule): isolated FARM / Stable 71 / 169 (from 71 / 167); five tiles 32_23 1069 (+6 / -8), 29_18 3442 (+35 / -71), 29_19
  480 (+3 / -3), 46_52 6988 (+38 / -71), 60_1 1019; only above 2 cm 1070 / 3442 (+1 / -37) / 480, above 5 cm no change.
- FARM's left upper-floor corner (2771, isolated FARM / Stable 71 / 167 unless given). The file removes the floor south of
  Q's 2 yd line run west past Q's outline edge B-C ((-7.465, -8.533)-(-2.162, -4.878)) to the floor's edge: the line
  through Q's removed-part corners (-2.247, -5.715) and (-3.325, -5.680) meets the edge at (-5.698, -5.602), the file
  (-5.699, -5.596); only Q's plane is under 2 yd there (1.80 at the corner; T3, raw 27 and 23 2.0-2.05). A replay of the
  floor's cut (scratch `orac*.py`) with Q first and Q's split along B-C skipped (its removed part still bounded by B-C)
  gives 2771 within 6 mm, 2770 and 2750. Skipping that split by a general rule loses: the removed part's closing edge
  (Q's B-C is it, Q''s mirror B'-C' is not) 53 / 145, also with its edges in ring order 50 / 139; the cutter's closing
  edge 58 / 157; every edge another cutter shares 55 / 163; the cutters' closing edge left out of the outline (floor replay:
  5 pieces left). Split along the removed part's edges in its ring order 61 / 157. Cutter side planes reversed / rotated
  by 1-3 / longest / shortest first 44 / 53 / 46 / 57 / 58 / 47, Stable 150 / 156 / 152 / 159 / 157 / 164. Finished floors
  of one cutter in reversed stage-1 order 68 / 167 (the left strip's 2770 right, the mirrored right half wrong: the
  rule is the cutter's vertex order, adopted). Floor cut as its mesh triangles or as its fan from vertex 0 (replay): no
  change on the strip. The roof's cutters in the file's partition ((S, M, K, N), (S, N, V), (M, Z, K)): no change.
- After `WMO_OWN_INPLACE_FIN_POS='rawvertex'` (isolated FARM / Stable 73 / 167): the removed part found with the height
  planes before the sides (`R_CLIP_HEIGHTS_FIRST`) 64 / 170 (the roof's dormer cut lost), for finished cutters only 72 /
  167 (2753's corner (-2.256, -5.737) right, the mirrored 2747 / 2751 lose theirs at (2.598, -5.715)), for uncut cutters
  only 64 / 170; no re-merge after each cutter (`WMO_REMERGE_EACH=False`) 73 / 165.
- After 'rawvertex': finished floors in their uncut cutter's list order instead of stage-1 output order between cutters
  ('rawvertex_src') 67 / 167 (hut 02 on 46_52 205 / 311 either way). The stage-1 merge's cut pieces with (first, last)
  cutter ties broken by the first receiver vertex each holds: isolated 73 / 168; five tiles 32_23 1075 (+4), 29_18 3532
  (+13 / -25), 29_19 489 (+3 / -1), 46_52 7011 (+15 / -25); with the receiver index before it 73 / 167. A removed part's
  corner on a cutter vertex counts as on the 2 yd plane only within a tighter limit, else the part is found with the
  height planes first (`R_CLIP_HEIGHTS_FIRST` as a float; FARM's floor under roof piece (S, M, N, V): V is 1.1 cm over
  the plane and the file's corner is the exact crossing (-2.256, -5.737), while the mirrored V' at 0.7 cm stays a
  corner): isolated FARM 0.5 / 0.6 / 0.8 / 1 / 1.2-3 cm 70 / 72 / 74 / 74 / 73, Stable 167; at 8 mm five tiles 32_23
  1071, 29_18 3570 (+31 / -5), 29_19 491 (+4), 46_52 7007 (+1 / -15), 60_1 1019.
- Westfall_Stable (isolated 167 / 193): its rings 725 / 726 under a cone of five steep cutters (113-117, apex 2.25 yd up)
  need the removed part found height planes first (with it for uncut cutters: 170).
- Stage-2 merge (2026-12-15): the 0.2 mm inward-bend test only on the corners left after dropping the straight ones
  (29_18 FARM 1092719 msur 2211 needs it: two cut pieces of stage-1 polygons 4 / 5 share an exactly straight model edge
  that float32 placement bends 0.7 mm inward): 32_23 997 (+12 / -86), 29_18 3377 (+31 / -198), 29_19 463 (+2 / -26),
  46_52 6825 (+19 / -215), 60_1 1015 (-4). The same tests before float32 rounding (`WMO_FINAL_TEST_FRAME='raw'`) 29_18
  3527 (+44 / -61), 29_19 483 (+3 / -7), 32_23 1053 (+9 / -27).
- Neighbour cutter shapes, again with the current stage 2: unfanned stage-1 polygons (`OTHERS_CUTTER_SOURCE='stage1'`)
  29_18 3506 (+15 / -53), 29_19 492 (+6 / -1); the fanned merge keeping straight corners / refusing joins that make one
  (`FANNED_MERGE` keep / reject) 3527 (+5 / -22) / 485, 3518 (+22 / -48) / 490; 32_23 unchanged. (29_18 FARM 1092735
  msur 951 / 1072 / 1073 and HumanTwoStory 1092736 msur 4 / 62 / 706 / 707 share the line from the HumanTwoStory roof's
  vertex (-3.035, -5.168) along its stage-1 edge between polygons 13 / 15, which the fanned merge erases; such lines
  explain 13 of 1690 missed-ring edges on 29_18.)
- 29_18 verified stage-1 polygons cut by neighbours (`s2clean.py` / `s2one.py` scratch): 299 / 914 file rings matched;
  of the 615 missed rings 598 have a corner on none of ours and an edge on none of our segments (3 mm). Their 2163
  edges (`edgecls*.py`): on the receiver outline 731, on our segment 564, on a cutter side line we do not run there
  506, on a neighbour stage-1 edge 13, other 606 (of which 292 run level over some cutter: h 0 +-0.04 about 100,
  2.00 +-0.05 about 120, the rest spread; 157 pass through a cutter vertex). Cutter sides projected onto the receiver
  along its normal explain 13 edges against 1279 for vertical sides. Corner offsets of the missed rings to our nearest
  vertex: under 3 mm 1078, 3 mm-5 cm 425, 5-30 cm 411, over 30 cm 507.
- Footbridge (32_23 1113551, one group, 54 / 93 isolated): the file keeps the deck split along the railing panel line
  x 4.866 and the post caps' 2 yd lines (1551 / 1556 / 1559); our re-merge after each cutter joins them again. No
  re-merge (`WMO_REMERGE_EACH=False`) or re-merging only the new pieces 53; every cutter as its finished floors
  (`WMO_OWN_INPLACE='all'`) 56; `WMO_OWN_CASCADE` replace / addfirst (no group rule) 58 / 58 (1559, 1571, 1575 exact).
- Tile-border misses on 46_52 (61 of 251, `border.py` scratch): no shared cause; corners kept 1-2 cm inside the border
  where we keep the border point after the 0.1 yd collapse (3619, 3622), border vertices kept or dropped, and interior
- Tuskarr Hut02 (46_52 uid 1414774, one group, 205 / 311 alone; 2026-12-16, `recv.py` / `nmone.py` / `hutscr.sh`
  scratch; screen = the six huts, tower and hovel alone, 2525 / 3699). Merged own cutters under 0.01 yd² do not cut
  (`WMO_CUTTER_MIN_POLY` 0.01, the floors' own minimum: two post-cap slivers of 0.0073 yd² over receivers 42 / 45):
  screen +2, 46_52 7023 (+2 / -0), the other tiles unchanged; adopted. Not adopted: the stage-2 fan from the ring's
  last vertex (`WMO_TRIANGULATION='fanlast'`, screen 2157; it fits rings 2680 / 2683, where the file drops a 0.0096 yd²
  fan sliver (v2, v3, v4) that a fan from v0 does not make) and rotating the ring first (`WMO_FAN_ROTATE` zmax / zmin /
  idxmin: Hut02 + Hut04 + Hovel 709 / 723 / 733 against 811); the writer's collapse keeping the edge's end
  (`MIN_EDGE_KEEP='end'`, screen 2497; it fits post cap 2543); the in-place cut in list order (`WMO_OWN_INPLACE='before'`)
  2529 (Hut01 855, Hut02 207, Hut03 497, Hut04 429, Tower 355, Hovel 186); later groups finished 2525; the cutter's
  finished floors only where the part its own cut removed lies outside the receiver's 0.03-2 yd band
  (`WMO_OWN_INPLACE='reach'` / 'groupreach', Hut02 + Hut04 + Hovel + Tower 1153 against 1163; it fits receiver 59,
  ramp under cap 170, and breaks 37, where cap 171's raw lines are the file's although its removed part is not over 37).
- Whole-tile gain / loss on 46_52 (2026-12-16): every cutter as its finished floors (`WMO_OWN_INPLACE='all'`) 6986 (+214
  / -249; Fortress +65 / -50, Hut01 +42 / -53, Forge +27 / -51); `WMO_OWN_CASCADE='replace'` without the group rule 7012
  (+233 / -242); `MIN_EDGE_KEEP='end'` 6968 (+6 / -59); `WMO_REMERGE_EACH=False` 6995 (+36 / -62); `WMO_FAN_ROTATE='idxmin'`
  6468; `WMO_OWN_INPLACE=None` 7012 (+0 / -9). About 230 rings want a cutter's finished floors and about 245 its raw
  outline; no tested rule (group, list order, reach) separates them.
  corners 6 mm-23 cm off.
- Finished or raw per (receiver, cutter) pair, 46_52 alone (2026-12-16; scratch `fpair.py`, `fpfeat.py`, `fpregion.py`,
  `fporacle.py`, table `fptable.csv`; test hook `_INPLACE_PAIR_HOOK`). Every own cutter 0.03-2.05 yd over a pre-cut
  receiver whose finished floors (fanned as they cut) are not its outline: 4632 pairs on the ten models, 1653 of which
  change the receiver cut alone. Each flipped alone against the default (`'group'`), the receiver's file rings scored on
  the whole placement: 311 pairs decide (147 want the finished floors, 164 the raw outline; 303 are same-group cutters,
  default raw), 757 change the rings but not the count, the rest change nothing. All gaining flips at once (an oracle):
  Hut01 +21, Hut02 +6, Hut03 +25, Hut04 +14, Tower +18, Forge +27, RoundBuilding +2, Fortress +68 (about +181 on the
  tile). No feature separates them (always raw: 164 / 311): the best single split is list order (cutter after the
  receiver: finished) 192 (Hut03 46 / 60, Fortress 54 / 84, but Hut02 2 / 9, Hut04 14 / 27); at most one later cutter
  over the cutter 185; the cutter within 0.42 yd over the receiver 179; source triangle order (MOVI) 178, BSP leaf 179,
  render batch (MOBA) and material 171, MOPY flags, mutual cut, where the cutter's removed part lies (over the
  receiver, in its band, above, below), areas, flatness, stage-1 output order 165-182. Depth 2: 72% on the first 225
  pairs, over-fitted. A flip changes the split lines across the whole receiver, not only near the cutter (Hut04
  receiver 62: cutter 292's finished floor lacks a small corner, and two rings at the far end are lost), so the ring
  labels are noisy.
  **Region test** (floor only, no lines): receiver points under the part of a cutter its own cut removed (raw outline
  0.03-2 yd over, no finished floor of it over), under no other cutter (raw or finished), kept / removed by the file
  (80% of the points): with the cutter within 0.12 yd over the receiver (crossing floors) kept 92 / removed 11, but
  our output keeps 86 of those already; stacked (0.125-2 yd) kept 59 / removed 131: the raw outline is right two to one,
  and our output removes almost all of them (before the Fortress: file kept, ours removed 44; both removed 87). Nothing
  separates the stacked kept ones: list order (cutter before the receiver 40 / 61, after 19 / 70), all the cutter's
  source triangles before the receiver's 25 / 19 (else 19 / 69), same render batch 7 / 34, order and height of the
  cutters that cut the cutter (2.0-2.4 yd over the receiver 19 / 12), by model (Forge 17 / 8, Hut03 5 / 41). The same
  cutter keeps floor over one receiver and not over its neighbour (Forge cutter 570: kept over 641 and 674, removed over
  642). As an in-place order (kept: the cutter processed before the receiver) the 190 constraints are nearly acyclic
  (3 on a cycle), but no key fits beyond the 2 : 1 base rate (zmax 138 / 52, area 122 / 68, index 110 / 80, x, y).
  Modes tried (`WMO_OWN_INPLACE`; an earlier group's cutter stays finished except in 'beforerev'), screen Hut01-04 +
  Tower + Hovel + Forge 3331: 'srcorder' (every source triangle of the cutter before the receiver's) 3301; 'after'
  (cutter after the receiver in the list) 3318; 'near' (within `WMO_OWN_INPLACE_NEAR` over it) 0.2 / 0.42 / 0.7 3336 /
  3339 / 3321, five tiles at 0.42: 32_23 1071 (+2 / -2), 29_18 3508 (+1 / -37), 29_19 487, 46_52 7042 (+115 / -96),
  60_1 1019; 'beforerev' (in place, reverse list order, receiver pieces) 3343 (Hut02 201, Tower 362), 32_23 1055 (+7 /
  -23), 29_18 3377 (+32 / -199), 29_19 474 (+5 / -18) (46_52 and 60_1 not finished: the sequential cut is slow); with the group rule ('groupbeforerev') 32_23 1055, 29_19 487.
- The clipped-ring split order's variants (2026-12-22; screen Hut01-04 + Tower + Hovel + Forge 3331 before, 3362 with the
  rule): the outline not clipped by the piece's sides (`R_EDGE_ORDER='cutter'`) 3361, 29_18 3547 (+35 / -32), 29_19 490 (+4 /
  -1), 60_1 1022 (+5 / -2); the outline clipped with the 5 cm on-tolerance (`R_EDGE_ORDER_EPS`) 3368, 29_18 3541 (+45 / -48),
  29_19 487; the walk started at the first height edge (code not kept) 3013.
- The small-corner rule elsewhere (2026-12-22; same screen, 3362 before, 3413 with the rule): stage-1 polygons only 3401; stage 2
  only 3399, with the cutters 3411 (29_18 3606, +46 / -9: it removes small corners the file has); both stages 3406, with the cutters 3418 (29_18
  3602, +46 / -13); the pre-cut receivers too 3405 against 3406; before the edge collapse 3401 against 3406; the first small corner from vertex 0
  instead of the smallest 3402 against 3406. As the straightness test inside the merges (a negative straight tolerance): all three merges
  3319, the stage-2 merge with the rule there and on the cutters 3413 (29_18 3561, +48 / -56; 29_19 487). It does not replace the 7 mm: stage-1 merges at
  1 mm 3392 against 3406, stage 2 3397 against 3399, cutters 3412 against 3413. 14 orders of the clean-up on the raw stage-1 rings
  (`finvar.py` scratch; 85 rings that decide): edges then smallest corner 76, corners then edges 70, one combined walk 61, no
  corner rule 13.
- With the small-corner rule in place (2026-12-22, screen 3413): the same 0.01581 yd² as the stage-2 input minimum (`WMO_FAN_MIN_AREA`)
  3405, on cut pieces (`WMO_PIECE_MIN_AREA`) 3410, as the removed part's minimum instead of its 5 cm width 3355, with the width
  3357, on merged cutters (`WMO_CUTTER_MIN_POLY`) 3414 and no change on five tiles; `WMO_SOURCE_MIN_WIDTH` 0 with the new area:
  32_23 -9, 29_19 -4, 29_18 +1 / -42. Rerun, still losing: `SPLIT_ON_ALL` 0.045 3402, `R_CLIP_HEIGHTS_FIRST` 0.008 3409 (32_23 -2, 29_19 +3 / -3,
  29_18 +30 / -27), `WMO_MIN_REST_WIDTH` 0 3410, `WMO_MIN_REMOVED_WIDTH` 0.04 3396.
- What the 5 cm removed width stands for (`THIN_TEST`, 2026-12-22; screen 3414 with 2 × area / longest edge): the smallest width of
  the part under 5 cm 3420 (the rule now; 0.04 3400, 0.055 3416 and 32_23 +4 / -3, 29_18 -4; on the split-off parts too 3419, 46_52
  +5 / -1); no corner further than 5 cm inside some cutting plane 3405 (4 cm 3392); the writer's finish leaving nothing of the part 3365
  (with the 0.01581 yd² area 3323, on the split-off parts too 3373). The recorded polygons' own thickness has no step (rising smoothly from 1 to
  10 cm, `corpthick.py` scratch).
- The removed width again, with the 5 cm on-tolerance in place (same screen, 3331; is the width rule only the
  tolerance?): `WMO_MIN_REMOVED_WIDTH` 0 3297, 0.03 with `WMO_MIN_REST_WIDTH` 0 3309.
- A near-miss corner as the crossing of the *neighbouring* receiver's cutter line with the shared edge (46_52 alone,
  `nbr.py`): true on Fortress receivers 3918 / 3950 (1 mm, ours 9.8 mm off along the edge), but over the missed rings' corners
  on a pre-cut edge 52 against 54 for the same corners slid 2 cm, so by chance; only on the cutter's own plane 13 against 2.5.
- Isolated FARM 1092726 (68 / 82): `WMO_OWN_CASCADE_FAN` with replace 61, `WMO_OWN_CASCADE` 'pieces' / 'piecesmerge'
  66 / 66, `WMO_OWN_ORDER` reverse / highest 53 / 64, `WMO_OWN_PLANE_ORDER='heights'` 62, `CUT_RECV_ORDER` area / h
  57 / 57.


**Cut by other objects** (stage 2, per placement)
- With the old cut, the height bounds from the least-squares plane of the cutter's part over the receiver: 29_18 3675 (+55 / -9), 46_52
  7192 (+65 / -14), 32_23 1081, M2s 519; superseded by `clip_cut`, which clips the cutter itself.
- Order of the other objects' cutters (`WMO_OTHERS_ORDER`): lowest first across objects (−38 against per object),
  highest first, by top or bottom corner; any object order is within 3. M2 floors keep lowest first (highest −3 / −1).
- The block cut, neighbours in the model-space stage 1 (`WMO_BLOCK_CUT`): 29_18 2850–2974 against 3023.
- The cascade (neighbours cut first): under every other object (`OTHERS_CUTTER_CASCADE`, +4 net, +186 polygons); their
  finished floors, a top-to-bottom bake (`OTHERS_CASCADE_FINAL` −9); uncut floors split, finished decide ('decide',
  `OTHERS_CASCADE_SPLIT` −8 / −5); even the file's own floors as oracle only +14. An M2 cutting with its finished
  floors (`M2_CUTTER_SOURCE='final'`): no change. Neighbours' stage-2 floors (`OTHERS_CUTTER_SOURCE='stage2'`) −6;
  as triangles (`OTHERS_CUTTER_TRIS`) −16; their stage-1 copies finished first (29_19 −3).
- The cut on stage-1 polygons: passed whole ('pieces' 2978) or fanned from vertex 0 (`True` 2964) instead of each fan
  triangle keeping its part; all lines at once 2773; T-junction vertices before the stage-2 merge
  (`WMO_FINAL_TJUNCTIONS`) −6 / −190; stage 2 not undoing the cut (`WMO_OTHERS_PROTECT`) −6 to −13; a kept removed
  part still splitting (`OTHERS_SPLIT_KEPT`) +1; the clearance strip (`OTHERS_CLEARANCE_STRIP`) no change; removals
  wider than 4 cm spared (`OTHERS_MIN_REMOVED_WIDTH` 0.06 / 0.08 / 0.12: −3 / −13 / −36); the tile clip rounded to float32 (+5/−3 on three tiles).

- The cutter side order in the stage-2 cut only (`OTHERS_EDGE_ORDER` reverse / rot1 / rot2 / longest / shortest):
  29_19 420 / 429 / 424 / 431 / 426.
- The clearance from the receiver polygon's plane in the stage-2 cut only (`OTHERS_CLEAR_REF` newell0 / lsq / orig):
  29_18 3044 (+9 / −7) / 3040 / 3042, 29_19 441 all.
- The other objects' cutter plane (`OTHERS_CUT_PLANE`) through vertices 0, 1, 2 ('tri0') / Newell through vertex 0:
  29_18 3032 (+12 / −22) / 3038 (+14 / −18), 29_19 441 / 443, 32_23 and 60_1 no change. (One 29_18 corner pair fits
  'tri0' to 1 mm with the file's floor as cutter; with file cutters and 'tri0' the verified polygons above keep 218.)
- Points of the file's corners off our lines, against every cutter plane (fit, Newell through vertex 0, vertices
  0-1-2, 0-last, the fan surface) over every receiver plane (fit, Newell, fan triangle) at 0 and 2 yd within 2 mm:
  no choice separates (each 42–81 of 1050; none 796).
- Stage-2 plane order (`OTHERS_SUBTRACT_ORDER`): height planes first 29_18 2920 (-122), 29_19 428; the cutter's
  own plane first ('p0first') 2985 / 430. The weld (`WELD`) 1 mm / 0.1 mm: 29_18 2972 / 2968, 29_19 431 / 429.
- Single-cutter clean failures (29_18, 8): every rotation and reversal of the cutter's side planes, none matches.
- Before 'merged' (2026-12-15, stage-1 polygons split and each fan triangle clipped, 'fan'; 29_18 3237, 29_19 465):
  re-merge of a polygon's pieces after each cutter (`OTHERS_REMERGE`) 3239 (+9 / -7) / 462, with `OTHERS_SPLIT_ON` 0.05
  3266 / 459; with `OTHERS_SPLIT_ON` 0.05: the own cut's thresholds too (dz 0.03, 5 cm width, no area, re-merge) 3271 /
  459, each fan triangle cut (`WMO_OTHERS_CUT_POLYGONS` None) 3255 / 461, 'pieces' 3251 / 465, True 3233 / 459, 5 cm width
  and no area 3270 / 462, dz 0.03 3273 / 462; the block cut (`WMO_BLOCK_CUT` append / first / height) 3206 / 456, 3150 /
  448, 2689 / 386; a changed stage-1 polygon merging only with itself in the stage-2 merge (`OTHERS_CUT_KEY` ring / cut)
  3184 / 461, 3178 / 461.
- With 'merged' + 'whole' + `OTHERS_SPLIT_ON` 0.05 (29_18 3377, 29_19 474): `FANNED_MERGE='drop'` 3332 / 476,
  `OTHERS_SPLIT_ON` 0.03 / 0.07 3339 / 476, 3347 / 473; 5 cm width and no area 3376 / 474; `WMO_OTHERS_CUT_DZ` 0.03 3379 /
  474; `FANNED_GROUPS=False` 3375 / 474; `WMO_FINAL_CUT_FIRST` 3367 / 473; `WMO_OTHERS_ORDER` None 3315 / 468;
  `OTHERS_REMERGE` 3329 / 470 (without the on-tolerance); `OTHERS_CUTTER_SOURCE='stage2'` 3381 / 481 but M2 32_23 528
  against 530.
- The placement's finished floors (clipped, merged, finished) cut whole by the others (`WMO_OTHERS_CUT_POLYGONS='final'`,
  `OTHERS_CUTTER_SOURCE='stage2'`): 29_18 3396 (+271 / -112), 29_19 481, 32_23 1070, 46_52 7013, 60_1 1019, but 6168
  polygons emitted on 29_18; cutters 'fanned' 3383 / 477; its pieces merged again per polygon / all
  (`OTHERS_FINAL_REMERGE`) 3391 / 485, 3369 / 484; cut as fan triangles merged again (`OTHERS_FINAL_FAN`) 3255 / 467;
  with `WMO_OTHERS_ORDER` None 3308, `OTHERS_REMERGE` 3396, on-tolerance 0.04 / 0.06 / 0 3386 / 3393 / 3358, the own cut's
  thresholds 3401. Its losses are corners 1-3 cm along a cut line that the stage-1 split had right.
- With 'merged' (29_18 3377, 29_19 474): a cut polygon's pieces merging only among themselves / not at all
  (`OTHERS_MERGED_KEY` poly / piece) 3386 (+43 / -34) / 476, 3378 / 471; piece corner heights from the fan triangle under
  them (`OTHERS_MERGED_Z`) 3352 / 470 (the losses of 'merged' include corners whose height the merged edge interpolates
  across a dropped fold, 3.5 cm on HumanTwoStory 1092742 ring 667, but the file follows the merged edge more often);
  `OTHERS_CUT_PLANE` tri0 / newell0 3360 / 474, 3371 / 475; `OTHERS_CLEAR_REF` lsq / origlsq 3341 / 473, 3333 / 473;
  `OTHERS_CASCADE_FINAL` 3375 / 474; `OTHERS_CUTTER_CASCADE` True / merge 3377 (+58 / -58) / 471, 3373 / 473;
  `WMO_OTHERS_ORDER` list_rev / obj_highest / list_inner_highest / obj_lowest 3375 / 474, 3374 / 474, 3386 (+64 / -55) /
  470, 3377 / 474.

## The controls

### Own-cut rules and their witnesses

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

### Own cut: what is still wrong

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

<a id="m2-scales-before-the-decoding"></a>
### M2 scales before the decoding

Until 2026-12-23 the scales of the `_obj0` were taken as stored and `pm4diff.py --refit-scale` (`refit_m2_scales`) moved each M2's scale within 0.5% to where the most recorded corners fell on its collision within 3 mm. That read the recorded
file, was no rule, and stopped at 572.858 for 573, 654.883 for 655, 828.745 for 829: near enough for most polygons, not for boards cut by one another. The [decoded scales](../../../docs/PM4.md#m2-scales) replaced it: M2 floors 32_23 546 → 551 of 551,
29_18 222 → 232 of 232; WMO floors unchanged; MSHD 172 → 179 of 218 tiles. The text of `docs/PM4.md` on the M2 floors before:

> Exact polygons: 32_23 546 / 551 (four more are corners that moved from 6 to 12 mm with the [exact placement](../../../docs/PM4.md#placement), all of one M2 whose scale is a guess), 29_18 222 / 232, 29_19 82 / 82.
>
> **What is left:**
>
> - **32_23, one polygon:** a corner of the shed 1103921 (msur 16, `camGoto 4547.8 -297.4 284 0 -60`) 1 cm off, under the church roof. Shed 1113213 has one polygon too many (`camGoto 4628.5 -313.6 284 0 -60`).
> - **29_18, ten polygons, all at one dock:** RedridgeDocksPlank01 1098341 (msur 39, 211, 1002, 1003, 2214; `camGoto 6993.0 1461.0 411 0 -60`) and the boardwalks 1098167 (msur 2216, 2218, 2219) and 1098166 (2221, 2222;
>   `camGoto 7031.5 1400.8 396 0 -60`). They cut one another; seven are right but for a corner within 1–2 cm. Slivers 1.4–3.1 cm wide lie between them.
> - **A post through the boardwalk end** (1098167, polygon 2216, under RedridgeDocksBeam01 1098339, `camGoto 6985.9 1459.6 414 0 -60`): the file cuts off the corner with one straight edge (1.98 and 2.01 yd under the
>   beam at its ends), not the 2 yd line the generator cuts 6 cm closer to the corner.

### The cut by other objects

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

### Diagnostics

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
