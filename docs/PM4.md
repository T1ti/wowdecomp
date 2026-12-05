# PM4: Blizzard's server pathing files

What PM4 files hold, how each field was established, how the data relates to the ADT, WMO and M2 data it was
built from, and what is still unknown. This is the reference for the editor's Pathing view
(`WowEdit/Source/App/WowEditPathing.{h,cpp}`) and for any future PM4 reader or generator.

Corpus: the `development` map's server data folder (616 `.pm4` files: 502 with chunks, 309 with object
geometry, 388 with terrain), MVER 12304. Compared with the Cataclysm split ADTs of the same map (root,
`_obj0`, `_tex0`), which are **newer than the PM4s** (some terrain and objects changed after the bake), and
with the 3.3.5 client's WMO and M2 files. No PD4 (per-WMO) files and no internal `.dat` terrain were
available.

Reproduce every "verified" line with `Tools/PM4Research/verify.py` (see its README). The other numbers come
from the experiments described in each section; the readers in `Tools/PM4Research/pm4lib.py` are enough to
redo them.

Labels:

- **Verified**: measured on the files; the figure is given.
- **Working**: what the numbers support, not proven.
- **Open**: not known.
- "Community" marks a claim from akspa0/parp-tools (`wow-viewer/docs/wowdev-wiki/pm4-pd4-draft.md`,
  `Pm4Reader/Program.cs`), checked here.

## Contents

