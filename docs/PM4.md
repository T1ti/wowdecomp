# PM4: Blizzard's server pathing files

What PM4 files hold, how each field was established, how the data was built from the ADT, WMO and M2 data, and what
is still unknown. This is the reference for the editor's Pathing view (`WowEdit/Source/App/WowEditPathing.{h,cpp}`)
and for the reference generator (`Tools/PM4Research/pm4gen.py`).

Corpus: the `development` map's server data folder (616 `.pm4` files: 502 with chunks, 309 with object geometry, 388
with terrain), MVER 12304. Compared with the Cataclysm split ADTs of the same map (root, `_obj0`, `_tex0`), which are
**newer than the PM4s**, and with the 3.3.5 client's WMO and M2 files. No PD4 (per-WMO) files and no internal `.dat`
terrain were available.

Every "verified" line is checked by `Tools/PM4Research/verify.py` (see its README; `--quick` takes about a minute) or
can be redone with the readers in `pm4lib.py`.

Labels: **Verified** (measured on the files, figure given), **Working** (what the numbers support, not proven),
**Open** (not known).

**For agents:** start at [What is left](#what-is-left). Before testing an idea, look it up in
[Ruled out: do not retry](#ruled-out-do-not-retry); most obvious ideas have been measured and lost. When a test fails,
add one line there (what, result, flag or script); when one works, update the rule and its numbers in place. Keep
this file to current rules: no narratives of failed attempts.

## Contents

1. [Overview](#overview)
2. [Coordinates](#coordinates)
3. [Chunk order](#chunk-order)
4. [Object navmesh: MSUR, MSVT, MSVI, MSLK, MSPV, MSPI, MSCN](#object-navmesh)
5. [Terrain: MPRR](#terrain-mprr)
6. [Ground contacts: MPRL](#ground-contacts-mprl)
7. [Destructible buildings: MDBH, MDBI, MDBF, MDOS, MDSF](#destructible-buildings)
8. [MSHD](#mshd)
9. [How the data was generated](#how-the-data-was-generated): the recipe,
   [how the generator was built](#how-the-generator-was-built),
   [comparison sources](#comparison-sources-and-test-objects), [source faces](#source-faces-and-groups),
   [removed floor](#removed-floor), [merging](#merging), [cuts inside floors](#cuts-inside-floors),
   [M2 floors](#m2-floors), [reference generator and chunk diff](#reference-generator-and-chunk-diff)
10. [What is left](#what-is-left): the floor misses by kind, the work in order, [open questions](#open-questions)
11. [Ruled out: do not retry](#ruled-out-do-not-retry)
12. [Editor support](#editor-support)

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

Floats are full precision (no grid quantization). MSVT vertices are bit-for-bit the placed WMO vertices.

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
| 0x04 | f32[3] | unit normal: the polygon's **Newell normal** | Verified: 99.8% within 0.5° |
| 0x10 | f32 | plane distance through **vertex 0** (d = −n·v0) | Verified: 48315/48316 within 0.01 yd (polygons are not exactly planar) |
| 0x14 | u32 | first MSVI index | Verified (contiguous) |
| 0x18 | u32 | first MSLK index | Verified (contiguous) |
| 0x1C | f32 | the WMO's MODF `position[1]` (height); 0 for M2s; on bit 0x04 surfaces the WMO liquid's surface height | Verified: 1057/1061 bit-exact against the MODF rows of the tile and its neighbours, the other 4 are bit 0x04 |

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

**No polygon edge is shorter than 0.1 yd (3D; verified, found by the other agent on 46_52 and 60_1).** 22 of 518092
polygons have one (shortest 0.093 yd: again slightly different coordinates). The writer collapses a shorter edge to its
start vertex, shortest first, then applies the area floor (`pm4gen.finish_polygon`, `MIN_EDGE`; collapsing to the end
instead loses: 32_23 894 against 899).

### MSVT, MSVI

Polygon vertices (vec3) and u32 indices.

**Layout (verified, 309 files).** MSVI and MSLK windows are back to back in MSUR order. MSVT holds every vertex once,
in order of first use in MSVI; the writer shares vertices by position. The 3.3.5 WMOs number MOVT the same way against
MOVI (1316 of 1316 groups of `World\wmo\Azeroth\Buildings`; `verify.py` 16 / 16 on 32_23), as does the default vertex
remap of Blizzard's Warcraft III stripifier: a Blizzard tool convention.

**MSUR order (working).** A short prefix, then the main body. Within an object, MSUR follows the merge's seed order.

- **The prefix holds re-cut polygons:** all 16 prefix polygons of 32_23 have a corner off their own model's vertices
  (the body: 507 of 1882), most lie against or link to another object (the sheds and wagons against the houses). The
  cutting rule and the order inside the prefix are open.
- **The M2 section is a deque.** On 32_23 the M2 polygons run in descending MDDF order (rows 67, 65, 63, 24, then
  11 down to 1), then ascending (rows 0 to 81), then the WMOs in MODF order. The descending head holds exactly the
  polygons the cut changed (37 of 37 generated head polygons come from cut floors, the 469 body ones from uncut floors;
  `verify.py`), each object's in reverse generation order: the writer appended uncut polygons and pushed each cut piece
  onto the front. 29_18 and 29_19 put the WMOs first in the same shape (a descending head, then ascending), with the M2
  deque after them. On 29_18 the WMO head is **not** "cut by other objects": all 10 matched head/prefix polygons have a
  stage-2 cut vertex, but so do 213 body polygons (`pm4gen` marks these `cut2`).

### MSLK: links

20 bytes each: polygon adjacency.

| Off | Type | Meaning | Status |
|---|---|---|---|
| 0x00 | u8 | link flags (below) | Working |
| 0x01 | u8 | the owning polygon's edge index (edge `e` to `e+1`) | Verified: on flag-1 links both edge vertices lie on the target, 27823/27823 |
| 0x02 | u16 | 0 | Verified |
| 0x04 | u32 | connection id, dense from 0, shared by the two directions of a link; `MSCN[len(MSUR) + id]` is its portal point | Verified |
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
| +0x08 (0x0A, 0x0C) | target higher by more than about 0.5 yd (up to 1.9); the reverse link has no 8 | | +0.5 to +1.9 yd |
| 0x04 | not collinear (a gap of 0.3–1.3 yd); never with 2 | 0.29, 1.33 yd | |
| 0x10 | only between WMO surfaces, never across tiles (0x11, 0x12, 0x14, 0x1A, 0x1C) | | Open |

Corpus counts: 0x01 670,499; 0x02 451,195; 0x04 54,724; 0x0A 64,048; 0x0C 23,411; 0x11 3,954; 0x12 4,087; 0x14 393;
0x1A 836; 0x1C 188.

A linker on these rules (`pm4gen.link_candidates`), fed with the file's polygons, finds 4684 of 4698 same-tile links of
32_23 with the flags right on 4662, and proposes 5644 links the file lacks. **Which candidates become links is open**:
collinear candidates are 76% real (a level segment 0.6 yd above the higher side that hits collision marks most false
ones); flag-4 candidates are mostly false, and offset, overlap, step, edge length, nearest candidate, mutual nearest and
mesh topology do not split them. The links were not taken from the mesh adjacency.

**Order and ids (verified).** In a polygon's window the flag-1 links come first, then the others by edge index (95.7%);
connection ids are numbered in order of first use along MSLK (309/309).

### MSPV, MSPI

Portal quad vertices and u32 indices: vertical 2-yard quads on the shared part of an edge, where the crossing is not a
clean shared edge (partial edge, step, non-collinear edge). Not collision.

### MSCN: path graph points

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
| 0x09 | liquid, deep enough to swim | 99.1% over MH2O; swim depth open (below) |
| 0x29 | liquid with an object in it | M2 collision in the water (93–98% against 13–25% of 0x09). Working |
| 0x11 | ground covered by an object | the cover rule below |
| 0x19 | liquid under an object floor | mostly under objects removed from the ADT since the bake. Working; not reproduced |

**Steep rule (verified, 99.98%).** Per **2 × 2-cell square**: each ADT cell has four, one per corner, each holding the
two ADT triangles that meet at that corner. The square is steep when either triangle has normal z < 0.6018
(`pm4lib.quad_min_normal_z`). The residue is height precision at the limit and squares next to liquid or objects.

**Object cover, bit 0x10 (working; `pm4gen.object_cover`).** A cell is covered when, for some placed object (M2 or WMO
collision triangles):

1. **band**: a triangle crosses the cell's column box, from the ground at the cell centre to 2 yd above it
   (triangle–box overlap by separating axes, Akenine-Möller 2001); or
2. **inside**: an odd number of the object's triangles lie over the centre above the ground, and the first is
   up-facing. Per object.

ADT holes are always covered (3328/3328, `verify.py`). IoU: 32_23 0.975, 20_38 0.974, 60_1 0.930, 46_52 0.796 (the big
WMOs there lose 6000 cells: open).

**Liquid depth (open).** No single depth fits: 32_23's river best 1.8 yd, still 6.4% wrong on the shores; 31_22 and
23_18 1.6 and 1.45 yd.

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

**Height and existence (working).** No contact attaches to a covered leaf (0x11).

- **Interior points**: at the ground height of the cell centre, present when the polygon lies 0–1 yd under the ground.
- **Edge points**: stored at `max(plane, ground)` at the foot (60_1, clean terrain: 283/283), present within a step of
  the ground (about −1.6 to +1.5 yd). Best existence rule so far (`pm4gen.contacts`): foot on the segment, edge without
  an MSLK link, within 2.5 cells of the chosen centre, in the step band: Jaccard 0.56.
- **In liquid leaves** the contact is on the water surface (the leaf's liquid height, or MH2O).
- On near-vertical cliffs measure the gap along the ground normal (`pm4lib.adt_normal_z`).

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

`[u32 a, u32 b, u32 c, 0, 0, 0, 0, 0]`. Open. a and c are ≤ 534 and follow the object geometry's extent (r = 0.72, about
+28 yd margin); values are shared by groups of neighbouring tiles (a, c behave like the overlap of a multi-tile
rectangle with the tile, b constant over the group, e.g. (31,38)…(31,42) b = 974). No count, span, height or liquid
extent explains them.

## How the data was generated

The recipe as far as the files pin it down; the subsections give the evidence.

1. **WMO floors** (per model, then per placement, [How the generator was built](#how-the-generator-was-built)):
   1. take the collidable faces (`F_COLLISION`, or `F_RENDER` without `F_DETAIL`) and keep the walkable ones; under
      the group's own liquid also faces more than about 1.5 yd down (bit 0x04); in a file whose MOHD flags lack 0x2
      (the vanilla-era files) a walkable face with MOPY 0x40 and without 0x08 is neither floor nor cutter; a face under
      0.01 yd², or a collision-only face (no 0x20) thinner than 4 cm (2 × xy area / longest edge), is not a floor;
   2. merge them per group into convex polygons, dropping corners within 7 mm of straight ([Merging](#merging));
   3. cut each merged polygon under the WMO's own merged floors (its walkable faces 5 cm wide or more, merged as in step 2; 0.1–2 yd under their least-squares planes; a cut that
      would remove less than 0.01 yd², or a part thinner than 4 cm, is skipped; a thin strip between the 2 yd line and
      the cutter's edge goes with a removed part of 0.3 yd² or more) and merge the pieces again, the cut pieces first
      (ordered by first cutter, ties by last cutter), then the uncut polygons; drop step groups the merge makes into a single polygon ([Removed floor](#removed-floor));
      then the writer's finish on each polygon (edges under 0.1 yd collapsed, polygons under 0.01 yd² dropped), as if
      stage 1 were written to a per-WMO file and read back ([How the generator was built](#how-the-generator-was-built));
   4. per placement: fan each polygon from vertex 0, place in float32, cut 0.05–2 yd under the other objects' floors, one object at a time in placement order, removed parts thinner than 4 cm staying (the cut splits the whole polygon, each fan triangle keeps its part; a WMO cuts
      with its stage-1 polygons fanned and merged again, an M2 with its merged triangles; of two coincident floors the higher stays),
      clip to the tile, drop triangles under 0.01 yd², merge with the M2 merge (but 7 mm straight); collapse edges
      under 0.1 yd, drop polygons under 0.01 yd².

   In both WMO cuts a piece is split only along the planes the removed part has a face on ("supported sides"); in
   the stage-1 cut a part goes when its centroid lies more than 0.03 yd under the cutter, and the pieces of a polygon
   merge again after each cutter that changes them.

   A stage-1 receiver can use the trimmed outlines of cutters covered by earlier floors in their own group. The
   generator takes that partition when the cutter sides, the short diagonal of a trimmed quad and an earlier
   clearance plane define one supported convex floor cell. The cell edges survive both merges. See
   [the 4827 and 3855 trace](../Tools/PM4Research/wmo-floor-controls.md#fortress-4827-and-forge-3855).

   For an ordinary cut between floors in the same group, the generator also tests the cutter outlines after
   coverage by that group's floors. It keeps the proposed receiver only when final corner cleanup would erase
   a bend with projected area above the weld distance times the perimeter, and the repaired corner survives
   the remaining own cuts. Ordinary joins and the fallback for cleanup with fewer than three corners still apply.
   See [the 5335 partition](../Tools/PM4Research/wmo-floor-controls.md#isolating-the-5335-partition).

   For receivers still using the ordinary partition, the own cut also tests whether its first same-group
   removal only grazes a corner of the receiver. The removal must remain exposed, run along the receiver
   edge farther than it extends inward, and leave the original receiver vertices outside the strict
   clearance band. Replaying the remaining cuts can split a longer supported side before a short one.
   See [the exposed-cut trace](../Tools/PM4Research/wmo-floor-controls.md#exposed-cuts-on-hut03-2853-and-fortress-6510).

   Later same-group cutters can also graze a corner. Every removal by that cutter must remain
   exposed and pass the graze test on both the original receiver and the fragment being cut.
   The replay preserves earlier bend and first-graze partitions. Separately, a pair of downward
   collision triangles can join overlapping floor edges in the same group. Spare the overlap
   when this strip covers it within the weld allowance and the entire gap is below 0.1 yd.
   See [the Hut03 controls](../Tools/PM4Research/wmo-floor-controls.md#combined-hut03-rules).

   The own cut also keeps cells traced from its cut history (`WMO_PARTITION_CELLS`). Across groups, a side that two
   surviving remnants of an earlier cutter share is followed into the lower receiver and closed by the clearance
   lines of adjacent cutters that meet on both removals; where two adjacent roof faces meet the receiver's rim at
   the clearance line, the rim strip is split at their shared cap point. A cell set is taken only when it is the
   unique choice and the surviving floor covers each cell within the weld distance times its perimeter; its edges
   survive both merges. Within a group, a cut that leaves a sliver under 0.01 yd² on one fragment continues across
   the old split when the neighbouring fragment's removal shares a side with it. A WMO whose floors change this way
   still cuts other objects with its ordinary partition (reusing the new one loses 29_18 1114/1115). 29_18 gains 65
   (33 FARM placements), 29_19 nine, 46_52 four, no losses. See
   [the subdivision trace](../Tools/PM4Research/wmo-floor-controls.md#december-12--retaining-intermediate-collision-subdivisions).

   Placement: `world = Rz(rot[1] + 180°) · local + position`. The WMO's own doodads (MODD) are not used, in any doodad
   set.
2. **M2 floors.** The walkable collision triangles of the MDDF placements (full rotation, float32 stored coordinates)
   of at least 1 yd², as class 3 with key 0; cut under the model's own merged floors, then under the other objects'
   merged floors lowest first (cuts under 0.005 yd² or thinner than 4 cm skipped); clipped to the tile; merged (0.2 mm convexity limit);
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

### How the generator was built

A reconstruction from the evidence (2026-12-07), each step tested against the files. Scores are matched WMO polygons
(32_23 / 29_18 / 29_19 / 46_52 / 60_1; the file has 1349 / 5734 / 766 / 9189 / 1048).

**One merge, one cut, two stages.** The tool has one directed merge (convex, up to 10 corners, receivers in list order,
straight corners dropped, refusing a corner that bends inward by more than 0.2 mm, plane tolerance 1/6 yd) and one cut
(subtraction of what lies 0.1–2 yd under a cutter polygon's fit plane; other objects' cutters lowest first; cuts under
0.005 yd² skipped). They run in two stages:

1. **Per model, in model coordinates, WMOs only** (once, shared by every placement): merge the kept walkable triangles
   per group, cut the merged polygons under the WMO's own merged floors (cuts under **0.01 yd²** skipped, the PM4 polygon
   floor; M2s and stage 2 use 0.005), merge the pieces.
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
| and the own cut's crossing points within 5 cm of a floor vertex moved onto it (vanilla-era files) | **1054** | **3029** | **441** | **6811** | **1019** |

The last row is the generator now (`pm4gen.OTHERS_MIN_REMOVED_WIDTH`, `WMO_OTHERS_ORDER`, `WMO_OTHERS_CUT_POLYGONS`, `WMO_CUTTER_MIN_WIDTH`, `WMO_OTHERS_CUT_DZ`, `WMO_SOURCE_MIN_AREA`, `WMO_SOURCE_MIN_WIDTH`, `WMO_FLOOR_SKIP_RENDER40`, `WMO_CUTTER_SKIP_RENDER40`, `WMO_CUTTER_STRAIGHT`, `WMO_CUTTER_STRAIGHT_TOL`, `WMO_PARTITION_CELLS`, `OTHERS_CUTTER_SOURCE`, `FANNED_GROUPS`, `WMO_CUT_PIECES_FIRST`, `WMO_CLEARANCE_STRIP`, `STRIP_MIN_R`, `WMO_MIN_REMOVED_WIDTH`, `WELD`, `WMO_MODEL_STRAIGHT_TOL`, `WMO_FINAL_STRAIGHT_TOL`, `WMO_FAN_MIN_AREA`, `WMO_CLIP_FIRST`, `WMO_FINAL_SNAP32`, `WMO_FINAL_STRAIGHT`,
`WMO_MODEL_STRAIGHT`, `WMO_OTHERS_CUT`, `WMO_MIN_REMOVED`, `MIN_EDGE`, `WMO_SUBTRACT_FACES`,
`WMO_OTHERS_SUBTRACT_FACES`, `WMO_OWN_PLANE0`, `M2_OWN_PLANE0`, `WMO_CUT_DZ`, `WMO_REMERGE_EACH`; all but the first
few found by the other agent. The cutter-plane bound alone takes 46_52 from 6270 to 6497: the tower's roofs cross
the roofs over them, and the removed part's centroid then lay above the cutter, so the whole cut was skipped). The minimum: 0.005 gives 891 / 2211 / 330 / 6086 / 1002,
0.015 894 / 2291 / 336 / 6084 / 1002, 0.02 891 / 2291 / 336 / 6075 / 1002; no 32_23 building loses with it. The other-object cut shows where FARM and HumanTwoStory placements stand close
together (29_18: 36 of 42 placements gain).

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
([Ruled out](#ruled-out-do-not-retry), "qbsp routines"). The directed merge, the receiver's vertex 0 kept and the
fragments in plane order are the bake's own.

How Tozour's recipe maps onto WoW's data (`pm4navmesh.py`): the floor is the walkable collision faces (WMO `F_COLLISION`
or render without detail, M2 collision of 1 yd² or more; 53°); the obstacles are not wall footprints but the walkable
faces less than 2 yd overhead, subtracted in xy (an agent's height), since WoW's collision has no closed solids to test
against (the inside-solid rule is ruled out); the regions are the WMO groups, so polygons stop at portals; the merge
order is the exporter's MOVI order; the tile is the ADT, clipped with Sutherland–Hodgman. His greedy merge is
pm4gen's: rerun on its own output it joins nothing more (one pair on 29_19). His second pass, the 3→2 merge, is not
in the bake ([Ruled out](#ruled-out-do-not-retry)).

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
  references, 29_19 35, 29_18 75 (the 32 ExcavationRopes have no file polygon).
- **M2 scales were re-quantized:** the bake used scales the `_obj0` does not store (fitted factors depend on the stored
  value, e.g. 224.64 for 225). Scaled M2s need `pm4diff.py --refit-scale` (a correction of the source, not a rule).
- **The bake read the 3.3.5-era WMO files (verified on the original tiles).** The same tiles generated from the 0.6
  client's WMOs (March 2004, WMO v16; `pm4gen` reads them since `models.py` takes 4-byte MOPY) score 850 / 298 against
  932 / 351 (32_23 / 29_19); every changed model loses (HumanTwoStory 305 → 285, FARM 181 → 141, Barn 101 → 82), and only
  5 / 12 file polygons match with the 0.6 models alone against 87 / 65 with the 3.3.5 ones. The 1.12 files are
  byte-identical to 3.3.5. Between 0.6 and 1.12 the exporter changed: MOVT numbered by first use in MOVI (0.6 does not,
  3.3.5 does in every group, as MSVT), MOPY bit 0x40 added (0.6 has none), more faces per group; the triangle order of
  the HumanTwoStory bench (t436–t459) and the 0.135 mm vertex offsets below are the same in both. MVER 12304 lies
  between the 3.3.5 builds 12213 and 12340. So the generator's input is the right data: the misses are the algorithm.
- **Not baked:** the 39 FENCE_GHOSTLANDS fences and 11 WestfallBarrel01 (scale 8714) of 32_23 (no polygon, no cover),
  and the 29_18 ExcavationRopes. Not a scale limit (other models are baked at 9338–14714); reads as models with no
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
  (about −20 over its placements); ND_WinterOrc_Stables has MOHD 0 and no change. [Controls](../Tools/PM4Research/wmo-floor-controls.md#december-13--line-audit-overlapping-buildings-and-mopy-0x40).
- **Narrow and low pieces.** The barracks' ground-floor strips, peg and post tops. A clean pair on
  Westfall_HumanTwoStory (32_23 uid 1113033, `camGoto 4612.0 -362.0 287 0 -60`): two ledges at z 277.87 along the
  same wall; the file keeps t1782 + t1783 (polygon 1049, 0.33 yd wide, MOPY 0x08) and drops t541 + t707 and
  t558 + t559 (0.23 and 0.30 yd wide, MOPY 0x20); the generator keeps both.

What was tried for whole pieces and failed: [Ruled out](#ruled-out-do-not-retry).

### Merging

**The directed merge (working).** For a convex pair of adjacent triangles, each far corner's distance to the other's
plane: merged pairs have the smaller distance at most 1/6 yd (1,860 of 1,862), separate pairs exceed it (all 1,351).
The simulation:

- visits faces in **MOVI order**, per WMO group (M2s as one group);
- tries the receiving polygon's edges in cyclic order from vertex 0; earlier polygons stay available to be absorbed;
  the receiver keeps its order after the splice;
- requires every donor corner within 1/6 yd of the receiver's Newell plane through vertex 0;
- requires convexity in top view (refusing a corner bent inward by more than 0.2 mm in float32 stored xy) and at most
  10 corners; straight corners are dropped (T-junctions are not kept; MSLK's partial links cover them). **In the WMO
  merges a corner within 7 mm (xy) of the segment joining its neighbours counts as straight**, and dropping it loses
  the sliver outside (`pm4gen.WMO_MODEL_STRAIGHT_TOL`, `WMO_FINAL_STRAIGHT_TOL`; 1 mm before: see the table in [How the
  generator was built](#how-the-generator-was-built)). Westfall_Barn 32_23 uid 1113039, local (−4.124, −9.996, 1.861),
  world (4498.93, −93.19, 270.27) (`camGoto 4498.9 -93.2 295 0 -60`): the merged t26 + t136 has that corner 4.5 mm outside the line from (−0.020,
  −9.992) to (−4.815, −9.991); the file's polygon 602 has the other fan of the triangle left after dropping it, and no
  file polygon covers the 0.0116 yd² sliver. Over the corpus, WMO polygon corners 0–5 mm from straight are rare (72
  per mm against 231 per mm at 10–20 mm, rising smoothly in between), M2 corners are not (54 against 56; `verify.py`).
  The M2 merge keeps 1 mm (7 mm: 531 / 82 / 212, the two RedridgeDocksBoardwalk02 polygons lost), and so do the WMO's
  own cutters (7 mm: 975 / 387);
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
the five controls. Both losses are Tuskarr Hut01 polygons 1758 and 1759 on 46_52. [Placement counts](../Tools/PM4Research/wmo-floor-controls.md)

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
- **The 2 yd cut (working; `pm4gen.subtract_cut`).** The part of a piece inside the cutter's outline (xy), under the
  cutter's plane and less than 2 yd under its least-squares plane, is taken out when its centroid lies more than 0.1 yd
  down (0.03 in a WMO's stage-1 cut; a floor that crosses its cutter keeps what lies above it); the rest is cut along that part's bounding planes, one convex piece per
  plane; cuts under 0.005 yd² are skipped (0.01 in a WMO's stage-1 cut), and so are cuts whose removed part is
  thinner than 4 cm (2 × xy area / longest edge; WMO stage 1 and M2s, not the WMOs' stage-2 cut by other objects:
  29_19 405 against 407). Westfall_HumanTwoStory 1113033 polygon 1059 (`camGoto 4630.0 -354.0 297 0 -60`): the floor
  0.49 yd above ends 14 mm short of the floor's edge, and the file keeps that 0.025 yd² sliver; vertices within 5 mm welded. The cutter is a **merged polygon with its fit
  plane**: under the windmill's top floor (32_23 uid 1113215, polygon 42) the file's cut is one straight segment, within
  0.6–2.4 mm of the fit plane's 2 yd line on all 11 windmills (`verify.py`), not kinked at the triangle seam.
  Thresholds are flat (0.05–0.3 and 1.9–2.05 yd change nothing).
- **Cut points snap to a floor vertex (working, 2026-12-14; `SPLIT_SNAP`).** In the own (stage-1) cut, where a
  cutting plane crosses a piece's edge within 5 cm (3D) of an end that is a vertex of the model's kept floor
  triangles, the cut goes through that vertex instead (the cut line bends). Witnesses on 32_23: HumanTwoStory MSUR
  876 (both corners are collision vertices on the receiver's edge, 3.5 and 3.9 cm from where the cutter's sides
  cross it; the file's ring even takes their z, 1 mm above the edge's ends), Farm MSUR 1310 (2.1 cm). These vertices
  are 0.2–5 mm off straight, so the merges drop them as corners, but they stay vertices of the piece being cut. 0.04
  and 0.05 score the same; 0.03 / 0.06 / 0.1 give 32_23 1050 / 1054 / 1029, 29_19 437 / 432 / 419. 32_23 +9 / −1,
  29_19 +4 / −1, 29_18 +11 / −13, fewer polygons on all three (29_18 5914 → 5835). **Fitted:** on the Northrend-era
  files (MOHD 0x2) it loses 71 on 46_52 (every model, sloped hut roofs and the Fortress), so it is off there
  (`SPLIT_SNAP_ERA`), as with the 0x40 floor faces; why it differs is open.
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
  [WMO floor benchmark](../Tools/PM4Research/wmo-floor-controls.md#2026-12-10-walkability-after-fanning).
- **Other objects' cuts.** Floors under another object's floors are cut the same way, cutters **lowest first**
  (mean corner height) under an M2; under a WMO **one object at a time** in placement order, each object's cutters in
  its own order (any object order is within 3 rings; mixing the objects' cutters by height loses 38,
  [December 14](../Tools/PM4Research/wmo-floor-controls.md#december-14--the-other-objects-act-one-at-a-time-block-cut-portals-visual-review)). The other object's faces may cross the floor, so it is also split along their plane (WestfallShed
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
3. **The cut**: under the model's own merged floors, then under the other objects' merged floors, lowest first (an M2's
   triangles of 1 yd² or more merged, a WMO's stage-1 polygons fanned and merged again, placed; with its uncut merged floors the M2 scores are the same); 0.005 yd² minimum cut
   (`pm4gen.MIN_REMOVED`), no cut of a part thinner than 4 cm (`M2_MIN_REMOVED_WIDTH`).
4. Each piece clipped to the tile, vertices within 5 mm welded (2 mm gives the same M2 scores).
5. The directed merge as one group with the **0.2 mm convexity limit** (`pm4gen.STRICT_EPS`): on all 11 windmills,
   merging t210 makes a corner exactly straight in the model, bent inward 0.26–0.63 mm in float32 on the three copies
   whose file keeps t210 alone, convex or under 0.2 mm on the eight that merge it.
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
  crossing); no tested float32 formula reproduces the stored crossings bit for bit.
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

### Reference generator and chunk diff

`pm4gen.py` rebuilds a tile's chunks in memory from the ADT, the WMOs and the M2s; `pm4diff.py` compares them chunk by
chunk with the file. It writes no PM4 file. Each stage is fed the file's own upstream data so an error does not count
twice; floors are scored by exact corner rings (same count and winding, every corner within 0.006 yd). 32_23,
`python -I pm4diff.py 32_23 --refit-scale` (19 s):

| stage | reproduced | notes |
|---|---|---|
| MPRR cell types | 261212 / 262144 (99.64%) | walkable/steep 99.81%; liquid 99.68% (swim depth open); cover IoU 0.975 |
| MPRR liquid heights | 6422 / 6422 | |
| MPRR nodes from the file's cell types | identical | |
| MSCN polygon points | triangles 654 / 671; 4+ corners xy 1086 / 1229 | |
| MPRL interior contacts | 85 / 99 (2 extra) | |
| MPRL edge contacts | 738 / 1047 (249 extra) | existence open |
| MSLK same-tile links | 4684 / 4698, flags 4662 | 5644 extra candidates: existence open |
| M2 floors (references) | 530 / 551 | 29_18 214 / 232, 29_19 82 / 82 |
| WMO floors | 1054 / 1349 (1394 generated) | 29_18 3029 / 5734, 29_19 441 / 766, 46_52 6811 / 9189, 60_1 1019 / 1048 |

Benchmark: `verify.py --quick` must not regress; 46_52 is slow, run it in the background.

Layout follows the verified rules (MSVT by first use, MSVI and MSLK back to back, MSUR prefix then the deque); the
writer is not built yet.

## What is left

Scores now (exact rings): WMO floors 32_23 1054 / 1349 (78%), 29_18 3029 / 5734, 29_19 441 / 766, 46_52 6811 / 9189,
60_1 1019 / 1048; M2 floors 530 / 551, 214 / 232, 82 / 82; MPRR cell types 99.64%, nodes identical; MSLK flags 99.5%
(from the file's polygons). The PM4 writer is not built.

**Where the misses are (2026-12-14).** By model, missed recorded rings: FARM and HumanTwoStory on 29_18 / 29_19
3039 (53–60% matched; the same models alone on 32_23 match about 80%: the cut by other objects in a dense layout); on
46_52 2378, all from the object's own cut (every WMO there scores the same isolated; over 90% of its misses are cut
rings): Tuskarr huts 1086 (59–68%), Fortress 758, Forge 323. **The single cut is mostly right; several cutters on one
polygon are not** (`kcls.py` scratch: recorded rings by the number of own cutters 0.03–2.05 yd over the pre-cut
polygon under them, matched / recorded):

| Own cutters over the polygon | 32_23 + 60_1 + 29_19 | 29_18 | 46_52 (alone) |
|---|---|---|---|
| none | 1967 / 2230 (88%) | 2043 / 3464 (59%) | 4920 / 5182 (95%) |
| one | 367 / 466 (79%) | 497 / 1093 (45%) | 1081 / 1625 (67%) |
| two | 121 / 252 (48%) | 396 / 762 (52%) | 422 / 987 (43%) |
| 3–5 | 29 / 75 (39%) | 18 / 40 (45%) | 268 / 876 (31%) |
| 6 or more | 19 / 133 (14%) | 69 / 365 (19%) | 114 / 513 (22%) |

(A first count, committed with 54% for one cutter, mixed objects up: computing a neighbour's cutters runs the same
capture hooks.) Where cutters lie over the polygon, about 40% of the missed rings sit on polygons whose recorded and
generated area agree within 1% (the same floor split differently), the rest on polygons where one side has more floor.
**Near misses** (`nearmiss.py` scratch): 1119 of the 2383 missed rings on 46_52 alone, 260 of 631 on 32_23 + 29_19,
have a generated ring with the same corner count whose corners all agree but one or two, and 79–88% of those corners
slide along a ring edge. Half slide under 0.16–0.25 yd: 522 corners on 46_52 and 110 on 32_23 + 29_19 move only
6 mm–5 cm, a cut line slightly elsewhere. Their cut edges are either turned about the far corner (median 0.3–1°) or
moved parallel by 7–36 mm (median 17 mm, too far for the 7 mm straight rule); about 25 on 46_52 are clearance lines
1.96–2.05 yd under the cutter's fit plane where ours are at 2.000. The larger slides are partitions: of all the off
corners, 26–30% are a vertex of another generated ring.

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
The December 10 [floor partition and cut traces](../Tools/PM4Research/wmo-floor-controls.md#2026-12-10-floor-partition-and-cut-traces)
locate recurring errors before the other-object cut. Two placements of HUMANTWOSTORY lose the same collision
corners in the first merge. Two FARM placements lose the same wedge during their own roof cut. On 46_52, the
Fortress preserves floor at the interpolated receiver height under an authentic cutter and clears floor under
another cutter on the same source. The raw collision gap and the receiver's distance from its raw triangles each
fail to distinguish the cuts across placements. The replays leave the choice of receiver partition and the
conditions for subtracting a covered piece open.

The [Fortress receiver 3712 replay](../Tools/PM4Research/wmo-floor-controls.md#fortress-receiver-3712-before-cutter-3800)
traces four cuts on the branch that reaches cutter 3800. Trimming cross-group cutters under earlier floors almost
fully preserves both disputed floor footprints and retains the 4254 cut. Carrying a collision-derived seam through
both merges recovered MSUR 4769 in that replay. MSUR 4827 still missed, and the replay lost Forge MSUR 3855.

The [4827 and 3855 follow-up](../Tools/PM4Research/wmo-floor-controls.md#fortress-4827-and-forge-3855) finds the
short diagonal of the trimmed cutter 3799 at the 4827 edge. The generator now closes that cell with the earlier
clearance and cutter sides and uses the original cuts where no unique cell is present. The Forge retains 3855 and
the 4254 removal keeps the same projected footprint.

The [5335 partition](../Tools/PM4Research/wmo-floor-controls.md#isolating-the-5335-partition) keeps a
same-group replay when a bend lost during valid cleanup can survive the remaining own cuts. Integration
gains Fortress 5335, keeps Hut01 1470 and reproduces the four control tiles.

The [exposed-cut rule](../Tools/PM4Research/wmo-floor-controls.md#exposed-cuts-on-hut03-2853-and-fortress-6510)
recovers Hut03 2853 and Fortress 6510/7800 by preserving shallow corner overlaps on the receiver boundary.
The integrated replay keeps 5335 and 1470 and loses zero exact IDs on the five tiles.

The 2026-12-08 breakdown of never-made cut corners (`--corners`): on 32_23 165, of which 83 on an own cutter's edge, 40 on an extended edge, 31
made in xy at another height, 4 on a 2 yd line, 6 unexplained, 1 by another object; on 29_19 (houses that stand
together) 247, of which 70 unexplained and 27 on another object's face or cutter. The edges on no mesh edge of the
uncut misses (32_23 before the 7 mm rule: 85) are mostly fan diagonals of the generator's own stage-1 polygons from
their vertex 0 (43), so the stage-2 merge decides those; 18 are diagonals from another corner (another vertex 0) and
22 have one end off the generator's polygon. Whether the bake fanned the merged
polygons, or the baked WMOs had those quads split the other way, is **not settled**: the two-stage design gives the fan
a reason (stage 2 takes triangles) and it reproduces most such quads from the 3.3.5 files, but 64 uncut misses still have
an edge on no mesh edge (45 now). The 0.6 models (2004) score worse on every changed building, and 1.12 is identical to 3.3.5, so
the baked models were the 3.3.5 ones: work on the algorithm, not on guessing other model data.

**The cut by other objects (29_18 / 29_19).** On FARM and HumanTwoStory, rings that recur at the same model-space
place on most placements match 69% / 80%, placement-specific rings (shaped by a neighbour) 13% / 17%
([December 13](../Tools/PM4Research/wmo-floor-controls.md#december-13-later--the-cut-by-other-objects-on-29_18)). The removal is right: of the floor the cut
by others removes on the two tiles, 185 yd² is kept by the file against 11748 yd² removed by both. Two thirds of that
lies under a neighbour floor the file itself lacks there, but cutting with what is left of the neighbours gains at most
14 rings even with the file's own floors as the oracle ([December 14](../Tools/PM4Research/wmo-floor-controls.md#december-14-evening--the-four-farm-folds-the-cascade-with-the-original-floors)).
What differs is the partition. The file cuts by one neighbour at a time in placement order, splits the whole stage-1
polygon along a cutter's lines and leaves removals under 4 cm; neighbour cutter corners lie about 1 mm off the file's
(no plane choice is exact), which moves corners on sloped floors by centimetres, and our merge still rejoins 259 file
lines and misses 102 past our stage-1 polygon. A final polygon of the file can also join fan triangles of two stage-1
polygons whose union is not convex (29_19 Farm 1092305 msur 569, [December 14](../Tools/PM4Research/wmo-floor-controls.md#december-14--the-other-objects-act-one-at-a-time-block-cut-portals-visual-review)).
Missed rings that our floor covers but 5–15 cm off in height are non-planar rings split differently, not missing floor.

**The own cut.** Against the final output the partition along source edges is nearly right (88 of 3348 internal
source edges differ on 32_23 + 29_19, `wmo_partition_evidence.py`); the pre-cut merge cannot be scored on its own,
because a join across a triangle's edge 0 or 2 comes back as the stage-2 fan diagonal
([test set](../Tools/PM4Research/wmo-floor-controls.md#december-13-pre-cut-edge-test-set)). The split order agrees with the file at 319 of 334 cutter
corners; how far the lines run does not: 425 yd of extensions only ours, 141 yd only the file's. 43 of the 120
corners only we extend are two near-collinear cutters, where the file keeps the earlier cutter's line and our
re-merge after each cutter keeps the later one ([extensions](../Tools/PM4Research/wmo-floor-controls.md#december-13-pre-cut-edge-test-set-later--cut-line-extensions)).
This is the several-cutter loss in the table above, and with the near misses most of what is left.

**The work, in order of payoff:**

1. The near misses (about 45% of the missed rings): cut corners a few cm along an edge, cut edges turned under 1°
   or moved 7–36 mm, clearance lines at 1.96–2.05 yd. One rule here is worth a few hundred rings.
2. Several own cutters on one polygon: which cutter's line runs past a corner (near-collinear cutters first), then
   the rings missed on every FARM and HumanTwoStory placement (20 and 18; FARM loft and porch in the
   [controls](../Tools/PM4Research/wmo-floor-controls.md#december-13-later--the-always-missed-farm-and-humantwostory-rings)), and the HumanTwoStory bench
   (t452, a 0.135 mm inward bend at v369, [Cuts inside floors](#cuts-inside-floors)).
3. The partition of cut pieces (171 rings on 32_23 with cut corners on generated vertices or edges) and the uncut
   partition (59). On 60_1, the corner needed by DragonIsles_C MSUR 693 and 694 is a placed WMO vertex at
   stored (868.824585, 32511.080078, 8.536629). In group 2 the model-space merge joins MOVI 1437 to
   1434/1436/1435, then drops this vertex on a 74.952 yd edge with a 0.00001366 yd inward offset. Source polygon
   913 survives the cut intact and stage-1 ring 968 passes the long edge to the fan. Changing the final fragment
   order cannot restore that vertex. A signed turn-area cutoff of 0.001 yd² before and after the own-object cut
   also leaves both records unmatched. The unresolved question is which model-space join preserves the corner.
4. The M2 cases in [M2 floors](#m2-floors) (21 polygons on 32_23, 19 on 29_18).
5. MSUR order (the prefix and the WMO head), then the writer.
6. The rest of the open questions below.

### Open questions

1. MSHD a/b/c.
2. MSUR class bit 0x01; MPRR types 0x20/0x29 and 0x19 (not reproduced).
3. MSLK: which candidates become links; flag 4's partner choice; bit 0x10.
4. MPRL edge points: which (polygon, leaf) pairs get one (best Jaccard 0.56).
5. MSCN: the 4+ corner polygons 0.01–0.02 yd off; their z; the 10–28 yd outliers.
6. Object cover on 46_52's big WMOs (IoU 0.80).
7. The swim depth for 0x09 and the exact 1.45–1.61 yd limit for bit 0x04 floors.
8. WMO floors: the pre-cut polygons the file cut (the trims along walls are the cut; the bench's t452 refusal); the
   footbridge panel; MOPY 0x40 and narrow-piece exceptions to the removal rules; the other-diagonal quads.
9. M2 floors: the order of other objects' cutters (WestfallShed 1113214), the 29_18 plank and boardwalks, the float32
   crossings (M2s have no stage 1: no per-model file, [How the generator was built](#how-the-generator-was-built)).
10. MSUR order: the prefix rule and order, and the WMO head on 29_18/29_19.
11. Why the bake's M2 scales differ from the `_obj0`'s, and why the fences, giant barrels and ExcavationRopes were not
    baked.

## Ruled out: do not retry

Each line was measured and lost against the rule now in place. Scores are matched polygons (32_23 unless noted; M2
scores 32_23 / 29_18 / 29_19). Where a flag is named, it is a `pm4gen` flag left at its default so the test can be
rerun; restore every flag to its default before the next run. A result measured on an older pipeline can flip after a
big change (the WMO minimum cut lost at 712 / 716 before the two stages and now gains 16): after such a change, rerun
the cheap lines that touch it.

**Terrain (MPRR)**
- Steep test per cell (a triangle crossing the cell's interior) instead of per 2 × 2 square: 0.6% of cells wrong.
  Vertex normals (MCNR or smoothed) per vertex or interpolated: 3× more false steep cells. A 2 × 2 or 3 × 3 opening of the
  walkable cells: explains 15% of the extras. Threshold 0.6 instead of 0.6018: 570 squares wrong.
- Cover: a cell-centre test inside the triangles' xy projection (IoU 0.74); the column box with no height limit (2337
  extra cells); bands of 1.75 or 2.25 yd, a lower bound of ±0.25 yd; WMO cover from the PM4 polygons instead of the
  collision (worse on all 12 test objects); parity alone without the first-face condition (46_52 0.74).
- Swim depth: ground minimum, maximum or mean over the cell or its 2 × 2 square, the nearest ADT vertex, sample-point
  offsets: at most 95.5% on 32_23.

**Contacts (MPRL)**
- Position: the nearest point of the polygon (clamped to the edges) 95.3%; the area centroid instead of the MSCN point
  (9 of 2121 cells wrong); the first or last outward edge 91–93%.
- Existence: distance from the polygon or from its unlinked edges to the leaf (Jaccard 0.37).

**Links (MSLK existence)** — none of these splits real from false candidates: offset (best F1 0.18), overlap, height
step, edge length, edge angle, polygon areas, being the nearest candidate on the edge, being each other's nearest, an
exact or collinear link on the same edge, walkable collision under the gap, mesh topology (shared triangle edges, chains
through walkable or any triangles), triangles dropped by the 1 yd² filter (explains part of the M2 flag-4 links only).

**MSCN points**
- 4+ corners: the outline's area centroid (float64, float32 shoelace or fan sums), the vertex mean, untrimmed source
  triangles; weights by xy area (46_52 1404 against 1541), the outline's fan with 3D areas (1444); a float32 sum (no
  change). z: the plane at the centroid 72%, the vertex mean 52–78%, the 3D area centroid 80% (best: the fan weighted by
  xy area, 81–83%).

**MSHD** — MSUR/MSLK/MSVT/leaf counts, geometry or MPRL spans, ADT height range, MH2O extents, terrain regions, MODF
objects: all |r| < 0.3. b is not a region id (the same value on tiles far apart).

**Source faces** — render + detail faces (0x24, 0x25, 0x64, 0x65): 8400 extra polygons, 195 matches lost. The BSP face
list (MOBR) adds nothing. The WMO's doodads (MODD) and the terrain cut nothing.

**Removed floor**
- Reapplying the lone-polygon step-group removal to the final, clipped WMO polygons takes 46_52 from 6703/9795
  matched/emitted to 6691/9769 (12 exact rings lost). On 60_1 all three removed predictions are recorded rings
  (678, 686 and 1047). Exempting polygons within the existing 0.5 yd step gap of a tile edge preserves those
  three and removes 12 predictions on 46_52 without losing a match. It still loses five records on 29_18 and
  two on 29_19, including interior farm polygon 520.
  The existing pre-cut step-group pass remains the tested default.
- Rule 1 against any geometry (a headroom limit): kept floor under leaning walls has 0.01–0.5 yd of room. 1.8 or 2.2 yd
  instead of 2: worse.
- The inside-solid test (rule 2), dropping whole triangles or cutting along the crossing walls, on WMOs or across
  objects: 692, 664–679 (716 at the time); WestfallShed 1113214's roof runs through a wall and is kept.
- Step groups: a step of 1.65 yd (the battlement tops join the walkway), a gap of 1.0 or 0.25 yd, a slanted wall-test
  segment between the two lifted points (blocked by every stair riser), no wall test.
- Whole pieces: reachability from the ground or through the link graph (86% of the unreachable area is kept), piece or
  group size, island size, perimeter, face flags and material, slope, WMO group flags (no 0x80), MOHD/MOGI boxes, the
  BSP leaves, an agent footprint (radius 0.3–1.25 yd) or clearance radius, render-only faces as cover, a coincident
  down-facing face, "no point with 1.5 yd of room" (43 of 86 dropped pieces, 4 kept ones wrong).
- MOPY 0x40 as a rule on every file: dropping 0x60 faces as floors loses 710 on 46_52, pure-0x40 polygons 646 (the
  working rule is per file era, [Removed floor](#removed-floor)); a higher walkable limit instead (0.621 / 0.63): +15 / −21,
  +28 / −21 on 29_19 + 32_23, and recorded triangles reach normal z 0.6018.

**Merge**
- HumanTwoStory bench, 2026-12-09. Refusing a dropped inward corner when downward collision faces back both boundary
  edges and share a third vertex gives all three inferred pre-cut rings (baseline zero). MOVI faces 775 and 1205
  meet behind v369. With first-cutter order, 32_23 goes from 1008/1438 matched/emitted to 1010/1439 (+6/−4);
  29_19 goes from 414/823 to 406/816 (+1/−9). Both Westfall houses lose the ring near local (14.797, 13.205,
  −0.029), MSUR 1064 and 1267. Bench polygons 879 and 880 still miss after the re-merge.
- Refusing a final merge that flattens a tile-border height bend exceeding 0.006 yd across two different stage-1
  polygons gives 1019/1115 matched/emitted on 60_1 (+5/−2). DragonIsles_C polygons 798 and 799 come back as the
  separate inputs at a 0.123 yd bend. Polygon 445 disappears. On 46_52 the fortress goes from 3480/4511 to
  3478/4525 (+9/−11), the round building from 117/141 to 115/143 (+0/−2). At 0.001 yd the fortress loses 16 and
  gains 10. The border bend and distinct source rings alone do not decide whether the file kept the join.
- Global orders (longest shared edge first, largest area first), breadth- or depth-first growth, lowest triangle index
  first, distance to the seed's plane or vertical distance, normal-angle limits (5–45°), ear clipping, Hertel–Mehlhorn.
- Plane tolerance other than 1/6 yd: 0.05–0.2 yd on the walls; 0.1 / 0.25 now 712 / 683.
- Convexity: a sine tolerance of 0.001 (the first simulation's), sign only (M2 505), refusing every straight corner
  (`straight='reject'`: +3 on 29_18, −2 on 32_23); the 0.2 mm limit is right on all 11 windmills.
- Stage 1 (the WMO merge) in float32 world coordinates: 46_52 −32.
- Splitting merged polygons at a reflex corner: +2–4 of 3551, losses beyond. Schroeder decimation, Delaunay flipping
  (for the missing vertices).
- qbsp routines in place of pm4gen's (`pm4qbsp.install`, 2026-12-13; WMO 32_23 / 29_19 / 60_1, M2 32_23; the
  generator then 1046 / 431 / 1019, M2 530). Vertex 0 after the shared edge, as `TryMergeWinding` builds the joined
  winding: 777 / 290 / 988 (533 matches keep vertex 0, against 1044 now). Quake 1's `MergeFaceToList` and Quake 2's
  `MergeNodeFaces` as the list structure, either face as the receiver: 643–725 / 230–272 / 958–970, M2 478–502. The
  far-point convexity metric (the donor corner's distance from the line of the receiver's edge), in pm4gen's
  structure and against the same reimplementation with pm4gen's corner metric (1030 / 417 / 1019): as the refusal test
  1030 / 416 / 1019 (no change), as the straightness test 1015 / 397 / 1019; with one `CONTINUOUS_EPSILON` for both,
  0.2 mm 971 / 380, 1 mm 965 / 380, 5 mm 923 / 381.

- Tozour's 3→2 merge (`pm4navmesh.install(passes=('t32',))`: three convex polygons A–B–C re-cut into two along a
  diagonal of their union, no new vertices; WMO 32_23 / 29_19, M2 32_23). After the per-placement merge 781 / 333
  (1257 polygons emitted against the file's 1349), after the stage-1 merge 810 / 315, before the cut 816 / 308, on the
  own cutters 914 / 357, on the M2 merge M2 486 (all stages 706); the diagonal choice (first, shortest, most balanced)
  changes 3 at most. Tozour's restarting merge loop (`passes=('repeat',)`, the merged polygons merged again until
  nothing joins): no change on any stage, one join on 29_19 that loses a ring.

**Cuts**
- The 2 yd clearance under a sloped own cutter measured other than vertically (32_23, 29_19, 60_1: 414 ends of
  recorded edges 1.7–2.3 yd under cutters with normal z under 0.97): vertical 2 yd 38% within 3 mm; 2 yd along the
  cutter normal (2/nz vertically), 2·nz², 2·nz none; 2 yd along the floor's normal 8%. The Forge 3813 fit
  ([controls](../Tools/PM4Research/wmo-floor-controls.md#forge-msur-3813-open)) does not generalise.
- A WMO's own cutters as its own stage-1 floors (what is left of them after their cut, iterated 1 or 3 times, scratch
  plug-in on `_wmo_cut_floors`): 32_23 1024 / 1028, 29_19 428 (+10 / −28 and +9 / −12; FARM placements trade the same
  three rings).
- The stage-1 finish before the neighbours take the stage-1 polygons as cutters (not only before the fan): 29_19 431.
  Stage-1 vertices rounded to float32 in model space: no change.
- qbsp's cut routines (`pm4qbsp.install`, as above). `ClipWindingEpsilon` (crossings from each edge's start, axis
  planes snapped) gives the same polygons as `_split` at the same 1e-5 yd epsilon. A larger `ON_EPSILON` in place of
  the 4 cm and 0.01 yd² skips: 0.01 yd 1025 / 421, 0.02 yd 1028 / 421, 0.04 yd 1015 / 417 (with the skips: 0.001 yd
  1043 / 430, 0.005 yd 1033 / 425, 0.01 yd 1029 / 423). The crossing computed in float32: 1042 / 391, and 1649 instead of
  1656 of 2013 M2 cut corners bit for bit. `SubtractBrush`'s head-inserted fragment list (the outside parts of one
  subtraction in reverse plane order): 1045 / 429, M2 529 with 512 instead of 528 matches keeping vertex 0.
- Walking the supported planes in boundary order of the removed polygon, starting at its vertex 0, regresses on
  all five controls. On 46_52 it gains 73 MSUR rings, loses 309 and emits 9835 polygons (9795 in cutter order).
  On 60_1 it gains five and loses eight at 1109 emitted. On 29_18 it gains 21, loses 174 and emits 6278
  (6237 in cutter order). The intersection's geometry can be correct while this traversal changes its partition.
- A wall backing an upper floor edge fails to distinguish legitimate from excessive cuts. In 46_52 Forge, source 186 /
  cutter 114 removes 5.076 yd² with recorded floor 4143 under the probes. Five of ten sampled columns cross a wall
  (MOVI 802). Source 744 / cutter 334 removes 10.240 yd² with zero of five columns crossing a wall and a step at all
  five. Omitting the latter loses record 4010 (742 → 741 matches, both 1098 emitted). Omitting the former changes
  zero exact matches or emissions. In the fortress, the same lower source 3712 has recorded floor at all removed-area
  probes under cutter 3800 and at none under 4254. Both upper boundaries have zero wall hits, respectively 0/20 and
  0/5 columns. Their mean gaps are 1.558 yd and 0.24–0.34 yd. Other fortress cuts with mean gaps above 1 yd
  include 431 removals whose probes are all clear. Coverage was sampled within 0.04 yd in height on the clipped
  lower surface. The Forge and fortress omission counts here precede the identical-ring exclusion.
- Rounding the tile-clip output to float32 before the final weld and merge gives 46_52 +3/−2 rings and two more
  predictions, 29_18 +1/−1 and five more, 29_19 +0/−0 and two more, 60_1 no change. Measured after correcting the
  border planes, before excluding identical cutters.
- An M2 cutting WMO floors with its finished floors (cut by the other objects, clipped) instead of its merged
  triangles (`M2_CUTTER_SOURCE = 'final'`): no ring or emission changes on the five controls (2026-12-13; on 29_19
  2 of 7 M2 cutters change shape).
- Measuring the stage-1 cut and clearance strip by 3D area and longest 3D edge loses three rings on 46_52 and adds
  nine predictions. Measuring the strip perpendicular to the clearance plane adds 11 predictions there and one on
  60_1, with no exact rings gained on either tile.
- Cutters: the floor's own triangles (the cut line kinks at the triangle seam); a polygon's Newell plane through a
  corner (5–23 mm off) or through the corner mean (5 mm) instead of the least-squares plane; walls as cutters (484);
  cutting along every crossing wall (425, 809 generated); cutting under every qualifying overhead triangle (+3, −9).
- Inside tests on the cut pieces: parity 424–449, eight level rays 393–427.
- Thresholds: lower bound 0.05–0.3 yd, clearance 1.9–2.05 yd (flat); other-object clearance 1.9–2.02 yd (no change).
- Splitting by every cutter plane and undoing the splits where both sides stay (the old `polygon_cut`): T-junctions the
  merge cannot join. Splitting only along the removed part's faces on M2 cuts (`SUBTRACT_FACES`): 528 / 214 / 82
  (on WMO cuts it is now the rule; it lost at 703 before the two stages). T-junction vertices before the merge
  (`TJUNCTIONS`): 716.
- The split's snap distance (`CUT_EPS` 0.001–0.01 instead of 1e-5): 917–923, 29_19 336–349 (flat).
- Welding at 7 mm instead of 5: the same on 32_23, 29_19, 29_18 (5 mm lost before the 7 mm straight rule).
- Float32 crossings: ten float32 formulas for the cut crossing reproduce at most 1 of 26 stored crossings bit for bit;
  computing the crossing in model space then placing it: 2 of 26.

**M2 floors**
- Yaw-only rotation, the six other rotation orders and signs (6–129 of 310 corners on the faces, against 249).
- Polygon-area (1.25 yd²) or piece-area filters instead of the 1 yd² triangle filter; a width limit for the boardwalk
  slivers (45 corpus polygons are under 3 cm).
- Cutters under 1 yd² (the wagon's 0.6 yd² axle tops would cut its bed); cutters from all walkable triangles with small
  merged cutters dropped (`CUTTER_MIN_TRI`, `CUTTER_MIN_POLY`): 524 / 213 / 82.
- Other objects' walkable triangles as cutters (527 / 209); their cut floors (528 / 212); the file's own polygons as
  cutters (529 / 210 / 82: no better); cutters in list order (527 / 213) or highest first (527 / 212); each cutter's
  height plane before its edges (524 / 211); triangle cutters of any size (0 of 6 on 1113214); any simple order (highest
  or lowest corner, area, corner count, list) putting 993 before 1049 on 1113214 (at most 2 of 6).
- No 0.005 yd² minimum cut (527 / 211; 0.002: 530 / 212; 0.01: 32_23 loses 11); the minimum on the own cutters only.
- WMO cutters rounded to float32 (528).
- M2s in MDDF or reverse order, each cut by the finished floors of those done (524–530 / 211–213).
- Merging the M2 floors before the cut (`M2_CUT_POLYGONS`): 530 / 217 / 82 but vertex 0 lost on 11 windmill polygons.
  Cutting merged polygons without merging again: 509. Fanning the merged M2 floors (`M2_FAN_REMERGE`): 527 / 201.
- The tile clip after the merge, or a clip whose output starts at the border crossing (IronStump04 merges wrongly).
- A terrain cut (M2 floors under the ground are all in the file); reachability (the file keeps unreachable floors); an
  animation frame instead of the bind pose.

**WMO floor pipeline** (WMO scores 32_23, at the time / now)
- The cascade: WMOs cutting with their finished floors, a top-to-bottom bake (`OTHERS_CASCADE_FINAL`): −9 on 29_18 +
  29_19; uncut floors split and finished ones decide ('decide', `OTHERS_CASCADE_SPLIT`): −8 / −5; the oracle with the
  file's own floors only +14. The stage-2 width limit above 4 cm: 0.06 / 0.08 / 0.12 −3 / −13 / −36.
- The block cut, other objects' cutters in the model-space stage 1 (`WMO_BLOCK_CUT`): 2964 / 2940 on 29_18 against
  3023; everything highest first 2850. Portals (MOPT) as cut lines: none near the marked cases. Own clearance
  2.002 / 2.003 / 2.005 yd: +4 / −3 / −29 (32_23 + 29_19).
- Pre-cut corner limit below 10 (`WMO_PRECUT_MAX_CORNERS`), another edge walk (`WMO_PRECUT_EDGE_ORDER`), receivers in
  BSP order (`WMO_PRECUT_ORDER` 'mobr' / 'mobn'): all worse on the pre-cut edge score (767–1322 errors against 758);
  fan triangles of the pre-cut polygons cut (`WMO_FAN_CUT_TRIS`) re-checked: 874.
- Re-merge between cutters off (`WMO_REMERGE_EACH=False`, re-checked): 1035; only the pieces the cutter made
  (`WMO_REMERGE_SCOPE='new'`): 1043. Cut-line extension mismatches split into near-collinear lines of two cutters (43
  of 120) and cut-out outlines that differ at the corner
  ([extensions](../Tools/PM4Research/wmo-floor-controls.md#december-13-pre-cut-edge-test-set-later--cut-line-extensions)).
- Own cut along every cutter plane (`WMO_SUBTRACT_FACES=False`): 1030 / 1046; own cutters unmerged
  (`WMO_OWN_CUTTER_TRIS`): 975; the model-space merges' `PLANE_TOL` 0.05 / 0.1 / 0.25 yd: 886 / 940 / 925 (1/6 yd
  sharp); the own-cutter merge alone tighter (`WMO_CUTTER_PLANE_TOL` 0.1 / 0.05 / 0.02): 1040 / 1034 / 1019.
- The cut stage-1 pieces passed whole (`WMO_OTHERS_CUT_POLYGONS='pieces'`, 29_18 2978 / 2990) or fanned from their own
  vertex 0 (`True`, 2964); fan triangles split by every line of the pieces at once 2773.
- T-junction vertices on the stage-2 merge input (`WMO_FINAL_TJUNCTIONS`): cut corners only 29_18 2929 / 2935,
  every vertex 2760. WMO doodads as cutters: the file's floor continues under 151 of 188 barrels.
- Small corner shifts, other mechanisms (2026-12-14, 32_23 / 29_19 against 1046 / 438): the cut corner snapped after
  the cut to a floor vertex within 3 / 5 / 9 cm (`WMO_CUT_SNAP`) 1046 / 1046 / 1034, 438 / 440 / 433; straight corners
  kept before the cut (`WMO_PRECUT_STRAIGHT='keep'`) 1040 / 437, in both stage-1 merges (`WMO_MODEL_STRAIGHT='keep'`)
  the same, and with the collapse keeping the end vertex 1027 / 432; the stage-1 straight limit 3 / 1 mm 1024 / 1020,
  416 / 416. The split snap onto any piece vertex (not only model floor vertices) 1023 / 430; as a fraction of the
  edge (3 / 5 / 8%) 1035 / 1015 / 966; model vertices within 2 / 4 / 6 cm of the plane counted as on it (qbsp's
  `ON_EPSILON`, `SPLIT_ON_EPS`) 1050 / 1048 / 1028, 440 / 438 / 400. Cut edges as the cutter's sides extruded along
  its normal instead of vertically: fits 2 of 433 shifted edges on 46_52.
- The object's other stage-1 corners inserted into each stage-1 polygon's edges (T-junctions) before the stage-2 fan
  (`WMO_STAGE1_TJ`; witness 32_23 HumanTwoStory MSUR 1041 / 1048, whose diagonal ends at a neighbour polygon's corner
  on the shared edge): all corners within 5 mm 32_23 973, 29_19 389 (1046 / 438); per group the same; only corners
  the cut made 981 / 403; only collision vertices 1038 / 424, and exactly on the edge (0.1 or 1 mm) 1048 / 438 /
  29_18 3027 / 60_1 1018 / 46_52 6806: net 0.
- Own-cut pieces fanned from vertex 0 before each next cutter (`WMO_FAN_EACH`): 998 / 1037, 29_19 414 / 424. The
  width rule on render faces too (`WMO_SOURCE_MIN_WIDTH_FACES='all'`): the Fortress keeps render faces down to 1.5 cm
  (−2). Either source filter on the own cutters too (`WMO_CUTTER_SOURCE_FILTER`): no change.
- Stage-2 cut by other objects (29_19 / 29_18, 2026-12-13): a removed part kept by the 0.1 yd test still splitting the
  piece (`OTHERS_SPLIT_KEPT`) +1 / —; stage 2 not undoing the cut (`WMO_OTHERS_PROTECT` 'pieces' / 'source' / 'edges')
  −13 / −7 / −6; neighbour cutters as triangles (`OTHERS_CUTTER_TRIS` 'refan' / 'stage1') −9 / −7; the neighbour's
  stage-2 floors (`OTHERS_CUTTER_SOURCE='stage2'`, rerun) −3 / −3; neighbour cutters first cut under every other object
  (`OTHERS_CUTTER_CASCADE`) −3 / +12 (+43 / −31, 97 more polygons).
- Cutting the triangles instead of the merged polygons: 716 against 737.
- Cutters from the kept triangles only: 692 against 716. Other objects' triangles as cutters in stage 1 (model
  coordinates): no change (the other-object cut belongs to stage 2).
- The stage-1 minimum cut at another value: none 876, 0.005 891, 0.015 894 but 46_52 6084 (6104), 0.02 891.
- Own cutters only from the triangles rule 3 keeps (`WMO_CUTTERS_KEPT`): 873 (876 then). Only the own floors the file
  keeps as cutters (an oracle through `WMO_OWN_CUTTER_FILTER`): 865, 29_19 331: dropped floors do cut.
- Rule 3 left out (`WMO_RULES=('cut',)`): 877 / 326 / 1001 with 15 more polygons (876 / 326 / 1001 then); it decides
  little once the cut runs, but the barracks battlements need it.
- Small merged polygons out of the own cutters (`WMO_CUTTER_MIN_POLY` 0.3–2 yd²): 731–671 (737).
- Walkable MOPY 0x40 faces out of the cutters (`WMO_CUTTER_SKIP_FLAGS`): footbridges +3 each but 46_52 −105; out of the
  floors (`WMO_FLOOR_SKIP_FLAGS`): 736. A steeper slope for cutters (`WMO_CUTTER_MIN_NZ` 0.63–0.7): 743 but 46_52
  5549–5416.
- The own cutters by height (735; 29_18 −200), highest first (724), smallest first (722), reversed (720)
  (`WMO_OWN_ORDER`): list order 737.
- The fan pass before the cut (`WMO_FAN_REMERGE`: 850), in both places (820), two or three passes (821–814), on the cut
  pieces before the last merge (852), on the cutters (`WMO_FAN_CUTTERS`: 845): after the last merge 860.
- Fan triangle orders (`WMO_FAN_ORDER`): by first MOVI triangle 848, fans reversed 764, polygons reversed 710, all
  reversed 687; lone triangles kept out (`WMO_FAN_SKIP_TRIANGLES`): 806.
- NvTriStrip (Warcraft III `Stripifyae.exe`) rules: its seed choice as receiver order (`WMO_PRECUT_ORDER` 'nvseed',
  'open_first', 'open_last': 931 / 816 / 851); stage-1 polygons as strips instead of fans (`WMO_TRIANGULATION`:
  701 / 869); collision-only faces first ('coll_first', 'coll_cyclic': 931 / 913); its first-two-faces edge table and
  duplicate filter change nothing here. Render and collision floors share exact edges under all 30 mixed misses of
  32_23 (932 then).
- Inward-bend limit of the stage-1 merges (`WMO_PRECUT_EPS`, `WMO_REMERGE_EPS`; 0.2 mm now): before the cut 0 / 0.01 /
  0.05 / 0.1 / 0.14 mm give 32_23 923 / 928 / 929 / 932 / 926, 29_19 332 / 346 / 346 / 349 / 351 (29_18 2252 at
  0); after the cut 0 / 0.1 / 0.5 / 1 mm: 911 (with 0 before), 932, 932 / 352
  but 29_18 2429 / 2406. Refused one at a time on HumanTwoStory, the
  gaining merges bend 0.002–0.136 mm and the losing ones 0.000–0.157 mm (a one-off scan).
- Material rules in the WMO merges (`WMO_MAT_SPLIT`, `WMO_MAT_DONOR`): render and collision-only faces apart before the
  cut 928 / 29_19 351, also after it 926 / 350, also in stage 2 893 / 324; per material 916 / 351; each 0xFF face alone
  913 / 343; render-seeded polygons not absorbing 0xFF faces 911 / 346 (with 'coll_first' 931 / 340); the reverse is a
  no-op (render faces always come first in MOVI).
- The stage-1 straight test measured otherwise (`STRAIGHT_MODE` with `WMO_MODEL_STRAIGHT_TOL`, against 7 mm in xy: 971
  then): 3D distance 5 / 7 mm 936 / 947; sine of the turn 0.005–0.06 942 / 963 / 939 / 897; distance over the span
  0.002–0.015 966 / 942 / 882; the cross product 0.005–0.04 yd² 932–965. xy distances 3–20 mm: 942, 968, 969, 971,
  969, 967, 967 (29_19 356–387). One tolerance for every merge (`STRAIGHT_TOL` 5–10 mm): M2 29_18 212–210.
- Stage-2 input minimum area (`WMO_FAN_MIN_AREA`) 0.005 / 0.015 / 0.02: 977 / 980 / 976, 29_19 393 / 395 / 395 (0.01: 978
  / 398). A merge mode keeping straight corners until the end and testing only the splice corners
  (`WMO_PRECUT_STRAIGHT='keep'`, 0 / 0.01 / 0.2 mm): 919 / 924 / 928 (932 then); it reproduces the bench too.
- Stage 1 in placed float32 coordinates for the bench: v369's bend becomes +0.45 mm on 1113033 and −0.04 mm on 1106934,
  but the file treats both placements alike.
- The stage-2 tests on the placed vertices before the float32 rounding (`WMO_FINAL_TEST_FRAME='raw'`) or no rounding
  (`WMO_FINAL_SNAP32=False`): 967 / 397, 967 / 396 (978 then), though it fixes Westfall_Stable 1103922 polygons 874/875
  (`camGoto 4614.5 -268.7 304 0 -60`), where rounding turns a 0.69 mm inward bend into 0.13 mm.
- Stage-1 cut pieces under 0.01 yd² dropped before the re-merge (`WMO_PIECE_MIN_AREA`): no change; M2 cut pieces under
  0.01 yd² dropped before the merge (`M2_PIECE_MIN_AREA`): M2 528 / 82 / 209. Plane tolerance 0.15 / 0.18 yd: 919 / 939.
- Rechecked with the 7 mm rule (978 / 398 then): 'nvseed' 976 / 398, 'coll_first' 967 / 366, no re-merge per cutter
  976 / 398, protect-cuts 954 / 383, vertex-0 anchoring and `MERGE_KEEP_V0` no change, strict cutters 976 / 396,
  stage 2 across groups 977 / 391, `WMO_CUT_DZ` 0.06 976 / 398, `WMO_MIN_REMOVED` 0.015 977 / 404, edge collapse to
  the end vertex 971 / 395, fan order by MOVI no change.
- The removed-part width limit at other values (stage 1, 980 / 399 without it): 0.01 / 0.02 / 0.03 / 0.05 / 0.06 / 0.08 /
  0.1 / 0.15 yd give 980 / 982 / 982 / 984 / 982 / 977 / 979 / 967, 29_19 399 / 401 / 407 / 407 / 407 / 408 / 408 / 404;
  it does not replace the 0.01 yd² minimum (both needed: 0.05 alone 980). In the WMOs' stage-2 cut by other objects
  (`OTHERS_MIN_REMOVED_WIDTH` 0.02 / 0.04): 980 / 984, 29_19 399 / 405.
- Wider welds and plane snaps after the 7 mm rule: `WELD` 0.01 / 0.015 / 0.025 974 / 966 / 963; `CUT_EPS` 0.005 / 0.015
  979 / 975 (29_19 393 / 399). The inward-bend limit of the WMO stage-2 merge (`WMO_FINAL_EPS`) 0.1 / 0.3 / 0.5 mm: 981 /
  981 / 975, 29_19 399 / 400 / 396; of stage 1 again 0.3 / 0.5 / 1 mm: 980 / 982 / 974, 397 each (980 / 399 then).
- The 0.6 client's WMOs as input (`PM4_WMO_ROOT`): 850 / 298 (see [Comparison sources](#comparison-sources-and-test-objects)).
- Receiver orders for the stage-1 merge (`WMO_PRECUT_ORDER`): reverse 676, lowest corner first 811, mean height 740,
  highest corner 760 (MOVI 922), although reverse and lowest first reproduce the HumanTwoStory bench polygons.
- Cut pieces merging only with pieces of their own source (`WMO_PROTECT_CUTS`, the other agent's "protect-cuts"): 899,
  29_19 335, 46_52 6255 (no change).
- The stage-1 lower bound at another value (`WMO_CUT_DZ`, with the cutter-plane bound): 0 (each floor cuts itself) 494,
  0.01 799 / 46_52 6126, 0.06 928 / 6470, 0.1 922 / 6420 (0.03: 930 / 6497). Cutters at their Newell plane through
  vertex 0 (`WMO_CUT_PLANE='newell0'`): 920, with the 0.03 bound 853. Vertex-0 anchoring of merged pieces
  (`WMO_ANCHOR_V0`): no change.
- WMO faces as n-gons, fan triangles cut then merged once (`WMO_FAN_CUT_TRIS`): 836 (802 with the fan after); the merge
  never dropping vertex 0 (`MERGE_KEEP_V0`): 847; stage 2 across groups (`WMO_FINAL_GROUPS=False`): 856; the own cutters
  with the strict merge (`WMO_CUTTER_STRAIGHT`): 874 (876).
- Near-miss tests (2026-12-07, 984 / 407 then): the stage-1 clearance (`WMO_CLEARANCE`) 1.98 / 2.02 / 2.04 / 2.06 / 2.1:
  975 / 977 / 979 / 979 / 957, 29_19 392 / 388 / 389 / 389 / 385. Split-off parts thinner than 0.01–0.1 dropped with
  the removed part (`WMO_MIN_REST_WIDTH`): 984–981, 29_19 407. The 2 yd plane as a test only, never a split
  (`WMO_SPLIT_CLEARANCE=False`): 968 / 391 (+6, −22). Refusing a WMO merge whose dropped straight corner is folded in
  height (`FOLD_TOL` 1 / 3 / 6 / 10 / 20 mm): 901 / 921 / 930 / 928 / 942, 29_19 344–389 (folds merge across almost
  everywhere). The thin-strip rule (`WMO_CLEARANCE_STRIP` 0.1): 46_52 6602, also for any cut (`STRIP_ANY`) 6603; with
  the smallest width (`STRIP_WIDTH='calipers'`) 0.07 / 0.075: 32_23 984 / 990, 46_52 6610 / 6599; on the cutter's own
  plane too (`STRIP_PLANES='heights'`) no change, on its edges ('all') 962 / 390; in the stage-2 cut by other objects
  (`OTHERS_CLEARANCE_STRIP`) no change; only where the strip is at most 0.25 / 0.5 × the removed part's area
  (`STRIP_MAX_RATIO`): 46_52 6610 (`STRIP_MIN_R` 0.3: 6611). Headroom under the first face above (32_23 walkable WMO floor sampled):
  kept 17–90% in each 0.1 yd band from 0 to 2 yd under downward faces, so no headroom limit separates kept from
  removed floor.

- Stage-2 and order tests (2026-12-08, 990 / 409 / 2667 / 6611 then): the stage-2 merge refusing a join that makes a
  corner straight in xy (`WMO_FINAL_REFUSE_STRAIGHT` 0.1 / 0.3 / 1 / 3 / 7.1 mm): 989 / 989 / 985 / 980 / 980, 29_19
  380–367 (tile-border corners exempt: 399–395), although such joins are 16% of the wrong joins against 2% of the
  right ones. The stage-2 plane tolerance (`WMO_FINAL_PLANE_TOL`) 0.05 / 0.1 / 0.13 / 0.2 / 0.25 yd: 808 / 883 / 931 /
  949 / 889, 29_19 367–402. Stage 2 taking the fans of cut stage-1 polygons first (`WMO_FAN_CUT_FIRST`): 1000 / 402;
  last: 965 / 409. The cut pieces of the stage-1 re-merge (`WMO_CUT_PIECES_FIRST`) last: 961 / 409; first in cut
  order (True) 1000 / 410 / 2712 / 6668 / 1008; reversed 'rev' 1017 / 398; sources reversed 'revsrc' 1018 / 399;
  pieces reversed within a source 'srcrev' 999 / 409; by the last cutter 'wasc' 1006 / 410 / 2712 / 6674 / 1009,
  'wdesc' 1005 / 409; by the first cutter descending 'w1desc' 999 / 396; all pieces by area ascending / descending
  850 / 965, by corner count 979. M2 cut pieces (`M2_CUT_PIECES_FIRST`) first: M2 530 / 82 / 211; last 530 / 82 / 216
  (a +2 lead on 29_18, opposite to the WMO rule, not adopted); first reversed 525 / 213; last reversed 525 / 82 / 218.
- After the cut-first rule (1008 / 410 / 2712): the stage-2 merge refusing a join that drops a straight corner another
  polygon still uses (`WMO_FINAL_REFUSE_TJ`): 1003 / 404; stage 2 taking the pieces cut by other objects first
  (`WMO_FINAL_CUT_FIRST`): 1008 / 407, 29_18 2705. Rechecked, no change or worse: no re-merge per cutter 1006 / 410,
  protect-cuts 966 / 395, 'nvseed' 1006 / 410, `WMO_REMERGE_EPS` 0.1 mm and `WMO_ANCHOR_V0` no change. The last FarmB
  miss (1113038 polygon 1858, fan triangle 0 alone) is a join that drops an exactly straight corner at local
  (5.798, 2.183), which the file refuses, while it accepts other such joins.
- Refusing only flat near-straight joins in stage 2 (`WMO_FINAL_REFUSE_STRAIGHT` 0.2–0.9 mm with `REFUSE_STRAIGHT_DZ`
  0.3–1 mm, `REFUSE_STRAIGHT_MIN` 0.005–0.02 mm): 32_23 1006–1010, 29_19 397–404. On 32_23 the joins the file refuses
  drop a corner flat in height (dz under 1 mm) and 0.03–1.1 mm from straight, while most it accepts are folded
  (dz 3–142 mm) or bent more; the rule makes Westfall_Stable 1103922 polygons 874/875 and FarmB 1774/1775/1857, but
  loses the FarmB lone triangle 1862, two HumanTwoStory ones and five 29_19 FARM polygons. The bake-time test is
  something else; the stage-2 joins can be listed through the debug hooks `pm4gen._STAGE2_LOG` and `_JOIN_LOG`.
  The stage-2 test frame rechecked after cut-first: 'raw' 991 / 409, no float32 snap 991 / 408.

**MSUR order** — "cut by another object" as the 29_18 WMO head rule: 213 body polygons are cut too (`cut2`).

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
