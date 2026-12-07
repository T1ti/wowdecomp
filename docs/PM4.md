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
9. [How the data was generated](#how-the-data-was-generated): the recipe,
   [how the generator was built](#how-the-generator-was-built) (the two-stage reconstruction), then
   [comparison sources and test objects](#comparison-sources-and-test-objects),
   [source faces and groups](#source-faces-and-groups), [removed floor](#removed-floor), [merging](#merging),
   [cuts inside floors](#cuts-inside-floors), [M2 floors](#m2-floors), [unlinked polygons](#unlinked-polygons),
   [reference generator and chunk diff](#reference-generator-and-chunk-diff)
10. [Community claims](#community-claims)
11. [Open questions](#open-questions)
12. [Checked in the editor (2026-12-05)](#checked-in-the-editor-2026-12-05)
13. [Editor support](#editor-support)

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
| 0x00 | u8 | class: a flag byte, below | Verified (bits 0x10, 0x02, 0x04 "under WMO liquid"); Working (0x01) |
| 0x01 | u8 | vertex count, 3–24 (10 or fewer in nearly all) | Verified |
| 0x02 | u8 | MSLK count | Verified 309/309 (windows contiguous, sum = len(MSLK)) |
| 0x03 | u8 | 0 | Verified |
| 0x04 | f32[3] | unit plane normal: the polygon's **Newell normal** | Verified: 99.8% within 0.5° on the verify tiles (48211/48316), the rest float noise on small polygons |
| 0x10 | f32 | plane distance d (n·p + d = 0), through **vertex 0** (d = −n·v0) | Verified: 48315/48316 within 0.01 yd. The polygons are not exactly planar (corners up to ~0.1 yd off), so d through the vertex mean fails for about 30% of them |
| 0x14 | u32 | first MSVI index | Verified 309/309 (contiguous) |
| 0x18 | u32 | first MSLK index | Verified 309/309 (contiguous). Not an MSCN index (an earlier reading) |
| 0x1C | f32 | the WMO's MODF `position[1]` (height), as a float; 0 for M2 doodads. On bit 0x04 surfaces: the WMO liquid's surface height (MODF height + MLIQ height) | Verified: 1057/1061 keys bit-exact against the MODF rows of the tile and its 8 neighbours; the other 4 are the bit 0x04 liquid heights (below) |

Class bits, which use the same bit set as the MPRR leaf types:

- `0x10`: a WMO surface. Every class 16–21 key matches a MODF row. Class 3 has key 0 (M2 doodads,
  including whole-tile doodad navmeshes like 42_49's Tauren camp).
- `0x02`: outdoor. Verified on 154 objects by placing their surfaces into WMO groups: class 18/19 lies in
  exterior groups (MOGP flag 0x8) 99–100%; class 16/17 lies in interior groups (0x2000) 90–100%.
- `0x04`: a floor **under WMO liquid**: the bottom of a WMO's water or slime, where an agent swims. Verified: on
  these surfaces 0x1C is the liquid's surface height, not the MODF height. Stormwind's canals: MLIQ height −6.483 +
  Stormwind's MODF 101.957 = 95.474, the key of the large class 21 floor over 14_37 to 16_37. Its moonwell: the
  5 × 5-tile liquid group (21 yd) at −7.636 gives 94.321, the key of the 18 × 20 yd class 21 floor on 14_37. The
  Undead Ziggurat's slime pool: MLIQ 4.709 + each ziggurat's height gives the 5 class 20 keys (34_24 twice, 34_25,
  49_28, 49_51), and those tiles hold the ziggurat's own floors under its MODF height. Found by the user in the
  editor: the violet floors fill the canals and the moonwell exactly. That is why these keys match no MODF (the
  bit is on every surface whose key matches no MODF, and on none of the others: 1061/1061 on the tiles with an
  `_obj0`) and why the floors keep steep polygons (normal z 0.3 in the slime pool, its walls: swimming ignores
  the slope). They are the only steep polygons in the corpus. Two earlier readings were wrong: "too steep", and
  "a WMO the ADT does not place".
  **Which triangles** (`Tools/PM4Research/wmo_liquid.py`): an up-facing triangle of a WMO group, under that
  group's own liquid, becomes a bit 0x04 floor when its **deepest vertex is more than about 1.5 yd under the
  surface**; it is then kept even when steep. Otherwise it is an ordinary floor and the walkable filter applies.
  Verified per triangle, tracing each PM4 polygon to the WMO triangles whose vertices it uses: Stormwind (moonwell
  and canals) 705 bit 0x04 triangles at 1.61–9.72 yd, 97 normal ones at 0.05–1.45 yd, none on the wrong side; the
  ziggurat 150 at 1.87–3.59 yd. The limit lies between 1.45 and 1.61 yd (1.5 likely). Steep triangles: 158 and 72
  kept under deep liquid.
  - This is what the user saw in the editor: the moonwell's gently sloped rim, under less than 1.5 yd of water,
    stays an ordinary (orange) floor, while the rim next to a steep drop reaches deeper and turns violet; in the
    canals, steps under shallow water stay ordinary and the ramp, which runs down to the canal bottom (9.6 yd),
    is violet.
  - Only the liquid's own group: floors of other groups under the canals (rooms and tunnels 16–25 yd down) stay
    ordinary.
  - WMOs whose liquid is nowhere deeper than about 1 yd get no such floors (ND_WinterTauren_BigWall 1.03 yd,
    ND_NerubianEntrance01 1.00 and 0.59, NightElfSmallHouse 0.44), whatever the liquid type: ND_NerubianEntrance01
    has the canals' Slow Water id and none. Stormwind Harbor, whose liquid also has none, is not on the map the
    user's editor loads (no docks): its MODF is only in the newer `_obj0`, so it was most likely added after the
    bake.
  - Links: floors under liquid join the rest of the mesh with ordinary links (flags 0x01, 0x02, and 0x0A climbing
    out, the target 2.9 yd higher on average); there is no special link for entering the water.
  - Stormwind.wmo has no MODF row in this corpus; StormwindHarbor.wmo's placement (same place) puts its vertices
    exactly on the floors (13181 of 15295 polygons on 15_37).
- `0x01`: Working. It tracks WMO group flag 0x8000: 96% (class 17) and 83% (class 19), against 21% and 0%
  without the bit. Terrain cells and M2 surfaces always carry it. Meaning unknown. On 32_23 the reference generator's
  class byte (0x10, + 0x02 for an exterior group, + 0x01 for MOGP 0x8000) equals the file's on all 633 WMO polygons it
  reproduces exactly ([Reference generator](#reference-generator-and-chunk-diff)).

Walkable means normal z ≥ cos 53° = 0.6018, for objects and terrain alike. Objects: the lowest normal z of the
517744 polygons without bit 0x04 is 0.60182, and none is below 0.601815 (715 lie between 0.6018 and 0.603).
Terrain: MPRR, below.

**No polygon is smaller than 0.01 yd² (verified, 2026-12-06).** Measured as a 3D area, none of the 333736 WMO polygons
of the corpus is under 0.01 yd², and 3 of the 184356 M2 polygons are, all triangles at 0.0098–0.00996 yd² (41_50
polygons 3928 and 3944, 42_49 polygon 13866, far from tile borders): a limit of 0.01 tested on slightly different
coordinates. The xy area has no such floor (the smallest are 0.0063 yd²). Smaller polygons are dropped
(`pm4gen.MIN_AREA_3D`, `verify.py`: 518089 of 518092).

### MSVT, MSVI

Polygon vertices (vec3) and u32 indices. Polygons are convex and planar, with 3–24 vertices.

**Layout (verified, 309 files with polygons).** MSUR windows into MSVI and MSLK are back to back in MSUR order.
MSVT holds every vertex once, in order of first use in MSVI (309/309), and no two vertices share a position except on
22_18 (16,660 of 126,596: the unplaced WMO, [Unlinked polygons](#unlinked-polygons)) and 42_49 (2 of 50,357): the
writer shares vertices by position. **MSUR order across objects (working, three tiles):** the main body is the M2 floors,
then the WMOs in MODF order; before it comes a short prefix of polygons from several WMOs in another order (46_52: 29
polygons in 6 runs, MODF rows 7, 6, 5, 4, 3, 2; 32_23: 16 polygons, M2 and WMO mixed). Within an object, MSUR follows the
merge's seed order ([Merging](#merging)). **The prefix holds re-cut polygons (working, 2026-12-06):** all 16 prefix polygons
of 32_23 have a corner off their own model's vertices (the body: 507 of 1882), 9 of them lie against another object (the
sheds and wagons against the houses and farms) and 11 link to another object (M2 polygons assigned to their placement by
their corners; the body: 16 of 1884). By MSUR key alone, links to another object: 7 of 16 in the prefix against 8 of 1884
in the body on 32_23, 6 of 29 against 2 of 9160 on 46_52. So a later pass re-cut floors where objects meet (and a few
others: the same two-polygon pairs on both FarmB copies, with no other object near) and wrote the new pieces first. The
cutting rule and the order inside the prefix are open.

**The M2 section is a deque (working, 2026-12-06).** On 32_23, after the 16-polygon prefix, the M2 polygons run in
descending MDDF row order (rows 67, 65, 63, 24, then the windmills 11 down to 1: polygons 16–75), then in ascending order
(rows 0 to 81: 76–558), then the WMOs in MODF order. The descending head holds exactly the polygons the cut changed: of
the M2 polygons the generator reproduces, the 37 in the head come only from the cut floors and the 469 in the body only
from the uncut ones (`verify.py`; the waterwheel, row 0, sits at the turn and has both). Within one object the head
polygons come in reverse generation order (6 objects; on the 5 windmills that merge the cut piece, two swap), the body
polygons in generation order (30 of 31). So the writer appended each object's uncut polygons to a list and pushed each
cut piece onto its front. The head also holds the cross-object cuts of row 67 (WestfallShed 1103921 under
WestfallChurch 1103919) and rows 63/24 (WestfallShed 1113211 and WestfallChurch 1113034, each under the other). 29_18
and 29_19 put the WMOs first, in the same shape (29_18: a descending head W45 … W0 at 83–205, a few M2 polygons, then
W0 … ascending), with the M2 deque after them; the prefixes before hold more cross-object cuts. The complete order
(prefix, and which list each object type goes to) is open. Tested with the two-stage generator ([How the generator was
built](#how-the-generator-was-built)): on 29_18 all 9 matched head polygons (MSUR 83–205) and the 1 matched prefix
polygon have a vertex made by the stage-2 cut under another WMO, but so do 213 matched body polygons (190 of them under a
WMO as well), so the WMO head is not "cut by other objects" (`pm4gen` marks such polygons `cut2`).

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

**Flag geometry (verified on the links, 2026-12-06; 32_23 and 46_52, same-tile links).** For each link, take the target
edge whose ends lie closest to the owner edge's line:

| Flag | horizontal offset of the target edge (median, 99th pct) | overlap / edge length (median) | target height − owner height (1st–99th pct) |
|---|---|---|---|
| 0x01 | 0, 0 | 1.00 | 0 |
| 0x02 | 0.001, 0.09 yd | 0.93 / 0.91 | −1.89 to +0.47 / −1.63 to +0.57 yd |
| 0x0A | 0.001, 0.09 yd | 0.99 / 1.00 | +0.48 to +1.89 / +0.35 to +1.88 yd |
| 0x04 | 0.29, 1.33 / 0.34, 5.85 yd | 0.85 / 0.57 | −1.70 to +0.51 / −1.92 to +0.65 yd |
| 0x0C | 0.23, 1.32 / 0.60, 3.61 yd | 0.57 / 0.64 | −0.56 to +1.91 / −1.28 to +2.20 yd |

So 1 = the edge reversed; 2 = collinear within 0.1 yd, partly shared; 4 = not collinear (a gap of 0.3–1.3 yd); +8 =
the target higher by more than about 0.5 yd; steps up to 1.9 yd. A linker built on these rules
(`pm4gen.link_candidates`), fed with the file's polygons, finds 4684 of 4698 same-tile links of 32_23 (99.7%) with the
flags right on 4662 (99.5%: 0x01 2730/2730, 0x02 1325/1338, 0x04 174/183, 0x0A 378/385, 0x0C 55/62). It also proposes
5644 links the file does not have: **which candidates become links is open.** Collinear candidates are 76% real (1718 of
2259); a level segment 0.6 yd above the higher side, across the shared stretch, that hits collision marks most false ones
(blocked: 53 real of 175; clear: 1665 of 2084). Non-collinear candidates are mostly false (178 of 4161 for flag 4), even the
nearest one on an edge that has no collinear neighbour (762 of 4158 on 32_23 and 46_52).

**What does not decide existence (measured 2026-12-06, 32_23 and 46_52, candidates from the file's polygons).** Links
come in reciprocal pairs, so the decision is per polygon pair, not per edge. None of these splits the flag-4 candidates
(1568 real of 45597): offset (best F1 0.18), overlap, height step, edge length, edge angle, polygon areas, being the
nearest candidate on the edge (795 real, 3687 false), being each other's nearest (543 / 1927), an exact or collinear
link on the same edge. Walkable collision under the middle of the gap: 184 real / 3294 false against 52 / 1809 without
(32_23). Mesh topology, per object (M2 references and WMOs, triangles shared by position, chains through triangles in
no file polygon):

| | flag 2, 32_23 | flag 2, 46_52 | flag 4, 32_23 | flag 4, 46_52 |
|---|---|---|---|---|
| a triangle of A shares an edge with one of B | 234 real / 23 false | 1368 / 320 | 2 / 194 | 19 / 1014 |
| joined through walkable triangles in no polygon | 21 / 4 | 120 / 42 | 63 / 95 | 14 / 383 |
| joined through any triangles | 350 / 76 | 620 / 432 | 92 / 1701 | 482 / 5765 |
| not joined | 838 / 259 | 5004 / 3169 | 63 / 2538 | 652 / 23688 |

On the M2 floors alone (three original tiles), flag-4 pairs joined through triangles the 1 yd² filter dropped are 49
real / 68 false, against 47 / 271 joined otherwise and 21 / 208 not joined: the dropped slivers explain part of the
flag-4 links on M2s, not those on WMOs. The links were not taken from the mesh adjacency.

**Order and connection ids (verified).** Inside a polygon's window, the flag-1 links come first, then the others by edge
index (95.7% of the 380068 windows with two or more links; 99.7% on 60_1, 93.7% on 46_52); same-edge links are not
ordered by target index. Connection ids are numbered in order of first use along MSLK (309/309 files), and an id is
used by one link or by the two directions of one link (98.9% of the shared ids; `verify.py`).

### MSPV, MSPI

Portal quad vertices and u32 indices: vertical 2-yard quads on the shared part of the edge. They are not
collision. They mark where an agent crosses from one polygon to the next when the crossing is not a clean shared
edge: a partial edge, a step (each stair tread is its own polygon, hence the "doors" in front of stairs), or a
non-collinear edge.

### MSCN: the path graph's points

Count = `len(MSUR) + number of MSLK connection ids`, verified 309/309.

- `MSCN[len(MSUR) + MSLK.0x04]` is the connection's portal point: the portal quad's centre in xy within
  0.001 yd (32538/32538), on the edge.
- `MSCN[i]` for `i < len(MSUR)` is polygon i's centroid, computed on the final PM4 polygon (on trimmed polygons it
  is the trimmed shape's centroid, not the source WMO triangles': 607 of 633 checked) by **two routines**:
  - **triangles**: `(a + b + c) × 0.33333` (xyz) for 80% of the 3-vertex polygons (178345; 43179 exact, 59 other).
    The 0.33333 constant scales the stored coordinates by 1 − 10⁻⁵: this is the "shift", growing with the tile
    index (−0.0054 yd per tile in each stored axis: (−0.20, −0.26) on 48_37, (−0.10, −0.12) on 22_18, 0 on 00_00),
    the same for every object on a tile. On clean WMOs 596 of 603 triangles use it, whole WMO triangles and
    clipped ones alike, so the switch is the vertex count, not the source. The exact ones are 3.7 times as likely
    to have another polygon's vertex on an edge (35% against 9.6%): perhaps triangles that had a collinear corner
    when the point was computed.
  - **4 or more vertices**: the area centroid (89% within 0.006 yd, the float32 grain at these coordinates; 11%
    are 0.01–0.1 yd off, not explained by float32 shoelace or fan sums, by the vertex mean or by untrimmed source
    triangles). Its z is not the plane's height there (the polygons are not exactly planar): within 0.01 yd, the fan
    triangles from vertex 0 weighted by their xy areas give 81–83% on 32_23 and 46_52 (58% on 60_1), the plane at the
    area centroid 72%, the vertex mean 52–78%, the 3D area centroid 80%. Open.
  A few are far off: up to 28 yd on 22_18 and 10–20 yd on 23_18 and 31_22 (see `docs/PM4-odd-cases.md`).
  Which triangles use the exact centroid varies within objects, not between them: on 13 tiles, 58 objects have none,
  most have 10–30%, 22_18's largest WMO 87% (of 11123 triangles) and the M2 surfaces of 42_49 77%. On the clean test
  objects only 6 of 641 triangles do (none of the triangles the merge simulation reproduces), so the clean objects
  cannot tell what switches it.
  - **The exact mean marks a triangle made by a cut (working, 2026-12-06).** Every M2 triangle with a corner that is
    not a model vertex (tile borders apart) has the exact mean, every other one (a + b + c) × 0.33333: 32_23 152 of 154
    within 0.003 yd (13 cut pieces), 29_18 114 of 114, 29_19 50 of 51 (`verify.py`, `pm4diff.py --stage mscn`). In the
    parts of the MSUR list that hold the cut polygons ([MSVT, MSVI](#msvt-msvi): 32_23 0–75, 29_18 0–212 and 2214–2222,
    29_19 0–233) no triangle uses × 0.33333 (exact 9, 66, 54; neither 7, 1, 3). WMO triangles with the exact mean have a
    cut corner too (14 of 14 on 32_23, 600 of 610 on 29_18), but 116 and 583 WMO triangles with a cut corner use
    × 0.33333: WMO floors seem cut at two stages, the earlier one before the merge (whose output triangles use
    × 0.33333), and the exact mean marks the pieces of the later one. A marker for the WMO cut study.
  - The triangle test needs 0.003 yd: both points are float32, whose grain at stored y ≈ 17000 is 0.002 yd (with
    0.002 yd, 553 of 671 triangles on 32_23 passed; with 0.003 and the cut rule, 654).
- **4 or more corners, merged polygons (working, 2026-12-06).** The point is the centroid of the triangles the merge
  joined, weighted by their 3D areas, not the area centroid of the outline. On the WMO polygons the generator
  reproduces: xy within 0.006 yd 1541 of 1730 on 46_52 (outline 1331), 290 of 335 on 32_23 (275), 744 of 817 on 29_18
  (699); z within 0.01 yd 1538, 274, 671 (outline 1370, 252, 666). Weights by xy area do worse (46_52 1404), the fan of
  the outline from vertex 0 with 3D areas too (1444), a float32 accumulation of the sum changes nothing. The rest are
  0.01–0.02 yd off. On the M2 polygons (pieces as sources) xy 375 of 379 either way, z 335 against 329.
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
| 0x03 | walkable ground | every cell has normal z ≥ 0.6 on all ADT triangles crossing its interior (2435686/2435686) |
| 0x05 | too steep | an ADT triangle of the cell's 2 × 2-cell square is steeper than 53°; the rule below |
| 0x09 | liquid, deep enough to swim | 99.1% of liquid-type cells lie over MH2O (14 tiles); depth ≥ ~2.7 yd (1st percentile). Shallow water stays 0x03 (depth ≤ ~1.1 yd, 95th percentile) |
| 0x29 | liquid with an object in it | 93–98% of these cells have M2 collision below or across the water surface, against 13–25% of 0x09 cells. 0x20 is not the liquid type (types 2 and 5 both appear) and not MH2O "deep" (no deep bits set in these ADTs). On 32_23 they are the cells the object-cover rule below marks in the river (the waterwheel): liquid + cover gives 0x29 for 89 of its 168 cells and 0x11 (liquid missed) for 78. Working |
| 0x11 | ground covered by an object | **The cover rule below (2026-12-06): IoU 0.975 on 32_23, 0.974 on 20_38.** Earlier best match: M2 collision above ground − 1 yd at any height, xy footprint (19_39: IoU 0.71, recall 0.88, precision 0.79). Doodads changed since the bake limit the fit. **WMOs: taken from the WMO collision triangles, not from the PM4 polygons** (better on all 12 test objects: WG_Gate01 0.84 against 0.67, DSNightElfMoonwell 0.86 against 0.71, Redridge_Barracks 0.91 against 0.87; WG_Gate01's ramps have no PM4 floor but their ground is 0x11). By the height of the lowest WMO collision surface over the cell centre: 0–2.5 yd above the ground 98–100% marked, 3–4 yd 94%, 4–6 yd 80%, 6–10 yd 59%; just under the ground (−0.5–0) 33%. Working |
| 0x19 | liquid under an object floor (0x08 + 0x10, as 0x11 is ground under one) | 86–100% under MSUR polygons; M2 collision in only 16%. In the editor nearly every cluster is under a boat, dock or building that is no longer in the ADT, or never was (on 34_24 and 34_25, Undead Ziggurats with their slime-pool floors). Working |

**Steep rule.** The type is decided per **2 × 2-cell square**: each ADT cell (4 × 4 MPRR cells) has four, one per
corner, and each square holds exactly the two ADT triangles that meet at that corner. The square's cells are steep
(0x05) when either triangle has normal z < cos 53° = 0.6018, else walkable (0x03). Verified: 99.98% of the 0x03/0x05
cells on the 14 comparison tiles (2795386/2795927); on 27 tiles where the terrain matches the bake, the residue is
2292 cells whose normal z is 0.600–0.602 (height precision at the limit) and 513 walkable cells, 92% of them in
squares that also hold liquid or object cells. `pm4lib.quad_min_normal_z`.

- The threshold: steep squares reach normal z 0.60200 and walkable ones go down to 0.60172; 0.6018 (53°) splits
  them with 39 errors among the squares within 0.01 of it. 0.6 (53.13°), the earlier reading, leaves 570 steep
  squares on the walkable side.
- How it was found: the old per-cell rule (an ADT triangle crossing the cell's interior is steeper than 0.6) left
  0.6% of the cells as "extra steep", 96% of them next to a rule-steep cell, with no preferred direction. Counting
  triangles that touch a cell only at a corner explained them, but only for the 8 cells around each ADT cell's
  outer ring (97–99% steep when the touching triangle is) and never for the 4 centre cells (2%). That is the
  per-square rule. The user saw it in the editor first: red squares where only one of the square's two triangles
  is steep.
- Rejected on the way: vertex normals (MCNR, or smoothed from the heights), per vertex or interpolated (3× more
  false steep cells); a 2 × 2 or 3 × 3 morphological opening of the walkable cells (the 2 × 2 one explains 15% of
  the extras, all of which the per-square rule also explains).

The terrain triangulation is the ADT's (4 triangles per ADT cell, from each edge to the inner vertex). The
editor drapes leaves on it in 2-cell squares, whose diagonals follow those triangles: the same squares as the
steep rule.

**Object cover, bit 0x10 (working, 2026-12-06; `pm4gen.object_cover`).** A cell is covered when, for some placed object
(its collision triangles, M2 or WMO):

1. **band**: a triangle crosses the cell's column box, the full cell square from the ground height at the cell centre to
   2 yd above it (triangle–box overlap by separating axes, as in Akenine-Möller,
   [Fast 3D triangle-box overlap testing](https://doi.org/10.1080/10867651.2001.10487535), 2001); or
2. **inside**: the ground point at the cell centre is inside the object: an odd number of the object's triangles lie over
   the centre above the ground, and the first of them is up-facing (hit from behind). Per object, so overlapping objects
   do not cancel.

ADT terrain holes are always covered: 3328 of 3328 hole cells carry the bit on 60_1, 46_52 and 22_18 (`verify.py`).
How it was found, on 32_23 (7412 covered cells): a cell-centre test inside the triangles' xy projection gives IoU 0.74,
with rims missing all round the trees and eaves over-marked; the conservative column box with no height limit catches
every covered cell (recall 7412/7412) plus 2337 more. By the collision's height range in the cell, collision reaching from
the ground to 2 yd above is marked 99% of the time, collision wholly under the ground almost never (5 of 231), and
collision wholly higher than 2 yd is mixed (2245 of 3967) until split by the facing of the first face above the ground:
down-facing (a ceiling or eave seen from below) 0 of 282 on the houses, up-facing (the ground inside a closed shell)
228 of 230 on the barn. The parity test alone gives IoU 0.9745; the first-face condition adds 0.002 on 32_23 and takes
46_52 from 0.74 to 0.80 (one-sided overhangs). Bands of 1.75 and 2.25 yd and a lower bound of ±0.25 yd do worse.

| tile | IoU | file cells | generated |
|---|---|---|---|
| 32_23 | 0.975 | 7412 | 7510 |
| 20_38 | 0.974 | 22546 | 22942 |
| 60_1 | 0.930 | 24808 | 26233 |
| 46_52 | 0.796 | 33644 | 28693 |

(cells whose type has bit 0x10: 0x11 and 0x19; 0x29 has no 0x10 bit.) The big WMOs of 46_52 still lose 6000 cells.
On 32_23 the bake did not see 30 FENCE_GHOSTLANDS04 and 9 FENCE_GHOSTLANDS02 placements (no cover, no polygon) nor the 11
WestfallBarrel01 at scale 8714 ([Comparison sources](#comparison-sources-and-test-objects)).

**Liquid depth (open).** The swim threshold is not a clean depth: on 32_23's river the best single threshold on liquid
height minus ground at the cell centre is 1.8 yd and still misses 812 of 12672 cells over MH2O (6.4%), all on the shores;
on 31_22 and 23_18, 1.6 and 1.45 yd (0.6% and 0.1% wrong). Ground minimum, maximum or mean over the cell or its 2 × 2
square, the nearest ADT vertex, and offsets of the sample point up to a cell do not do better than 95.5% on 32_23.
The liquid height is `floor(4 × MH2O height)` on all three tiles. Type 0x19 is not reproduced: the tiles that have it
next to placed objects (48_39, 43_24) have objects tens of yards under the river bed, so their terrain changed.

**The quadtree builder (verified).** Rebuilding the minimal quadtree from the file's own cell types and liquid heights
gives identical nodes (`verify.py`, the ADT tiles; 32_23 too): chunk roots 0–255 in rows, then each root's subtree
depth-first with children allocated in quadrant order. MPRL records are listed in the depth-first order of the leaves
(502/502 files).

## Ground contacts: MPRL

| Off | Type | Meaning | Status |
|---|---|---|---|
| 0x00 | u16 | tile id `y << 8 \| x` | Verified 265/265 (community "zone id": refuted) |
| 0x02 | i16 | −1 | Verified |
| 0x04 | u16 | the MSUR polygon touched | Verified: always < len(MSUR); edge points lie on its edge; interior points lie inside it, at the ground height (0–1 yd above its plane) or on the water surface |
| 0x06 | u16 | 0x8000 | Verified |
| 0x08 | f32[3] | position, placement frame | Verified |
| 0x14 | i16 | the polygon's edge the point lies on; −1 for a point inside the polygon | Verified: 97.8% of 129,701 edge records lie on that edge within 0.05 yd. Values reach 15 (on polygons of up to 24 vertices); none is ≥ its polygon's vertex count |
| 0x16 | u16 | 0x3FFF when 0x14 = −1, else 0 | Verified 265/265 |

Each record belongs to exactly one MPRR leaf (the leaf's range). An MPRL record is a **terrain leaf → object
polygon connection**, and there are no record kinds beyond edge/interior: 0x02, 0x06 and 0x16 never vary (read
as one u32, 0x14 is the edge index, or 0x3FFFFFFF for an interior point).

**Position (verified).** At most **one record per (polygon, leaf)** (178588/178588 on all tiles). Take the leaf
cell whose centre is nearest the polygon's **MSCN point** (its stored centroid, with the triangle routine's
shift; for a 1 × 1 leaf, its only cell). When that centre lies inside the polygon it is the contact, an
**interior point** (0x14 = −1). Otherwise take the edge whose line the centre is **furthest outside of** (the
polygon as a set of edge half-planes) and drop a perpendicular onto that line, **not clamped to the segment**:
that foot is the **edge point**, with that edge's index. On ten clean tiles this places 98.1% of the edge points
(6125/6241, point and index) and 96% of the interior points within 0.02 cell. Weaker variants: the nearest point
of the polygon (clamped to the edges) 95.3%; the area centroid instead of the MSCN point loses 9 of 2121 cell
choices; first or last outward edge 91–93%. Edge points can therefore lie beyond their edge's end, on its line
(about 2% lie more than 5% of the edge length past an end). Every interior point off a cell centre is in a liquid leaf
(below): 48887/48887 on all tiles.

**Height and existence (working).** No contact ever attaches to a leaf under an object (0x11). In walkable
leaves (0x03, 0x05):

- **Interior points**: stored at the **ground height** of the cell centre (exact on clean terrain), and present
  when the polygon lies **0 to 1 yd under the ground** there (contact z − plane z runs 0.007–0.986 yd; 98%
  of such cells with a gap under 1 cell have one, 1044/1066). Where the polygon is above the ground, or more than
  1 yd under it, almost none (0.1–1%).
- **Edge points**: on the edge (plane height), present when the edge point lies from about **1.6 yd under to
  1.5 yd over the ground**: a step height, both ways (ground up onto the object, object down onto the ground),
  as the user predicted from the editor view. **Height (verified 2026-12-06):** the stored z is the plane's height at the
  foot when the plane is above the ground there (708 of 724 on 32_23), and the ground's when the plane is under it
  (`max(plane, ground)` at the foot; 32_23's ground has drifted ±0.2 yd since the bake, so only 85 of 294 are exact there;
  on 60_1, whose terrain is clean, every matched contact is exact, 283/283). **Existence (working):** feeding the file's
  polygons and leaves to `pm4gen.contacts`, the best rule so far keeps a candidate when the foot lies on the edge
  segment itself (95% of the real edge contacts, 34% of the false candidates), the edge has no MSLK link, the foot is
  within 2.5 cells of the chosen cell centre and −1.6 to +1.5 yd from the ground: Jaccard 0.56 on 32_23, 46_52, 60_1,
  20_38 and 31_22 (2556 found, 772 extra, 1257 missed). Contacts reach through walls: on the Westfall houses the ground
  cells outside connect to the floor polygon's edge 2–3 cells inside. Distance from the polygon or from its unlinked
  edges to the leaf does worse (Jaccard 0.37). Interior points: 0–1 yd under the ground keeps 680 of 773 with 17 extra. Along unlinked floor edges with walkable ground just outside,
  77–96% of the edge has a contact within 1 yd from −1.0 to +1.45 yd, then 32% at 1.50–1.55, 20% at 1.6,
  7% at 1.75, 2% at 2.0; below the ground 60% at −1.5, 20% at −1.7, 5% at −2.0. Reach: falls with the gap
  between the cell centre and the edge (57% within half a cell, 27% at 1.5 cells, 4% at 2.5). On unlinked edges
  (no MSLK) 76% of candidates within a cell and the step band have a contact, on seam edges (MSLK flag 0x01)
  26%: the rest of the rule is open.
- **In liquid leaves** the contact is on the water surface, not the ground: interior points off the cell
  centres, at the leaf's liquid height (within 0.2 yd, quarter-yard steps; 2492 points) or, in liquid leaves
  that store no height (0x09/0x29 on 48–49_39–40), at the MH2O height (713 points). These are where a polygon
  crosses the water line (Redridge_LumberMill's piers and the shore at −0.89 yd on 20_38). Edge points in
  liquid leaves stay on the edge.
- On near-vertical cliffs a contact can be many yards off the ground vertically and still touch it (user's
  check, 2026-12-05): measure the gap along the ground normal (`pm4lib.adt_normal_z`). Of the 18952 contacts in
  dry leaves, 584 are more than 2 yd off vertically; most are objects moved since the bake or such cliffs.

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

The recipe as far as the files pin it down. The subsections give the evidence; [Open questions](#open-questions)
lists what is still missing for a faithful generator.

1. **WMO floors.** For each placed WMO (MODF), group by group:
   1. take the collidable faces (`F_COLLISION`, or `F_RENDER` without `F_DETAIL`) and keep the walkable ones
      (normal z ≥ cos 53° = 0.601815); under the group's own liquid, also faces more than about 1.5 yd down
      (MSUR bit 0x04, 0x1C = the liquid height);
   2. remove covered floor: the kept walkable triangles are merged first (step 4), and each merged polygon loses what
      lies 0.1–2 yd under one of the WMO's own merged floor polygons (its least-squares plane), in model coordinates, as
      for M2s; the pieces are merged again; remove floor inside solids, and every step group the merge would make into
      a single polygon ([Removed floor](#removed-floor));
   3. cut floors where walls pass through them and at the ADT tile border ([Cuts inside floors](#cuts-inside-floors));
   4. merge into convex polygons of up to 10 corners, in WMO triangle order ([Merging](#merging));
   5. per placement, as for M2s (step 2): each polygon fanned from its vertex 0, placed in float32, cut by the other
      objects' merged floors, clipped to the tile and merged with the M2 merge ([How the generator was
      built](#how-the-generator-was-built)).

   The vertices are the WMO's own vertices placed by MODF (`world = Rz(rot[1] + 180°) · local + position`): for
   GuardTower, MSVT matches WMO vertices within 0.001 yd for 98–100% of them. Area check: WG_Wall01 MSUR 381.6 yd²
   against 381.5 for its walkable triangles; GuardTower 3600 against 3609. The WMO's own doodads (MODD) are not used.
2. **M2 floors.** The walkable collision faces of the ADT's M2 placements (MDDF, full rotation, float32 stored
   coordinates), as class 3 polygons with key 0: triangles under 1 yd² dropped first; each cut away where one of the
   model's own merged floor polygons (its least-squares plane) is 0.1–2 yd above it, then where one of the other
   objects' merged floor polygons is, lowest first (a cut that would take away less than 0.005 yd² is skipped); the
   pieces clipped to the tile; then the same directed merge, refusing corners that bend inward by more than
   0.2 mm; polygons under 0.01 yd² dropped; lone polygons are kept, rule 2 does not apply ([M2 floors](#m2-floors)). Cut polygons are written at the front of the list, in reverse
   ([MSVT, MSVI](#msvt-msvi)).
3. **Plane.** The polygon's Newell normal, and d through its vertex 0.
4. **Adjacency.** MSLK links per edge (full share: flag 1), portals on partly shared or stepped edges (2-yard
   quads; steps up to 1.95 yd), connection ids shared by both directions, linking also across objects and states.
   Cross-tile links address the neighbour file's MSUR index. In a polygon's window the flag-1 links come first, then
   the others by edge; connection ids in order of first use. Flags from geometry ([MSLK](#mslk-20-bytes-polygon-adjacency));
   which candidates become links is open.
5. **Graph points.** MSCN: polygon centroids (triangles: vertex sum × 0.33333, the exact mean for pieces made by a
   cut; others: the 3D-area-weighted centroid of the triangles the merge joined), then portal centres in connection-id
   order.
6. **Terrain.** Per 1.04-yard cell of the ADT surface: type from slope (per 2 × 2-cell square, steep when one of
   its two ADT triangles is steeper than 53°), MH2O liquid and depth (swim threshold between ~1.1 and ~2.7 yd),
   object collision over the ground or the liquid (0x10: within 2 yd above the ground in the cell's column, or the
   ground inside the object; ADT holes) or in the water (0x20). Then a minimal quadtree per ADT chunk, merging aligned
   squares of one type, nodes written root-first (256 chunk nodes, then each subtree depth-first).
7. **Contacts.** MPRL: for each walkable terrain leaf and each polygon within reach, one point: the leaf cell
   nearest the polygon's MSCN point; that centre if inside the polygon, else its perpendicular foot on the line of
   the edge it is furthest outside of. Inside the polygon it is kept at ground height when the polygon is 0–1 yd
   under the ground; on an edge, when the edge is within a step (about ±1.5 yd) of the ground (stored at the higher
   of plane and ground); in liquid leaves, on the water surface. Listed in that leaf's range, leaves in depth-first
   order.

### How the generator was built

A reconstruction from the evidence (2026-12-07), each step tested against the files. Scores are matched WMO polygons
(32_23 / 29_18 / 29_19 / 46_52 / 60_1; the file has 1349 / 5734 / 766 / 9189 / 1048).

**One merge, one cut, two stages.** The tool has one directed merge (convex, up to 10 corners, receivers in list order,
straight corners dropped, refusing a corner that bends inward by more than 0.2 mm) and one cut (subtraction of what lies
0.1–2 yd under a cutter polygon's fit plane, cutters lowest first for other objects, cuts under 0.005 yd² skipped).
They run in two stages:

1. **Per model, in model coordinates, WMOs only** (computed once, shared by every placement): merge the kept walkable
   triangles per group, cut the merged polygons under the WMO's own merged floors, merge the pieces.
2. **Per placement, in float32 world coordinates, every object**: a triangle list is cut under the object's own
   merged floors (M2s; a WMO did that in stage 1) and under the other objects' merged floors, clipped to the tile and
   merged. For an M2 the list is its walkable triangles of 1 yd² or more; for a WMO it is the stage-1 polygons, each
   triangulated as a fan from its vertex 0.

This explains why WMO polygons look merged twice with a fan in between (the fan is how stage 2 gets triangles from
stage 1's polygons), why M2s show no fan (their input already is triangles; fanning their merged floors: 32_23 527,
29_18 203 against 530 / 213), and the quads the 3.3.5 mesh splits along the other diagonal. Tested one step at a
time, each prediction holds (clean runs, every other flag at its default):

| step | 32_23 | 29_18 | 29_19 | 46_52 | 60_1 |
|---|---|---|---|---|---|
| fan and merge after stage 1 (model coordinates, WMO merge) | 860 | 1953 | 292 | 5873 | 1003 |
| the stage-2 merge is the M2 merge (0.2 mm) | 865 | 1974 | 293 | 5874 | 1003 |
| the stage-1 merges are the M2 merge too | 863 | 1980 | 290 | 5884 | 1003 |
| the fan triangles clipped to the tile before the merge | 860 | 1959 | 290 | 5875 | 1005 |
| all of these, placed in float32 | 876 | 2025 | 291 | 5923 | 1001 |
| and cut by the other objects' merged floors | 876 | 2199 | 326 | 5926 | 1001 |

The last row is the generator now (`pm4gen.WMO_CLIP_FIRST`, `WMO_FINAL_SNAP32`, `WMO_FINAL_STRAIGHT`,
`WMO_MODEL_STRAIGHT`, `WMO_OTHERS_CUT`). The other-object cut shows on 29_18 and 29_19, where FARM and HumanTwoStory
placements stand close together: on 29_18, 36 of 42 placements gain (HumanTwoStory 1092742 71 → 91 of 242).

**Variants that do not fit** (32_23 unless noted):
- WMO faces as authored n-gons: the stage-1 polygons fanned and the fan triangles cut, then merged once (836); with the
  fan-and-merge after (802).
- The merge keeping the receiver's vertex 0 even when it becomes straight: 847 (fan after), 733 (no fan).
- Stage 2 merging across WMO groups: 856.
- The WMO's own cutters built with the M2 merge: 874 (876).

**Open in this picture:** M2s are cut under their own merged floors in stage 2 (float32 world), WMOs in stage 1 (model
coordinates); whether stage 1 also ran for M2s is untested. The trims along walls and the step-group rule belong to
stage 1. The MSCN point of a stage-2 polygon follows the stage-1 polygons wholly inside it (436 of 515 within
0.006 yd on 32_23).

The internal `.dat` terrain (community draft `dat-draft.md`): its height grid is the ADT's (129 × 129 outer
+ 128 × 128 inner per tile, 4.1667 yd spacing, heights in inches). MPRL interior points sit exactly on the
ADT triangles, so the bake used the same heights or ones equal to them where objects stand.

### Comparison sources and test objects

**What to trust (user, 2026-12-05).** Only the Cataclysm split ADTs in the development folder are a reliable
comparison source. The WotLK models are right for most objects, but some changed since the bake (small boats, dock
pieces). Compare only objects that the Cataclysm ADTs place and that still match their WotLK model. The user's
editor loads "restored" ADTs with missing objects put back, so what it shows can include objects that are not in
the `_obj0`.

**Original tiles.** 29_18, 29_19 and 32_23 have their original object placements; rules are checked there first.
Matching is judged by whether each PM4 corner lies on a collision face of the placed model (3 cm); "corner on a
model vertex" undercounts, since floors are cut (roofs at every dormer and chimney: 50% of HumanTwoStory's corners
are vertices, 97–100% lie on its faces):

- all 56 WMO placements with polygons match, 0.91–1.00 (FARM.WMO and HUMANTWOSTORY.WMO on 29_18/29_19, five FARMs
  straddling the two tiles; the Westfall buildings and WetlandsFootbridge01 on 32_23). The two BleachersWood02 on
  32_23 have no polygons;
- M2 floors: with the placement's **full rotation** (2026-12-06), every class-3 corner of 32_23 lies on a placed M2
  (1326/1326), 190 of 228 on 29_19 and 569 of 617 on 29_18. Before, with the yaw alone, 0.99, 0.75 and 0.49: the
  "changed" Redridge dock pieces, fallen trees and wagons were the tilted placements. The rotation is
  `world = Rz(rot[1] + 180°) · Ry(rot[0]) · Rx(rot[2]) · scale · local + position` (`models.rotation`; the six other
  orders and signs tested put 6–129 of the 310 corners near the tilted M2s of 29_18 on the faces, this one 249);
- **M2 scales were re-quantized (2026-12-06).** The bake used scales the Cataclysm `_obj0` does not store: fitting a
  scale factor per placement to the file's corners gives factors that depend on the stored value, not the model
  (TirisfallGladeCanopyTree02 at 225: ×0.9984, at 234: ×1.0028; WinterSpringTree02 at 1002: ×1.00095 on all 20, at 849:
  ×0.99995 on all 25), i.e. original scales such as 224.64, 234.66 and 1002.95 in 1/1024 units. Comparisons of scaled M2s
  need `pm4diff.py --refit-scale` (a correction of the comparison source, not a rule): on 29_18 it takes the exactly
  reproduced M2 polygons from 114 to 202 of 232;
- not baked: the 39 FENCE_GHOSTLANDS fences of 32_23 (no polygon on their 300 walkable triangles, no terrain cover) and
  its 11 WestfallBarrel01 at scale 8714 (10 inside the windmill caps, uid 1103920 on the ground at (4731.0, −100.6,
  277.0)): no polygon on their 24 yd² tops, no cover under the one on the ground. Either added after the bake or ignored
  by it; `pm4diff.NOT_BAKED_*` leaves them out. **Not a scale limit** (2026-12-06, every tile with an `_obj0`: an M2
  counts as baked when a file class-3 corner lies within 0.05 yd of a corner of its generated floors): large M2s of
  other models are baked, DarkIronThrone 45 of 45 at scales 9338–14714, AquaductStone_LongPillar 4 of 4 at 8714 (the
  barrels' own scale), the Un'Goro crystals 13 of 13 at 9166–13070. Baked share per scale band: 82–92% up to 8192,
  53 / 73 at 8192–12000, 51 / 65 at 12000–20000, 1 / 47 above 20000. The unbaked large ones are whole models, each
  found only at large scale: WestfallBarrel01 0 / 14 (32_22 and 32_23, all at 8714), Harpoon01 0 / 45 (19199–23736),
  AquaductStone_Pillar1 1 / 11, DuskwallowStoneWallPost 0 / 6, AhnQirajSconce01 0 / 4, Barrel01 0 / 1 (27538). Reads as
  models that had no walkable collision in 2005, not a size cut-off. ElwynnTreeCanopy01 was baked (it covers its cells) but its 1.9 yd² tops
  are made of triangles under 1 yd² ([M2 floors](#m2-floors));
- **Reference filter (2026-12-06, `pm4diff.reference_m2s`, used by the floors stage).** Models whose data differ from
  the 3.3.5 files are not references and are left out on both sides of the M2 floor score. A file class-3 polygon is
  explained by an M2 when all its corners lie within 3 cm of that M2's placed collision faces (cut corners lie on the
  faces too); an unexplained polygon goes to the M2 whose faces are nearest. An M2 is a reference when it explains at
  least 95% of its polygons; 'model changed' when not (its polygons leave the score); 'no file polygon' when floors are
  generated for it but the file has none (its floors leave the score). With the scale refit: 32_23 44 references, none
  left out; 29_19 35, none; 29_18 75, and the 32 ExcavationRopes left out (no file polygon). Without the refit it also
  catches 12 re-quantized WinterSpringTree02 on 29_18. A bounding-box attribution does not work: the windmills and the
  lighthouse, and neighbouring tree canopies, hold each other's polygons in their boxes;
- 29_18 and 29_19 have only `_obj0` and `.pm4` files, no terrain ADT, but their MPRR has walkable and steep cells
  (0x03/0x05), so there was terrain at the bake. Reachability from the ground cannot be tested there.

**Terrain-checked tiles (merge study).** Every ordinary WMO floor on 46_52 and 60_1: each of the 13 MODF rows has a
distinct height key in MSUR and every MSUR key has a placement. Of the unique corners counted per placement,
19,154/19,187 on 46_52 and 1,284/1,284 on 60_1 match a placed collision vertex within 0.006 yd or lie on a placed
upward face within 0.04 yd. 46_52 has no MDDF rows; the only MDDF on 60_1 is a smoke emitter with zero collision
triangles. The ADT predicts all 228,500 and 237,336 dry walkable/steep cells, and across 110 and 206 dry interior
MPRL contacts the largest height errors are 0.02876 yd and under 0.00001 yd. 49_28 and 49_30 lack a comparable
terrain check and are left out of these scores.

**Test objects, simplest first.** Only 15 placed WMOs (of 280 with PM4 floors on tiles that have both a terrain ADT
and an `_obj0`) have 90% or more of their polygon corners on WMO vertices; the others need the face check above.
A tile's terrain is usable when its walkable/steep cells (MPRR 0x03/0x05) agree with the 53° rule on the current
ADT: 0.9999–1.0000 on every tile checked here, 20_38 included. (Interior contacts on the ADT are not a terrain test:
the lumber mill's lake gives 20_38 900 water-surface contacts.) By complexity:

| Step | Objects | Merge reproduced |
|---|---|---|
| Lone exterior, flat ground | TaurenTallHut (40_16, on stilts), WG_Gate01 (00_00), WG walls (00_00), TrollTentDesert01 (36_24), DSNightElfMoonwell (1_1, with liquid) | 12/12, 7/7, 239/288, 32/36, 89/139 |
| Small interior | BlackrockOrcTwoStory (35_22), HighElf_SmallHouse01 (48_37), ND_Nerubian_Temple03 (29_41) | 48/54, 96/106, 98/126 |
| Buildings with clipping | GuardTower (49_28), Westfall_HumanTwoStory (32_23) | 151/214, 97/202 |
| Interior rooms, one model three times | Duskwood_Barracks (48_18), Human_Barracks (48_37), Redridge_Barracks (50_29) | 403/610, 475/723, 458/723 |

The table's numbers are for growth by lowest triangle index (the first simulation). 48_18's terrain does not match
its objects (floors 172 yd under the ADT), so it is left out of ground tests.

### Source faces and groups

**Source faces (verified).** The floors come from the client's collidable faces: `F_COLLISION`, or `F_RENDER`
without `F_DETAIL` (the test in `MapObjRender.cpp`), from MOVI/MOPY directly. Invisible collision-only faces
(material 255) count; the BSP's face list (MOBR) adds nothing, since it references every face (158844 of
158844 on ten objects, detail faces included) and the queries filter by flag. Adding the render + detail faces
(0x24, 0x25, 0x64, 0x65) makes 8400 extra floor polygons on the 16 objects and loses 195 matches. No polygon is
steeper than 53° (the lowest normal z of 517744 polygons without bit 0x04 is 0.60182).

**WMO groups.** The bake worked on the split groups, as the client has them: PM4 polygons stop at portals like the
groups do (2 of 880 polygons on five multi-group buildings pass through a portal opening, and 4 of the Westfall
house's 186 span two groups). Single-group buildings (lumber mill, stable) miss as often as multi-group ones.

**Exterior transitions (checked).** Interior groups with a portal to an exterior group behave like the others. On
eleven buildings (portal links from MOPT/MOPR and the group headers), matched polygons: exterior groups 74%,
interior groups with an exterior portal 69%, interior-only groups 64%; removed walkable area 5.7%, 7.2%, 6.3%. At
the doorways floor is kept up to the portal: 93% of the floor within 0.5 yd of a portal plane is kept, as away from
portals (93.5%; 95–98% at 0.5–3 yd), and polygons with a corner on a portal match as often as the rest (74%, 68%).
The polygons on the two sides of a doorway are linked like any seam: 162 of 166 polygon edges inside portal
openings carry an MSLK link to the other side (122 flag 0x01, 37 flag 0x02, 3 flag 0x04); the other 4 have no
floor beyond them.

**Not used.** The WMO's own BSP (MOBN/MOBR): every merged polygon lies in one BSP leaf, but so do all neighbouring
triangle pairs, so the leaves split nothing. The WMO's doodads (MODD): on the three original tiles, 242 doodads
with collision (default set plus the MODF set) match no class-3 corner at all. Doodads and the ADT terrain cut
nothing (4 of about 7400 corners on 32_23, 20_38, 31_23 and 48_39 lie on the ground, all on moved shipwrecks or a
log machine).

### Removed floor

Some walkable collision floor gets no polygon: 0.1% of GuardTower's walkable area, 4–5% on the Westfall buildings
and the Redridge lumber mill (sampled at 4 points per yd², a point counted as kept when any PM4 polygon of the tile
covers it). Before the step-group rule was found, by area on 13 buildings: whole connected pieces dropped 67% (1682
yd²), trims (triangles partly kept) 27% (669 yd², 63% explained by the first two rules below), whole triangles
inside kept pieces 6%. Three rules explain most of it; `wmo_floors.py` measures the first two, `walk_groups.py` the
third.

**1. Covered floor (verified; the cut: working, 2026-12-06).** Floor with a **walkable face less than 2 yd above it**
is removed. In the generator this is now the M2 cut ([Cuts inside floors](#cuts-inside-floors)): the cutters are the
WMO's own merged floor polygons with their least-squares planes. Found by
another agent (floor edges that follow the line exactly 2 yd under a sloping walkable face, the side with more
room kept); checked here by casting straight up against the walkable faces only. On 12 objects it accounts for
916 of 7335 removed sample points and wrongly removes 56 of 87307 kept ones (Westfall_HumanTwoStory 212/282,
Westfall_Stable 207/307, Westfall_Barn 165/509, GuardTower 16/18; 1.8 yd: 826/49, 2.2 yd: 946/113). Only
walkable faces count: a headroom limit against any geometry fails, since kept floor under leaning walls has
0.01–0.5 yd of room (257 sample points on GuardTower).

**2. Inside solid geometry (working).** From 0.5 yd above a floor point, cast 8 horizontal rays: when 6 or more
first hit a face from behind, the point is inside a closed solid (under a wall, a bench, a bed). On nine
buildings this flags 1498 of 4286 removed sample points and 1.8% of kept ones; with rule 1 (mostly the same
points: solids with a walkable top) 1557 removed (36%). The rest of the removed floor sits in strips along walls
and under ceilings less than 1 yd up, where as much floor is kept as removed. Once rule 1 cuts exactly, dropping
whole triangles by this test costs more than it gains (32_23 716 polygons without it, 692 with it; 46_52 5374 against
4526), so the generator leaves it out. Cutting each piece along the planes of the walls that cross it and dropping
the parts the test calls inside is worse too (32_23 664–679, rays from 0.05, 0.5 or 1 yd, 6 or 8 rays of 8). Across
objects it fails too: the roof of WestfallShed 1113214 runs through the HumanTwoStory's wall, and the test calls all of
it inside (8 of 8 rays), while the file keeps all of it but the strip under the wall top ([M2 floors](#m2-floors)).

**3. Lone polygons (working; `walk_groups.py`, checked in `verify.py`).** Join the walkable pieces of an object
(walkable triangles sharing edges) into **step groups**: a point of one within **0.5 yd** in xy of a point of the
other, at most **1.6 yd** higher or lower, with no collidable face across a level segment 0.6 yd above the higher
point; the terrain counts as one more node. **A group that the merge makes into a single polygon is removed**;
groups of two or more polygons are kept. Per group, floor removed by rules 1–2 left out, on the three original
tiles (58 WMOs) and the 11 test objects:

| group | kept | dropped |
|---|---|---|
| one polygon | 4 (27 yd²) | 125 (1411 yd²) |
| two one-polygon pieces | 1 (187 yd²) | 3 (217 yd²) |
| one piece of two polygons | 53 (663 yd²) | 2 (4 yd²) |
| three or more polygons | 262 (92518 yd²) | 2 (37 yd²) |

On 32_23 alone (`verify.py`): 12 of 13 one-polygon groups dropped, 39 of 41 larger groups kept.

- **The limits are measured.** The step is between 1.59 and 1.62 yd: at 1.6 the barracks' 5.9 yd² pieces (their
  neighbour 1.59 yd away) join a group and are kept, as in the PM4, while the outer battlement tops (1.62 yd above
  the floor beside them) stay alone and are dropped; at 1.65 the 24 battlement pieces join the walkway and the rule
  fails on them. The gap is between 0.25 and 0.70 yd: at 1.0 yd, one-polygon pieces 0.70–0.93 yd from another
  floor (a Redridge_Barracks pair, five BlackrockOrcTwoStory pairs) count as joined but are dropped; at 0.25 yd,
  20 kept pieces fall out of their groups. The PM4 links (steps up to 1.95 yd, the 2 yd portal height) are made
  later with a looser height limit; links were not the test.
- **The wall test.** A level segment above the higher point, not a slanted one between the two lifted points (that
  cuts through the riser of every step, so stair landings found no neighbour), and many candidate pairs per piece
  pair (the closest ones are often blocked). With both, the HumanTwoStory landings on 29_18 (4.2, 1.2, 0.9 yd², the
  same on every copy) join their floors and are kept, as in the PM4 (polygon 4667 at 413.03 links to 4658/1790 at
  411.61 with flag 2). Without any wall test, the barracks' crenel floors pair with the battlement tops through the
  parapet.
- **Exceptions.** Kept one-polygon groups: GuardTower's two 9.2 yd² tops (their nearest floor 1.83 yd down, linked
  in the PM4), a 5.1 yd² lumber mill piece, a 3.9 yd² Westfall_Barn piece. Dropped groups of several polygons:
  WG_Gate01's ramps (grouped only through the terrain; see below), the two Nerubian pairs at z 47 (two one-polygon
  pieces of 11.7 yd² touching at one corner, 0.10 yd of contact, MOPY 0x60; the kept pair at −26 also touches at
  one corner, 0.25 yd, MOPY 0x48), two 1.8 yd² open-sky pieces on Westfall_Human_Farm, a 15.3 yd² HumanTwoStory roof
  top (four polygons, open sky) and one four-piece group of barracks floor at z 175.9 (21.5 yd²).

**Case studies.** The cases that led to rule 3, with places to look at in the editor:

- **Barracks battlements (verified, a clean pair).** Identical 2.8 × 2.0 yd squares (2 triangles, MOPY 0x20, local
  z 24.83) in four rows along the two long walls. The two **outer** rows (local |y| 25.6–27.6) have no floor, the two
  **inner** rows (|y| 14.4–16.6, along the main roof) are kept: 12 and 12 squares on each of the three barracks,
  whatever the triangle order (`verify.py`: 60/60 triangles each way; outer tops alone and inner tops in the roof's
  group, 40/40 each on Human_ and Duskwood_Barracks). Same group, flags and material, open sky over both. An outer
  square drops 1.62 yd to the floor beside it and 2.27 yd outside; an inner square goes down 1.35 yd to the walkway
  over a sloped 0x60 face. In the editor (user): the inner squares are linked to the roof by portals, the outer ones
  are a drop to the terrain. Look at: Human_Barracks (48_37, uid 1138381), dropped square (−3113.1, −8888.2, 194.8),
  kept square (−3114.7, −8875.9, 194.8).
- **Nerubian balconies.** ND_Nerubian_Temple03 (29_41) has two 318 yd² invisible collision squares (MOPY 0x08) at
  z 15 (−5202.5, 1186.6; −5248.2, 1206.0): the side balconies, one polygon each, 11.3 yd from the next floor, dropped.
  The user confirms they cannot normally be reached. The floating obelisk over each is part of the WMO mesh:
  collidable faces (MOPY 0x60, materials 6 and 11), an inverted pyramid whose down-facing sides are 1.7–7.5 yd over
  the balcony and cover 25% of it (not walkable, so rule 1 does not fire). The temple's 1465.9 yd² roof, also out of
  reach, is many polygons and kept, as are the barracks' four tower roofs (345.8 yd² each, 7.5 yd from anything).
- **WG_Gate01's ramps.** Two 85 yd² ramps (four invisible collision-only triangles, MOPY 0x08, material 255, normal
  z 0.72–0.73; the visible ramp faces are 0x24, not collidable) are dropped at every height: they dip up to 0.7 yd
  under the terrain and rise 1.8 yd above it, 22 × 2.8 yd each. The ground under them is marked covered (0x11: 178 of
  240 sample points), so the bake saw them when it marked the terrain. Each is one polygon; they join a group only
  through the terrain. The gate is a destructible building with only its state 0 baked
  ([Destructible buildings](#destructible-buildings)); its top (7 polygons at z 51.97) is kept. Floor at terrain
  level is otherwise kept: on the 15 test objects 95–100% of walkable floor area in every band from 1 yd under the
  terrain to 2 yd over it.
- **The barracks' narrow strips.** 0.65–0.70 yd wide raised strips along the ground floor's outer walls, 0.78 yd above
  the room floor, 3.75 yd under the ceiling (an invisible 16.7 yd² collision strip and visible 11.6 / 6.4 / 4.9 yd²
  ones), mostly dropped; identical strips one storey up (3.3 yd²) are kept on all three barracks. Look at:
  Human_Barracks, dropped strip (−3118.2, −8886.4, 168.86), kept upper strip (−3118.7, −8843.1, 177.68). With
  rule 3 they sit in the ground floor's group, so they are among the open cases below.

**Still open.**

- **MOPY 0x40.** The client ignores faces with MOPY flag 0x40 in walkable-only world queries
  (`CMapObj::CreateWmoIgnoreFlags`, `WORLD_QUERY_WALKABLE_ONLY`), and walkable 0x40 faces are mostly dropped: 0x60
  faces lose 88% of their area and 0x48 faces 26%, against 1–8% for flags without 0x40. Not a rule as it stands:
  47 of 115 walkable 0x40 triangles are in polygons, with the same slopes (0.602–0.642) and neighbours as the dropped
  ones. The Tauren hut's six big roof triangles (normal z 0.603–0.604, 0x60) are dropped while their 0x20 neighbours
  stay. FARM.WMO's 1.9 yd² piece, dropped on all 34 copies while it is in a large group, is three 0x60 faces at the
  slope limit (normal z 0.602–0.62) and a flat 0x08 strip 0.35 yd wide.
- **Narrow and low pieces.** A whole piece is dropped when no point of it has 1.5 yd of room above (against any
  geometry): 43 of the 86 dropped pieces on seven buildings, with 4 of 204 kept pieces wrong. The barracks' strips,
  WG_Wall02D's two 1 × 3.6 yd strips (geometry 1.6 and 2.4 yd above), TrollTentDesert01's 0.25 yd² peg tops and the
  Westfall barn's post tops. Some of these may now be rule 3; not re-measured. A clean pair on Westfall_HumanTwoStory
  (32_23 uid 1113033, `camGoto 4612.0 -362.0 287 0 -60`): two ledges at z 277.87 along the same wall, both with
  1.93–1.98 yd of room up to the faces above and both in the ground step group. The file keeps t1782 + t1783 (polygon
  1049, 0.33 yd wide, group 3, MOPY 0x08) and drops t541 + t707 and t558 + t559 (0.23 and 0.30 yd wide, 1.4 yd² as
  one polygon, group 0, MOPY 0x20); the generator keeps both. This ledge also decides the cut of WestfallShed 1113214
  ([M2 floors](#m2-floors)).
- **Trims along walls.** Below ([Cuts inside floors](#cuts-inside-floors)).

**Ruled out for whole pieces** (2026-12-05, 17 objects, 2615 yd² dropped against 55717 kept):

- **Reachability alone.** With 1 yd / 1.5 yd groups and the terrain as the source, 98% of the reachable area is kept
  but so is 86% of the unreachable area (roofs, wall tops). On 32_23 the MSLK link graph has 221 components, and 156
  of them (9616 yd², against 3729 yd² for the rest) touch neither the ground (MPRL) nor another tile. Falling from
  any height changes little (14 more kept pieces, 723 yd², and 6 more dropped ones, 74 yd², become reachable).
- **Size**, of pieces or of step groups (no area threshold: the balconies, 318.4 yd², are dropped and the tower
  roofs, 345.8 yd², kept), and island size in the final mesh (it keeps link islands down to 0.01 yd²: 116 under
  2 yd² on 48_37).
- Among unreachable pieces: the perimeter (rising into a wall 0.22 vs 0.24, dropping away 0.75 vs 0.75, dropped vs
  kept, by area), face flags and material (MOPY 0x08 with material 255 is the largest share of both), slope (flat
  open tops are kept too: GuardTower's 8.7 yd² tops, WG_Gate01's 193.5 yd² top).
- WMO group flags (no group has 0x80 "unreachable"), the MOHD and MOGI bounding boxes (every dropped piece is inside
  both), the WMO's BSP (descending MOBN from 0.05 yd above any walkable triangle reaches a leaf whose MOBR list holds
  that triangle, dropped and kept alike).
- An agent footprint (a disk of radius 0.3–1.25 yd fully supported within a 1–2 yd step) or a clearance radius
  from the piece's borders: at every radius as much kept floor fails as dropped (r 0.5: 277 yd² of 2239 dropped
  caught, 1167 yd² of 55717 kept wrongly). The kept gutter round the barracks roof (123.6 yd², 0.8 yd wide, 0.7 yd
  of room) is narrower and lower than the dropped wall strips.
- Render-only faces as cover (a non-collidable face less than 2 yd above: 15% of removed points, 2.9% of kept; 45%
  of the HighElf house's kept floor is under its canopy); a coincident down-facing face (zero-thickness floors: 15%
  of removed points against 0.6%, but these are tower stairs with 1.1–1.4 yd of room, and the Tauren hut's deck is
  kept with 95% of its floor double-sided).

### Merging

Studied on placed WMOs whose PM4 floors still match the WMO (`wmo_floors.py`, then `wmo_floor_merge.py`). The
cleanest are the Wintergrasp walls on 00_00 (WG_Wall01C, WG_Wall01D, WG_Wall02D): every polygon corner is a WMO
vertex. Polygons run counterclockwise viewed from above.

**The current model: a directed merge (working).** For a convex pair of adjacent source triangles, measure each far
corner's perpendicular distance to the other triangle's plane. In 1,860 of 1,862 identifiable merged quads on the
terrain-checked tiles the smaller distance is at most 1/6 yd (the other two are within 0.000019 yd of the limit and
pass when measured on the stored PM4 corners); all 1,351 convex pairs emitted as two separate triangles exceed it
(smallest 0.167127 yd). In 91 merged pairs only the later triangle's plane accepts the earlier one, and in 90 of
those the quad starts at the later triangle's first vertex. The simulation visits faces in MOVI order and tries the
receiving polygon's edges in cyclic order from vertex 0; a previously visited polygon stays available to be
absorbed; every corner of the donor must fit within 1/6 yd of the receiver's current Newell plane through vertex 0;
the receiver keeps its order after the splice. It merges within one WMO group, checks convexity in horizontal
projection and drops corners within 0.001 yd of the segment between their neighbours (fitted). The two-triangle test
has stronger support than its extension to larger polygons. M2 floors are merged after placement, on float32 stored
coordinates, and refuse a corner that bends inward by more than 0.2 mm; WMO floors look merged in model coordinates
([M2 floors](#m2-floors)).

| Tile | Recorded floors | Previous merge | Directed merge | After clipping to the tile |
|---|---:|---:|---:|---:|
| 46_52 | 9,189 | 4,536 | 4,834 | 4,968 |
| 60_1 | 1,048 | 871 | 906 | 950 |

A match requires the same number of corners, the same winding and every corresponding XYZ position within
0.006 yd, one-to-one, initially allowing a cyclic shift. All 5,740 directed-merge matches before tile clipping also
start at the stored vertex 0. Of the remaining 4,319 unmatched floors, 3,679 have a corner away from a tile boundary
and farther than 0.006 yd from every source vertex: merge order or plane tolerance cannot produce those corners, so
the open part is the cuts ([Cuts inside floors](#cuts-inside-floors)).

**Reconstructing the overlap fragments.** The `--overlap footprint-first` experiment visits the
other merged walkable floors of the same WMO in source order. It splits the lower floor against each
vertical side of the upper footprint, starting at its vertex 0, then against the two height planes.
Each split saves the outside piece and passes the inside piece to the next plane. Pieces from the
same lower floor can subsequently merge across shared edges. A cut must cover at least 0.01 square
yards and reach a vertical gap of 0.031 yd. These guards are empirical.

| Tile | Recorded | Tile clipping alone | Height planes first | Footprint sides first | Footprint-first predictions |
|---|---:|---:|---:|---:|---:|
| 46_52 | 9,189 | 4,968 | 5,604 | 5,979 | 11,918 |
| 60_1 | 1,048 | 950 | 959 | 984 | 1,136 |

Processing the footprint first recovers 400 more complete rings than changing only the plane order.
Relative to tile clipping alone it gains 1,103 matches and loses 58. The extra vertices created on
intermediate outside pieces therefore explain some recorded subdivisions. The selection of blockers
and the recombination of fragments are still incomplete. Across both tiles, 6,963 of 13,054 predicted
rings match, compared with 5,918 of 9,185 before carving. Use `--overlap height-first` for the
controlled comparison. Both modes use WMO geometry and the ADT placement to make predictions.

**Earlier experiments (first simulation, `wmo_floors.py`).** MSUR order followed seed order in 586/592 adjacent
matched pairs, and vertex 0 matched the earliest triangle's first vertex in 561/598 rings (the later-receiver cases
above explain the rest). Growth across the polygon's **own edges in order from vertex 0** (the first edge with an
acceptable neighbour wins; lowest triangle index only among triangles on the same edge), while:

- it stays **convex** seen from above, with a tiny tolerance: a corner may bend inward by a sine of about 0.001
  (0.06°), and such corners are kept (the barracks' stair and ramp polygons bend in by 8×10⁻⁵ to 3×10⁻⁴). On the 16
  objects: strict 2343 matches, 0.0001 2375, 0.001 2467, 0.002 2472, 0.005 2449, 0.01 2428; a distance tolerance
  peaks lower (0.002 yd: 2462). Only the WG walls lose with any tolerance (WG_Wall01C 79 → 76);
- it has **at most 10 vertices** once collinear vertices are dropped (a few polygons elsewhere have up to 24).
  Collinear vertices are dropped even when a neighbour has a corner there (T-junctions are not kept; MSLK's partial
  links cover them);
- its corners stay within about **0.08–0.1 yd of the plane** (Newell normal through the seed's vertex 0). Triangle
  normals do not matter: merged triangles differ by up to 33°. Sweep on the walls (matches of 288): 0.05 yd 222,
  0.08 239, 0.1 230, 0.15 208, 0.2 188. The 1/6 yd pair rule generalised to a growing polygon does as well (walls
  238/288, buildings 371/603).

Edge-order growth gives 2343 of the 16 objects' 3427 polygons (2284 by lowest index), 2467 with the convexity
tolerance (the barracks 439, 497 and 498, 69%). **The barracks experiment** led to it: Duskwood_Barracks,
Human_Barracks and Redridge_Barracks have the same rooms in **different triangle orders**, and their PM4 floors
differ exactly where the orders differ (group 3: Duskwood's seed t560 = (A, B, D) joins t597 across its first edge
A→B, not the lower-index t561 across B→D, while Human's t588 and Redridge's t436 = (C, D, B) join across D→B).
Variants that did no better: global merge orders (longest shared edge first, largest area first, as in Tozour's
merge), breadth-first or depth-first growth, distance to the seed triangle's plane, vertical distance,
normal-angle limits (5–45°), region growing with ear clipping (Ratcliff's FlipCode triangulator) or Hertel–Mehlhorn
(70/87, 81/129).

### Cuts inside floors

- **The ADT tile border (verified).** Clipping the placed outline against the four tile boundaries, interpolating
  height along the crossed edges, recovers 178 more complete polygons and loses none (126 on the Winter Orc
  fortress). The standard Sutherland–Hodgman construction
  ([Sutherland and Hodgman, 1974](https://doi.org/10.1145/360767.360802)).
- **Two yards under sloping walkable faces (working).** On the terrain-checked tiles, 213 of 11,297 tested interior
  edge segments run 2.00 yd vertically below an oblique walkable face of the same WMO (one at 1.90, one at 2.10).
  For 146 of them, where the clearance crosses 2 yd within 0.12 yd on either side, 143 keep floor only on the side
  with more room, none only on the other. At 194 of the 213 an upper PM4 floor also survives within 0.08 yd. This is
  rule 1's edge. Which upper faces take part is open (cutting under every qualifying overhead triangle gains three
  outlines and loses nine). Another agent's current lead: splitting a floor against the sides of an overhead
  polygon makes intermediate pieces, and clipping against the footprint sides before the height planes explains
  more corners than the reverse order (23 of 89 new interior corners on DragonIsles_C).
- **The M2 cut fits WMOs too (working, 2026-12-06; `pm4gen.wmo_floors`, `verify.py`).** The cutters are the WMO's own
  merged floor polygons (all its walkable triangles merged per group, no cuts), each at its least-squares plane; each
  kept triangle loses what lies 0.1–2 yd under one of them (`subtract_cut`), in model coordinates; the pieces are welded
  within 2 mm and merged per group as before. Polygons reproduced exactly, against the sampled rules 1–3:

  | tile | file WMO polygons | sampled rules 1–3 | the cut, rule 2 kept | the cut, no rule 2 |
  |---|---|---|---|---|
  | 32_23 | 1349 | 633 (1129 generated) | 692 (1518) | 716 (1543) |
  | 46_52 | 9189 | 4216 (6697) | 4526 (8987) | 5374 (10183) |
  | 60_1 | 1048 | 948 (1076) | 978 (1121) | 981 (1124) |

  The class byte stays right on all 716 of 32_23, and the MSCN point of the 4+ corner polygons improves with them
  (359 of 403 by the source triangles). Cutters from the merged polygons of the kept triangles only: 32_23 692 against
  716 from all walkable ones. Thresholds flat (32_23: lower bound 0.05 720, 0.2 716; clearance 1.95 / 2.05 717). Other
  objects' walkable triangles as more cutters (in this WMO's coordinates, as for M2s) change nothing (32_23 716, 46_52
  5376): WMO floors are made per model. Without the step-group rule 32_23 has 717, so with the cut that rule decides
  little there. The cut generates too many polygons (46_52 10183 against 9189): the trims along walls and the merge of
  the pieces are what is left.
- **WMO floors are merged before the cut (working, 2026-12-06; `pm4gen.WMO_CUT_POLYGONS`).** Cutting the merged
  polygons of the kept triangles instead of the triangles, then merging the pieces again per group:

  | tile | file WMO polygons | cut triangles | merge, cut, merge again |
  |---|---|---|---|
  | 32_23 | 1349 | 716 (1543 generated) | 737 (1477) |
  | 46_52 | 9189 | 5374 (10183) | 5623 (9755) |
  | 60_1 | 1048 | 981 (1124) | 984 (1122) |

  Every 32_23 building gains or stays (barn 79 → 84 of 124, stable 126 → 130, HumanTwoStory 114 → 116 and 111 → 113,
  farms 62 → 66, FarmB unchanged, the footbridge unchanged at 38 of 93 with 10 fewer polygons); vertex 0 stays right on
  729 of 737; the MSCN point of 4+ corner polygons 372 of 418 (89%, as before) when an uncut merged polygon keeps its
  source triangles and a cut piece is its own source. Found on WetlandsFootbridge01 (32_23 uid 1113551,
  `camGoto 4741.4 -197.5 284 0 -60`): the file's deck panel 1579 is the four deck triangles t75–t78 as one quad trimmed
  along its two long sides; the cut pieces of those triangles cover it exactly (9910 of 9910 sample points), but the
  directed merge could not grow them back into one convex polygon. What does not help:
  - inserting T-junction vertices into the pieces before the merge (`TJUNCTIONS`): 32_23 716, 20 more polygons;
  - splitting only along the planes the removed part R ends up with a face on, instead of every plane that clipped it on
    the way (`SUBTRACT_FACES`): WMOs 703, M2s 528;
  - leaving small merged polygons out of the WMO's cutters (`WMO_CUTTER_MIN_POLY`): 0.3 yd² 731, 0.5 704, 1 682, 2 671
    (with the triangle cut: 0.5 693, 1 676). The deck panel is still split along the extended edge of two 0.28 yd²
    rail-end tops 1.9 yd up (cutters 44 and 68), which the file does not show.
  - The user's view of the footbridge (2026-12-06) shows two dark strips across the deck where the PM4 polygons go under
    the planks. They are not holes: the deck is an arch folded at z 274.151 (t75/t76 from 273.755 up to the fold, t77/t78
    from the fold to 274.395, each with a duplicate t85–t88), and the file's panel 1579 is one 4-corner polygon from
    273.755 to 274.395 with no corner on the fold, so the fan triangulation of the drawn polygon runs up to 0.24 yd under
    the planks there. The merge drops corners that are straight in top view across a fold; the generator does too (its
    pieces cross the fold), so this is not what splits the panel.
  - The rail-end tops are MOPY 0x60 (the deck 0x20), and the client ignores 0x40 faces in walkable-only queries (see
    MOPY 0x40 under [Removed floor](#removed-floor)). Leaving walkable 0x40 faces out of a WMO's own cutters
    (`WMO_CUTTER_SKIP_FLAGS`) gives the footbridges 38 → 41 each (32_23 743, 60_1 986, 29_18 1708 and 29_19 254
    unchanged) but costs 46_52 105 (5518: the Tuskarr huts 32 to 0 each, the forge 32, the fortress 23), where walkable
    0x60 faces are large (the fortress 3147 yd², the forge 352 yd²). With 0x01 faces left out too: 32_23 743, 29_18
    1725 (261 fewer polygons), 29_19 259, 46_52 5482. Dropping 0x40 faces as floors too (`WMO_FLOOR_SKIP_FLAGS`): 32_23
    736 (HumanTwoStory keeps 3 polygons on 0x40 faces). A steeper slope for cutters than for floors
    (`WMO_CUTTER_MIN_NZ`; the rail-end tops are 0.600 and 0.623, so only one triangle of each is walkable): 0.63 gives
    32_23 743 but 46_52 5549, 0.65 743 / 5508, 0.7 743 / 5416. So neither the flag nor the slope is the rule.
  - **What the file does along the rail** (measured across from the panel's side line, positive towards the deck, and
    along it from the near end). The deck merged polygon reaches across −0.291, under the rail. The rail is a sloped
    beam whose walkable top spans −0.185 to −0.73 (cutters 11 and 13, meeting at along 2.443, 1.1–1.4 yd over the deck);
    its inner side leans in to a bottom edge at −0.092 to −0.099; over the strip from −0.092 to 0 nothing lies above the
    deck. The posts carry pyramid caps (walkable faces of 0.28–0.30 yd², about 1.9 yd over the deck): one with faces
    t517 / t520 (along 1.03–1.89, an edge on across 0.000), one with t498 / t501 (along 4.42–5.29, an edge on −0.053).
    The file has panel 1579 with its side on across 0 over its whole length (along 0 to 5.246, the line of t520's edge),
    and keeps the strip under the rail's leaning side as separate polygons: 1563 (along −1.81 to 1.18, out to −0.184)
    and 1568 (along 1.88 to 4.53, out to −0.186). 1568's inner side runs from (−0.097, 1.879) to (−0.024, 4.401), a line
    that meets across 0 at the panel's far corner; it is no cutter's edge (t501's edge is 1.7° off it, at −0.053) and no
    2 yd line (1.83–1.97 yd under the nearest cap faces at its ends), and the thin wedge between it and the panel
    (about 0.16 yd², nothing above it) is in no file polygon.
  - The generator cuts the rails first (lower), and their edge planes and 2 yd planes split the deck panel inside;
    with the cap that has the across-0 edge first, the panel's near side comes out right (its first two corners match the
    file's). The order of a WMO's own cutters (`WMO_OWN_ORDER`): list 737 (32_23), lowest mean corner first 735 (the
    footbridge unchanged, 17 fewer polygons; 29_18 1708 → 1508, 60_1 984 either way), highest first 724, smallest
    first 722, list reversed 720. So the own cutters act in merge order; what keeps the panel whole is still open.
  The same order on M2 floors (`M2_CUT_POLYGONS`, the triangles clipped to the tile first) gives 530 / 217 / 82 (29_18's
  boardwalks +4) but loses vertex 0 on 11 polygons of 32_23: the windmill floor 2 yd under the top floor (polygon 42 on
  uid 1113215, and its copies) starts at the vertex of the triangle it was cut from in the file, which the triangle cut
  reproduces and the polygon cut does not. So the M2 bake cut triangles, the WMO bake merged polygons; it stays off for M2s.
- **WMO floors are merged twice: fanned from vertex 0 in between (working, 2026-12-06; `pm4gen.WMO_FAN_AFTER`).**
  After the last directed merge (the one after the cut), each polygon is split into a fan of triangles from its vertex 0,
  and the fan triangles (in polygon order, then fan order) go through the same directed merge again. Placing the fan
  pass before the cut instead (after the first merge, `WMO_FAN_REMERGE`) was found first and gains less:

  | tile | file WMO polygons | no fan pass | fan pass before the cut | after the last merge |
  |---|---|---|---|---|
  | 32_23 | 1349 | 737 (1477 generated) | 850 (1479) | 860 (1469) |
  | 29_18 | 5734 | 1708 (4755) | 1940 | 1953 |
  | 29_19 | 766 | 254 (683) | 286 | 292 |
  | 46_52 | 9189 | 5623 (9755) | 5843 | 5873 |
  | 60_1 | 1048 | 984 (1122) | 998 (1125) | 1003 (1126) |

  Found on Westfall_Barn (32_23 uid 1113039, the floor strip at (4497.3, −88.0, 273.34)): six triangles in a row
  (t4, t5, t10, t11, t15, t142) are polygons 596 (vertices 482, 200, 199, 639) and 597 (482, 639, 640) in the file. The
  edge 482–639 is no edge of the mesh: t4 and t5 split their flat quad 482-481-639-640 along 481–640. Merged in MOVI
  order with that quad split along 482–639 instead, the directed merge gives 596 and 597 exactly, with the file's vertex
  orders. Of the uncut file polygons the generator missed on 32_23 (every corner a model vertex), 168 have an edge that
  no mesh edge or chain of collinear mesh edges covers, against 96 made of mesh edges; 184 of the 270 such edges are the
  other diagonal of a quad of two mesh triangles. The first merge makes that quad (from t4, whose vertex 0 is 482), its
  fan from 482 has the diagonal 482–639, and the second merge joins one fan triangle to t10–t142. On uncut floors alone
  the second merge gives 32_23 647 → 767. On 32_23 and 46_52 every building gains or stays (the footbridges, 46_52's
  forge, hovel and stables unchanged).
  - Measured on 32_23: two passes before the cut 821, three 814; before the cut and after the last merge 820;
    fanning the cut pieces themselves before the last merge 852. Not on the WMO's own cutters (845), not on M2 floors
    (`M2_FAN_REMERGE`: 32_23 527, 29_18 201). The order of the fan triangles: polygon output order 850 (with the pass
    before the cut), by each polygon's first MOVI triangle 848, fans reversed 764, polygons reversed 710, all reversed
    687. Keeping lone triangles out of the second merge: 806. The merge's plane tolerance stays at 1/6 yd (0.1: 712,
    0.25: 683).
  - MSCN: a polygon of the second merge takes as sources the sources of each first merged polygon wholly inside it and
    the fan triangles of the others: 429 of 505 matched polygons of 4+ corners within 0.006 yd (with the pass before the
    cut: 423 of 499, fan triangles only 410; outline centroid 399). The misses are about 1 cm (median 0.0098 yd, two over 0.05), all on
    polygons 0.01–0.12 yd out of plane, where the centroid depends on how the inside was triangulated.
  - Whether the bake really fanned the merged polygons or the development-time WMOs had those quads split the other way
    is open; the fan rule reproduces most of them from the 3.3.5 files.
- **Trims along walls (working).** Floors that run into or under a wall are cut along it: of the polygon edges that
  cut across WMO triangles, GuardTower 23 of 62, Westfall_HumanTwoStory 29/125 and Redridge_LumberMill 55/182 lie
  inside a wall triangle, against 0–4 for random chords of the same polygons. Nearly always only one side is kept,
  and it is not the wall's front. The inside test tells them apart: raised 0.5 yd, a removed point usually sees a
  back face first straight above it (house 58% of removed points against 0.5% of kept, lumber mill 56% / 1.0%, barn
  38% / 2.2%; GuardTower 72% / 1.9% at 0.05 yd). In one barracks room a triangle pair becomes a triangle with one
  corner cut off where a wall passes (Redridge #1527).
- **Missing WMO vertices.** A few WMO vertices are missing from the polygons with the area around them split along a
  different diagonal (5 of 164 walkable vertices on WG_Wall01C, 22 of 227 on WG_Wall02D). Not Schroeder decimation
  nor Delaunay flipping. On the 17 test objects most walkable WMO vertices that are not corners lie on a straight
  polygon edge (261 dropped as collinear against 101 kept where a seam starts); only 22 of 359 interior vertices
  disappear, flat and bent ones alike, while 30 perfectly flat ones stay corners. One case reads as a merged polygon
  **cut at a reflex corner**: WG_Wall02D (0_0, uid 2540841) P1351 + P1352 are exactly the union of t406–t409 and
  t412, a pentagon whose corner bends inward by sine −0.0015, just over the merge's 0.001, split there; as a general
  rule it gains 2–4 of 3551 polygons and loses beyond.
- **Slivers.** Near-zero-area collinear WMO triangles along an edge join the first polygon they touch; a few keep a
  vertex 0.01 yd off a straight edge.

### M2 floors

Class 3 polygons (key 0) on the M2 placements' collision. On the original tiles 0.49–0.99 of their corners lie on a
placed M2 (changed models above). Unlike WMO floors they keep lone polygons: tree collision tops have no link at all
(WinterSpringTree02: 33 unlinked polygons on 29_18, 22 on 29_19; WinterTree01: 14 of 15), and 6.9–34% of each
original tile's M2 polygons are unlinked (11.1% over the corpus), against 8 of 2384 polygons on the clean WMOs, all
slivers of 0.23 yd² or less.

**The rules (working, 2026-12-06; `pm4gen.m2_floors`, checked in `verify.py`).**

1. The M2's collision mesh, placed with the full rotation and **rounded to float32 in the stored frame**: the bake's own
   coordinates (on 32_23, 993 of the 1115 file corners on uncut M2 vertices are the float32 of the exact placement bit for
   bit, the rest one ulp off). The merge decisions below depend on these values.
2. Its walkable triangles (normal z ≥ 0.601815) of at least 1 yd².
3. **The cut:** each triangle loses what lies 0.1–2 yd under one of the model's own merged floor polygons (step 5 run
   once without cuts), the polygon's height taken from its **least-squares plane through its corners** (`fit_plane`),
   then what lies 0.1–2 yd under a **merged floor polygon of another object**, the same thresholds: its walkable
   triangles merged without cuts, the polygons it cuts its own floors with (`pm4gen.cutter_polygons`; an M2's triangles of
   1 yd² or more, a WMO's walkable triangles merged per group in model coordinates and placed, not rounded), taken
   **lowest first** (mean corner height). The other object's faces may cross the floor, so they also split it along their
   own plane. A cut that would take away less than **0.005 yd²** (3D) leaves the piece whole (`pm4gen.MIN_REMOVED`). A piece is split only where
   it loses something: the part inside the cutter's outline (xy) and in the height band is taken out and the rest is
   cut along that part's bounding planes, one convex piece per plane (`pm4gen.subtract_cut`; the earlier
   `polygon_cut` split by every plane and undid the splits whose two sides both stayed).
4. Each piece **clipped to the tile before the merge**, by a Sutherland–Hodgman pass that walks each edge from its start
   vertex, so a triangle's vertex 0 stays first (`pm4gen.tile_clip_ordered`); piece vertices closer than 2 mm welded.
5. The directed merge ([Merging](#merging)) as one group, with a **strict convexity test**: a merge is refused when a
   corner of the merged polygon bends inward by more than 0.2 mm in float32 stored xy (`pm4gen.STRICT_EPS`); corners
   within 1 mm of straight on the convex side are dropped as before.

No inside rule (rule 2) and no lone-polygon rule. Polygons under 0.01 yd² go ([MSUR](#msur-32-bytes-a-polygon)).

| tile | file M2 polygons | full rotation | with `--refit-scale` | rule 1 cut, triangle cutters | own cutters only | other objects' triangles | the rules above |
|---|---|---|---|---|---|---|---|
| 32_23 | 551 | 453 (vertex 0 right: 452) | 469 (518 generated) | 503 (555 generated) | 520 (536 generated) | 527 (549) | 530 (551 generated, vertex 0 right 528) |
| 29_18 | 232 | 114 | 202 (264) | 206 (278) | 210 (237) | 209 (259) | 213 (255) |
| 29_19 | 82 | 47 | 77 (81) | 77 (81) | 81 (82) | 82 (82) | 82 (82) |

(references only, [Comparison sources](#comparison-sources-and-test-objects); 29_18 without the ExcavationRopes.) Each
step measured as it was added, three tiles: float32 coordinates with a sign-only convexity test 505 / 209 / 77; polygon
cutters with the fit plane 508; the 0.2 mm limit 517; welding 520; the clip before the merge 29_19 81.

- **How the threshold was found.** With every walkable triangle merged, 375 of 551 match on 32_23, and the generated
  polygons under 1 yd² are absent from the file (667 absent against 9 present; narrower than 0.5 yd: 716 against 1). The
  windmill shows the cause: the thin slivers along the inner rims of its three base frames (0.08–0.83 yd²) are gone, and
  t9 (1.354 yd²) is a lone triangle in the file (polygon 89) because its neighbour t8 (0.136 yd²) went first, so the
  filter acts on triangles, not merged polygons. Kept triangles go down to 1.035 yd² (the waterwheel's t68), dropped ones
  up to 0.918 (t132): the limit lies between them; sweeping 0.95–1.03 gives the same matches on all three tiles.
  Polygon-area (1.25 yd², 92.8%) and piece-area filters fit less well.
- **Where the cut comes from.** Of the 187 corners of M2 polygons on 32_23, 29_18 and 29_19 that are not model vertices
  (tile borders apart), 84 lie on a model floor edge where a wall of the same model crosses it, 19 more are also 2.00 yd
  under a walkable face of the model, 29 lie on a floor edge only, 11 on a wall only, 17 involve another object, 27
  nothing tested. Cutting along every crossing wall makes it worse (32_23: 425 of 551, 809 polygons generated): those
  walls are the sides of the upper floor itself. On the windmill balcony (uid 1113215) the lower plank strip is cut
  along the edges of the upper strip where it runs under it (polygons 39–41). Measured against the rule: walls as
  cutters too (32_23 484 against 501, prototype); an inside test on the pieces (parity 424–449, eight level rays
  393–427); cutters under 1 yd² (the WestfallWagon01 axle and wheel tops, 0.6 yd², 29_18 uid 1098327, would cut the wagon
  bed, which the file keeps whole); the thresholds are flat (lower height 0.05–0.3 yd and clearance 1.9–2.05 yd give the
  same 32_23 score).
- **The cutter is the upper polygon, with a fitted plane.** Under the windmill's top floor (z 311, polygon 42 on uid
  1113215) the triangle cutters made a cut line kinked at the seam between t205 and t206, lying where the clearance is
  exactly 2.000 yd; the file's cut is one straight segment, at a clearance of 1.991–1.992 yd under those faces. The
  segment is straight because the cutter is one polygon (file #303 = t203 + t205 + t206). Its height: through any corner
  with the Newell normal the cut lands 5–23 mm off, through the corner mean 5 mm, by the least-squares plane through the
  corners 0.6 and 2.4 mm (`verify.py`: all 11 windmills). The same corners in model coordinates on all 11 copies.
- **Straight corners are decided in float32.** On all 11 windmills, merging t210 (1.84 yd²) into t199 + t200 + t209
  makes a corner that is exactly straight in the model (ratio 0.254 both ways). In float32 stored xy it bends inward by
  0.26, 0.27 and 0.63 mm on the three windmills whose file keeps t210 alone (uids 1113215, 1113553, 1113409: polygons
  305, 388, 360), and is convex, straight, or 0.15 mm inward (1113041) on the eight that merge it. The three vertices are
  bit-exact float32 placed vertices where the file shows them. A 0.2 mm limit separates all 11 (`verify.py`); the sign
  alone gets 10. Before, the merge treated any corner within 1 mm as straight, and refusing all straight corners
  (`straight='reject'`) gained 3 on 29_18 and lost 2 on 32_23.
- **WMOs are not merged in float32 world coordinates.** The WMO merge run on float32 stored coordinates loses 32 of 4969
  matches on 46_52 (60_1: 3 of 948), with the strict test 76–111; in model coordinates the 1 mm tolerance stays best. WMO
  floors look made once per WMO model (as PD4 files would be), M2 floors per placement after placing it.
- **Cut corners carry float32 error (not reproduced).** On 6 of the 11 windmills the lower strip's piece of t153 stays
  apart from t154's (uid 1103917: polygons 72 and 74, the triangle with local corner (−2.544, −0.131, 6.80)); on the
  other 5 they are one polygon (40 on 1113215). The corner where they meet is the crossing of the vertical plane through
  the upper strip's edge with the t153/t154 diagonal, on the straight line of the cut in exact arithmetic. The file's cut
  corners lie on their edges within 0.7 mm but 1–6 ulps (x) and up to 31 ulps (z) along them from the exact crossing, so
  the split parameter was computed in float32; on the 6 split copies the stored corner lies 1.5–3 mm off the line of its
  neighbours. Ten float32 formulas for the crossing reproduce at most 1 of 26 stored crossings bit for bit, so which
  copies split cannot be predicted (12 polygons on 32_23, and 2 more on 1111405). The 11 copies fall into two groups by
  the shape of the cut polygon only because of that corner: where the file keeps it (the 6 split copies) it is 1.5–3 mm
  off the line, 1–1.5 float32 steps in y at stored y ≈ 17200 (one step there is 0.00195 yd); where it is gone, it was
  within 1 mm. Computing the crossing in model space and placing it afterwards matches no better (2 of 26 bit for bit,
  6 within one step, against 1 and 9), so the bake cut the placed, float32 copy.
- **Bind pose, not an animation frame.** The windmill's head turns in its stand animation (the user's question), but the
  placed raw collision vertices are what the file holds (993 of 1115 corners bit for bit on 32_23), and the 2 yd cut under
  the head lands within 0.6 and 2.4 mm of the file on all 11 copies with the head in its bind pose: M2 collision has no
  bones. The waterwheel (1117456) likewise.
- **Clip before the merge.** IronStump04 on the 29_18/29_19 border (29_19 uid 1099041): the file has t36 + t37 + t38 as
  one polygon (308) and t39 apart (309). Clipped, t39's far corner is 0.1696 yd from the receiver's plane (limit 1/6),
  unclipped 0.1589, so the merge saw clipped pieces. The usual Sutherland–Hodgman output starts at the border crossing;
  with the pieces starting at their vertex 0 (the fan's apex, as the file's 308 does) the merge runs t38 ← t37 ← t36 and
  refuses t39, as in the file. WinterSpringFallenTree02 (uid 1099044) comes right the same way (its border corner at
  15753.913 instead of 15753.792).
- **Welding.** The float32 rounding moves a cutter edge about one ulp off a floor vertex it passes through, and the
  splits leave 2 mm slivers that block the merge (the waterwheel 1117456, polygons 80, 82, 83). Welding cut-piece
  vertices within 1–3 mm gains these 3 and changes nothing else; at 5 mm 29_18 gets 2 more polygons.
- Tried and dropped: cutting the merged polygons instead of the triangles, without merging again (the top floor comes
  right, the balcony breaks: 32_23 509 with 581 generated); the old triangle cutters with float32 coordinates (505).
- **Cuts by other objects: rule 1 with the other objects' walkable triangles (working, 2026-12-06).** The Westfall
  sheds lean against the church and the houses, and their roofs (two triangles) are cut where they run under those
  buildings' roofs:
  - WestfallShed 1113213 against Westfall_Human_Farm 1113212 (32_23, `camGoto 4631.3 -314.2 284 0 -60`): the cut corners
    of polygon 0 lie on edges (xy) of the farmhouse's raw walkable triangles 0.24–0.33 yd above them (t642, t647 and
    t184, t190: normal z 0.80–0.83, within 0.2–1 mm), not on its merged polygons (one corner of file polygon 1328 bends
    2 cm away from the cut) nor on any face in 3D (3–10 cm off). The farmhouse is a clean reference (134 of 134 polygons
    on its faces).
  - WestfallShed 1113211 against WestfallChurch 1113034 (`camGoto 4588.1 -309.2 287 0 -60`): one cut edge runs under the
    church's eave edge (x 12483.46–12483.51), and three corners lie on the church roof face t22 (normal z 0.745) within
    1 mm, where the shed roof passes through it: the part above the church roof stays (polygon 22). So the cutter also
    splits the floor along its own plane where the two cross.
  - With these cutters (1 yd² or more, the thresholds of the own cut: 0.1 and 2 yd were best again against 0 / 0.05 /
    0.2 and 1.5 / 2.5) and the subtraction above: 32_23 520 → 527, 29_19 81 → 82 (all), 29_18 209 (210 without), with
    22 more polygons generated on 29_18; sheds 1103921 and 1113211 6 of 7 (`verify.py`; the seventh has one corner
    1.1 cm off). Splitting every piece by every cutter plane and undoing the splits where both sides stay (the old cut)
    left T-junctions the merge could not join (1113213: 16 pieces for 2 polygons). The cut polygons go to the head of
    the M2 section like the others: 43 of 43 (37 of 37 before, `verify.py`).
  - Using the file's own polygons of the other objects as cutters instead (as a test: `m2_floors(other_polys=...)`)
    gives 529 / 210 / 82: the merged polygons do no better than the triangles.
  - Cutter triangles under 1 yd² add 29_18 extras and gain nothing.
  - **The other object's merged floors cut, lowest first (working, 2026-12-06).** WestfallShed 1113214 against
    Westfall_HumanTwoStory 1113033 (32_23, `camGoto 4607.4 -360.4 287 0 -60`; 0 of 6 before, now 3: file polygons 4, 6,
    19). The user saw the house's roof slab cut the shed's eave with its vertical side, not its top. A section across
    the eave (vertical section along (0.67, 0.74)) shows what that side is: the house wall, 0.9 yd thick, from its
    outer face (t1003/t1056) to its inner face (t1628/t1813, the side the user saw), topped by two flat faces at
    z 277.87 (t1782 + t1783, 1.0 yd over the shed roof, 0.43 yd² each) and by two beams; the shed roof runs through the
    whole wall and comes out over the house's upper floor (z 276.5). The file removes only the 0.33 yd strip under the
    wall top (polygon 1049 of the house = t1782 + t1783) and keeps the roof inside the wall on both sides of it
    (polygon 20 up to the strip, polygon 19 beyond it, over the house floor). So it is rule 1, not an inside rule:
    - **Inside-solid test (ruled out here):** splitting the roof along every house face that crosses it and casting
      8 level rays from 2 cm up, the strip and the kept roof inside the wall both see back faces in 8 of 8 directions.
    - **The cutters are the other object's merged floors.** The house keeps t1782/t1783 (polygon 1049) and drops the
      beam tops beside them (t541/t707 and t558/t559, 0.3–0.4 yd², no file polygon); the strip is cut under the first
      and not the second. The other cut lines are edges of house polygons: C2, which crosses the whole roof triangle
      t1 (4 corners on it, from (4604.07, −355.15) to (4613.35, −361.90)), is the edge of polygon 993 (= t387, 1.5 yd up)
      extended; L1/L2 and the strip's ends are 1049's edges. With the file's own polygons of the other objects as cutters
      (a test), the shed's removed area is exact and 32_23/29_18/29_19 give 529/210/82 in list order. Taking the
      cutters **lowest first** and skipping cuts under 0.005 yd² gives 530/213/82 (the 0.001 yd² sliver that 908 would
      take at 1.98 yd is what splits the roof otherwise). The generator's own cutters do as well: the other objects'
      uncut merged floors (the same polygons as their own cutters; a WMO's after the lone-polygon rule or its final
      floors give the same score) 530/213/82; the other M2s' cut floors as cutters lose 3 (528/212).
    - **Measured choices.** Order: lowest first 530 / 213, list order 527 / 213, highest first 527 / 212 (32_23 /
      29_18); only 1113214 changes on 32_23. The 0.005 yd² limit: none 527 / 211, 0.002 530 / 212, 0.004–0.005
      530 / 213, 0.007 530 / 213 (256 generated), 0.01 519 / 213 (563 generated on 32_23: the own cuts take pieces that small); it is needed on
      both the own and the other cutters (others only: 530 / 212). Not on WMO floors: 0.005 there gives 32_23 712 / 1349
      against 716 and 46 more polygons (60_1 982 against 981). The WMO cutters at their float64 placement, not rounded
      to float32 (rounded: 528): the file's line C2 lies within 0.5–2 mm of the raw t387 edge and up to 5 mm off the
      float32 one, and its corner where it meets L1 (a 6° crossing) moves 1.3 cm along L1 with the rounded edge.
      Cutting each cutter's height plane before its edges for other objects: 524 / 211. Triangles of any size (the
      previous rule with no size limit) 0 of 6 on this shed.
    - **What is left on 1113214.** Polygons 5 and 7 (the strip along the ridge) need 993 to cut before 1049: in the
      file the ridge strip is split along C2, here along 1049's edge L2 (1049 is lower: 277.87 against 278.00 for the
      merged polygon holding t387). No simple order puts 993 first (by highest corner, lowest corner, area, corner
      count or list order: at most 2 of 6 with the file's polygons as cutters). Polygon 20 comes out only when the
      house drops its beam-top strip, which the generator keeps and which cuts a second strip out of 20 (a WMO case). The near edge of the cut at the
      ridge corner, from (4604.964, −355.794) to (4606.032, −355.275), follows the 2 yd line under the single triangle
      t117 (2.000 and 2.018 yd), not under the polygon it is merged into (908: 1.968 and 2.058 by its fit plane).
  - On WestfallShed 1113213 the user sees three edges on the farmhouse roof (its top edge, the slab's thickness, the
    underside); the cut follows the edges of the top's walkable triangles (1 of 2 with either cutter rule).
  - Still open: the church 1113034 (1 of 4); on 29_18 RedridgeDocksPlank01 1098341 (1 of 9) and the boardwalks
    (1098166: 28 of 31, 1098167: 23 of 29 with the merged-floor cutters; 26 and 21 before).
  - **RedridgeDocksPlank01 1098341 (29_18, `camGoto 6993.0 1461.0 411 0 -60`).** A 17 × 0.4 yd plank, tilted (z 399.4 at
    one end, 403.8 at the other), running under and over the boardwalks 1098166/1098167. Where the file removes it is
    where a boardwalk floor lies 0.1–2 yd above, but only when the boardwalks' *file* polygons are the cutters: sampled
    at 1500 points per yd², the 2 yd zone under the file's polygons ends on the file's own cut lines (polygon 1009 kept
    and clear, 211's long slanted top edge), while under the boardwalks' uncut merged floors it reaches into 1009 and
    39 and runs board by board, and the generated pieces stop at every board edge (13 pieces). So the plank is cut by
    the boardwalks' cut floors, and the boardwalks themselves are not right yet. Processing the M2s in MDDF order, each
    cut by the final floors of the ones already done (and the uncut floors, or nothing, of the rest), or in reverse
    order: 32_23 524–530, 29_18 211–213, no gain (the boardwalks feeding the cut are the wrong ones). The two small
    kept triangles 2214 and 1003 lie inside the 2 yd zone even under the file's cutters.
  - **Boardwalk slivers.** 10 of the 63 generated M2 polygons that the file lacks on the three tiles are 1.4–3.1 cm wide,
    all on the 29_18 boardwalks; the file's M2 polygons there are never narrower than 3.6 cm (two under 5 cm). One of
    them (1098167, `camGoto 6988.7 1461.8 412 0 -60`, at (6988.71, 1461.84, 402.80)) lies on a lower layer (t197, the
    top of a stringer 2–3 cm under the planks' undersides and 0.26 yd under their tops), in the 1.4 cm gap between the
    merged top polygons of two planks. The gap is closed by a small bump of the planks' tops at the seam (t181–t183;
    t183 walkable, 0.057 yd²), which the 1 yd² filter keeps out of the cutters. Building the cutters from all walkable
    triangles and dropping merged cutters under 1 yd² (`CUTTER_MIN_TRI`, `CUTTER_MIN_POLY`) removes slivers (29_18 255 →
    250 polygons generated) but gains no match there and costs 32_23 six (four windmills, the waterwheel, a wagon):
    524 / 213 / 82; other limits (triangles 0.05–0.1, polygons 0.5–2 yd²) 523–526 / 208–213. A width limit is not the
    rule either: the corpus has 45 M2 polygons narrower than 3 cm (of 184356; 4 under 2 cm). The wedge-shaped gap
    between two planks that the file leaves empty (between 2350 and 2353, `camGoto 7042.4 1408.6 400 0 -60`) is still
    open.
  - **A post through the boardwalk end.** On 1098167 the dock beam 1098339 (RedridgeDocksBeam01, a post from z 382.6 up
    to its top at 405.9–406.0, seen by the user standing up through the boardwalk) is about 2 yd over the boardwalk's end (polygon 2217, `camGoto 6985.9 1459.6 414 0 -60`). The file cuts off the boardwalk's corner vertex
    (6985.436, 1459.524, 1.92 yd under the beam) with one straight edge from the beam's edge (6985.325, 1460.053) to
    (6985.898, 1459.564); the second point lies 2.01 yd under the beam by its fit plane, its Newell plane and both top
    triangles, the first 1.98, so that edge is not the 2 yd line, which the generator cuts 6 cm closer to the corner and
    bounds by the beam's corner (6986.188, 1460.146). Other-object clearances of 1.9–2.02 yd change nothing on the
    three tiles (529–530 / 212–213). The cut's first corner lies on the post's north side face (t5, 0.8 mm), the second
    inside the post's footprint, and the floor inside the post east of the cut is kept: so the floor inside the post is
    not removed as inside a solid; only the corner under the post's top goes.
- **No terrain cut.** M2 floors under the ground stay: on 32_23 all 77 generated M2 polygons wholly under the ADT surface
  (WestfallWindmill footings up to 4 yd down) and all 43 partly under it are in the file. The user saw IronStump04
  (29_19 uid 1099041) half sunk into the terrain; its top comes out right without any terrain test.
- **What is left** (32_23 530 / 551): the 13 windmill polygons of the float32 crossings above; the sheds and the church
  (8); on 29_18 the plank and the boardwalks (19).
- **ExcavationRope:** on 29_18 its 32 placements give 92 polygons and the file has none; the cells under the ropes carry
  the cover bit only 27 times in 104. Not baked, or no collision in the 2005 model (open question 15).
- Check in the editor (32_23 and 29_19):
  - WestfallWindmill uid 1113215, the walkway at z 296: where the two plank strips meet at the corner (4459.1, −409.5,
    296.0) the lower strip's pathing stops at the edge of the upper strip instead of running under it
    (`camGoto 4459.1 -409.5 306 0 -60`);
  - the same windmill, the floor 2 yd under the top floor (polygon 42 at (4455.9, −405.3, 311.3)): its upper edge is one
    straight line, not kinked under the seam of the floor above (`camGoto 4455.9 -405.3 321 0 -60`). Seen by the user
    (2026-12-06): the floor is two pieces on either side of the head, and their upper edges line up on one straight line;
  - WestfallWindmill uid 1103917, the walkway at (4751.4, −112.6, 291.3): a small triangle (polygon 74) apart from its
    neighbour where the same spot on 1113215 is one polygon (`camGoto 4751.4 -112.6 301 0 -60`). The user suggested the
    placement's rotation and position (the rounding above: yes, through float32) or reachability (a pillar foot off the
    ground); the file keeps unreachable floors (the windmill head's top, roofs), and reachability would drop a polygon,
    not split it;
  - IronStump04 on 29_19, uid 1099041, at (6932.3, 1318.5, 400): the stump's top is two polygons, the small triangle
    on the high side apart (`camGoto 6932.3 1318.5 410 0 -60`). The user saw it sunk through the terrain (no terrain
    cut, above).

### Reference generator and chunk diff

`Tools/PM4Research/pm4gen.py` rebuilds a tile's chunks in memory from the ADT, the WMOs and the M2s with the rules of this
section; `pm4diff.py` compares them chunk by chunk with the file. It writes no PM4 file. Each stage is scored on its own,
fed with the file's own upstream data (MPRL gets the file's polygons and leaves, MSLK the file's polygons), so an upstream
error does not count twice; the floors are scored end to end by exact corner rings (same count, winding and every corner
within 0.006 yd). 32_23, `python -I pm4diff.py 32_23 --refit-scale` (19 s):

| stage | reproduced | notes |
|---|---|---|
| MPRR cell types | 261212 / 262144 (99.64%) | walkable/steep 99.81%; liquid bit 99.68% (the swim depth is open); cover IoU 0.975 |
| MPRR liquid heights | 6422 / 6422 | `floor(4 × MH2O)` |
| MPRR nodes from the file's cell types | identical | |
| MSCN polygon points | triangles 654 / 671 (M2 152 / 154); 4+ corners xy 1086 / 1229, z 999 / 1229 | from the file's polygons (outline centroids); the generated points of matched polygons, from the merge's source triangles: M2 450 / 520, WMO 550 / 633 within 0.003 / 0.006 yd in 3D |
| MPRL interior contacts | 85 / 99 (2 extra) | |
| MPRL edge contacts | 738 / 1047 (249 extra) | existence open; positions of matched pairs 661 / 826 (terrain drift; 60_1: 283 / 283) |
| MSLK same-tile links | 4684 / 4698, flags 4662 | 5644 extra candidates: existence open |
| M2 floors (references) | 530 / 551 (551 generated) | left: float32 crossings at cut corners (13), cuts by other objects (8: the sheds 1113214, 1113213, 1113211 (one corner 1 cm off), the church); 29_18 213 / 232 with the ropes left out (the dock plank and boardwalks), 29_19 82 / 82 |
| WMO floors | 876 / 1349 (1494 generated) | per model merged, cut, merged; per placement fanned from vertex 0 and run through the M2 stage ([How the generator was built](#how-the-generator-was-built); 29_18 2199 / 5734, 29_19 326 / 766, 46_52 5926 / 9189, 60_1 1001 / 1048); trims along walls open |

**Floor rules tested and ruled out** (each a `pm4gen` flag left at its default, so it can be rerun; scores are matched
file polygons, 32_23 / 29_18 / 29_19 M2 references and WMO floors per tile; details in the sections linked):

| tried | result | where |
|---|---|---|
| inside-solid test (8 level rays) on WMO floors, or across objects | WMO 692 against 716 dropping triangles, 664–679 cutting along walls; 1113214's roof runs through a wall and is kept | [Removed floor](#removed-floor) |
| other objects' walkable triangles as M2 cutters | 527 / 209 against 530 / 213 with their merged floors | [M2 floors](#m2-floors) |
| other objects' cutters in list order / highest first | 527 / 213, 527 / 212 (lowest first: 530 / 213) | [M2 floors](#m2-floors) |
| no 0.005 yd² minimum cut on M2s; the same minimum on WMOs | 527 / 211; WMOs 712 against 716 | [M2 floors](#m2-floors) |
| WMO cutters rounded to float32 | 528 | [M2 floors](#m2-floors) |
| the other M2s' cut floors as cutters; M2s in MDDF order cut by the ones done | 528 / 212; 524–530 / 211–213 | [M2 floors](#m2-floors) |
| cutters from all walkable triangles, merged cutters under 1 yd² dropped (`CUTTER_MIN_TRI`, `CUTTER_MIN_POLY`) | 524 / 213 / 82 | [M2 floors](#m2-floors) |
| other-object clearance 1.9–2.02 yd | no change | [M2 floors](#m2-floors) |
| M2 floors merged before the cut (`M2_CUT_POLYGONS`) | 530 / 217 / 82, but vertex 0 lost on 11 windmill polygons | [M2 floors](#m2-floors) |
| WMO floors: cutting the triangles instead of the merged polygons | 716 / 5374 / 981 (32_23 / 46_52 / 60_1) against 737 / 5623 / 984 | [M2 floors](#m2-floors) |
| T-junction vertices before the merge (`TJUNCTIONS`) | WMO 716 (triangle cut) | [M2 floors](#m2-floors) |
| splitting only along the removed part's faces (`SUBTRACT_FACES`) | WMO 703, M2 528 | [M2 floors](#m2-floors) |
| small merged polygons left out of a WMO's cutters (`WMO_CUTTER_MIN_POLY` 0.3–2 yd²) | 731–671 | [M2 floors](#m2-floors) |
| walkable MOPY 0x40 faces left out of a WMO's cutters (`WMO_CUTTER_SKIP_FLAGS`) | 32_23 743, 46_52 5518 (−105) | [M2 floors](#m2-floors) |
| walkable 0x40 faces dropped as WMO floors (`WMO_FLOOR_SKIP_FLAGS`) | 32_23 736 | [M2 floors](#m2-floors) |
| a steeper slope for WMO cutters than floors (`WMO_CUTTER_MIN_NZ` 0.63–0.7) | 32_23 743, 46_52 5549–5416 | [M2 floors](#m2-floors) |
| a WMO's own cutters by height, highest first, by area, reversed (`WMO_OWN_ORDER`) | 735 / 724 / 722 / 720 on 32_23; 29_18 1508 by height | [M2 floors](#m2-floors) |
| the fan-and-merge pass before the cut (`WMO_FAN_REMERGE`), repeated, on the cut pieces, on the WMO's cutters, on M2 floors (`WMO_FAN_CUTTERS`, `M2_FAN_REMERGE`) | 850 (both places 820, 2–3 passes 821–814), pieces 852; 845; M2 527 / 201 | [M2 floors](#m2-floors) |
| other orders of the fan triangles, lone triangles kept out (`WMO_FAN_ORDER`, `WMO_FAN_SKIP_TRIANGLES`) | 848–687; 806 | [M2 floors](#m2-floors) |
| WMO faces as n-gons (fan, cut the triangles, merge: `WMO_FAN_CUT_TRIS`); vertex 0 never dropped (`MERGE_KEEP_V0`); stage 2 across groups (`WMO_FINAL_GROUPS`); strict cutter merge | 836; 847; 856; 874 | [How the generator was built](#how-the-generator-was-built) |

Layout follows the verified rules: MSVT in order of first use with vertices shared by position, MSVI and MSLK windows back to
back, MSUR the re-cut prefix (open), then the cut M2 polygons pushed to the front (descending MDDF order, each object's in
reverse), the uncut M2 polygons in MDDF order, then the WMOs in MODF order, each in seed order (the writer is not built
yet).

### Unlinked polygons

Across the corpus 48348 of 518092 polygons (9.3%) have no MSLK entry. About half are one object on tile 22_18,
which has no `_obj0` (no Cataclysm ADT places it, so it is out of scope): 29084 class-19 polygons at z 173 over
about 140 × 147 yd, 73.7% unlinked, the unlinked share falling along the MSUR list from 92% to 3%. It is almost all
of class 19's 31.5% unlinked; M2 polygons make most of the rest.

### What it resembles

Greedy merging of triangles into convex polygons, as in the navigation meshes of the time (Snook, Game Programming
Gems 1, 2000; Tozour, AI Game Programming Wisdom, 2002), with Newell's normal for the polygon planes, floors clipped
by the walls that pass through them, and small disconnected regions culled.

## Community claims

| Claim | Verdict |
|---|---|
| MSUR 0x02 = MSLK count, 0x18 = first MSLK | Confirmed |
| MSUR 0x1C = placement Z | Confirmed (WMO MODF height; 0 for M2s) |
| MSUR class 0x10..0x15 "height strata" | Refuted: flag bits (WMO, outdoor, not placed by the ADT) |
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
| MPRL 0x04 matches MSLK 0x04 for 98.97% | Refuted: MPRL 0x04 is an MSUR index (always < len(MSUR), the point on or over that polygon) |
| MSCN repeated, translated 8-point patterns on 00_00 | The two GuardTower instances' polygon centroids (see MSCN) |
| MSLK bit 3 (0x08) = height step / ledge | Agrees: the target is about 1 yd higher |
| MSLK bit 4 (0x10) = local WMO-only | Confirmed (counts identical), meaning still open |
| MSUR 0x00 has 7 values; the 0x10..0x13 role labels unsupported | Agrees on the values; decoded here as flags (WMO, outdoor, not placed by the ADT) |
| MSHD a/c overshoot the MSVT/MSCN extents, r = 0.78/0.85 | Agrees (r = 0.72 here, +28 yd median) |
| MSUR 0x1C map-wide match 69.7% of surfaces | Matching against the tile and its 8 neighbours gives 1057/1061 objects; the 4 unmatched are bit 0x04 floors, whose 0x1C is a WMO liquid height |
| "34.4% unlinked MSLK" retracted | Agrees |
| WL* liquids (.wlw/.wlm/.wll): heights match MH2O | Not in this corpus; not checked here |

## Open questions

1. MSHD a/b/c.
2. MSUR class bit 0x01 (= MOGP 0x8000 on every reproduced WMO polygon of 32_23, meaning unknown); MPRR type bit 0x20
   (liquid + object cover in the reference generator) and 0x19 (liquid under an object floor: not reproduced).
3. MSLK: which link candidates become links (the flags follow the geometry: 99.5%; offset, overlap, step, nearest
   candidate and mesh topology do not decide it), flag 4's partner choice, bit 0x10.
4. MPRL edge points: which (polygon, leaf) pairs get one (best rule so far Jaccard 0.56); the position and height rules
   are known.
5. MSCN: which WMO cut pieces keep the exact mean (on M2s: every cut piece); the 4+ corner polygons still 0.01–0.02 yd
   off the source-triangle centroid; the 10–28 yd outliers. (The common 0.1–0.26 yd shift is solved: the triangle
   routine's 0.33333.)
6. Object cover 0x10: what the big WMOs of 46_52 add (IoU 0.80 there against 0.975 on 32_23).
7. ND_Human_Wall's missing walkable area.
8. The exact depth limit for bit 0x04 floors under WMO liquid (between 1.45 and 1.61 yd, per triangle), and the
   terrain's swim rule for 0x09 (no single depth fits 32_23's river shores: best 93.6%).
9. Liquid cells with no MH2O under them (0.9%): sea-level areas at z 0 on 23_17, 23_18, 36_24. The user's check
   agrees: water removed, or cropped below the terrain when the ADTs were rebuilt.
10. Cuts inside WMO floors (merged first, then cut, then merged again): the exact inside test for trims along walls (the sampled rule 2 hurts once rule 1 cuts),
    the merge of cut pieces (the cut over-generates), and the re-split diagonals around missing WMO vertices; the 2 yd
    cut itself is the M2 one (own merged polygons, fit plane).
11. The merge past two triangles: how the 1/6 yd pair test extends to a growing polygon.
12. The removal leftovers: MOPY 0x40 faces (dropped mostly, not always), narrow and low pieces (the barracks' strips,
    peg and post tops), and the exceptions to the lone-polygon rule (corner-contact pairs, GuardTower's 9.2 yd² tops).
13. M2 floors: the order of the other objects' cutters (WestfallShed 1113214 needs a higher one first), the 29_18 dock
    plank and boardwalk slivers, and the float32 arithmetic of the cut crossings (which windmill copies keep the t153
    piece apart); the triangle filter, full rotation, the cut (own merged polygons with their fit planes, then the other
    objects' merged floors lowest first, cuts under 0.005 yd² skipped), the clip before the merge, the 0.2 mm convexity
    limit and the 0.01 yd² floor are known. No inside-solid rule across objects (1113214 runs through a wall).
14. MSUR order: which pass re-cuts the prefix polygons (where objects meet) and in what order it writes them; the M2
    section is a deque (cut pieces pushed to the front), the WMO sections on 29_18/29_19 look the same.
15. Why the bake's M2 scales differ from the Cataclysm `_obj0`'s (up to 0.3%), and why the 32_23 fences, the giant
    barrels (not a scale limit: other models are baked at 8714–14714) and the 29_18 ExcavationRopes were not baked.
16. MSCN z for polygons of 4 or more corners (best formula 81–83%).

Answered on 2026-12-06: the M2 placement rotation (full, not yaw only), the M2 triangle filter (1 yd²), the M2 floor
cut (rule 1, exact, by the model's own merged floor polygons and their least-squares planes), M2 merges in float32 with a
0.2 mm convexity limit (the windmill's t210), the tile clip before the M2 merge, the M2 part of the MSUR order (cut
pieces pushed to the front), M2 cuts by the other objects' merged floors (lowest first, 0.005 yd² minimum cut), the
0.01 yd² polygon floor, no terrain cut
on M2 floors, the WMO 2 yd cut (the M2 rule, per model, on the merged polygons), the object cover
rule (band + inside), ADT holes (covered), the MPRL order (depth-first leaves) and edge-point height, MSLK flag geometry,
link order and connection ids, what the MSUR prefix holds (re-cut polygons).

Answered on 2026-12-05: the extra steep cells (per-square rule, 53°), type 0x19 (liquid under an object floor), the
objects whose 0x1C matches no MODF (bit 0x04: floors under WMO liquid, 0x1C the liquid height), why whole WMO floor
pieces are dropped (step groups made into one polygon), the step and gap of those groups (1.6 yd, 0.5 yd).

## Checked in the editor (2026-12-05)

The user went through `docs/PM4-odd-cases.md` in WowEdit, one case per area. What they saw, and what came of it:

| Category | Seen in the editor | Result |
|---|---|---|
| Type 0x19 | Leftovers of boats in frozen water (14_50), a big boat (31_22, 5033 467), docks moved since the bake (31_22, 5172 459), a missing building (34_24, 3869 −1212), a missing boat (43_25) | 0x19 is liquid under an object floor; the objects are gone from the ADT. On 34_24 and 34_25 they are Undead Ziggurats |
| Type 0x29 | Missing cliff rocks like those nearby (17_51) | M2 collision in the water, removed since the bake |
| Extra steep cells | Red squares where the Impassable overlay marks only one of the square's two triangles, or only part of a triangle | The per-square rule; the list is now empty. The overlay is a different test (below) |
| Liquid with no MH2O | Deleted or cut water; MH2O is cropped below the terrain when the ADTs are built | Not a format question |
| Liquid height off MH2O | Steep, waterfall-like liquid: the pathing leaf stays flat at the top | A leaf holds one height; MH2O slopes |
| MSCN off the centroid | Mostly deleted objects | The list now only uses objects still placed where it can |
| MSLK flag 0x04, bit 0x10 | Objects deleted at the listed places | The list now takes links on WMOs that are still placed |
| MSUR classes 20/21 | With the bit 0x04 floors alone (the layer now called Under WMO liquid): the violet floors fill Stormwind's canals and its moonwell exactly, wherever there is WMO water | Bit 0x04 is a floor under WMO liquid; 0x1C on it is the liquid height (MLIQ checked: canals 95.474, moonwell 94.321, ziggurat slime) |
| MPRL far from the ground | Near-vertical cliffs, contact lines through the terrain; objects slightly moved | Gap measured along the ground normal; liquid-surface contacts left out |
| Cross-tile links to missing tiles | Many tiles were never released | Not a format question |
| MSUR 0x1C with no MODF | Blue portals near the slime flow on 49_28, near undercityslimebubbles01 and skullspout01 | It is the Undead Ziggurat's slime pool floor (class 20, 0x1C = the ziggurat's 167.567 + 4.709) |
| Destructibles on 00_00 | GuardTower uid 2156383 has no model in the editor | The placement is in the Cataclysm `_obj0`; the editor's ADT may not have it |

## Editor support

- **View > Display > Pathing (PM4)**: object floors by class, portals, links to neighbour tiles, terrain
  cells draped on the loaded ADT (walkable pale green, steep red, liquid blue at its height, liquid with an
  object darker blue, under an object amber, liquid under an object cyan), and ground contacts (a tick with a
  line to the polygon's centre; orange for interior points). Files are read from the project folder or the
  MPQs at `World\Maps\<map>\<map>_<x>_<y>.pm4`.
- **World > Pathing Tool** (the main toolbar's map button, right of the flight paths): turns the Pathing view on
  while it is up (and back to how it was when put down) and opens its window (`Tools/WowEditApp/PathingDlg.h`):
  each layer on or off without reading the files again (M2 floors, WMO floors, floors under WMO liquid (bit 0x04, violet),
  portals, path graph, ground contacts, and the terrain cells as walkable, steep, liquid and under objects), fills and outlines separately,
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
  world position, a `camGoto` line to look at it, and what to look for.
- The **Impassable** overlay (View > Display, "Impathable Polygons") is not the PM4 rule: it is Blizzard's 8.1
  editor shader, red per pixel where the face is steeper than **50°** (normal z < cos 50° = 0.643), from the screen
  derivatives of the position. PM4 terrain uses 53° per 2-cell square. So faces of 50–53° are red in the overlay
  and walkable in the pathing data, and faces near 50° look sprayed (the derivatives are noisy there).

- Portals are drawn as outlines, coloured by link flag: red for a partly shared edge or a step down, blue for a step
  up (drawn over the matching step-down portal at the same place), pale cyan for a target edge that is not
  collinear. Stairs in WMOs are mostly one sloped polygon each, which starts at floor height, so their entrances
  are red flag-2 portals, not steps. Step-up portals are real ledges about 1 yd high (32_37: 1263 of 6550 portals). They are not collision but the crossings between two polygons, like the red frames standing on
  edges at level changes in the 1.9.0 WoWEdit screenshot (`navmesh/image-029.png`, user's evidence folder). The
  match is by appearance only.
- The files are looked up as `<map>_<xx>_<yy>.pm4` (two digits, Blizzard's naming), then with the ADT naming.

Not drawn yet: the MSHD rectangle.
