# PM4: Blizzard's server pathing files

What PM4 files hold, how each field was established, how the data was built from the ADT, WMO and M2 data, and what
is still unknown. This is the reference for the editor's Pathing view (`WowEdit/Source/App/WowEditPathing.{h,cpp}`)
and for the reference generator (`Tools/PM4Research/pm4gen.py`).

Corpus: the `development` map's server data folder (616 `.pm4` files: 502 with chunks, 309 with object geometry, 388
with terrain), MVER 12304. Compared with the Cataclysm split ADTs of the same map (root, `_obj0`, `_tex0`), which are
**newer than the PM4s**, and with the 3.3.5 client's WMO and M2 files. No PD4 (per-WMO) files and no internal `.dat`
terrain were available.

Labels: **Verified** (measured on the files, figure given), **Working** (what the numbers support, not proven),
**Open** (not known). `Tools/PM4Research/verify.py` rechecks most verified claims (`--quick` takes about a minute); the
rest can be redone with the readers in `pm4lib.py`.

**Working on the generator? Read in this order:**

1. [What is left](#what-is-left): the scores, where the misses are, the work in order.
2. [The rules now](#how-the-data-was-generated): the recipe, then each rule with its evidence.
3. [Ruled out](#ruled-out-do-not-retry): look every idea up there before testing it. Ideas measured on an older pipeline
   are listed by name; their figures are in [the history](../Tools/PM4Research/wmo-floor-history.md).
4. [The toolkit's README](../Tools/PM4Research/README.md): the scripts, the set-up and how to run an experiment.

**Keeping this file:** it states the current rules and numbers only. A rule that wins replaces the old text and the
scores in place; a test that loses gets one short entry under Ruled out (what, result, flag or script). Text a change makes
obsolete moves to the history file. No narratives. The file has CRLF line ends and `docs/` is ignored by Git: stage it with
`git add -f docs/PM4.md`.

## Contents

1. [Overview](#overview), [coordinates](#coordinates), [chunk order](#chunk-order)
2. [Object navmesh](#object-navmesh): [MSUR](#msur-polygons), [MSVT, MSVI and the polygon order](#msvt-msvi),
   [MSLK](#mslk-links), [MSPV, MSPI](#mspv-mspi), [MSCN](#mscn-path-graph-points)
3. [Terrain: MPRR](#terrain-mprr), [ground contacts: MPRL](#ground-contacts-mprl)
4. [Destructible buildings: MDBH, MDBI, MDBF, MDOS, MDSF](#destructible-buildings), [MSHD](#mshd)
5. [How the data was generated](#how-the-data-was-generated): the recipe, [the two stages](#how-the-generator-was-built),
   [comparison sources](#comparison-sources-and-test-objects), [source faces](#source-faces-and-groups),
   [removed floor](#removed-floor), [merging](#merging), [cuts inside floors](#cuts-inside-floors)
   ([the cut](#the-cut), [float32](#cut-float32), [own cut](#own-cut-passes), [cut by other objects](#tile-list),
   [corner pool](#corner-pool)), [M2 floors](#m2-floors), [reference generator](#reference-generator-and-chunk-diff)
6. [What is left](#what-is-left): [the misses](#misses),
   [the work in order](#work), [open questions](#open-questions)
7. [Ruled out: do not retry](#ruled-out-do-not-retry)
8. [Editor support](#editor-support)

## Overview

A PM4 is the server's navigation data for one ADT tile, in two parts:

1. **Object navmesh.** Flat convex polygons (MSUR over MSVT/MSVI) made from the walkable collision triangles of the
   WMOs and M2 doodads, their adjacency links (MSLK) with portal quads (MSPV/MSPI), and the path graph's points (MSCN).
2. **Terrain.** A quadtree of square cells over the tile (MPRR), each cell typed: walkable, too steep, liquid, or
   covered by an object. Terrain heights are **not stored**: they are the ADT's. MPRL holds the points where the
   ground meets an object polygon, which joins the two parts.

## Coordinates

| Data | Stored as | Status |
|---|---|---|
| MSVT, MSPV, MSCN | `(17066.67 - worldX, 17066.67 - worldY, worldZ)`, yards | Verified |
| MPRL position | `(17066.67 - worldY, worldZ, 17066.67 - worldX)`: the frame of the ADT placements (MODF/MDDF `position`) | Verified |
| MSUR plane | `n·p + d = 0` with `p` in the MSVT frame | Verified |
| MPRR grid | 512 × 512 cells a tile, 1.0417 yd (4 per ADT outer-vertex spacing). Cell x runs along the file's x (world −Y), cell y along world −X; cell (0,0) is the tile's corner of largest world X and Y | Verified |
| Tile ids (MSLK 0x0C, MPRL 0x00) | `(fileY << 8) \| fileX`; MSLK's has `0xFFFF` in its high word | Verified |
| File naming | `<map>_<x>_<y>.pm4` is the same tile as `<map>_<x>_<y>.adt` | Verified |

Floats are full precision (no grid quantization).

<a id="placement"></a>**Placement (verified bit for bit; `models.place`).** MSVT vertices are the placed WMO vertices, every operation in float32: angle = yaw × 0.017453292, c and s its cosine and sine,
stored x = ((c·x − s·y) + pos[2]), y = ((s·x + c·y) + pos[0]), z = z + pos[1]. 22,849 of 22,889 uncut WMO vertices on the five tiles (60_1 1105 / 1105, against 390 when computed in 64 bit). Unscaled M2s 301 / 301.
M2s with a scale cannot be checked: the Cataclysm `_obj0` stores other scales than the bake had.

## Chunk order

Verified on 502/502 files:

`MVER MPRL MPRR MDBH [MDBI MDBF MDBF MDBF]* MSHD MSPV MSPI MSCN MSLK MSVT MSVI MSUR MDOS MDSF`

Chunk ids are stored byte-reversed, as in ADTs. MDBI/MDBF appear only on tile 00_00.

## Object navmesh

### MSUR: polygons

32 bytes each.

| Off | Type | Meaning | Status |
|---|---|---|---|
| 0x00 | u8 | class: flag byte, below | Verified (0x10, 0x02, 0x04); Working (0x01) |
| 0x01 | u8 | vertex count, 3–24 (10 or fewer in nearly all) | Verified |
| 0x02 | u8 | MSLK count | Verified 309/309 |
| 0x03 | u8 | 0 | Verified |
| 0x04 | f32[3] | unit normal ([frame](#frame)) | Verified, bit for bit |
| 0x10 | f32 | plane distance through **vertex 0** (d = −n·v0; [frame](#frame)) | Verified, bit for bit |
| 0x14 | u32 | first MSVI index | Verified (contiguous) |
| 0x18 | u32 | first MSLK index | Verified (contiguous) |
| 0x1C | f32 | the WMO's MODF `position[1]` (height); 0 for M2s; on bit 0x04 surfaces the WMO liquid's surface height | Verified: 1057/1061 bit-exact against the MODF rows of the tile and its neighbours, the other 4 are bit 0x04 |

<a id="frame"></a>**The frame: normal, d and graph point come from one routine (verified bit for bit; `pm4gen.floor_frame`).** Every operation in float32, on the corners [before the vertex pool](#corner-pool):

- **A model triangle nothing was joined to or cut from:** normal (b − a) × (c − a) over its length, |n|² summed (z² + y²) + x²; d = −((nx x + ny y) + nz z) of vertex 0; point ((a + b) + c) × 0.33333. The constant shifts
  the point by 1e-5 of its coordinates. When the tile's border made such a triangle a quad, the frame is still that of its first three corners (130 of 133 such quads on the five tiles).
- **A polygon a merge or a cut made, triangles too:** the triangles (corner i, corner i + 1, **last** corner). Weight w = length of the triangle's cross product × (1 / their sum). Normal = Σ (unit normal × w), made unit again with
  |n|² summed (x² + z²) + y²; d = −((nx x + nz z) + ny y) of vertex 0; point = Σ (((a + b) + c) × (1/3) × w).

On the file's own polygons (32_23, `pm4diff.py --stage mscn`): normals 663 / 671 triangles and 1211 / 1229 larger ones, points 663 and 1161; all points within 4 mm. The others have a corner the pool moved later. It replaced a fit
(Newell normal; centroid of the triangles the merge joined, z right on 81–83%).

Class bits (the same bit set as the MPRR leaf types):

- `0x10`: a WMO surface. Class 3 (key 0) is M2 doodads.
- `0x02`: outdoor: class 18/19 lies in exterior groups (MOGP 0x8) 99–100%, class 16/17 in interior groups 90–100%.
- `0x04`: a floor **under WMO liquid** (the bottom of a WMO's water or slime, where an agent swims); 0x1C is the liquid
  surface (MODF height + MLIQ height: Stormwind's canals 95.474, its moonwell 94.321, the Undead Ziggurat's slime pool).
  The bit is on every surface whose key matches no MODF and on none of the others (1061/1061). An up-facing triangle of a
  group, under that group's own liquid, becomes such a floor when its **deepest vertex is more than about 1.5 yd under
  the surface** (Stormwind 705 at 1.61–9.72 yd, 97 ordinary at 0.05–1.45 yd; `wmo_liquid.py`), and is then kept even
  when steep (the only steep polygons in the corpus). Floors of other groups under the liquid stay ordinary. Links into
  the water are ordinary links.
- `0x01`: Working: tracks MOGP flag 0x8000 (96% / 83% against 21% / 0%). Terrain cells and M2 surfaces always carry
  it. On 32_23 the generator's class byte (0x10, + 0x02 exterior, + 0x01 for MOGP 0x8000) is right on every WMO polygon
  it reproduces.

Walkable means normal z ≥ cos 53° = 0.601815, for objects and terrain alike (lowest polygon normal z 0.60182).

**No polygon is smaller than 0.01 yd² (3D area; verified).** 3 of 518092 are just under (0.0098–0.00996 yd²): the
limit was tested on slightly different coordinates (`pm4gen.MIN_AREA_3D`).

<a id="small-corners"></a>**WMO polygons lose the small end triangles of their fan: |a × b|² < 0.001 (verified in the files; `pm4gen._drop_ears`, `EAR_MIN_CROSS2`,
`WMO_EAR_DROP`).** a and b are the corner's two edges in 3D, so the corner's triangle is under √0.001 / 2 = 0.01581 yd². It happens at the start of stage 2, on the placed polygon in float32 stored coordinates, before
the fan from corner 0, while more than 3 corners are left:

1. an end triangle of the fan under 0.01 yd² goes ([the area limit of every merge](#merging));
2. then corner 1 while its triangle is small, then the last corner, unless the corner before it is small too. Corner 0 and the inner corners are never tested here: the merge of the fan drops those that are
   [straight](#join-corners).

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

**No polygon edge is shorter than 0.1 yd (3D; verified).** 22 of 518092
polygons have one (shortest 0.093 yd: again slightly different coordinates). The writer collapses a shorter edge to its
start vertex, shortest first, then applies the area floor (`pm4gen.finish_polygon`, `MIN_EDGE`; collapsing to the end
instead loses: 32_23 894 against 899).

### MSVT, MSVI

Polygon vertices (vec3) and u32 indices; vertices closer than 10 mm on every axis are one ([the pool](#corner-pool)).

**Layout (verified, 309 files).** MSVI and MSLK windows are back to back in MSUR order. MSVT holds every vertex once,
in order of first use in MSVI; the writer shares vertices by position. The 3.3.5 WMOs number MOVT the same way against
MOVI (1316 of 1316 groups of `World\wmo\Azeroth\Buildings`; `verify.py` 16 / 16 on 32_23), as does the default vertex
remap of Blizzard's Warcraft III stripifier: a Blizzard tool convention.

**MSUR order (verified; `lorder.py` scratch).** The polygons stand as the [tile's one list](#tile-list) ends: the parts that cuts made, the newest first, then the uncut
polygons of the M2s in MDDF order, then those of the WMOs in MODF order, each object's in the order of its merges. A merged polygon stands where its first member does. Our output against
the file, over all reproduced polygons, objects mixed:

| tile | polygons | pairs in the file's order | next polygon in the file's order | next polygon the file's next |
|---|---|---|---|---|
| 32_23 | 1847 | 1.000 | 0.992 | 0.963 |
| 29_18 | 5657 | 0.998 | 0.988 | 0.942 |
| 29_19 | 802 | 0.999 | 0.990 | 0.936 |
| 46_52 | 8511 | 0.999 | 0.975 | 0.916 |
| 60_1 | 1041 | 1.000 | 1.000 | 0.996 |

The order is a check that needs no ring score: without the [octree](#own-cut-passes) the last column is 0.941 / 0.874 / – / 0.882 / 0.990. The steps that go the wrong way lie in the models whose own cut is not
right yet (Forge 52 of 985, Hut03 40 of 718, Hut01 45 of 1121, Fortress 53 of 4012, the footbridges 6 of 167; `lorder2.py`), and on 29_18 / 29_19 in the parts cut by neighbours.

### MSLK: links

20 bytes each: polygon adjacency.

| Off | Type | Meaning | Status |
|---|---|---|---|
| 0x00 | u8 | link flags (below) | Working |
| 0x01 | u8 | the owning polygon's edge index (edge `e` to `e+1`) | Verified: on flag-1 links both edge vertices lie on the target, 27823/27823 |
| 0x02 | u16 | 0 | Verified |
| 0x04 | u32 | connection id, dense from 0: the place of the link's point in the pool of such points; `MSCN[len(MSUR) + id]` is the point. The two directions share it when their points are the same | Verified |
| 0x08 | i24 | first MSPI index; −1 = no portal | Verified |
| 0x0B | u8 | MSPI count: 4, sometimes 5–6 | Verified |
| 0x0C | u32 | target tile: `0xFFFF0000 \| y << 8 \| x` | Verified |
| 0x10 | u16 | target MSUR index, in the target tile's file | Verified: 7211/7211 cross-tile flag-1 links share the full edge in the neighbour file; 1114 point to missing tiles |
| 0x12 | u16 | 0x8000 | Verified |

Same-tile links are reciprocal. Links cross objects that touch, and every state of a destructible building links to
its other states.

**Flags (verified geometry, 32_23 and 46_52).** Take the target edge closest to the owner edge's line:

| Flag | meaning | horizontal offset (median, 99th pct) | height step |
|---|---|---|---|
| 0x01 | edge fully shared (reversed), no portal | 0 | 0 |
| 0x02 | collinear within 0.1 yd, partly shared; 2 yd portal quad | 0.001, 0.09 yd | −1.9 to +0.5 yd |
| +0x08 (0x0A, 0x0C) | fewer than two of the portal's corners lie within **2/3 yd** (two feet) over the owner's plane | | +0.6 to +1.9 yd |
| 0x04 | not collinear (a gap of 0.3–1.3 yd); never with 2 | 0.29, 1.33 yd | |
| 0x10 | only between WMO surfaces, never across tiles (0x11, 0x12, 0x14, 0x1A, 0x1C) | | Open |

Corpus counts: 0x01 670,499; 0x02 451,195; 0x04 54,724; 0x0A 64,048; 0x0C 23,411; 0x11 3,954; 0x12 4,087; 0x14 393;
0x1A 836; 0x1C 188.

<a id="link-rule"></a>**Which links exist (flags 1, 2, A solved; 4, C partly; `pm4gen.link_floors`).** Three passes: shared edges, then collinear links, then links over a gap. For polygon A's edge e and another polygon B:

1. **Shared edge (1).** Both ends of B's edge are e's ends, reversed, within 10 mm on every axis (the pool's "same point"). No portal. The edge, and the pair of polygons, take no other link.
2. **Collinear (2).** Both ends of B's edge f lie within 0.1 yd of e's plane and f runs against e. **3. Over a gap (4).** f is B's edge most opposed to e.
4. The link needs [a portal](#portals) of 4 corners or more. Of several edges the first e that sees its portal counts, and there the f with the largest portal.
5. **Line of sight.** The middle of each portal (A's and B's) must be in clear sight of **both** polygons' graph points, **1/3 yd up**. Collision faces block from both sides; terrain does not. Blocked: 1 of 21,925 recorded
   collinear links and 1 of 2,233 over a gap, 151 and 59 of the wrong ones. The heights 0.30 / 0.32 / 0.35 / 0.36 yd block 74 / 24 / 5 / 9 of 6191 recorded pairs, 1/3 none.
6. Both directions must have a link; one can be 2 and the other 4.
7. **Cover (stands in for a rule we lack).** A gap link is refused when its portal's middle lies in the portal of a collinear link on the same edge, on either side, or when the pair has a collinear portal that is out of sight.

Fed with the file's polygons and points and all objects' collision, whole tiles (directed links: recorded, generated, right; `pm4diff.py --stage mslk`):

| tile | flag 1 | flags 2, A | flags 4, C |
|---|---|---|---|
| 32_23 | 2730, 2730, 2730 | 1723, 1770, 1723 | 245, 268, 235 |
| 29_18 | 5232, 5232, 5232 | 9431, 9631, 9429 | 497, 693, 485 |
| 29_19 | 754, 754, 754 | 1222, 1241, 1222 | 46, 79, 46 |
| 46_52 | 11746, 11754, 11746 | 9399, 9539, 9390 | 1453, 2191, 1426 |
| 60_1 | 2192, 2192, 2192 | 165, 176, 165 | 73, 74, 71 |

The flag byte is right on all flag 1 and 2 links and on 99% of the others (bit 0x10 does not occur on these tiles); of 54 gap pairs with 8 on both directions, 25 have it on the side without a step (unexplained). The edge index is
right on 99.9%, the portal within 1 cm on 99%.

- **The same links decide which floors stay:** [no link, no floor](#removed-floor).
- **Open:** a third of the generated gap links and 2% of the collinear ones are not in the file. Best witness: the footbridges 32_23 uid 1113551 and 1113552, identical polygons, different links (positions in the object's MSUR list:
  29–66 and 50–66 only on the second, 29–84 only on the first, 53–84 on both). [What does not explain them](#ruled-links).

**Order and ids (verified).** In a polygon's window shared edges come first, then the collinear links, then those over a gap, each by edge index (every window of 32_23 and 46_52). Several links on one edge: the lower target first in about
70% of the windows, open. Connection ids are numbered in order of first use along MSLK (309/309).

<a id="portals"></a>
### MSPV, MSPI

Portal vertices and u32 indices: the upright quad two polygons can pass through, where they do not share a whole edge. 4 to 6 corners. Not collision.

**The portal of edge e of polygon A to edge f of B (verified, `pm4gen._portal`).** Every operation in float32; Sutherland–Hodgman, a corner within **0.01 yd** of a plane on it, the walk starting with the edge from the last corner to the first:

1. The wall on f: f1, f1 + 2 yd, f0 + 2 yd, f0.
2. **Collinear:** clip by the planes of the edges before and after e only. The result stays where it is, on f. **Over a gap:** clip by the four sides of the rectangle from e to 1.0 yd in front of it.
3. Clip by A's plane (keep what is above), then by that plane through vertex 0 + 2 yd (keep what is below), distances summed (nx x + ny y) + nz z + d.
4. **Over a gap:** move every corner square onto e's plane (the crossing of a 10 yd segment with it). A portal of three corners is no portal.

Recorded portals of the right corner count: collinear 11,201 of 11,287 (32_23, 60_1, 46_52), over a gap 1751 of 1771, within 1 cm; new corners bit for bit 21,659 of 22,442. The tolerance: corners 3–10 mm beyond a side plane are kept in 153 of
181 cases, farther ones never; for the heights 0.005 / 0.01 / 0.02 yd 1864 / 1872 / 1832 of 1888.

**Pools.** MSPV holds every corner once, in order of first use in MSPI, whose windows are back to back in MSLK order. A corner within 10 mm on every axis of an earlier one is that one, but the portals of one polygon never share corners (all 2776
pairs of equal corners on four tiles belong to one polygon). The points of the connections have the same pool (`pm4gen._PointPool`).

### MSCN: path graph points

Count = `len(MSUR) + number of MSLK connection ids` (309/309).

- `MSCN[i]`, `i < len(MSUR)`: polygon i's point, from the [frame](#frame).
- `MSCN[len(MSUR) + id]`: the connection's point, for the polygon that uses the id first (`pm4gen.portal_point`): the middle of a shared edge, or the mean of the portal's corners in x and y (× 1/n), z on the polygon's plane
  (−((nx x + ny y) + d) / nz). Bit for bit 10,675 of 10,937 in x and y, z 1868 of 1868 on 32_23 and 60_1.

## Terrain: MPRR

An array of 16-byte nodes forming a quadtree (388 files):

- **Roots.** Nodes 0–255 are the tile's ADT chunks, in rows (node `k` = chunk `(k % 16, k / 16)`, 32 × 32 cells).
- **Inner node.** `u32 child[4]`: quadrants `(x, y)`, `(x+1, y)`, `(x+1, y+1)`, `(x, y+1)`.
- **Leaf:**

| Off | Type | Meaning | Status |
|---|---|---|---|
| 0x00 | u16 | first MPRL index | Verified: the ranges cover every MPRL record once |
| 0x02 | u8 | MPRL count | Verified |
| 0x03 | u8 | type (flags, below); never 0, which tells a leaf from an inner node | Verified |
| 0x04 | i16 | liquid height in quarter yards, `floor(4 × MH2O)`, for types with bit 0x08; 0xFFFF otherwise | Verified |
| 0x06 | u16 | 0 | Verified |
| 0x08 | u16 × 2 | first cell x, y | Verified |
| 0x0C | u16 × 2 | last cell x, y | Verified |

The tree is **minimal by type**: a leaf is a maximal aligned square of one type; liquid height and MPRL never split.
**Builder (verified):** rebuilding from the file's cell types gives identical nodes: 256 roots, then each root's
subtree depth-first, children in quadrant order. MPRL records follow the leaves' depth-first order (502/502).

### Leaf types

| Type | Meaning | Evidence |
|---|---|---|
| 0x03 | walkable ground | the steep rule below |
| 0x05 | too steep | the steep rule below |
| 0x09 | liquid, more than 1.5 yd deep | [the depth rule](#cell-types) |
| 0x29 | liquid with an object in it | M2 collision in the water (93–98% against 13–25% of 0x09). Working |
| 0x11 | ground covered by an object | the cover rule below |
| 0x19 | liquid under an object floor | mostly under objects removed from the ADT since the bake. Working; not reproduced |

<a id="cell-types"></a>**One type per 2 × 2 cells, or per cell next to an object (verified).** An ADT cell has four 2 × 2 squares, one per corner, each holding parts of the two ADT triangles that meet at that corner. A square is typed as a whole:

- **steep** when either triangle has normal z < 0.6018 (cos 53°; `pm4lib.quad_min_normal_z`);
- **liquid** when the MH2O surface is more than **1.5 yd** (`WADE_DEPTH`) over the [bake's ground](#bake-ground) in all four cells.

A square with a covered cell is split, and each of its cells is typed by its own triangle (the worse of two on a cell diagonal) and its own depth. Land cells of 32_23, 20_38 and 60_1, wrong in split squares: 0 of 8806 by the cell, 6 by the square; in whole
squares 3 of 695,176 by the square, 950 by the cell. The liquid bit is right in every cell of 32_23 and 46_45; on 20_38 it is wrong in 205 cells (not looked into).

<a id="bake-ground"></a>**The bake's ground (verified; `pm4gen.CELL_GROUND`).** The bake uses one ground height per cell. For the ten cells of an ADT cell on and right of its diagonal it is the ADT's height at the cell's centre. For the six cells left of the diagonal the bake
takes wrong corners: the height is a sum of quarters of the cell's four outer heights and its inner one that is not on the terrain. Quarters of (top left, top right, bottom left, bottom right, inner), rows along the file's y:

| row | column 0 | 1 | 2 | 3 |
|---|---|---|---|---|
| 0 | 3 0 0 0 1 | 2 1 0 0 1 | 1 2 0 0 1 | 0 3 0 0 1 |
| 1 | **1 1 1 0 1** (2 0 1 0 1) | 1 0 0 0 3 | 0 1 0 0 3 | 0 2 0 1 1 |
| 2 | **0 2 1 0 1** (1 0 2 0 1) | **0 1 0 0 3** (0 0 1 0 3) | 0 0 0 1 3 | 0 1 0 2 1 |
| 3 | **0 1 2 0 1** (0 0 3 0 1) | **0 2 0 1 1** (0 0 2 1 1) | **0 1 0 2 1** (0 0 1 2 1) | 0 0 0 3 1 |

Bold: not the terrain's height, which is in brackets. Three of the six equal their mirror cell across the diagonal; no formula for all six is known. Three independent proofs:

- **Contacts** store it: of 6455 interior points of the corpus in the six cells (dry leaves, uneven ground) 6278 have it within 4 mm, 75 the terrain's height; in the other ten 10,487 of 10,947.
- **Liquid:** on 95 of the 100 tiles with shores (the top right squares, which have no wrong corners, do not fit on the other five) the 1.5 yd depth over it gives all four squares of 87,341 shore cells of the ADT, but for 5 squares. With the true height 163 of 2080 bottom left
  squares of 32_23 and 31_22 are wrong.
- **Cover** (below): with the true height 32_23 misses 34 covered cells instead of 8, 20_38 54 instead of 20.

<a id="object-cover"></a>**Object cover, bit 0x10 (`pm4gen.object_cover`).** Two tests, for the placed collision triangles of M2s and WMOs:

1. **near**: a triangle crosses the cell's column box, from the ground to 2 yd over it (triangle–box overlap by separating axes, Akenine-Möller 2001). An M2's triangle counts from 0.1 yd over the ground on, a WMO's from the ground;
2. **inside**: straight up from the ground at a point, the first triangle of some object is met from behind (it faces up). Per object. Of two triangles at one height the one facing down counts (double-sided sheets).

They run **down the quadtree from the chunk**: a square with no triangle near any of its cells whose centre is not inside is open as a whole; any other square is split. A cell reached at the bottom is covered when it is near or inside. So a square in the
middle of a big roof's shadow is open or covered at once, and the shadow's outline shows the squares.

ADT holes are always covered (3328/3328, `verify.py`). Cells covered in the file, missed, too many, with the file's placements:

| | 32_23 | 20_38 | 46_52 | 60_1 | 46_45 |
|---|---|---|---|---|---|
| covered | 7412 | 22546 | 33644 | 24808 | 6047 |
| missed / too many | 2 / 9 | 34 / 79 | 131 / 312 | 31 / 204 | 7 / 8 |
| a test per cell, true ground, odd number of faces overhead (the rule before) | 46 / 143 | 97 / 494 | 6023 / 1072 | 219 / 1644 | |

Open: the squares too many on 46_52 and 60_1 (nearly all under the Fortress and DragonIsles_C). [What was tried](#cover-tests).

## Ground contacts: MPRL

| Off | Type | Meaning | Status |
|---|---|---|---|
| 0x00 | u16 | tile id `y << 8 \| x` | Verified |
| 0x02 | i16 | −1 | Verified |
| 0x04 | u16 | the MSUR polygon touched | Verified |
| 0x06 | u16 | 0x8000 | Verified |
| 0x08 | f32[3] | position, placement frame | Verified |
| 0x14 | i16 | the polygon's edge the point lies on; −1 inside | Verified: 97.8% within 0.05 yd of that edge |
| 0x16 | u16 | 0x3FFF when 0x14 = −1, else 0 | Verified |

Each record is a **terrain leaf → object polygon connection**, at most one per (polygon, leaf), listed in its leaf's
range.

**Position (verified).** Take the leaf cell whose centre is nearest the polygon's MSCN point. If that centre is inside
the polygon it is the contact (interior point). Otherwise drop a perpendicular from it onto the line of the edge it is
furthest outside of, **not clamped to the segment**: the edge point (98.1% exact on ten clean tiles).

**Height (verified).** The ground is the [bake's ground](#bake-ground) of a cell, not the terrain's height at the point:

- **interior point**: the ground of its cell;
- **edge point**: the polygon's plane at the point, or the ground of the cell the point lies in when that is higher: 4278 of 4279 on seven tiles, in dry leaves, and 138 of 138 in liquid ones. (The terrain's own height at the point: 766 of 1047 on 32_23.)

Positions are within one float32 step (2 mm) of the formula; the bake's order of operations is not known.

<a id="contact-rule"></a>**Existence (limits verified, one refusal open; `pm4gen.contacts`).** No contact attaches to a covered leaf (0x11). A polygon is a candidate for a leaf when its bounding box comes within **2 yd** of the leaf's square: 0 of 2048 recorded edge contacts of 60_1, 32_23 and
46_52 lie outside, the farthest at 1.998.

- **Interior point:** the ground lies 0 to 1 yd over the polygon. All 558 recorded ones of 60_1, 32_23, 46_52 and 20_38 whose cell's centre is inside the polygon, and 3 others; 19 more are recorded as interior where our reading gives an edge point.
- **Edge point:** plane and ground at the point at most **1.5 yd** apart (98% of the 2048); the point at most 1.5 yd over the ground of the leaf's cell; not past the end of the edge (0.05 yd, 97%); and a **line of sight**: from 1/3 yd over the ground of the leaf's cell to 1 yd over the point no
  collision triangle is in the way. The line refuses 0 of 775 recorded points on unlinked edges of 32_23 and 429 of 700 others.
- **Waterline:** in a liquid leaf a polygon that goes through the water's surface is met on its line in it, at the middle of the part within the same 2 yd box around the leaf: 905 of 925 on 20_38 within 2 cm. Edge index −1. No line of sight.

**Open: what refuses the others.** With the limits alone 1947 of the 2048 recorded edge points are found, and 1980 others. The generator refuses the points farther than 2.65 yd from the cell's centre and those with another polygon on the straight way; both stand in for the
rule. Found of recorded, too many, fed with the file's polygons and leaves:

| | 32_23 | 60_1 | 46_52 | 20_38 | 31_22 |
|---|---|---|---|---|---|
| interior, dry | 95 / 99, 0 | 204 / 206, 1 | 107 / 110, 1 | 151 / 162, 1 | 201 / 214, 0 |
| edge, dry | 823 / 1047, 79 | 81 / 183, 9 | 596 / 810, 105 | 1251 / 1598, 155 | 86 / 157, 31 |
| in liquid leaves | – | – | – | 946 / 967, 713 | 154 / 230, 81 |

60_1 shows it best: every one of the 56 candidates with nothing in between is recorded; of the 123 where only another polygon lies in between, at an edge the two share, 49 are. [What was tried](#contact-tests).

## Destructible buildings

Only on 00_00 (Wintergrasp walls and towers). All verified against `_obj0`.

- **MDBH**: u32 building count. Each building is one MDBI (u32 MODF uniqueId) and 3 MDBF (alternate WMO paths:
  damaged, destroyed, rebuilding; empty when absent).
- **MDOS (8 bytes)**: `(u32 MODF uniqueId, u32 state)`; entry 0 is `(0, 0)`; state 0 the intact model, 1–3 the MDBF
  models.
- **MDSF (8 bytes)**: `(u32 MSUR index, u32 MDOS index)`, sorted by MSUR: the surfaces of each state. Each state has
  its own full surface set, all with the MODF height in 0x1C; states overlap and link to each other, so the server
  filters by the active state. Some sets are empty (WG_Gate01 has state 0 only).

## MSHD

`[u32 a, u32 b, u32 c, 0, 0, 0, 0, 0]`: **the extent of everything placed on the tile (verified; `pm4gen.tile_extent`)** along s1, height and s0, in yards, as `int(size) + 1`.

- It is the box around all of the tile's MODF and MDDF placements, baked or not, with s1 and s0 clipped to the tile (so at most 534). The height is not clipped.
- A WMO has its MODF box. An M2 has the box around its header's bounding box as placed: everything it draws, in every animation and with its particles, not its collision (29_18: 386 286 227 recorded and generated, 371 286 216 by the collision).
- Without a placement it is the whole tile and no height: 534, 1, 534 on all 79 tiles whose `_obj0` places nothing.

All three numbers are right on 172 of the 218 tiles that have an `_obj0` with placements: a 214, b 175, c 214. The 46 others, as far as they could be checked, come from the input and not from the rule:

- **Particle models:** their header box changes with every export. StoneTalonWaterWheel reaches 37.76 yd below its origin in 3.3.5, 37.70 in 2.4 and 46.46 in 7.3.5; four tiles, 32_23 among them, ask for 46.0–46.85. With the 7.3.5 boxes 17 of the 46 are right, and
  Dragonblight_WindGust_01 (3262 recorded on 8 tiles, 1759 with 3.3.5, 3236 with 7.3.5) and StranglethornWaterfall01 have yet another one.
- **Scales (likely):** on 10 tiles one number is 1 too small and the size 0.02–0.21 yd under the whole yard it had to pass; the `_obj0` scales are not quite the bake's. Elsewhere the number minus the exact size is spread evenly over 0–1.

## How the data was generated

The recipe as far as the files pin it down. The subsections after it give each rule's evidence; every rule is a `pm4gen` flag whose
default turns it on.

1. **WMO floors, stage 1: per model, in model space, once, when the WMO was last exported.**
   1. Take the collidable faces (`F_COLLISION`, or `F_RENDER` without `F_DETAIL`) and keep the walkable ones, normal z ≥ cos 53°, or cos 50° [in WMOs unchanged since the release](#tool-versions).
      Neither floor nor cutter: a face the [finish](#finish) would not leave (an edge under 0.1 yd, or under 0.01581 yd² as for [small corners](#small-corners)).
      Under the group's own liquid, faces more than about 1.5 yd down are floor even when steep ([bit 0x04](#msur-polygons)).
   2. [Merge](#merging) them into convex polygons, only faces of the same surface class.
   3. [Cut](#the-cut) those polygons under one another, [in passes over one list, the cutters out of an octree with 2 yd leaves](#own-cut-passes).
   4. Merge all pieces again, in the order that list ends in. Drop every polygon without a [link](#link-rule) to another one of the model ([Removed floor](#removed-floor)).
   5. [Finish](#finish) each polygon.
2. **Stage 2: per tile, in float32 stored coordinates, [one list](#tile-list) of all M2 and WMO floors.**
   1. The M2s first, in MDDF order: the walkable collision triangles of at least 1 yd² (full rotation). Then the WMOs in MODF order: each stage-1 polygon placed, without its [small corners](#small-corners), and fanned from vertex 0, without the
      triangles that are no longer walkable. Class 3 with key 0 for the M2s.
   2. Clip every triangle to the tile and [finish](#finish) the ones that changed; merge per object.
   3. Cut the polygons under one another, whatever object they belong to.
   4. Merge each object's polygons again in the order the list ends in, finish. Lone polygons stay.
   5. Over the whole tile, [one corner per 10 mm](#corner-pool). The list is the file's [polygon order](#msvt-msvi).

   [Placement](#placement): `world = Rz(rot[1] + 180°) · local + position` in float32. The WMO's own doodads (MODD) are not used, in any doodad set.
3. **[M2 floors](#m2-floors)** have no stage 1.
4. **Plane and graph point.** Both from the [frame](#frame) routine, before the corner pool.
5. **Adjacency.** MSLK per edge (flags from geometry), portals on partial or stepped edges, connection ids shared by
   both directions, across objects, states and tiles: [the link rule](#link-rule).
6. **Graph points.** MSCN: the polygons' points, then the links' points in id order, both [verified](#mscn-path-graph-points).
7. **Terrain.** Down a quadtree per chunk: [object cover](#object-cover) (2 yd over the ground or inside; ADT holes); per 2 × 2 cells of 1.04 yd, next to objects per cell, slope (53°) and MH2O liquid more than 1.5 yd deep,
   all with the [bake's own ground](#bake-ground); objects in water (0x20); a minimal quadtree per chunk, written root-first then depth-first.
8. **Contacts.** MPRL: per open leaf and polygon within 2 yd, one point (nearest cell to the MSCN point; inside, or
   the foot on the furthest-outside edge line; in water the waterline), kept [within a step and in sight](#contact-rule); leaves in depth-first order.

Below, five scores in a row are exact WMO floor rings on 32_23 / 29_18 / 29_19 / 46_52 / 60_1, and two are 29_18 / 29_19, unless said otherwise. An exact ring has the
same corner count and winding and every XYZ corner within 0.006 yd, one-to-one. A figure is from the day its rule was adopted; [What is left](#what-is-left) has
today's scores. How each rule moved the scores: [score history](../Tools/PM4Research/wmo-floor-controls.md#score-history).

### How the generator was built

**One merge, one cut, two stages.** The tool has one directed merge and one polygon clip, run per model and then once over all objects of the tile. This explains why WMO
polygons look merged twice with a fan in between, why M2s show no fan, and the quads the 3.3.5 mesh splits along the other
diagonal (Westfall_Barn uid 1113039, polygons 596/597 at (4497.3, −88.0, 273.34): the first merge makes a quad, its fan from
vertex 0 has the other diagonal, and the second merge joins one fan triangle to the strip).

- **Stage 1 is per model (verified).** Its rings recur at the same model-space place on most placements whatever the neighbours
  and the tile, and its [slope limit](#tool-versions) follows the age of the WMO, not of the tile. It has one product, the linked and finished polygons (`WMO_STAGE1_FINISH`): they become the object's floors and cut its neighbours
  (the unfinished copies as cutters: no change on any tile). That is what a per-WMO file would hold (a PD4, known only from a 2014 client).
- **Walkability after fanning.** A new diagonal across a nonplanar stage-1 ring can make a steep face although every source triangle passed, so placed fan triangles
  and finished rings are tested again (+76 rings / −0). All 333,388 ordinary WMO floor records have a stored normal z of at least 0.60181540.
- **No merge after the last one (verified, `python -I pm4navmesh.py 32_23 29_19`).** The file is not merge-maximal: 89 pairs of floor polygons of
  one object (32_23; 29_19 36) share a full edge and would pass the merge test, and pm4gen's output leaves the same pairs apart.
- **The tile border (verified).** The clip routine of the [cut](#cut-float32) against the four borders of the tile, in float32, each edge walked from its start vertex so
  vertex 0 stays first (`pm4gen.tile_clip_ordered`): of 686 recorded border corners 671 are bit for bit right in height and along the border. A corner within 0.01 yd of a border is on it and stays where it is, also outside: the file keeps
  corners 2.9 and 4.9 mm outside the tile and clips all from 11.7 mm on (`TILE_CLIP_EPS`; 29_18 +1 / −0, 29_19 +2 / −0, 46_52 +1 / −0). It comes first of all in stage 2, before the first merge and the cut (after the cut: 29_18 5233 against 5267), and a triangle it changed goes
  through the [finish](#finish) (`TILE_CLIP_FINISH`; 29_18 +51 / −0, 29_19 +34 / −0, 46_52 +13 / −0; its edge limit is sharp at 0.1 yd). The plane is `float32(index * float32(1600 / 3))`: both rounding
  steps are needed (all 48 measured boundary edges at index 61 on 60_1, all 30 at index 52 on 46_52).
- **Open: eight joins on the border the file does not make** (`w_c8.py`, `w_c15.py` scratch; 16 rings: 60_1 6, 29_19 8, 29_18 2). Of the 4973 joins of the first merge that the file confirms or refutes it refutes these 8, all across an edge the
  border cuts, where the crossing corner lies straight between its neighbours seen from above. In all 8 the two polygons form a valley: the crossing corner lies 1.5–123 mm under the line between its neighbours. Of the joins with the corner 1 mm or more
  under it 26 are made, with the corner over it all 17, with it on the line all 65. [What was tried](#first-merge-tests).
- **What it resembles:** greedy merging of triangles into convex polygons, as in the navigation meshes of the time (Snook, Game Programming
  Gems 1, 2000; Tozour, AI Game Programming Wisdom, 2002), with floors clipped where other walkable floors pass over them. The Quake BSP-compiler routines
  (`pm4qbsp.py`) and Tozour's 3→2 merge (`pm4navmesh.py`) each lose when put in place of ours.
- **The WMO files' own trees (verified).**<a id="cutter-tree"></a> The 0.5.3 builder in `WoW/Common/AaBspBuild.cpp` (`CAaBsp`, planes at whole yards) with 32 faces
  per leaf and depth 9 makes every MOBN node of 51 groups, 17903 of 17903 (`aabsp.py`, `aabspfit.py` scratch). A lookup in such a tree does not order the cutters
  ([Ruled out](#ruled-out-do-not-retry)).

<a id="finish"></a>**The writer's finish (`pm4gen.finish_polygon`).** Collapse 3D edges under 0.1 yd to their start vertex, shortest first; drop the polygon
under 0.01 yd². The [small corners](#small-corners) go later, on the placed polygon.
**Source faces go through it too (`WMO_SOURCE_MIN_EDGE`):** a walkable face with an edge under 0.1 yd is neither floor nor cutter. The limit is sharp (32_23 / 29_19 gained: 0.095 yd 0 / 0, 0.1 +14 / +1, 0.105 +14 / −1)
and replaced two fitted ones (collision-only faces thinner than 4 cm, own cutters thinner than 5 cm): +61 / −0 on the five tiles. Witness: the strip t756 / t757 of Westfall_Human_Farm, 0.093 yd wide, beside 32_23 msur 1399.

### Comparison sources and test objects

- **Compare only against the Cataclysm split ADTs** of the development folder. WotLK models are right for most objects,
  but some changed since the bake (small boats, dock pieces). The user's editor loads "restored" ADTs with objects put
  back, which may not be in the `_obj0`.
- **Original tiles: 29_18, 29_19, 32_23** (original placements; rules are checked there first). 29_18/29_19 have no
  terrain ADT. **Terrain-checked tiles: 46_52, 60_1** (every ordinary WMO floor, terrain matching: 19,154/19,187 and
  1,284/1,284 corners on placed collision). 48_18's terrain does not match its objects; 22_18's big object has no
  `_obj0` placement (out of scope).
- **Reference objects:** an object is a reference when its PM4 corners lie on its placed collision faces within 3 cm
  ("corner on a vertex" undercounts, since floors are cut). All 56 WMO placements with polygons on the original tiles
  match. M2s need the **full rotation** `world = Rz(rot[1] + 180°) · Ry(rot[0]) · Rx(rot[2]) · scale · local + position`
  (`models.rotation`; with it every class-3 corner of 32_23 lies on a placed M2).
- **Reference filter (`pm4diff.reference_m2s`).** An M2 is a reference when it explains at least 95% of its file
  polygons; models that differ from 3.3.5 are left out of the M2 score on both sides, never tuned to. 32_23 44
  references, 29_19 35, 29_18 75: every M2 with walkable faces that was baked.
- **M2 scales were re-quantized:** the bake used scales the `_obj0` does not store (fitted factors depend on the stored
  value, e.g. 224.64 for 225). Scaled M2s need `pm4diff.py --refit-scale` (a correction of the source, not a rule).
- **The bake read the 3.3.5-era WMO files (verified on the original tiles).** The same tiles generated from the 0.6
  client's WMOs (March 2004, WMO v16; `pm4gen` reads them since `models.py` takes 4-byte MOPY) score 850 / 298 against
  932 / 351 (32_23 / 29_19); every changed model loses (HumanTwoStory 305 → 285, FARM 181 → 141, Barn 101 → 82), and only
  5 / 12 file polygons match with the 0.6 models alone against 87 / 65 with the 3.3.5 ones. The 1.12 files of
  these tiles are byte-identical to 3.3.5. Between 0.6 and 1.12 the exporter changed: MOVT numbered by first use in MOVI (0.6 does not,
  3.3.5 does in every group, as MSVT), MOPY bit 0x40 added (0.6 has none), more faces per group; the triangle order of
  the HumanTwoStory bench (t436–t459) and the 0.135 mm vertex offsets below are the same in both. MVER 12304 lies
  between the 3.3.5 builds 12213 and 12340. So the generator's input is the right data: the misses are the algorithm.
- **Not baked:** the 39 FENCE_GHOSTLANDS fences and 11 WestfallBarrel01 (scale 8714) of 32_23 (no polygon, no cover),
  and the 32 ExcavationRopes of 29_18 (left out since 2026-12-22: they had cut 24 floors the file has whole). Not a scale limit (other models are baked at 9338–14714); reads as models with no
  walkable collision in 2005 (`pm4diff.NOT_BAKED_*`).

### Source faces and groups

- **Source faces (verified).** The client's collidable faces: `F_COLLISION`, or `F_RENDER` without `F_DETAIL` (as in
  `MapObjRender.cpp`), from MOVI/MOPY. Invisible collision-only faces count; render + detail faces would add 8400
  wrong polygons.
- **WMO groups.** Merged per split group: polygons stop at portals (2 of 880 cross one). Doorways keep floor up to the
  portal, and both sides link like any seam.
- **Not used:** the WMO's BSP (MOBN/MOBR), its doodads (MODD: placed by set 0 and the MODF set, or any set, their
  collision holds no PM4 corner that is not also on the WMO's faces, 0 of 4197 on 32_23 and 29_19), and the ADT terrain (no cuts by the ground; M2 floors
  under the terrain stay).

### Removed floor

Some walkable collision floor gets no polygon (4–5% on the Westfall buildings). Two rules are known (1 and 3), and at least one is missing:

**1. Covered floor (verified).** Floor with a **walkable face 0–2 yd above it** is removed; only walkable faces count. This is [the cut](#the-cut). Floor edges
follow the line exactly 2 yd straight up under a sloping walkable face, the side with more room kept.

**2. Inside solids: not used.** An inside-solid test costs more than it gains; the roof of WestfallShed 1113214 runs through a wall and is kept.

<a id="dropped-polygons"></a>**3. No link, no floor (`WMO_LINK_DROP`, `pm4gen._linked_floors`; verified on the original tiles).** A stage-1 polygon without a [link](#link-rule) to another polygon of its own model,
past that model's own collision, is dropped, as a floor and as a cutter of other objects.

- **Per model, before the neighbour cut:** on 29_18 and 29_19 every lone floor of FARM and HumanTwoStory is kept on all placements or on none (`drop_consist.py` scratch). It still cuts its own model's floors: the drop comes after the own cut.
- **Before the finish:** the floors the file keeps without a link (32_23 msur 884 and 1087, 29_19 671 and 749, all one HumanTwoStory triangle; most of the 46_52 ones) have links to slivers the finish then removes. Tested after the finish
  32_23 / 29_18 / 29_19 / 46_52 lose 2 / 10 / 2 / 5.
- It replaced the step groups (0.5 yd gap, 1.6 yd step, a wall test and the terrain as a node; [history](../Tools/PM4Research/wmo-floor-history.md#replaced-by-the-link-rule)): with both rules one ring less than with this one alone.
- **Result:** 32_23 +1, 29_18 +146 / −5, 29_19 +24 / −2, 46_52 +6 / −16; generated polygons without recorded floor under half of them 987 → 150 (32_23 3, 29_18 19, 29_19 1, 46_52 125, 60_1 2); 60_1 now generates the recorded number, 1048.
- Witnesses: FARM's attic triangle (29_19, model (−4.91, −5.77, 8.65)), which shares 2.38 yd of level edge with a kept floor and has a ceiling 1.1–1.35 yd over it; Westfall_Human_FarmB's hearth (10 yd²) with the chimney
  standing on its centre; Westfall_Barn's 13 yd² stall with the divider through its centre.
- **Open:** on 46_52 the drop loses 16 exact rings (11 of them without a link in the file too) and 125 stay that it lacks, 84 of them in the huts.

<a id="tool-versions"></a><a id="generator-versions-by-tile"></a>
**Two tool versions: 50° and 53° (verified; `WMO_RELEASE_WALKABLE`, `models.release_wmo`).** In a WMO whose files are unchanged since the release client, no face steeper than **cos 50° = 0.642788** is floor or
cutter; in a WMO exported later the limit is the 53° of everything else.

- **MOPY 0x40 marks those faces.** The bit is set exactly where the face's normal z in the model is under cos 50°, in every group file, on render and collision faces alike.
- **The WMO's age decides, not the tile's.** 46 WMOs unchanged since the release have 0 recorded floors between 50° and 53° over the corpus (MD_IceCave03 alone 4 of 1516), and nearly all changed ones have some. So stage 1
  was made once per WMO, when it was last exported. The whole WMO counts: the unchanged groups of a re-exported one follow the new limit (MD_GoldMine group 0 has 154 of its 184 such faces). M2s use 53° on every tile.
- Nothing in the 3.3.5 file shows the age. `release_wmos.py` compares the group files' CRC with the ones stored in a 1.x client's `Data/wmo.MPQ` and writes `release_wmos.txt`: 466 WMOs.
- **Result:** 32_23 +8, 29_18 +33, 29_19 +6, nothing lost; off today: −62, −96, −21, 60_1 −3. It replaced a rule by MOPY 0x40, MOHD flags and the Northrend WMOs on the tile
  ([before](../Tools/PM4Research/wmo-floor-history.md#generator-versions-by-tile)). HumanTwoStory's three walkable faces with 0x40 were its exception and are not one now.

**Open: narrow and low pieces.** The barracks' ground-floor strips, peg and post tops. A clean pair on
Westfall_HumanTwoStory (32_23 uid 1113033, `camGoto 4612.0 -362.0 287 0 -60`): two ledges at z 277.87 along the
same wall; the file keeps t1782 + t1783 (polygon 1049, 0.33 yd wide, MOPY 0x08) and drops t541 + t707 and
t558 + t559 (0.23 and 0.30 yd wide, MOPY 0x20); the generator keeps both.

### Merging

**The directed merge (working; one rule for every merge, WMO and M2).** It

- visits polygons in list order (for source triangles **MOVI order**) and grows each by absorbing neighbours; it tries the receiver's edges in cyclic order from
  vertex 0; earlier polygons stay available to be absorbed; the receiver keeps its order and its vertex 0 after the splice;
- joins only WMO faces of the same **surface class**: interior or exterior group (MOGP 0x8) and MOGP 0x8000, the two bits MSUR stores per polygon (`WMO_MERGE_CLASS`).
  29_18's file joins floors of different groups; M2s are one class;
- requires every donor corner within **1/6 yd** of the receiver's Newell plane through vertex 0 (merged pairs 1,860 of 1,862 within it, separate pairs all 1,351 over it);
- requires at most **10 corners**;
- tests the **two corners a join makes**<a id="join-corners"></a> by one number (`MERGE_CROSS`, `pm4gen._join_turns`): the cross product a × b of the corner's two
  edges, laid straight down on the receiver's plane. Under **−0.001 yd²** the corner bends inward and the join is refused; under **√0.001 = 0.0316
  yd²** (the [small corner](#small-corners) limit) it is straight and dropped. The other corners are not looked at again. Both limits are sharp
  (32_23 / 29_19 / Hut03 + Hut04 + Tower, 1176 / 561 / 1464 here): inward 0.0001 1139 / 537 / 1464, 0.0005 1156 / 554 / 1467, 0.002 1148 / 534 / 1447, 0.003
  1132 / 530 / 1438; straight 0.01 1134 / 539 / 1443, 0.02 1146 / 548 / 1457, 0.028 1162 / 561 / 1464, 0.035 1173 / 561 / 1417, 0.045 1147 / 561 / 1385;
- does not keep T-junctions (MSLK's partial links cover them);
- finds neighbours by position, not by MOVT index: the bake worked on position-welded geometry;
- in stage 2, drops input triangles under 0.01 yd² first (`WMO_FAN_MIN_AREA`; Barn polygon 601).

Witnesses: the three barracks (48_18, 48_37, 50_29) have the same rooms in different triangle orders, and the PM4 floors differ exactly where the orders differ. The
HumanTwoStory bench (32_23 uid 1113033, file polygons 879 / 880, local (18.1, −2.9, −0.2), `camGoto 4624.4 -364.4 282 0 -60`) has the stage-1 polygons t448 + t450 + t451 + t453, t452
alone, and t438 + t446 + t447 + t449 (`verify.py`). A dropped corner: Westfall_Barn 32_23 uid 1113039, local (−4.124, −9.996, 1.861)
(`camGoto 4498.9 -93.2 295 0 -60`), 4.5 mm outside the line. Over the corpus, WMO corners 0–5 mm from straight are rare (72 per mm against 231 at 10–20 mm).

### Cuts inside floors

Everything here was found on 2026-12-22 and replaced a set of separately fitted rules ([history](../Tools/PM4Research/wmo-floor-history.md)).

<a id="the-cut"></a>
**The cut is one polygon clip (`pm4gen._clip_cut_piece`), the same in stage 1 and over the tile.** For a floor polygon P and a cutter C, both as 3D rings:

1. clip **C** by the vertical planes through P's edges in ring order, then by P's plane (its [frame](#frame); keep
   what is above) and by that plane moved up 2 yd (keep what is below): Sutherland–Hodgman, C's own corner heights,
   distances along the plane's normal, a corner within **0.05 yd** of a plane on it (`CLIP_EPS`);
2. a clip that leaves no corner more than 0.05 yd in front of the plane leaves nothing, also when every corner is on it: no cut;
3. split P by the vertical plane through each edge of what is left, in that ring's order, with the same 0.05 yd; the outer
   part goes through the [finish](#finish) and is kept, what is inside all the edges is removed (`CLIP_FINISH`);
4. the parts of one floor merge once, after its last cutter. A cutter the finish would drop does not cut, nor does one whose corners are all corners of P;
5. <a id="short-side"></a>a clipped cutter with a side of **length² under 0.001 yd²** (0.0316 yd, seen from above) does not cut at all (`CLIP_EDGE_MIN2`), the 0.001 of the [small corners](#small-corners). Found twice
   independently, on own cuts and on neighbours' cuts. 112 WMOs, stage 1 alone: 0.0004 +46 / −0, 0.0006 +71 / −1, **0.001 +81 / −2**, 0.0012 +81 / −22, 0.0016 +80 / −41. Off: 29_18 −22, 29_19 −6, 46_52 +5 / −36.

**The clip makes the file's corners.** On 1543 floors of other models with exactly one cutter 4221 of 4364 cut corners are the file's (`cc.py` scratch); most of the other 143 are corners of the cutter's own floor.

The constants are sharp. Replay of every own cut on its captured inputs (`rpcap.py`, `rpscr.py` scratch: 11001 receivers in 6 s, recorded rings made, 8315): clearance
1.99 / 1.995 / 2.005 / 2.01 yd 8113 / 8164 / 8167 / 8106; `CLIP_EPS` 0.048 / 0.052 8301 / 8276. The ring order is C's as clipped, from its first corner left: one edge later or
earlier 7108 / 7088 against 8261, reversed 6917.

<a id="cut-float32"></a>
**It runs in float32: model coordinates in stage 1 (`WMO_CLIP_F32`), stored ones in stage 2.** Every operation is rounded. An edge's plane is the plane of three corners, the edge's two and the **first one raised by 2 yd**
(`CLIP_PRISM_SIDES`): its normal times the reciprocal of its length, through the first corner, distance (nx x + ny y) − d. In stage 1 that length goes into the reciprocal **unrounded**, for a triangle's own plane too
(`OWN_CUT_LENGTH_64`); in stage 2 it is rounded first. A crossing is p + (q − p) t with t = sp / (sp − sq), p before q in the ring; the floor's plane is its
[frame](#frame), but its d always −((nx x + nz z) + ny y); a corner's height over it ((nx x + ny y) + nz z) + d; the clearance plane is that plane through vertex 0 raised 2 yd straight up.

The parts of the arithmetic, one changed at a time (`w_bs.py` scratch: corners that neighbour cuts made on 29_18, equal to a corner of the file bit for bit, of 5970):

| | exact |
|---|---|
| Newell normal, heights summed (x + z) + y (until 2026-12-22) | 3456 |
| heights summed (x + y) + z | 3658 |
| the frame's normal for merged floors | 4087 |
| the frame for every floor | 4230 |
| crossings from the lower to the higher corner → in ring order | **4242** |
| the raised plane as d − 2 nz / its d summed x, y, z / heights summed x, z, y | 3921 / 3934 / 4040 |
| the height clips before the edges / the raised plane first | 2445 / 4199 |
| edge planes divided by the length / through the second corner / through the lower corner | 1595 / 1414 / 2081 (on 3658) |

- d summed (x + z) + y for the uncut triangles too, on the same base: 29_18 4199 → 4221, 29_19 606 → 613, the own cuts of 46_52 4727 → 4746.
- **The own cut**, 6880 of its corners on 46_52 bit for bit: 64 bit 4036, float32 4793 (rings: 46_52 +2 / −0, 116 WMOs −2; ring scores cannot tell the two apart, the bits can). Changed alone, against 4727 of the corners before the pool:
  crossings against the ring's direction 4565, from the inner / outer corner 4635 / 4617, from the lower / higher 4638 / 4653, from the nearer / farther end 4622 / 4628; p (1 − t) + q t 3345; t in 64 bit 4583, t by the reciprocal 4663;
  the frame of a joined polygon for all 4709, of a triangle for all 4197; the raised plane as d − 2 nz 4663, its d summed x, y, z 4686; heights summed x, z, y / z, y, x 4619 / 4622, relative to vertex 0 4575.
- **The side planes of the own cut** (floors under exactly one own cutter, whole corpus; `w_i2.py`, `w_i18.py` scratch). Stored z shows the last bits only near sea level, x and y never. Exact corners by the line they lie on:

  | Side plane | unshared edges (497) | inside the floor (402) | edges two floors share (1046) | heights on unshared edges (242) |
  |---|---|---|---|---|
  | the edge's 2D perpendicular, length rounded (until 2026-12-23) | 449 | 334 | 875 | 202 |
  | the same, length unrounded | 461 | 351 | 916 | 214 |
  | three corners, the second one raised, unrounded | 462 | 341 | 903 | 219 |
  | three corners, the first one lowered 2 yd, unrounded | 459 | 350 | 914 | 214 |
  | **three corners, the first one raised 2 yd, unrounded** | **470** | **365** | **925** | **222** |

  Over 215 models 32066 → 32246 corners bit for bit; 46_52 stage 1 4746 → 4924 of 6880, 60_1 33 → 30 of 89, the other tiles the same. No ring changes on the five tiles. The floor's plane, the raised one, the order of the clips and every
  other step of the arithmetic, changed alone on 2690 corners near sea level (2094 exact, by chance about 70%), are lower; double precision for every dot product gives 1897.
- **In stage 2 the length is rounded:** 29_18 4221 of the corners exact, unrounded 2109; 29_19 613 against 422–603 for every other form of the plane.
- **Open:** the length is unrounded in some models and rounded in others, the same on every tile and at every angle (corners where only one of the two is right, unrounded : rounded): WINTERORC_STABLES 55 : 3, TUSKARR_HUT01 21 : 1, HUT03 18 : 1,
  WINTERORC_FORGE 9 : 0, FORSAKEN_SHIPWRECK_CHUNK03 9 : 0, but WINTERORC_FORTRESS 0 : 18, WINTERTAUREN_COUNCILHUT 0 : 17, LOFT 0 : 8, TUSKARR_HUT04 2 : 7, and evenly in WINTERTAUREN_INN and LONGHOUSE_B. Nothing in the files tells them apart (groups, size,
  age). A maths library that picks its code by processor would do it, if the models were made on different machines; not shown.
- What is left there: 1255 corners on 46_52 within 5 mm, most of them only in the last bits of z. Where two floors cut each other along one line, the file has one of the two versions, the one stored first.
  For 832 of the near ones the same two lines through other corners give the file's bits (471 for a made-up target): there our cuts came in another order (`w_prov4.py`, `w_alt.py` scratch).

<a id="own-cut-passes"></a>
**A WMO's own cut goes in passes over one list, its cutters out of an octree (`pm4gen._own_cut_passes`, `OWN_CUT_GRID`).** The merged floors of all its groups are one list in seed order, and each both cuts
and is cut:

1. a pass walks the list; a floor that an entry cuts leaves it, and its parts go to the **front**, where this pass does not look
   again: one cutter per floor and pass. Passes repeat until nothing cuts;
2. the cutters come out of an **octree in model space, centred on 0, 0, 0, with 2 yd leaves**. A polygon is in every leaf its box touches; the leaves of the floor's box (2 yd more on top) are read down the tree, the low
   child first on x, then on height, then on y (`_cell`);
3. in a leaf the polygons stand in creation order: the ones the merge never joined, the joined ones, then the parts as they were made. The first one that cuts wins.

- **Scores** of the 2 yd cells, read in x, y, z loops, against the list per group before: 32_23 +77 / −18, 29_18 +49 / −36, 29_19 +5 / −3, 46_52 +533 / −165, 60_1 +3 / −0. They need no WMO groups and no merged finished floors.
  **The octree against the loops** (`OWN_CUT_OCTREE`): 32_23 +15 / −0, 46_52 +50 / −47, the other three 0. All six orders of its axes beat the loops on the models of other tiles
  (20887–20901 of 22224 different rings against 20862).
- **On models it was not found on** (111 WMOs of other tiles, `s1bench.py` scratch): 22653 of 24011 rings; without it +286 / −791.
- **Without rings:** the [polygon order](#msvt-msvi) follows the file better on every tile, with the octree again on 32_23 (0.955 → 0.963) and 46_52. On 159 floors of other models only one first cutter can make all of the file's
  rings (`first.py` scratch): it is the octree's on 123, creation order's on 100. Where the start alone separates two cutters, 2 yd cells with the corner at 0 are right on 167 of 192 pairs, a random corner on 141, any other size
  (1.5–4 yd) on 135–152.
- **The size**, the same 111 WMOs: leaves of 1 / 1.5 / 1.9 / 2.1 / 2.5 / 3 / 4 yd 22464 / 22454 / 22515 / 22469 / 22555 / 22535 / 22575 against 22653.
- **Open: which cells.** Over the whole corpus 2433 pairs of cutters are decided by the file's corners (compared to one float32 step in x and y and 0.00004 yd in z; `b2.py`, `w_dec4.py` scratch). The octree is right on 2138, creation order alone on 1710.
  - No whole yard between the two starts: creation order wins 97–99%. One whole yard between: 53%; two: 19%; three or more: under 4%. So there are borders at whole yards, 2 or 3 yd apart.
  - A border belongs to (model, axis, whole yard): 71 of 76 pairs of floors agree on it, on every tile and at every angle. An even yard has one 53% of the time, an odd one 27%, but which ones differs from model to model: STORMWINDHARBOR 78 of 81 pairs
    right, BIGWALL 80 / 85, FORTRESS 113 / 125, but WINTERORC_STABLES 85 / 109, WINTERTAUREN_INN 36 / 49, TUSKARR_LOFT 20 / 27.
  - What makes them is not known; what was tried is in [Ruled out](#octree-tests).
- The passes, each changed alone, on the base without the grid (32_23 / 29_19 / Hut03 + Hut04 + Tower, 1195 / 583 / 1619): parts visited in the same pass 1184 / 561 / 1576; every cutter in one pass 1173 / 554 / 1565; parts left in the floor's
  place 1161 / 570 / 1534; cutters as they stood when the pass began 1191 / 583 / 1532; uncut cutters 1172 / 583 / 1505. Slots freed by a cut are not used again (every way of reusing them: huts 1544–1555).

<a id="tile-list"></a><a id="neighbour-cutters"></a><a id="neighbour-passes"></a>
**The cut over the tile: every floor of every object in one list (`TILE_ONE_LIST`, `pm4gen._one_list`; verified by the [polygon order](#msvt-msvi)).** The M2s' merged polygons in MDDF order, then the WMOs' in MODF order; each both
cuts and is cut, by its own object too:

1. a pass walks the list; a floor that an entry cuts leaves it, and its parts go to the front, the last made first, not looked at again in that
   pass: one cutter per floor and pass, until nothing cuts;
2. the first entry that cuts wins, in the order the entries were made: every uncut polygon of the tile that nothing was joined to, then the joined ones, then all parts. A part cuts from the moment it is made. No grid here (in the cut over the
   tile it loses: 29_18 4502, 29_19 594);
3. each object's polygons merge again in the order the list ends in, and take their places in it.

**Open: one cutter out of turn** (`w_v1.py`, `w_v11.py`, `w_z2.py` scratch). On 232 floors of 29_18 and 29_19 the file's corners decide which cutter came first; it is ours on 214. On the other 18, one joined polygon cut before all others, uncut ones that
nothing was joined to included, and the rest follow in our order: HumanTwoStory 1092790 roof 112 was cut by Farm 1092791's polygon 71 first (27 of the file's corners exactly right, against at most 4 with any other first cutter). These floors are nearly all large sloped
roofs and hold 80 of the 218 rings 29_18 misses. The same polygons cut in their normal turn on other floors ([what was tried](#tile-order-tests)).

It replaced a list of the WMOs alone with each M2 by itself: 32_23 +6, 29_18 +225 / −13, 29_19 +59 / −1, M2s 32_23 539 → 550 of 551. WestfallShed 1113214, where no order of the cutters gave more than 2 of 6 polygons, is right as a whole.
Changed alone (29_18 / 29_19, reference 5267 / 674): unjoined first per object 5238 / 673, no unjoined first 4800 / 631; M2s first but only cutting 4970 / 622; parts in their floor's place 4866 / 622; the walk from the back
4591 / 590; the last merge floor by floor 5249 / 673; the fan triangles instead of the merged ones into the last merge 5243 / 674.

**The merges keep every polygon's own corners (`pm4gen._ring_merge`).** Two corners match within 5 mm on each axis, and at a joint the receiver's stay; in stage 2 from the start, in stage 1 after the cut (`STAGE1_RING_MERGE`; off: 29_18 +2 / −2, 46_52 +2 / −4).

<a id="corner-pool"></a>
**Corners closer than 10 mm on every axis are one, over the whole tile (`TILE_WELD`, `pm4gen._pool_corners`).** The last step, after the [frames](#frame) and the links: polygons in
file order, each corner replaced by the first earlier one within 0.01 yd on all three axes. 29_18 4918 -> 4978 (+69 / −9), 29_19 621 -> 622 (+4 / −3), 46_52
8003 -> 8042 (+53 / −14), the others 0; M2 floors 32_23 534 -> 538. Evidence:

- in 614 of the 616 recorded files no two different corners are closer: the closest pairs are 10.01 mm apart on their largest axis, and pairs become common
  just above; WMO, M2 and mixed pairs alike (`closepairs.py` scratch). The exceptions, unexplained: 42_49 (2 M2 pairs) and 22_18 (15,841, nearly all in one object). A 10 mm distance
  instead of the three axes 4964 on 29_18, 8031 on 46_52;
- where our cuts make several versions of a corner within 20 mm, the file has the last made 553 times, the first 196, one between 7;
- the radius is sharp: 7.5 / 10 / 12.5 / 15 mm 29_18 4940 / 4978 / 4963 / 4942, 46_52 8021 / 8042 / 8027 / 8005; the order backwards 4857 / 7961.

### M2 floors

Class 3 polygons (key 0) on the M2 placements' collision. Unlike WMO floors they have no stage 1 and keep lone polygons (tree tops have no
link at all).

**The rules (working; `pm4gen.m2_floors`, `_m2_seeds`, `verify.py`).**

1. The collision mesh placed with the full rotation and **rounded to float32 in the stored frame** (993 of 1115 uncut
   corners on 32_23 bit for bit, the rest one ulp off). Bind pose: M2 collision has no bones.
2. Walkable triangles of at least **1 yd²** (kept ones down to 1.035, dropped up to 0.918; the filter acts on triangles,
   not merged polygons: windmill t9 is lone because its neighbour t8 was dropped).
3. The rest is [stage 2](#tile-list), with the WMOs: clipped to the tile, [merged](#merging) as one class, cut in the one list, merged, [finished](#finish), in the [corner pool](#corner-pool).

Exact polygons: 32_23 546 / 551 (four more are corners that moved from 6 to 12 mm with the [exact placement](#placement), all of one M2 whose scale is a guess), 29_18 222 / 232, 29_19 82 / 82.

**What is left:**

- **32_23, one polygon:** a corner of the shed 1103921 (msur 16, `camGoto 4547.8 -297.4 284 0 -60`) 1 cm off, under the church roof. Shed 1113213 has one polygon too many (`camGoto 4628.5 -313.6 284 0 -60`).
- **29_18, ten polygons, all at one dock:** RedridgeDocksPlank01 1098341 (msur 39, 211, 1002, 1003, 2214; `camGoto 6993.0 1461.0 411 0 -60`) and the boardwalks 1098167 (msur 2216, 2218, 2219) and 1098166 (2221, 2222;
  `camGoto 7031.5 1400.8 396 0 -60`). They cut one another; seven are right but for a corner within 1–2 cm. Slivers 1.4–3.1 cm wide lie between them.
- **A post through the boardwalk end** (1098167, polygon 2216, under RedridgeDocksBeam01 1098339, `camGoto 6985.9 1459.6 414 0 -60`): the file cuts off the corner with one straight edge (1.98 and 2.01 yd under the
  beam at its ends), not the 2 yd line the generator cuts 6 cm closer to the corner.

### Reference generator and chunk diff

`pm4gen.py` rebuilds a tile from the ADT, the WMOs and the M2s and writes a complete PM4 file (`pm4gen.py X_Y FILE`; `tile_file`, `write_pm4`): every chunk in the file's order, with the floors of the neighbour tiles for the links over
the border. `pm4diff.py X_Y FILE` writes it and compares it with the recorded one field by field. Without a FILE it scores each stage alone, fed with the file's own upstream data.

<a id="file-score"></a>**The written files against the recorded ones** (2026-12-23, `pm4diff.py X_Y FILE --refit-scale`; the polygons are paired by shape, every other field is read on the paired ones; "a, b / n": equal bit for bit, equal within the
tolerance named, of n). MVER, MDBH, MDOS and MDSF are identical on all five.

| field | 32_23 | 29_18 | 29_19 | 46_52 | 60_1 |
|---|---|---|---|---|---|
| polygons (MSUR) in both | 1843 / 1900 | 5739 / 5966 | 811 / 848 | 8539 / 9189 | 1042 / 1048 |
| MSUR class, vertex count, object height | 1843 / 1843 | 5739 / 5739 | 811 / 811 | 8539 / 8539 | 1042 / 1042 |
| MSUR link count | 1754 / 1843 | 5325 / 5739 | 756 / 811 | 7709 / 8539 | 1027 / 1042 |
| MSUR normal, triangles (2e-7) | 625, 629 / 652 | 1866, 1871 / 2058 | 250, 251 / 299 | 3841, 3850 / 4170 | 792, 792 / 811 |
| MSUR normal, 4+ corners (2e-7) | 1139, 1139 / 1188 | 3453, 3459 / 3662 | 483, 483 / 509 | 3641, 3701 / 4332 | 201, 204 / 231 |
| MSUR distance, triangles (2 mm) | 625, 629 / 652 | 1866, 1872 / 2058 | 249, 251 / 299 | 3841, 3853 / 4170 | 792, 792 / 811 |
| MSUR distance, 4+ corners (2 mm) | 1131, 1139 / 1188 | 3453, 3459 / 3662 | 483, 484 / 509 | 3656, 3694 / 4332 | 201, 208 / 231 |
| next pair in the same order | 1826 / 1842 | 5679 / 5738 | 804 / 810 | 8330 / 8538 | 1041 / 1041 |
| MSVT corners (1 mm) | 6783, 7031 / 7112 | 21273, 21804 / 22222 | 2943, 3016 / 3116 | 29575, 30831 / 30968 | 3303, 3385 / 3385 |
| MSCN polygon points, triangles (6 mm) | 626, 647 / 652 | 1916, 2056 / 2061 | 263, 300 / 300 | 3905, 4155 / 4173 | 802, 811 / 811 |
| MSCN polygon points, 4+ corners (6 mm) | 1079, 1191 / 1191 | 3315, 3676 / 3678 | 468, 511 / 511 | 3256, 4359 / 4366 | 194, 231 / 231 |
| MSLK flag 1 (+ ours only) | 2674 / 2674 | 4986 / 4986 | 712 / 712 | 11188 / 11188, +8 | 2176 / 2176 |
| MSLK flag 2 | 1506 / 1506, +39 | 8731 / 8733, +202 | 1119 / 1119, +19 | 7495 / 7514, +117 | 165 / 165, +11 |
| MSLK flag 4 | 218 / 228, +33 | 421 / 431, +192 | 41 / 43, +29 | 1221 / 1254, +651 | 71 / 73, +3 |
| flag byte, flag 2 links | 1506 / 1506 | 8731 / 8731 | 1119 / 1119 | 7490 / 7495 | 165 / 165 |
| flag byte, flag 4 links | 214 / 218 | 418 / 421 | 40 / 41 | 1203 / 1221 | 69 / 71 |
| edge index, flag 2 links | 1498 / 1506 | 8690 / 8731 | 1112 / 1119 | 7427 / 7495 | 165 / 165 |
| MSCN link points, flag 1 (3 mm) | 2606, 2670 / 2674 | 4784, 4984 / 4986 | 690, 712 / 712 | 10990, 11176 / 11188 | 2168, 2176 / 2176 |
| MSCN link points, flag 2 (3 mm) | 1455, 1505 / 1506 | 8121, 8699 / 8731 | 1070, 1118 / 1119 | 5344, 7201 / 7495 | 65, 157 / 165 |
| MSCN link points, flag 4 (3 mm) | 201, 212 / 218 | 346, 412 / 421 | 33, 38 / 41 | 1007, 1172 / 1221 | 66, 71 / 71 |
| MSPV portal corners, flag 2 (1 cm) | 5720, 6043 / 6044 | 33272, 35026 / 35059 | 4370, 4484 / 4484 | 24698, 30302 / 30397 | 448, 660 / 664 |
| MSPV portal corners, flag 4 (1 cm) | 791, 852 / 872 | 1479, 1677 / 1698 | 146, 156 / 168 | 4113, 4923 / 4962 | 262, 290 / 290 |
| links to other tiles, flag 1 | 0 / 0 | 56 / 56 | 56 / 56 | 105 / 105 | 38 / 38 |
| links to other tiles, flag 2 | 2 / 2 | 73 / 76 | 73 / 77 | 71 / 78 | 12 / 12 |
| links to other tiles, flag 4 | 0 / 0 | 5 / 14, +2 | 3 / 9, +4 | 2 / 8 | 0 / 0 |
| MPRR cells of the same type | 262133 / 262144 | – | – | 261700 / 262144 | 261909 / 262144 |
| MPRR leaves (square, type, liquid height) | 8033 / 8059 | – | – | 7918 / 8500 | 3204 / 3595 |
| MPRL contacts (leaf square, polygon) | 913 / 1146 | – | – | 655 / 920 | 260 / 389 |
| MPRL position (2 cm) | 120, 881 / 913 | – | – | 69, 644 / 655 | 25, 259 / 260 |

**[MSHD](#mshd)** is right on 29_18, 29_19, 46_52 and 60_1; on 32_23 the height is 101 for 106 (the water wheel's box). Not comparable: the root ADTs of 29_18 and 29_19 are not in the data folder, so their MPRR and MPRL cannot be generated.

Each stage alone, 32_23:

| stage | reproduced | notes |
|---|---|---|
| MPRR cell types | 262133 / 262144 | the 11: cover 2 missing, 9 too many |
| MPRR liquid heights | 6870 / 6870 | |
| MPRR nodes from the file's cell types | identical | |
| MSCN polygon points | 1900 / 1900 within 4 mm, 1824 bit for bit | |
| MPRL interior contacts | 95 / 99 (0 extra) | |
| MPRL edge contacts | 823 / 1047 (79 extra) | what refuses the last ones is open |
| MSLK same-tile links (owner, edge, target) | 4679 / 4698, flags 4679 | 80 extra |
| MSUR class byte on matched WMO floors | 1297 / 1297 | |

## What is left

**Scores (2026-12-23; exact rings).** The whole files, field by field: [the table](#file-score).

| | 32_23 | 29_18 | 29_19 | 46_52 | 60_1 |
|---|---|---|---|---|---|
| WMO floors | 1297 / 1349 (96%) | 5517 / 5734 (96%) | 729 / 766 (95%) | 8539 / 9189 (93%) | 1042 / 1048 (99%) |
| generated | 1358 | 5729 | 766 | 9217 | 1046 |
| M2 floors | 546 / 551 | 222 / 232 | 82 / 82 | | |

Each rule turned off alone (gained / lost): the [2 yd cells](#own-cut-passes) 32_23 +11 / −89, 29_18 +5 / −60, 29_19 0 / −7, 46_52 +157 / −537, 60_1 0 / −3; their octree order 0 / −15, 0, 0, +47 / −50, 0; the [one list](#tile-list) 0 / −6, +13 / −225, +1 / −59, +2 / −31, 0 / −1; the [small corners](#small-corners) +1 / −5, +5 / −5, +2 / −0, +2 / −20, 0.

<a id="misses"></a>
**Where the misses are.** 962 of the 18086 recorded rings are missed (`rcdump3.py`, `recount3.py` scratch; one class per ring):

| Cause | 32_23 | 29_18 | 29_19 | 46_52 | 60_1 | all |
|---|---|---|---|---|---|---|
| own cut (own cutters over the uncut polygon, no change by a neighbour) | 51 | 12 | 3 | 565 | 0 | 631 |
| the other objects or the corner pool changed our floor there | 0 | 195 | 18 | 0 | 0 | 213 |
| neither (no cutter 0.03–2.05 yd over) | 1 | 5 | 1 | 55 | 0 | 62 |
| a corner on the tile border | 0 | 5 | 15 | 30 | 6 | 56 |

- **By model** (missed of recorded): on 46_52 Fortress 235 of 4267, the four Tuskarr huts 297 of 2991, Forge 89 of 1080, Tower 25 of 503; FARM 134 of 3782, HumanTwoStory 123 of 2718 (29_18 + 29_19); on 32_23 the footbridges 19 of 186.
- **By own cutters over the uncut polygon:** none 296 of 12445 (2%), one 107 / 1685 (6%), two 134 / 2022 (7%), 3–5 179 / 1335 (13%), 6 or more 250 / 599 (42%).
- **Shape:** the ring crosses ours 328, lies inside one of ours 320, ours is larger or smaller by a part 226, a union of ours 36, no floor of ours there 56.
- **Near misses:** 472 have a generated ring with the same corner count and all corners right but one or two; 180 of them within 5 cm, 134 within 2 cm.
- **Other tiles** (111 WMO models with rings on two or more placements, without neighbours; `s1bench.py` scratch): 22690 of 24011 rings (94%), the models unchanged since the release 96%. A few of these misses are joins that miss a limit
  only at the place the test puts the model (float32).
- **Order or not** (floors of other models under 2–6 cutters, `bound.py` scratch): 1675 of 2102 rings are right; on the floors with at most 5 cutters 1269 of 1473, the best order of the cutters 1395. So the order of the cutters is most of
  what is left there.

<a id="work"></a>**The work, in order of payoff:**

1. **The own cut under three or more cutters** (46_52): the floors that contradict the [octree](#own-cut-passes). The [polygon order](#msvt-msvi) shows in which pass each part was made,
   without using the rings.
2. **The cut over the tile** on 29_18 (195 misses): the 18 floors where [one cutter comes out of turn](#tile-list) (80 rings).
3. **The gap links** ([the link rule](#link-rule)): what refuses the third of them the file lacks.
4. **MPRL edge contacts**: [what refuses](#contact-rule) a third of those within the limits; likely the same rule as for the gap links.
5. The tile border (56 rings; 16 of them [eight joins the file does not make](#merging)), the [M2 cases](#m2-floors).

Single cases worth a look: DragonIsles_C MSUR 693 / 694 (60_1) need the placed WMO vertex at stored (868.824585, 32511.080078, 8.536629), which the group 2 merge of MOVI 1437 with
1434 / 1436 / 1435 drops on a 74.952 yd edge, 0.0000137 yd inward. The footbridge 32_23 uid 1113551 (`camGoto 4741.4 -197.5 284 0 -60`): the file splits the deck along the handrail end.
More witnesses with coordinates: [history](../Tools/PM4Research/wmo-floor-history.md#own-cut-what-is-still-wrong).

### Open questions

1. MSHD: solved; what the bake used the [numbers](#mshd) for.
2. MSUR class bit 0x01; MPRR types 0x20/0x29 and 0x19 (not reproduced).
3. MSLK: which gap links (flag 4) are refused; bit 0x10.
4. MPRL: what [refuses](#contact-rule) contacts that meet every limit found (1947 of 3927 dry edge points, 919 of 1621 in water).
5. The own cut's bits on 60_1, and why some models round the length and others do not ([the cut in float32](#cut-float32)).
6. Object cover: about 1% of the quadtree squares under big WMOs are open in the file although a face seen from behind is right overhead (46_52 312 cells, 60_1 204).
7. How the bake's [ground](#bake-ground) comes to its wrong corners; the exact 1.45–1.61 yd limit for bit 0x04 floors.
8. WMO floors: why 22_18 breaks the 10 mm and small-corner limits.
9. M2 floors: the 29_18 plank and boardwalks.
10. MSUR order: the remaining wrong steps (they follow the cuts that are not right yet).
11. The order of several links on one edge.
12. Why the bake's M2 scales differ from the `_obj0`'s, and why the fences, giant barrels and ExcavationRopes were not
    baked.

## Ruled out: do not retry

Each entry was measured and lost against the rule now in place. Scores are matched polygons (32_23 unless noted; M2
scores 32_23 / 29_18 / 29_19). Where a flag is named, it is a `pm4gen` flag left at its default so the test can be
rerun; `pm4gen.reset_flags()` restores the defaults. Functions that only a ruled-out flag calls live in
`Tools/PM4Research/pm4gen_ruled_out.py`.

**A result can flip after a big change** (tested before the present cut and merge rules, a cross-product corner test and merging across groups both lost; both are rules now). After such a change,
rerun the cheap entries that touch the changed stage. The entries under [Older pipelines](#older-pipelines) are the ones to distrust most.

**Terrain (MPRR)**
- Steep test per cell (a triangle crossing the cell's interior) instead of per 2 × 2 square: 0.6% of cells wrong.
  Vertex normals (MCNR or smoothed) per vertex or interpolated: 3× more false steep cells. A 2 × 2 or 3 × 3 opening of the
  walkable cells: explains 15% of the extras. Threshold 0.6 instead of 0.6018: 570 squares wrong.
- <a id="cover-tests"></a>**Cover** (cells missed / too many; before each rule was found): a cell-centre test inside the triangles' xy projection (IoU 0.74); the column box with no height limit (2337 extra cells); bands of 1.75 or 2.25 yd; WMO cover from the PM4 polygons instead of the
  collision (worse on all 12 test objects); an odd number of faces overhead (46_52 6023 / 1072, first face alone 67 / 2614).
  - The tree (46_52, 60_1): a square that is inside counts as covered whole 127 / 1629, 16 / 773; a start at 16, 8, 4 cells 60_1 43 / 1018, 1247, 1444; the square's own box from its lowest ground to its highest + 2 yd is the same as its cells' boxes (145 / 389, 40 / 205),
    the box at its centre's ground 192 / 386, 82 / 205.
  - The first face per WMO group: 46_52 118 / 3230; only groups or objects whose box holds the point: 131 / 941, 32_23 201 / 19; the first face over all objects together: 32_23 483 missed.
  - The ray in another direction (6 axes, 24 random, tilts up to 0.3): up is the only one right on every covered square; the facing of the nearest triangle: no.
  - M2 faces from 0.05 / 0.125 / 0.15 yd on: 20_38 241 / 197 / 226 wrong cells against 165 at 0.1; WMO faces from 0.1: 46_52 +56, 60_1 +50. A box smaller at the sides by 0.01 yd: 32_23 53 → 65 wrong.
- Liquid depth with the true ground: ground minimum, maximum or mean over the cell or its 2 × 2 square, the nearest ADT vertex, sample-point offsets: at most 95.5% on 32_23; any one depth 1.45–1.8 yd.

**Contacts (MPRL)**
- Position: the nearest point of the polygon (clamped to the edges) 95.3%; the area centroid instead of the MSCN point
  (9 of 2121 cells wrong); the first or last outward edge 91–93%. The waterline's middle 179 of 925, its point nearest to the graph point, the cell or the leaf 8–18.
- Existence: distance from the polygon or from its unlinked edges to the leaf (Jaccard 0.37); foot within 2.5 cells, edge without a link (0.56).
- <a id="contact-tests"></a>**What refuses the last edge points** (60_1, 32_23, 46_52; Jaccard): all limits and sight 0.48; and no link on the edge 0.59; no other polygon on the way 0.65, and at most 2.2 / 2.65 yd 0.64 / 0.68 (the generator's). Not sharp: other open leaves on the way; distances between
  leaf, foot and polygon in any norm (at best 330 of 4357 wrong, at 2.02 yd along the axes); whole cells away; leaf size; rank by distance among the leaf's or the polygon's candidates; the foot in a link's portal; sight from the polygon's graph point (17–81 recorded refused
  on 32_23); a way through another polygon of the leaf (1.05 times as long or less: 16 recorded, 80 others) or through a neighbour leaf (no separation).
- The waterline points: sight at any height (recorded and others blocked alike), and the same list.

**Links (MSLK existence)**
<a id="ruled-links"></a>
- **What refuses the last extra links** (fed with the file's polygons; near extras 211, recorded pairs 10937): covered by other portals (32 of the extras, 114 of the recorded); sight between the two points at 2/3 yd (blocks 59% of the extras, 8.5% of
  the recorded), at other heights and targets; portal area and width, both polygons' areas, their number of links, the point inside the other's polygon, distances, index difference (separation at best 0.21–0.30, 0.5 is none).
  Not tried: the WMO's own doodads as blockers.
- **The order of links on one edge:** lower target first 143 of 225 windows (32_23), 947 of 1338 (46_52); octree and Morton orders of the targets 300 of 499 pairs at best against 289 by index; the C library's qsort with ties, the
  position along the edge, the portal's size: no.
- Flag 8 by a height of 0.5 yd or by the MSCN points' heights: replaced by the [two-foot rule](#link-rule) (21,774 of 21,799).
- Before [the line of sight](#link-rule) none of these split real from false candidates: offset, overlap, height step, edge length, edge angle, areas, nearest candidate, mutual nearest, another link on the
  edge, walkable collision under the gap, mesh topology.
- **Gap links, after the cover filter** (1205 right, 643 wrong pairs; 0.50 is no separation): clearance round portals, centres and lines 0.48–0.56; turning angle, incidence and path length 0.41–0.59; depth of the centres behind the
  edges 0.66; slope and height of the ground under the gap 0.46–0.56; the two polygons' boxes overlap 892 / 365; one grid cell of 0.26–33 yd no effect; skipped when 2–6 links already join the two 1053 / 495 at best; covered by an accepted
  gap link, eight orders, 1147 / 545 at best; portals at least 0.05 / 0.1 yd wide 1181 / 539, 1129 / 444 (recorded ones go down to 0.012 yd); a third floor's prism in the line 0.36–0.47.
- <a id="gap-copies"></a>**Gap links, copies of one model** (`w_g9.py`–`w_h2.py` scratch). The same pair of polygons in several copies of a WMO is always linked in 34 of 48 cases, never in 11, and only 3 are mixed, so the refusal is geometric and not an order. In the mixed ones (a FARM
  pair, linked in 5 copies of 7; footbridge pairs on 32_23) only the triangles' graph points differ, by up to 0.1 yd, so the test uses them. No single line does it: from any graph point, portal middle, bottom, top or edge middle to any other at heights of 0–2.2 yd
  no combination is right on the farm and both bridges (36 fit the two bridges, 9 the farm). Not it either: the thickness of the lines (recorded links pass faces at 1–3 cm as often as refused ones); the portal's lowest corner over its own floor; the length over the gap
  against the way round through other links (recorded ones are mostly longer than 1.5 times, but no limit separates them).
- The line from portal middle to portal middle clear too: 0 right and 22 wrong refused. The line to MSCN[len(MSUR) + id] (at the floor), at a fixed height, or to 0.4 / 0.6 of the quad's height blocks recorded links. B's edge may
  have a flag-1 link: 14 more right, 38 more wrong. Terrain blocks: 32_23 gap links 239 → 208 of 245.

**MSCN points and normals** — the outline's area centroid, the vertex mean, xy-area weights, the fan from vertex 0, the centroid of the triangles the merge joined, Newell normals: all replaced by the [frame](#frame) (figures: [history](../Tools/PM4Research/wmo-floor-history.md)).

**MSHD** — the extents of the collision (29_18 371 286 216 for 386 286 227), of the PM4's own vertices (32_23 height 69 for 106), the ADT's height range, MH2O extents, terrain regions; MSUR, MSLK, MSVT and leaf counts (all |r| < 0.3).

**Source faces** — render + detail faces (0x24, 0x25, 0x64, 0x65): 8400 extra polygons, 195 matches lost. The BSP face
list (MOBR) adds nothing. The WMO's doodads (MODD) and the terrain cut nothing.

**Removed floor**
- The lone-polygon step-group removal re-applied to the final clipped WMO polygons: 46_52 −12 (exempting the tile-edge gap
  still loses 5 on 29_18, 2 on 29_19, e.g. farm polygon 520). Rule 1 against any geometry (headroom): kept floor under
  leaning walls has 0.01–0.5 yd of room; 1.8 / 2.2 yd instead of 2 worse.
- The inside-solid test (rule 2), whole triangles or cut along crossing walls: 692, 664–679 (716 then).
- Step groups: a 1.65 yd step, a 1.0 / 0.25 yd gap, a slanted wall test, no wall test.
- Whole pieces: reachability (86% of the unreachable area is kept), piece / group / island size, perimeter, face flags,
  material, slope, WMO group flags, MOHD/MOGI boxes, BSP leaves, agent footprint 0.3–1.25 yd, render-only faces as
  cover, a coincident down-facing face, "no point with 1.5 yd of room" (4 kept ones wrong).
- cos 50° on every WMO instead of the [unchanged ones](#tool-versions): 46_52 −710. By tile or by MOHD flags: the same models have the same limit on every tile, and 46 unchanged WMOs break any rule by tile.
- Headroom under the first face above: kept 17–90% in every 0.1 yd band, no limit separates kept from removed.
- Of the floor the cut by others removes, 185 yd² (29_18 + 29_19) is wrongly removed against 11748 right: removal is
  not where the losses are (see the cascade below).

**Own cut and merge** (measured with the polygon clip; the entries say on which base)
- Variants of the polygon clip (2026-12-22, own-cut replay, 8261 or 8315 with the rule then in place): the heights clipped before the sides 8133; the side planes along P's
  normal instead of vertical 7657; the cutter's plane by least squares 8122, Newell through vertex 0 8130, vertices 0-2 8079 (against its real
  corners 8191); P's plane by least squares 8244, the uncut source polygon's Newell plane 8297; no re-merge 8191, once after the last cutter 8323 (on the tiles
  32_23 1098, 29_19 508, huts +7); no height test at all 8303, on the highest corner 7843; the clipped part's small corners dropped (|a × b|² < 0.001) 8192, its short edges
  collapsed at 0.05 yd 8252 (at 0.1 yd 8047 against 8122, with the cutter still on its fit plane); a minimum area for it instead of a width 0.005 / 0.01 / 0.0158 yd² 8247 / 8209 / 8171; the pieces' small
  corners dropped 8257. The re-merge after each cutter in the neighbour cut too (`OTHERS_CLIP_CUT='remerge'`): 29_18 3758, 29_19 501.
- Which of two own cutters cuts first (2026-12-22, hut screen 3420, tiles against the current scores). Replaying both
  orders on every receiver with two effective cutters gives 203 pairs where the order decides how many recorded rings
  match: the list order is right in 127. On the 121 of them where one order matches every piece it is right in 75.
  - `CUT_RECV_ORDER='bsp'` (cutters in the order a query of the group's MOBN / MOBR tree, negative side first, meets
    them, asked per source face of the receiver): right in 150 of 203 and 96 of 121. Screen 3443; 46_52 +164 / −112,
    60_1 +2 / −0, 32_23 +14 / −19, 29_19 +11 / −61, 29_18 +79 / −494. One FARM receiver, the loft floor under the two
    chimney pots, costs 11 rings per copy: the file cuts the pot at x 1.66 before the one at x 0.56, the tree the other
    way. Whole-receiver or fan-triangle queries, positive side first, exact triangle overlap and MOVI order score lower
    or lose other farm witnesses; none fits all seven pairs that many farm copies confirm.
  - `'splits'` (most sides of the overlap inside the receiver first; right in 41 of the 51 pairs where it differs):
    screen 3408, 32_23 +6 / −13, 29_19 +5 / −18, 29_18 +38 / −133. `'splits_bsp'` (ties by the tree): 3391,
    +8 / −17, +15 / −68, +104 / −525.
  - No signal: the recorded polygons' MSUR order (88 right, 94 wrong), area of the removed part, heights, distances,
    whether a cutter was itself cut, or the receiver's own place in the list. When the two orders leave different piece
    counts on a clean pair, the right one always leaves fewer (17 of 17); in all 203 pairs, 18 against 8.
  - The order that leaves the fewest pieces, over two or three acting cutters, ties by the list (not kept in the code):
    screen 3417, 32_23 +0 / −6, 29_19 +0 / −2, 29_18 +2 / −6.

**Dropped polygons** ([the rule](#dropped-polygons))
- The 2 yd clearance along the floor's normal: recorded floor has its step at 2.0 yd straight up on every slope, none along the normal.
- Dropping every unlinked polygon at the very end: 27814 of the corpus' 333388 WMO polygons have no link.
- The link test after the finish: loses 19 rings; with collinear links only: 32_23 −15, 60_1 −7; repeated until nothing changes: no change on 32_23 / 29_19; dropped floors still cutting the neighbours: 29_19 −22, 29_18 −136.
- Rerun after the link rule, all still lose: `WMO_FINAL_LIST_ORDER` 29_18 +9 / −22; `OTHERS_CUTTER_JOINED_LAST=False` 29_18 +36 / −428, 29_19 +11 / −43; `WMO_SOURCE_MIN_AREA=0` 32_23 −10, 29_19 −2; `WMO_CUTTERS_KEPT` no change on 32_23 / 29_19.
- The features tested one by one before the rule was found: [history](../Tools/PM4Research/wmo-floor-history.md#replaced-by-the-link-rule).

<a id="octree-tests"></a>**The own cut's octree** (2026-12-22, night). The counts are rings of 111 WMOs of other tiles (of 24011; "different": 22224 different rings), first cutters on 159 floors, pairs of cutters that are never cut (263).
- The order of the leaves, x height y adopted: x y z 32_23 +5 / −0, 46_52 +41 / −35; y x height +5 / −0, +55 / −65; y height x +3 / −4, +59 / −66; height x y +13 / −4, +52 / −48; height y x +13 / −4, +64 / −78; 29_18, 29_19, 60_1 0.
  Loops in any order of the axes are a tie (32610–32686 rings, the largest models included).
- The root elsewhere, the split planes rounded or not: the middle of the model's box cut to whole yards 22886 against 22838 for loops, but 32_23 +16 / −35, 46_52 +172 / −336; its lowest corner 22690–22813; the middle of the walkable,
  collidable, MOHD or MOGI box 22759–22854; k-d trees over the box 22636–22795.
- A polygon only in the smallest node that holds it, before or after the children: 92–105 of 159 first cutters (its leaves 123); the leaf of its centre 105, of its own start 106.
- Adaptive trees over the polygons, the walkable or all triangles, per WMO or group (15 split rules, 8 roots, `CAaBsp`; every leaf count, depth and smallest size): 230 of 263 pairs at best, the loops 219. No cell of N parts of a model box
  gets more than 229.
- The corner of the cells per model: swept in 0.1 yd steps on each axis 22817 at 0 and less elsewhere (x 0.5 22641, height 0.8 22653, y flat); the corner at floor / ceil / middle of any box of the model at best x +19, y +45, height 0.
  The best corner per model gains 221, as much as for any wrong size: fitting noise.
- **Cells from the floor's own low corner** (rounded down, 2 yd, y x height): the best of 15400 variants without rings (132 of 159, 239 of 263 pairs; the loops 121 and 219), but 32_23 +26 / −36, 29_19 0 / −59, 46_52 +213 / −246; cut to
  integers toward zero 130, +24 / −36, 0 / −9, +211 / −249; from the first floor's corner for its parts too +14 / −40, 0 / −10, +198 / −230; not rounded 123. Only for whole floors, for parts, for small or for wide floors: none gains.
  Other corners (vertices, centre, source triangles, group, model: 60) 109–129.
- Boxes grown: the cutter's by 0.02 / 0.1 / 0.25 / 0.5 / 1 yd −6 / −56 / −172 / −186 / −128, by −0.1 −89; the floor's by 0.02 to 1 yd −6 to −199, its start 0.15 yd later +72 / −39 but 1 yd +235 / −264. Cells modulo 4 / 8 / 10 / 16
  −322 / −106 / −53 / −15. The exact polygon instead of the floor's box +31 / −56, of the cutter's +25 / −80, of both +49 / −107.
- Source triangles instead of polygons in the cells, on either side: 117–123 of 159. A sort by one number that calls differences under a yard equal (`(int)(a - b)`; 200 numbers): 125 at best. Creation order among all cutters within
  1.25 yd of the lowest start 124.
- Whether a cutter is cut itself before its turn: it is behind 16 of 27 pairs both the cells and creation order get wrong; the passes already do this.
- Halving the model's box in whole numbers (`w_r1.py` scratch; 52,200 variants: 5 boxes, 5 roundings, its own size, a cube or a power of two, offsets −4 to 4, leaves of 1–4 yd): the best has 256 of 353 facts of the polygon order, the 2 yd cells at 0 have 248,
  the mean is 201 with a spread of 20: no better than chance.

**The own cut's cells, on the 2433 decided pairs** (2026-12-23; the 2 yd octree at 0: 2138, creation order 1710; on the 2225 of them without the biggest models 1945):
- Cells of 1 / 1.95 / 2.05 / 3 / 4 yd 1871 / 1845 / 1833 / 1858 / 1878; the corner moved by 0.1 to 1 yd on any axis lower; x, y, z loops at best 1926, the other axis orders of the octree 1922–1945; the cutter's or the floor's box grown: no gain.
- The exact polygon instead of its box in the cells (2206 pairs, boxes 1897): the cutter 1859, the floor 1886; without the 2 yd over the floor 1828.
- The cells' corner from 42 points of the model (best: 0). Regular cells fitted to a box of the model, 43,200 combinations of box, rounding, padding and count: 251 of 353 known borders against 248 for the 2 yd cells at 0.
- Trees: octree or k-d, halving one of five boxes of the model with every rounding, limits of 2–4 yd, 27,000 combinations: 1955 of 2220 pairs against 1956 for the cells; node boxes shrunk to their polygons or triangles, any count limit: 2020 of 2301 against 2034;
  `CAaBsp` lookups over the merged, walkable or all triangles: 2041 of 2433.
- An order without the floor: the files' own `MOBN` walked from its root 1136 of 1550 pairs of uncut cutters (cells 1382, creation order 1087), its face list 790. A part in the place of the polygon it was cut from 127 of 198 (ours 174); parts first: lower.

<a id="tile-order-tests"></a>**The order in the cut over the tile** (2026-12-23; 952 pairs of cutters on 29_18 and 29_19, creation order 836):
- Cells of any size from 1 to 128 yd or a fraction of the tile, corner at the tile, at 0 or in world coordinates: at best 840 (96 yd), 2 yd 572, 4.17 yd 628, 33.33 yd 802. Any spacing and corner on one axis: 211 of 222 floors at best, creation order 208.
- Trees over the tile's list (814 pairs, creation order 735): `CAaBsp` 730, quadtree and octree by count 720. Cells in the cutter's own model space lower at every size (537 pairs: 443 against 496).
- The cutter that cut the polygon before is tried first: right on 2 floors, wrong on 31. Cutters by the floor's first fan triangle they touch: 198 of 232 floors against 214. A floor that was cut stays a cutter to the end of the pass: 29_18 +18 / −437, 29_19 +2 / −27.
- One fixed other order for the whole tile: no, the polygons that come first here come after others on other floors. The polygons that lose their turn are whole in the file too. Size, height over the floor, edges crossed, the cutter's own cuts: none tells the 16 from 576 others.

<a id="first-merge-tests"></a>**The first merge on the tile** (2026-12-23): rules that would keep the [eight pairs on the border](#merging) apart. None holds elsewhere:
- decided on the whole triangles, the corners from the clipped ones: 29_19 +3 / −20, 60_1 0; the plane test on the whole donor 29_19 +4 / −9, both ways +4 / −14, 32_23 0 / −24. 18 of 274 joins on the border that the file confirms would fail on the whole triangles, by up to 2.85 yd;
- clipped to a tile that is larger by 0.05–1000 yd, the exact clip after the first merge, after the cut or last: 29_19 at best +5 / −68, 60_1 +4 / −7;
- a crossing that differs between the two triangles in its last bits: it is the same on all 8 pairs in double precision and on 7 in float32;
- the clipped pieces fanned again: 29_19 +2 / −35, 60_1 0 / −9; only their small end corners dropped: +3 / −2;
- of 34 measures of the pair (distances from either plane with their sign, angle, slope, areas, lengths, the corner's depth, corner counts) no two leave fewer than 9 confirmed joins on the wrong side; what was tested and refused before, the order of the two and where the corner stands in the rings do not tell them either;
- merged before the clip to the tile 29_18 −66, 29_19 +2 / −41; with the triangles outside the tile 0 / −85, +2 / −57; the plane test both ways 29_19 +8 / −78, 32_23 +1 / −83, only between different stage-1 polygons +4 / −64, only between two clipped pieces +5 / −11;
- a corner counts as straight by |a × b|² < 0.001 in 3D: 29_19 +3 / −46, 32_23 0 / −106 (only in this merge +3 / −34, 0 / −9). The file drops the corners that are straight on the polygon's plane however far they are off in height (660 against 4);
  the turn as (a × b) · normal instead of laid on the plane: 29_19 +3 / −108, 29_18 +15 / −780; corners matched exactly instead of within 5 mm: 0.

**Inside the clip, with one cutter** (4364 corners of the file, exact ones gained / lost): P's edges from another first edge 0 / −35 to −73, reversed +1 / −110; the heights first +1 / −265; the cutter flattened +5 / −366; the cutter from another
corner +4 / −502; `CLIP_EPS` 0.03 / 0.04 / 0.045 / 0.055 / 0.06 / 0.07 +2 / −142, +2 / −77, 0 / −41, 0 / −108, 0 / −246, 0 / −543, for the heights alone 0.01 / 0.03 / 0.04 / 0.06 / 0.08 +1 / −129, 0 / −66, 0 / −31, 0 / −73, 0 / −261;
the plane from the first three corners +2 / −211. The polygons of one object not cutting each other over the tile: +9 / −20 rings.

**Which [small corners](#small-corners) go, and when** (2026-12-22, night; different rings of 116 WMOs)
- Any corner, in model space, against the smallest first (29343 of 31346): from corner 1 to the last, then 0 +27 / −4, from corner 0 +13 / −10, backwards +14 / −8 (46_52 +5 / −1); starting over after a drop or not, the same.
- The rest against corner 1 to the last, then 0. The end triangles of the fan under 0.01 yd² dropped first +8 / −0 (0.009 / 0.011 / 0.0125 yd² +4 / −0, +8 / −1, +5 / −1). With that: on every cut piece before the merge +3 / −6; without corner 0
  +3 / −0; only corner 1 and the last +12 / −6 (the last kept after a small corner: +12 / −0, adopted), the last one first +12 / −10, corner 1 alone +15 / −19, the inner ones first +3 / −16.
- After the fan has merged on the tile instead of before it: +13 / −26, 32_23 +1 / −1, 29_19 +3 / −0, 46_52 +4 / −10, 29_18 +6 / −7; at both places 0, on the tiles 29_19 +1 / −0, 46_52 +1 / −1, 29_18 +1 / −2.
- What else could decide it: another polygon at the corner or along its edges (the file keeps 50 of 139 small corners with one, 41 of 99 without); the turn laid on the polygon's plane instead of |a × b| explains 4 of 11 corners kept against
  the loop, but keeps one that the file drops.

**Around the grid, the short side and the one list** (2026-12-22, evening)
- Grid, on the 93 to 112 WMOs of other tiles (gained / lost rings): the floor's box 2 yd wider in xy −8 to −119 net, cutter boxes 2 yd further down +24 / −17 to a loss, the grid's corner at the model's box +98 / −163, cells truncated toward zero +28 / −19
  (undecided, floor kept), x and y only +27 / −47, descending x / y / z +101 / −448, +48 / −304, +29 / −66; cells by the exact polygon instead of its box 219 of 299 pairs against 227; group by group 46_52 8430 against 8436, 32_23 1266 against 1268.
  Order inside a cell: seed order +21 / −133, by last triangle −47, by member count −40, joined first +21 / −162, reversed +30 / −470, by area −256 / −365.
- A corner of the grid per model (centred on the model's box, `int((width + 1.58) / 2)` cells): fitted on 93 models +78, on 14 held-out ones a coin flip (−6). About 1500 formulas for the corner were tried.
- Trees instead of the grid, on 360 pairs (grid 311, creation order 266): `CAaBsp` per group or model, 88 leaf and depth settings, best 298; k-d, octree and bounding-volume trees 290 or less; the files' MOBN 246 of 299 (grid 263).
- The short side as another validity test (112 WMOs): the writer's finish on the clipped cutter as a test / for the cut +55 / −654, +63 / −880, on the removed part +47 / −671, after every clip +59 / −837; a mean height of 0.05–0.12 yd over the
  floor +15 / −187 and worse; a small corner anywhere refuses +30 / −900; its small corners dropped +13 / −207; the same length test after every clip 0 / −6, on the part removed 0 / −3; the 3D length is the same.
- A short edge collapsed to its end +6 / −344. Collapsed by a loop over the ring, corner i + 1 when the edge from i is short, instead of shortest first: the same on all five tiles and on 116 WMOs, so the files do not decide; the end of a short edge dropped, the closing edge's too, +5 / −92.
- The one list (29_18 / 29_19): merge distance 4 / 6.5 / 10 mm 5262 / 5259 / 5239 of 5267; the [corner test](#join-corners) inward 0.0005 / 0.002 5070 / 639, 4974 / 615, straight 0.02 / 0.045 5068 / 620, 5096 / 640; `CLIP_EPS` 0.045 / 0.055 4924 / 608,
  4973 / 627; `PLANE_TOL` 0.15 / 0.2 5015 / 641, 5071 / 632; `MIN_EDGE` 0.09 / 0.11 5053 / 638, 5025 / 636; the clearance plane needing 6–8 cm 5103–5066 of 5112; the receiver's corners within the donor's plane too 5286 / 685 of 5299 / 689; the corner
  test on 3D edges 4581; the heights clipped before the sides 4796 / 667 of 5318 / 706; no corner pool 4918 / 621; a four-term dot product 5117 / 678.

**Inside the clip, and the own cut's list** (2026-12-22)
- A split corner taking the place of the clipped cutter outline's corner (Fortress polygons 1995 and 194 have our x and y at the cutter plane's height): of the 973 missed corners
  3–100 mm off (32_23, 46_52, 60_1) 14 lie on an outline corner; where the two are 5–100 mm apart the matched and missed rings take ours 468 times, the outline's 27.
- Clip, replay 8384 for the rule: heights before sides 8176; clearance 1.99 / 2.01 8166 / 8158; vertical heights 8360; a clipped part under
  0.05 yd wide or 0.005 / 0.01 yd² refused 8375 / 8375 / 8327; its small corners dropped 8305; float32 in model space 8345 (of 8357);
  the finish keeping an edge's end 8275; no merge 8296 (of 8371). Merging the stage-2 parts at the end: 29_18 +1; per cutter +3, 29_19 -4.
- Source filters rerun with `clip_cut` (32_23 / 29_19; the widths before `WMO_SOURCE_MIN_EDGE`): `WMO_SOURCE_MIN_WIDTH` 0 -9 / -4; `WMO_SOURCE_MIN_AREA` 0.01 -4 / -1, 0 -8 / -1;
  `WMO_CUTTER_MIN_WIDTH` 0 0 / -4; `WMO_RULES=('cut',)` +1 / -2.
- The list in passes with its cutters in list order (32_23 / 29_19 / 46_52 huts, new base 1117 / 534 / 3655): seed order 1144 / 519 / 3755, unjoined
  first 1136 / 532 / 3800, and pieces last by creation 1122 / 521 / 3924. Pieces revisited in the pass, all cutters in
  one pass, pieces kept in place, or cutters as the pass began: all lower on the huts.
- With the [merge rules](#join-corners) (32_23 / 29_19 / Hut03 + Hut04 + Tower; the passes per group 1195 / 583 / 1619): uncut cutters by corner count 1183 / 574 / 1617,
  by member count 1183 / 572 / 1614, all in seed order with the parts last 1199 / 566 / 1558, in their polygon's place 1203 / 566 / 1509; the newest part first
  1195 / 583 / 1607; the parts of a floor merged after each cut, no change.
- **The own cutters in the order a `CAaBsp` lookup meets them** (the floor's box with 2 yd above; [the builder](#cutter-tree); a tree over the list rebuilt each pass). With the
  older merge it looked right: 46_52 without the Fortress 3962 of 4779 against 3924 in list order. With the merge rules it loses to list order (no groups,
  1183 / 554 / 1619): one tree per group, 16 faces, depth 8 1186 / 508 / 1608, polygon boxes or fan triangles; one tree per WMO 1186 / 554 / 1615. First cutter of a
  floor where the file decides it, on the 142 floors with uncut cutters: every triangle of the WMO 121, collidable faces 118, walkable polygons 116, the file's own MOBN
  111, a 2 yd grid 119; upper side first or read from the end is worse. No content stands out.

**Cut by other objects** (stage 2, per placement)
- Around the [corner pool](#corner-pool) (29_18 4978, 29_19 622): corners made one before the last merge too, 10 mm over the tile / per object 4956 / 614, 4964 / 616, 5 mm per
  object 4987 (+40 / -31) / 619 (+3 / -6), the other three tiles 0 (not adopted: +6 net against 37 lost), `WELD` 10 / 2 mm 4940 / 619, 4942 / 622; the last merge in the list's end order (`WMO_FINAL_LIST_ORDER`) 4964 / 622; the corner test's
  limit 0.0015 / 0.002 yd2 4747 / 593, 4624 / 578.
- Around the float32 cut, on the committed base (29_18 / 29_19, 4006 / 534): `OTHERS_MERGED_KEY='poly'` 4000 / 536. The inward-bend limit of the
  last merge (`WMO_FINAL_EPS`) 0.05 / 0.1 / 0.15 mm 4016 / 535, 4028 / 536, 4011 / 536 (32_23 1121 / 1121 / 1119); of every merge
  (`STRICT_EPS`) 0 / 0.05 / 0.1 / 0.14 mm 3361 / 441, 4053 / 541, 4113 / 549, 4028 / 536 (0.1 mm on 32_23: 1119, M2 532): it
  stood in for the [corner test](#join-corners).
- Before it (29_18 3891, 29_19 528): corners rounded to float32 after exact arithmetic 3888-3897 / 521; pieces merged with every polygon
  3871 / 525, first among themselves and then with every polygon 3879 / 525; with float32, `WELD` 1 / 2.5 mm 3909 / 526, 3929 / 527 against 3932 / 527.
- Neighbour cutters, on the passes base (29_18 4544, 29_19 591): cut under all the other objects first (`OTHERS_CUTTER_CASCADE` True / 'merge')
  4443 / 584, 4436 / 584; cut pieces first in the last merge (`WMO_FINAL_CUT_FIRST`) 4526 / 590; list order without joined ones last, parts in
  the order made 4361 / 584.
- Neighbour cutters in the order a `CAaBsp` lookup meets them (4305 / 569 without; [the builder](#cutter-tree)): 16 faces per leaf, depth 8, one tree
  per object, lower / upper side first: stored 4218 / 573, 4250 / 562, model 4236 / 566, 4237 / 557; fan triangles 4219 / 551; smaller leaves
  4170-4203 / 556; one tree for all objects 4218 / 560. 32 faces, depth 9: 4301-4311 / 567-573, near the list because few trees split
  (48 faces give the list itself).
- Neighbour cutters by a uniform 2 yd grid (first cell shared with the receiver's box; 3951 / 527 without): stored, tile and world
  coordinates 3776-3798 / 504-514; the cutter's model coordinates 3739-3764 / 498-502 (1.9 yd 3784, origin moved 1 yd 3787).
- With `clip_cut` and the joined-last order (29_18 3893, 29_19 527, prototype): the height limit (`OTHERS_CLIP_DZ`) 0 / 0.03 / 0.05
  3891 / 3896 / 3889, 29_19 527 each; pieces not merged at all (`OTHERS_MERGED_KEY='piece'`) 3884 / 519; merged after each cutter
  (`OTHERS_CLIP_CUT='remerge'`) 3877 / 529; stage-1 order with uncut polygons first 32_23 -36; cut pieces first in the last
  merge no change. With `clip_cut` alone (3757 / 505): the stage-1 polygons unfanned as cutters 3697 / 505, the finished floors
  cut (`WMO_OTHERS_CUT_POLYGONS='final'`) 3664 / 501, all cutters lowest first 3667 / 491, objects reversed 3756 / 505.

**M2 floors**
- Yaw-only rotation and the other rotation orders (6–129 of 310 corners on the faces, against 249).
- Polygon- or piece-area filters instead of the 1 yd² triangle filter; a width limit for boardwalk slivers.
- Cutters under 1 yd², from all walkable triangles (`CUTTER_MIN_TRI`, `CUTTER_MIN_POLY` 524 / 213 / 82), other objects'
  triangles (527 / 209), their cut floors (528 / 212), the file's polygons (529 / 210 / 82), list order or highest
  first, height plane before edges, any simple order on 1113214 (≤ 2 of 6).
- No 0.005 yd² minimum cut (527 / 211; 0.01: −11); WMO cutters in float32 (528); MDDF or reverse order with finished
  floors (524–530); merging before the cut (`M2_CUT_POLYGONS`: vertex 0 lost on 11 windmills), no merge after (509),
  `M2_FAN_REMERGE` (527 / 201); cut pieces last or reversed (`M2_CUT_PIECES_FIRST`); pieces under 0.01 yd² dropped
  (`M2_PIECE_MIN_AREA`); the tile clip after the merge; a terrain cut; reachability; an animation frame.

**Inputs**
- The 0.6 client's WMOs (`PM4_WMO_ROOT`): 850 / 298, worse on every changed building: the bake used 3.3.5-era models.

<a id="older-pipelines"></a>
**Older pipelines (before the rules of 2026-12-22).** Everything here lost, but against the old cut (`subtract_cut`), the old merge tests or a cut by others that went object by object. Names only; figures and witnesses are
under the same words in [the history](../Tools/PM4Research/wmo-floor-history.md#ruled-out-on-older-pipelines).

- **Merge:** receiver orders (`WMO_PRECUT_ORDER`: reverse, by height, by area, BSP, NvTriStrip) and edge walks (`WMO_PRECUT_EDGE_ORDER`, `WMO_FINAL_EDGE_ORDER`); global orders, breadth- or depth-first, normal-angle limits,
  ear clipping, Hertel–Mehlhorn, Delaunay flips, decimation; plane tolerances other than 1/6 yd (`PLANE_TOL`, `WMO_CUTTER_PLANE_TOL`, `WMO_FINAL_PLANE_TOL`); a corner limit under 10; straightness by distance, sine or span (`STRAIGHT_MODE`,
  `STRAIGHT_TOL`); keeping straight corners, folds or vertex 0 (`FOLD_TOL`, `MERGE_KEEP_V0`, `WMO_PRECUT_STRAIGHT`); refusing joins that make a straight corner (`WMO_FINAL_REFUSE_STRAIGHT`, `WMO_FINAL_REFUSE_TJ`); render seams
  (`WMO_SEAM_ADJACENCY`) and materials (`WMO_MAT_SPLIT`, `WMO_MAT_DONOR`) as borders; qbsp's routines, Tozour's 3→2 merge.
- **Fans:** before the cut, on the cutters or between cutters (`WMO_FAN_REMERGE`, `WMO_FAN_CUTTERS`, `WMO_FAN_EACH`), other fan orders and corners (`WMO_FAN_ORDER`, `WMO_FAN_ROTATE`, `WMO_TRIANGULATION`), fanning M2 floors (`M2_FAN_REMERGE`).
- **Own cut, which cutters:** the raw triangles, only kept floors, bigger or wider faces only, walls, doodads, portals, fanned uncut cutters (`WMO_OWN_CUTTER_TRIS`, `WMO_CUTTERS_KEPT`, `WMO_CUTTER_MIN_POLY`, `WMO_OWN_RAW_FAN`).
- **Own cut, finished or raw cutters:** the cascades (`WMO_OWN_CASCADE`) and the in-place modes `srcorder`, `after`, `near`, `beforerev`, `groupbeforerev`, `before`, `all`, `groupall`, `reach` (`WMO_OWN_INPLACE`). About 230 rings wanted finished cutters and 245 raw ones and no
  feature separated them. The [passes](#own-cut-passes) settled it.
- **Own cut, order:** by height, size, position or tree (`WMO_OWN_ORDER`, `CUT_RECV_ORDER`), the cutter's sides rotated, reversed or by length (`CUTTER_EDGE_ORDER`, `CUT_CHORD_ORDER`), heights before sides (`R_CLIP_HEIGHTS_FIRST`, `WMO_OWN_PLANE_ORDER`), no or partial re-merge (`WMO_REMERGE_EACH`,
  `WMO_REMERGE_SCOPE`).
- **Own cut, planes and limits:** least-squares, mean or three-vertex planes (`WMO_CUT_PLANE`, `CLEAR_REF`), other clearances (`WMO_CLEARANCE`, `WMO_CUT_DZ`), area and width minimums (`WMO_MIN_REMOVED`, `WMO_MIN_REMOVED_WIDTH`, `WMO_MIN_REST_WIDTH`, `THIN_TEST`), thin strips (`STRIP_*`).
- **Snaps and welds:** crossings onto vertices, planes, earlier crossings or a pool (`SPLIT_SNAP*`, `SNAP_SAME_CUTTER`, `SPLIT_ON_ALL`, `CUT_EPS`, `WMO_CUT_SNAP`, `PLANE_SHARE`, `PLANE_AXIS`), collapsing edges over a shared pool (`WMO_FINISH_POOL`), T-junction vertices (`TJUNCTIONS`, `WMO_STAGE1_TJ`, `REMERGE_TJ`). Not the same as the
  [corner pool](#corner-pool), which works.
- **Own cut, other shapes:** the kept part as one polygon re-cut into triangles (`REST_TRIANGULATE`), splitting where nothing is removed (`WMO_SPLIT_KEPT`), clipped outlines (`CHORD_CLIP`, `CHORD_ZERO`), the cells, bends, grazes and rims of the old cut (`WMO_PARTITION_CELLS`).
- **Cut by others:** cutters lowest or highest first (`WMO_OTHERS_ORDER`), neighbours in stage 1 (`WMO_BLOCK_CUT`), neighbours cut first (`OTHERS_CUTTER_CASCADE`, `OTHERS_CASCADE_FINAL`), other cutter shapes (`OTHERS_CUTTER_SOURCE`, `OTHERS_CUTTER_TRIS`, `FANNED_MERGE`), other receivers (`WMO_OTHERS_CUT_POLYGONS`:
  pieces, fan, final), its own planes, orders and widths (`OTHERS_CUT_PLANE`, `OTHERS_CLEAR_REF`, `OTHERS_EDGE_ORDER`, `OTHERS_SUBTRACT_ORDER`, `OTHERS_MIN_REMOVED_WIDTH`), pieces merged per polygon (`OTHERS_MERGED_KEY`, `OTHERS_CUT_KEY`, `OTHERS_REMERGE`).
- **Lead not followed since: mixed materials** (`material_mix.py`). Missed polygons over 5 or more triangles lay on two or more MOPY materials far more often than matched ones; the material marks a shape (thin render strips seeding
  long collision-only fans), not a merge rule.

## Editor support

- **View > Display > Pathing (PM4)**: object floors by class, portals, links to neighbour tiles, terrain cells draped on
  the ADT (walkable pale green, steep red, liquid blue, liquid with an object darker blue, covered amber, liquid under an
  object cyan), and ground contacts (orange for interior points). Files are read from the project folder or the MPQs as
  `World\Maps\<map>\<map>_<xx>_<yy>.pm4` (two digits), then with the ADT naming.
- **World > Pathing Tool** (main toolbar, right of the flight paths; `Tools/WowEditApp/PathingDlg.h`): layers on or off
  (M2 floors, WMO floors, floors under WMO liquid, portals, path graph, ground contacts, terrain cells by kind), fills
  and outlines, portal style, the destructible state, the tile under the camera with its counts and MSHD values, and the
  legend. Its Generate PM4 button is greyed (not implemented).
- Portals are outlines coloured by flag: red for a partial edge or a step down, blue for a step up, pale cyan for a
  non-collinear target. Stairs in WMOs are mostly one sloped polygon each, so their entrances are red flag-2 portals.
- **Camera tools** (View > Display > Camera Position, `WowEdit/Source/App/WowEditCameraTools.h`, `docs/DebugCommands.md`):
  `camGoto x y z yaw pitch`, `camTile 22 18`, read back from `WowEditCamera.txt`. Console: `pathingState n` (destructible
  state, −1 all), `pathingGraph 1` (MSCN path graph).
- `docs/PM4-odd-cases.md` (`Tools/PM4Research/odd_cases.py`) lists unexplained cases with `camGoto` lines.
- The **Impassable** overlay is not the PM4 rule: it is Blizzard's 8.1 editor shader, red where a face is steeper than
  50° per pixel; PM4 terrain uses 53° per 2-cell square.

Not drawn yet: the MSHD rectangle.