1. [Overview](#overview)
2. [Coordinates](#coordinates)
3. [Chunk order](#chunk-order)
4. [Object navmesh: MSUR, MSVT, MSVI, MSLK, MSPV, MSPI, MSCN](#object-navmesh)
5. [Terrain: MPRR](#terrain-mprr)
6. [Ground contacts: MPRL](#ground-contacts-mprl)
7. [Destructible buildings: MDBH, MDBI, MDBF, MDOS, MDSF](#destructible-buildings)
8. [MSHD](#mshd)
9. [How the data was generated](#how-the-data-was-generated)
10. [Community claims](#community-claims)
11. [Open questions](#open-questions)
12. [Editor support](#editor-support)

## Overview

A PM4 is the server's navigation data for one ADT tile, in two parts joined together:

1. **Object navmesh.** Flat convex polygons (MSUR over MSVT/MSVI) cut from the walkable collision triangles
   of the WMOs and M2 doodads, their adjacency links (MSLK) with portal quads (MSPV/MSPI), and the path
   graph's points (MSCN).
2. **Terrain.** A quadtree of square cells over the tile (MPRR), each cell typed: walkable, too steep,
   liquid, or covered by an object. Terrain heights are **not stored**: they are the ADT's. MPRL holds the
   points where the ground meets an object polygon, which joins the two parts.

The terrain is not in MSUR. A previous session missed it because it only looked there.

## Coordinates

| Data | Stored as | Status |
|---|---|---|
| MSVT, MSPV, MSCN | `(17066.67 - worldX, 17066.67 - worldY, worldZ)`, yards | Verified |
| MPRL position | `(17066.67 - worldY, worldZ, 17066.67 - worldX)`: the frame of the ADT placements (MODF/MDDF `position`) | Verified (lies on the ADT ground, below) |
| MSUR plane | `n·p + d = 0` with `p` in the MSVT frame | Verified |
| MPRR grid | 512 × 512 cells a tile, 1.0417 yd (4 per ADT outer-vertex spacing). Cell x runs along the file's x (world −Y), cell y along world −X; cell (0,0) is the tile's corner of largest world X and Y | Verified (the quadtree's rects; the ADT comparisons) |
| Tile ids (MSLK 0x0C, MPRL 0x00) | `(fileY << 8) \| fileX`; MSLK's has `0xFFFF` in its high word | Verified |
| File naming | `<map>_<x>_<y>.pm4` is the same tile as `<map>_<x>_<y>.adt` | Verified |

Floats are full precision: no grid quantization in any position chunk (tested steps from 1/36 to 1 yard).
MSVT vertices are bit-for-bit the placed WMO vertices (below).

## Chunk order

Verified on 502/502 files:

`MVER MPRL MPRR MDBH [MDBI MDBF MDBF MDBF]* MSHD MSPV MSPI MSCN MSLK MSVT MSVI MSUR MDOS MDSF`

Chunk ids are stored byte-reversed, as in ADTs. MDBI/MDBF appear only on tile 00_00. MVER is 12304.

## Object navmesh

### MSUR (32 bytes): a polygon

| Off | Type | Meaning | Status |
|---|---|---|---|
| 0x00 | u8 | class: a flag byte, below | Verified (bits 0x10, 0x02, 0x04); Working (0x01) |
| 0x01 | u8 | vertex count, 3–24 (10 or fewer in nearly all) | Verified |
| 0x02 | u8 | MSLK count | Verified 309/309 (windows contiguous, sum = len(MSLK)) |
| 0x03 | u8 | 0 | Verified |
| 0x04 | f32[3] | unit plane normal | Verified |
| 0x10 | f32 | plane distance d (n·p + d = 0) | Verified |
| 0x14 | u32 | first MSVI index | Verified 309/309 (contiguous) |
| 0x18 | u32 | first MSLK index | Verified 309/309 (contiguous). Not an MSCN index (an earlier reading) |
| 0x1C | f32 | the WMO's MODF `position[1]` (height), as a float; 0 for M2 doodads | Verified: 1057/1061 objects bit-exact against the MODF rows of the tile and its 8 neighbours |

Class bits, which use the same bit set as the MPRR leaf types:

- `0x10`: a WMO surface. Every class 16–21 key matches a MODF row. Class 3 has key 0 (M2 doodads,
  including whole-tile doodad navmeshes like 42_49's Tauren camp).
- `0x02`: outdoor. Verified on 154 objects by placing their surfaces into WMO groups: class 18/19 lies in
  exterior groups (MOGP flag 0x8) 99–100%; class 16/17 lies in interior groups (0x2000) 90–100%.
- `0x04`: too steep. Class 20 (0x14) has normal z around 0.3; every other class has normal z ≥ 0.6.
- `0x01`: Working. It tracks WMO group flag 0x8000: 96% (class 17) and 83% (class 19), against 21% and 0%
  without the bit. Terrain cells and M2 surfaces always carry it. Meaning unknown.

Walkable means normal z ≥ 0.6 (53.13°). This is the same limit for objects and for terrain (MPRR).

### MSVT, MSVI

Polygon vertices (vec3) and u32 indices. Polygons are convex and planar, with 3–24 vertices.

### MSLK (20 bytes): polygon adjacency

| Off | Type | Meaning | Status |
|---|---|---|---|
| 0x00 | u8 | link flags (below) | Working |
| 0x01 | u8 | the owning polygon's edge index (edge from vertex `e` to `e+1`) | Verified: on flag-1 links both edge vertices lie on the target polygon, 27823/27823 |
| 0x02 | u16 | 0 | Verified |
| 0x04 | u32 | connection id, dense from 0. It is shared by the two directions of most links, and `MSCN[len(MSUR) + id]` is its portal point | Verified (MSCN). Community "object group id matching MPRL 0x04": **refuted** (the ids are dense, so any small number "matches") |
| 0x08 | i24 | first MSPI index; −1 = no portal | Verified |
| 0x0B | u8 | MSPI count: 4, sometimes 5–6 | Verified |
| 0x0C | u32 | target tile: `0xFFFF0000 \| y << 8 \| x` | Verified |
| 0x10 | u16 | target MSUR index, in the target tile's file | Verified: cross-tile flag-1 links share the full edge in the neighbour file, 7211/7211; 95% of cross-tile links are reciprocal; 1114 point to missing tiles. Targets are edge neighbours only (one diagonal in the corpus) |
| 0x12 | u16 | 0x8000 | Verified |

Same-tile links are reciprocal (42_49: 100%). A polygon's links are in its window `[0x18, 0x18 + 0x02)`.
Links usually stay inside one object, but they do cross objects that touch: neighbouring walls on 00_00,
and every state of a destructible building to its other states (below). Adjacency was computed with all
the geometry present.

Flags (Working, measured on 42_49):

- `1`: the edge is fully shared with the target; no portal.
- `2`: the edge is partly shared. The portal is a 2-yard vertical quad on the shared part of the edge (97%
  collinear with it, bottom at floor height, top 2.0 yd above).
- `+8` (10, 12): the target is higher (median +0.98 yd). The reverse link has no 8.
- `4`: the target's edges are not collinear with this edge (78% have no overlap in xy). Open. Never set together with
  `2`.
- `0x10`: only on links between WMO surfaces, never across tiles (9,458 links: flags 0x11, 0x12, 0x14, 0x1A, 0x1C).
  It does not mark a change of object, class or indoor/outdoor group (98% have the same object and 90% the same
  class on both sides, like the links without it). Open. The community notes report the same counts.

Flag counts over the corpus: 0x01 670,499; 0x02 451,195; 0x04 54,724; 0x0A 64,048; 0x0C 23,411; 0x11 3,954;
0x12 4,087; 0x14 393; 0x1A 836; 0x1C 188.

### MSPV, MSPI

Portal quad vertices and u32 indices: vertical 2-yard quads on the shared part of the edge. They are not
collision. They mark where an agent crosses from one polygon to the next when the crossing is not a clean shared
edge: a partial edge, a step (each stair tread is its own polygon, hence the "doors" in front of stairs), or a
non-collinear edge.

### MSCN: the path graph's points

Count = `len(MSUR) + number of MSLK connection ids`, verified 309/309.

- `MSCN[len(MSUR) + MSLK.0x04]` is the connection's portal point: the portal quad's centre in xy within
  0.001 yd (32538/32538), on the edge.
- `MSCN[i]` for `i < len(MSUR)` is polygon i's point. 68% are the polygon's area centroid within 0.02 yd,
  on its plane. The rest are shifted in xy with z unchanged. Most shifts are small and near-constant: about 30%
  of polygons by (−0.20, −0.19) yd and 1% by (−0.10, −0.12) yd in the stored axes. A few are large: up to 28 yd on
  22_18 and 10–20 yd on 23_18 and 31_22 (see `docs/PM4-odd-cases.md`). Cause open.
- The community's "MSCN[0..7] and [8..15] are the same 8 points translated by (−114.52, −5.49, +12.39)" on 00_00
  is the two GuardTower placements: their MODF positions differ by exactly that, so those are the two towers'
  polygon centroids, not a separate MSCN pattern.
- Community "eroded navmesh boundary contour" reading: **refuted**.

## Terrain: MPRR

An array of 16-byte nodes forming a quadtree, verified on all 388 files that have it:

- **Roots.** Nodes 0–255 are the tile's ADT chunks, in rows: node `k` is chunk `(k % 16, k / 16)`, a
  32 × 32-cell square.
- **Inner node.** `u32 child[4]`: the node indices of quadrants `(x, y)`, `(x+1, y)`, `(x+1, y+1)`,
  `(x, y+1)` (counterclockwise).
- **Leaf:**

| Off | Type | Meaning | Status |
|---|---|---|---|
| 0x00 | u16 | first MPRL index | Verified: the leaves' ranges cover every MPRL record exactly once (178588/178588) |
| 0x02 | u8 | MPRL count | Verified (same) |
| 0x03 | u8 | type (flags, below); never 0, which tells a leaf from an inner node | Verified |
| 0x04 | i16 | liquid surface height in quarter yards, for types with bit 0x08 | Verified: within 1 of 4 × the MH2O height (534752/534786 cells on 14 tiles). 0xFFFF on every non-liquid leaf (3155847/3155847) |
| 0x06 | u16 | 0 | Verified |
| 0x08 | u16 × 2 | first cell x, y | Verified |
| 0x0C | u16 × 2 | last cell x, y | Verified: equals the rect the tree position implies (3247873/3247873) |

Every node is reached exactly once from the roots. The tree is **minimal by type**: among the 497,247
inner nodes whose children are all leaves, all have children of differing types. A leaf is therefore a
maximal aligned square of one type. Liquid height and MPRL never cause a split; a merged liquid leaf
carries a single height.

### Leaf types, against the ADT

Compared on tiles where MPRL matches the ADT ground, so the terrain is unchanged since the bake.

| Type | Meaning | Evidence |
|---|---|---|
| 0x03 | walkable ground | every cell has normal z ≥ 0.6 on all ADT triangles crossing its interior (360531/360531) |
| 0x05 | too steep | see the rule below |
| 0x09 | liquid, deep enough to swim | 99.1% of liquid-type cells lie over MH2O (14 tiles); depth ≥ ~2.7 yd (1st percentile). Shallow water stays 0x03 (depth ≤ ~1.1 yd, 95th percentile) |
| 0x29 | liquid with an object in it | 93–98% of these cells have M2 collision below or across the water surface, against 13–25% of 0x09 cells. 0x20 is not the liquid type (types 2 and 5 both appear) and not MH2O "deep" (no deep bits set in these ADTs). Working |
| 0x11 | ground covered by an object | best match: M2 collision above ground − 1 yd at any height, xy footprint (19_39: IoU 0.71, recall 0.88, precision 0.79). Doodads changed since the bake limit the fit. WMOs not tested. Working |
| 0x19 | liquid + 0x10 | 86–100% under MSUR polygons; M2 collision in only 16%. Open |

**Steep rule.** A cell is steep when an ADT triangle crossing its interior has normal z < 0.6. This
reproduces 99.4% of the 0x03/0x05 cells on 18 tiles, and the threshold 0.6 is the best fit on every tile.
It never calls a walkable cell steep. The remaining 0.6% are extra steep cells, all within 1–2 cells of
steep ground. No local rule explains them:

- the closed cell or a margin (adds false steep cells);
- an agent-radius disc or square;
- the cell's corner-height slope (plane, two triangles);
- the step height to neighbours.

None beats the baseline. Candidates: a different heightmap at bake time (older terrain, or the internal
`.dat` terrain), or a dilation that we cannot see.

The terrain triangulation is the ADT's (4 triangles per ADT cell, from each edge to the inner vertex). The
editor drapes leaves on it in 2-cell squares, whose diagonals follow those triangles.

## Ground contacts: MPRL

| Off | Type | Meaning | Status |
|---|---|---|---|
| 0x00 | u16 | tile id `y << 8 \| x` | Verified 265/265 (community "zone id": refuted) |
| 0x02 | i16 | −1 | Verified |
| 0x04 | u16 | the MSUR polygon touched | Verified: always < len(MSUR); on that polygon's plane |
| 0x06 | u16 | 0x8000 | Verified |
| 0x08 | f32[3] | position, placement frame | Verified |
| 0x14 | i16 | the polygon's edge the point lies on; −1 for a point inside the polygon | Verified: 97.8% of 129,701 edge records lie on that edge within 0.05 yd. Values reach 15 (on polygons of up to 24 vertices); none is ≥ its polygon's vertex count |
| 0x16 | u16 | 0x3FFF when 0x14 = −1, else 0 | Verified 265/265 |

Each record belongs to exactly one MPRR leaf (the leaf's range). Edge points sit within about 0.6 cell of
their leaf; interior points lie inside it. An MPRL record is a **terrain cell → object polygon
connection**:

- **Interior points** (0x14 = −1): on the ADT surface (60–75% within 0.01 yd), inside the polygon, where
  the polygon lies just under the ground (median 0.4 yd below).
- **Edge points**: exactly on the polygon edge (xy and z). Their height above the ADT ground: 22% exact
  crossings; 10–90% range −0.09 to +1.33 yd, a step-on margin. They are not on the 512-grid lines, not on
  ADT triangle edges, and not crossings with a resampled terrain (bilinear, cell triangles). Spacing along
  an edge is irregular (median 0.92 yd). Their sampling rule is open.

## Destructible buildings

Present only on 00_00 (Wintergrasp-style walls and towers: the community's "phased objects" note holds).

- **MDBH**: u32 building count (10; 0 elsewhere). Each building is one MDBI (u32: the building's MODF
  **uniqueId**) followed by 3 MDBF (the alternate WMO paths: damaged, destroyed, rebuilding; empty strings
  where there is none). Verified against `_obj0`.
- **MDOS (8 bytes)**: `(u32 MODF uniqueId, u32 state)`. Entry 0 is `(0, 0)`. State 0 is the intact model
  (the MODF row's own WMO); states 1–3 are the MDBF models in order. Verified.
- **MDSF (8 bytes)**: `(u32 MSUR index, u32 MDOS index)`, sorted by MSUR. It lists exactly the surfaces of
  destructible buildings (2684 of 00_00's 4110). Each state has its own full surface set, and all states
  keep the building's MODF height in MSUR 0x1C. Verified.
- The states overlap in space and link to each other through MSLK (e.g. the GuardTower state 0 ↔ 1 by 100
  links each way), so the server must filter by the active state. Some state sets are empty: WG_Gate01 has
  state 0 only although an MDBF alternative exists; WG_Wall03 has state 1 only.

## MSHD

`[u32 a, u32 b, u32 c, 0, 0, 0, 0, 0]`, the last five 0 in 502/502 files. Open, but its shape is known:

- a and c are ≤ 534 = ceil(tile size). b is 1 on tiles with no surfaces and up to 3285 elsewhere.
- a and c follow the object geometry's extent: r = 0.72 against the MSVT span along the matching stored axis (a:
  stored y, c: stored x), with a median margin of about +28 yd, clamped to 534. The community's updated notes give
  r = 0.78/0.85 for the same relation. This doesn't explain the tiles without geometry.
- **Values are often shared by groups of neighbouring tiles.** The same b also recurs on tiles far apart (b = 249
  on 24_20, 24_35, 26_51 and 42_49), so b is not a region id. a and c behave as the overlap of a multi-tile
  rectangle with the tile (534 inside it, partial at its ends), and b is constant over the group. Examples:
  - (31,38)…(31,42): a = 209, b = 974, c = 376 / 534 / 534 / 534 / 440.
  - (30,38) has b = 974, a = 534.
  - (27..29, 49..50): b = 3285.
- Not explained by any of these (all |r| < 0.3): MSUR/MSLK/MSVT/leaf counts, geometry or MPRL spans, ADT
  height range, MH2O liquid extents, terrain connected regions, or MODF objects (some groups have no MODF).
  Community "clamped spans": consistent with a and c.

## How the data was generated

What the files pin down (the generation recipe so far):

1. **Object polygons.** For each WMO, take its collision triangles. MOPY flag 0x04 triangles are left out;
   those with normal z ≥ 0.6 are walkable, and they are merged into convex polygons of up to 10 vertices.
   The vertices are the WMO's own vertices placed by MODF (`world = Rz(rot[1] + 180°) · local + position`):
   for GuardTower, MSVT matches WMO vertices within 0.001 yd for 98–100% of them. Area check: WG_Wall01
   MSUR 381.6 yd² against 381.5 for its walkable triangles; GuardTower 3600 against 3609. ND_Human_Wall
   486 against 768 is unexplained (4.x data changes, or removal of unreachable floors). M2 doodads were not
   compared (no PD4/M2 matching done).
2. **Plane.** Each polygon's exact normal and d.
3. **Adjacency.** MSLK links per edge (full share: flag 1), portals on partly shared or stepped edges (2-yard
   quads), connection ids shared by both directions, linking also across objects and states. Cross-tile
   links address the neighbour file's MSUR index.
4. **Graph points.** MSCN: polygon centroids (mostly area centroids), then portal centres in connection-id
   order.
5. **Terrain.** Per 1.04-yard cell of the ADT surface: type from slope (normal z ≥ 0.6 on the triangles in
   the cell), MH2O liquid and depth (swim threshold between ~1.1 and ~2.7 yd), object collision over the
   ground (0x10) or in the water (0x20). Then a minimal quadtree per ADT chunk, merging aligned squares of one
   type, nodes written root-first (256 chunk nodes, then children).
6. **Contacts.** MPRL: points where object polygons meet the terrain (edge crossings within a step margin, and
   interior points where a polygon lies just under the ground), each attached to a terrain leaf and listed in
   that leaf's range.

Still missing for a faithful generator: the extra steep cells (0.6%), the MPRL edge sampling, the exact 0x10
footprint rule (M2 and WMO), the MSCN centroid shifts, and MSHD.

The internal `.dat` terrain (community draft `dat-draft.md`): its height grid is the ADT's (129 × 129 outer
+ 128 × 128 inner per tile, 4.1667 yd spacing, heights in inches). MPRL interior points sit exactly on the
ADT triangles, so the bake used the same heights or ones equal to them where objects stand.

## Community claims

| Claim | Verdict |
|---|---|
| MSUR 0x02 = MSLK count, 0x18 = first MSLK | Confirmed |
| MSUR 0x1C = placement Z | Confirmed (WMO MODF height; 0 for M2s) |
| MSUR class 0x10..0x15 "height strata" | Refuted: flag bits (WMO, outdoor, steep) |
| MSLK 0x01 = edge ordinal | Confirmed |
| MSLK 0x04 = object group id, matches MPRL 0x04 | Refuted: connection id; MPRL 0x04 is an MSUR index |
| MPRL 0x00 = region/zone id | Refuted: the tile id |
| MPRL 0x04 = object group / packed angle | Refuted: MSUR index |
| MPRL 0x14 = floor level / counter | Refuted: the polygon's edge index (−1 inside) |
| MPRL = terrain contact points | Confirmed, and refined (polygon edge/interior contacts) |
| MSCN = navmesh boundary contour | Refuted: centroids + portal points |
| MPRR = 4k+3 sentinel quadtree over MPRL | Partly: a 16-byte-node quadtree over the terrain grid; its leaves own MPRL ranges. The "sentinel" is a leaf's 0xFFFF liquid field |
| MDBH/MDBI/MDBF/MDOS/MDSF = destructibles | Confirmed, and decoded (uniqueIds, states, surface sets) |
| 00_00 holds phasing/destructible data | Confirmed |
| 22_18 is the most complex tile, WLW "Snowball fort" liquid | 22_18 is the largest file (41,424 polygons). Its moat liquid matches MH2O at 59.8 yd (leaf 239 = 59.75); no WLW available to compare |

### Community update of 2026-12 (parp-tools d0d86151, spec 304)

The updated notes now agree with this document on several points: MPRR as 16-byte blocks in a 512 grid, inner
nodes holding 4 child indices, and leaves carrying an MPRL range. Their remaining "anomalies" are explained here:

| Their claim | Here |
|---|---|
| Leaves are blocks with e2 = 0xFFFF: 3,171,410. "Anomaly M1": 76,463 blocks of type 0x09/0x19/0x29 with e2 ≠ 0xFFFF (values 0, 60, 9, 239, −3, −13...) | These are the liquid leaves: e2 is the liquid height in quarter yards (239 = 59.75 yd on 22_18). 3,171,410 + 76,463 = 3,247,873, the leaf count found here |
| "Anomaly M2": on 00_00, 32.7% of a leaf's MPRL points lie in the leaf, 71.3% in its parent | Edge contacts lie on the polygon edge, within about 0.6 cell of their leaf; interior contacts lie inside it |
| MPRL 0x14 values 0..15, meaning open | The polygon's edge index (polygons have up to 24 vertices); −1 inside |
| MPRL 0x04 matches MSLK 0x04 for 98.97% | Refuted: MPRL 0x04 is an MSUR index (always < len(MSUR), point on its plane) |
| MSCN repeated, translated 8-point patterns on 00_00 | The two GuardTower instances' polygon centroids (see MSCN) |
| MSLK bit 3 (0x08) = height step / ledge | Agrees: the target is about 1 yd higher |
| MSLK bit 4 (0x10) = local WMO-only | Confirmed (counts identical), meaning still open |
| MSUR 0x00 has 7 values; the 0x10..0x13 role labels unsupported | Agrees on the values; decoded here as flags (WMO, outdoor, steep) |
| MSHD a/c overshoot the MSVT/MSCN extents, r = 0.78/0.85 | Agrees (r = 0.72 here, +28 yd median) |
| MSUR 0x1C map-wide match 69.7% of surfaces | Matching against the tile and its 8 neighbours gives 1057/1061 objects; 4 objects unmatched (in the odd-cases list) |
| "34.4% unlinked MSLK" retracted | Agrees |
| WL* liquids (.wlw/.wlm/.wll): heights match MH2O | Not in this corpus; not checked here |

## Open questions

1. MSHD a/b/c.
2. MSUR class bit 0x01; MPRR type bit 0x20 (beyond "object in liquid"); type 0x19.
3. MSLK flag 4 and bit 0x10.
4. The 0.6% extra steep cells near cliffs.
5. MPRL edge point sampling.
6. MSCN centroid shifts (about 32% of polygons; some by 10–28 yd).
9. 4 objects whose MSUR 0x1C matches no MODF nearby (objects moved or removed since the bake?).
10. Liquid cells with no MH2O under them (0.9%): sea-level areas at z 0 on 23_17, 23_18, 36_24, probably water removed
    since the bake.
7. The exact object footprint rule for 0x10 (M2 and WMO).
8. ND_Human_Wall's missing walkable area.

## Editor support

- **View > Display > Pathing (PM4)**: object floors by class, portals, links to neighbour tiles, terrain
  cells draped on the loaded ADT (walkable pale green, steep red, liquid blue at its height, liquid with an
  object darker blue, under an object amber, liquid under an object cyan), and ground contacts (a tick with a
  line to the polygon's centre; orange for interior points). Files are read from the project folder or the
  MPQs at `World\Maps\<map>\<map>_<x>_<y>.pm4`.
- **World > Pathing Tool** (the main toolbar's map button, right of the flight paths): turns the Pathing view on
  while it is up (and back to how it was when put down) and opens its window (`Tools/WowEditApp/PathingDlg.h`):
  each layer on or off without reading the files again (M2 floors, WMO floors, portals, path graph, ground
  contacts, and the terrain cells as walkable, steep, liquid and under objects), fills and outlines separately,
  portals as rectangles or as rectangles and translucent planes, and the destructible building state. It shows the
  tile under the camera (its file, floors and neighbour links, portals, terrain cells by kind, ADT chunks still
  loading, ground contacts, the MSHD values), what is in view, and the colour legend. Its Generate PM4 button is
  greyed: generating PM4 files is not implemented yet.
- **View > Display > Camera Position**, and the camera console commands and command file
  (`WowEdit/Source/App/WowEditCameraTools.h`, `docs/DebugCommands.md`). They let an agent or script place the
  camera (e.g. `camTile 22 18`) and read it back (`WowEditCamera.txt`).

- Console: `pathingState n` draws one destructible building state (0 intact by default, 1–3 the MDBH
  alternatives, −1 all); `pathingGraph 1` draws the MSCN path graph layer (the Pathing Tool's Path graph checkbox) (each polygon's point to its connections'
  portal points).
- `docs/PM4-odd-cases.md` (generated by `Tools/PM4Research/odd_cases.py`) lists every unexplained case with its
  world position and a `camGoto` line to look at it.

- Portals are drawn as outlines, coloured by link flag: red for a partly shared edge or a step down, blue for a step
  up (drawn over the matching step-down portal at the same place), pale cyan for a target edge that is not
  collinear. Stairs in WMOs are mostly one sloped polygon each, which starts at floor height, so their entrances
  are red flag-2 portals, not steps. Step-up portals are real ledges about 1 yd high (32_37: 1263 of 6550 portals). They are not collision but the crossings between two polygons, like the red frames standing on
  edges at level changes in the 1.9.0 WoWEdit screenshot (`navmesh/image-029.png`, user's evidence folder). The
  match is by appearance only.
- The files are looked up as `<map>_<xx>_<yy>.pm4` (two digits, Blizzard's naming), then with the ADT naming.

Not drawn yet: the MSHD rectangle.
