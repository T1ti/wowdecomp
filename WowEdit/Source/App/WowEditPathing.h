#ifndef WOWEDIT_SOURCE_APP_WOWEDITPATHING_H
#define WOWEDIT_SOURCE_APP_WOWEDITPATHING_H

// WowEdit: the Pathing view (port), a button of WoWEdit's Display bar ("View Pathing"): the server's pathing mesh of
// the map tiles around the camera, read from the map's PM4 files.
//
// The data: PM4 files of Blizzard's own server map data (MVER 12304, between 3.3.3 and 3.3.5a), one per map tile,
// named as the tile's ADT (World\Maps\<map>\<map>_<x>_<y>.pm4), only known for the development map so far. They are
// read through the client's file system: the project folder (loose files) or the MPQs. Their chunks have no
// documentation from Blizzard; what the view reads was established from the files themselves (the community's names,
// wowdev.wiki PM4, are guesses, and kept only where the files bear them out). The full format, the evidence for each
// field, how the data relates to the ADT/WMO/M2 data it was baked from, and the open questions are in docs/PM4.md;
// Tools/PM4Research has the Python readers and verify.py, which re-checks it against the files. Two parts:
//   - The objects' floors (WMOs and M2 doodads): a navigation mesh of flat convex polygons.
//     - MSVT: the floor vertices, MSVI: indices into it;
//     - MSUR (32 bytes): a floor polygon: its class (byte 0, flags: 0x10 a WMO's, 0x02 in an outdoor group, 0x04 under a
//       WMO's liquid; 3 for an M2's), its vertex count (byte 1, 3 to 10), its link count (byte 2), its plane (a unit
//       normal and the distance, n.p + d = 0, walkable when the normal's z is cos 53 deg = 0.6018 or more), its first MSVI index
//       (0x14), its first MSLK index (0x18), and its WMO's MODF height as a float (0x1C, 0 for an M2's; under liquid,
//       the liquid's surface height);
//     - MSLK (20 bytes): a polygon's links to its neighbors, one per shared edge part: byte 1 the polygon's edge,
//       0x04 the connection (shared by the two directions), the neighbor's MSUR index at 0x10, its tile at 0x0C
//       (0xFFFF followed by the tile's y and x bytes). Links on a partly shared or stepped edge carry a window of MSPI
//       (its first index, a 24-bit signed number at 0x08, -1 for none, and its count at 0x0B): the portal, a 2-yard
//       vertical quad on the shared part of the edge;
//     - MSPV: the portal vertices, MSPI: indices into it;
//     - MSCN: the path graph's points: each polygon's point, mostly its area centroid (one per MSUR), then each
//       connection's portal center;
//   - The terrain: a quadtree of square cells (MPRR) over a 512-cell grid a tile side (4 cells to an ADT cell), each
//     cell walkable ground, too steep, liquid (its height in the cell) or under an object; the heights come from the
//     ADT. MPRL: the points where the ground meets a floor polygon, which join the two parts.
//   - 00_00 also holds destructible buildings (MDBH/MDBI/MDBF, MDOS/MDSF): a surface set per building state, all of
//     them drawn here on top of each other.
// Vertices are stored as (17066.67 - world x, 17066.67 - world y, world z), in yards.
//
// Drawn: the floor polygons, translucent and outlined, in a color per class (3 blue; 0x10, 0x11, 0x12, 0x13 yellow,
// orange, green, magenta; brown for the steep 0x14/0x15); the portals as outlines, with translucent planes on request (not collision: the crossings
// between two polygons, a 2-yard frame on the part of the edge they share; red for a partly shared edge or a step down, blue for
// a step up (drawn over its step down), pale cyan for a target edge that is not collinear), as the 1.9.0 WoWEdit screenshot's red frames; the outline of a polygon linked to a neighboring tile in white; the
// terrain cells on the ground (walkable pale green, steep red, liquid blue on the liquid and darker blue with an object
// in it, under an object amber, liquid under an object cyan), and the ground contacts as a yellow tick with a line to
// their polygon's center (orange for a point inside the polygon). Depth tested, so a floor sunk into its object is
// hidden where it is inside it. A tile's floors are built once, when it first comes into view, its terrain a block of
// 4x4 chunks at a time as the client loads the ADT's chunks, and both kept in static vertex buffers, each with its box:
// the boxes outside the view frustum are not drawn. Turning the view on reads the files again.
//
// How Blizzard's editor drew it is not known; the 1.9.0 WoWEdit screenshot shows a WMO's pathing as outlined
// polygons, with white, dashed and red edges.

#ifdef WOWDECOMP_TOOL_FEATURES

#include <cstdint>

class C3Vector;

void WowEditSetPathing(bool show);
bool WowEditGetPathing();

// The layers of the view, each on or off without reading the files again (the Pathing tool window's checkboxes).
enum WOWEDITPATHINGLAYER : int32_t {
    WOWEDITPATHINGLAYER_FLOORS_M2, // MSUR class 3: M2 doodads' floors
    WOWEDITPATHINGLAYER_FLOORS_WMO, // MSUR classes 0x10..0x13: placed WMOs' floors
    WOWEDITPATHINGLAYER_FLOORS_UNDER_LIQUID, // MSUR bit 0x04 (classes 0x14, 0x15): floors under a WMO's liquid
    WOWEDITPATHINGLAYER_PORTALS, // MSPV/MSPI: the crossings between floors
    WOWEDITPATHINGLAYER_GRAPH, // MSCN: each floor's point to its connections' portal points (off at first)
    WOWEDITPATHINGLAYER_CONTACTS, // MPRL: where the ground meets a floor
    WOWEDITPATHINGLAYER_TERRAIN_WALKABLE, // MPRR cells, by type: 0x03
    WOWEDITPATHINGLAYER_TERRAIN_STEEP, // 0x05
    WOWEDITPATHINGLAYER_TERRAIN_LIQUID, // types with bit 0x08
    WOWEDITPATHINGLAYER_TERRAIN_OBJECT, // types with bit 0x10 and no 0x08
    NUM_WOWEDITPATHINGLAYERS,
};

void WowEditSetPathingLayer(int32_t layer, bool on);
bool WowEditGetPathingLayer(int32_t layer);
// The floors' and terrain cells' translucent fills and their outlines.
void WowEditSetPathingFill(bool on);
bool WowEditGetPathingFill();
void WowEditSetPathingOutlines(bool on);
bool WowEditGetPathingOutlines();
// Portals as translucent planes, besides their rectangle outlines (off: the rectangles alone).
void WowEditSetPathingPortalPlanes(bool on);
bool WowEditGetPathingPortalPlanes();
// The destructible building state drawn (00_00): 0 intact, 1..3 the MDBH alternatives, -1 all. Rebuilds the tiles.
void WowEditSetPathingBuildingState(int32_t state);
int32_t WowEditGetPathingBuildingState();

// The tile under the camera and the tiles in view, as of the last frame drawn.
struct WowEditPathingInfo {
    int32_t tileX = -1;
    int32_t tileY = -1;
    bool read = false; // the tile's file was looked for
    bool found = false;
    char path[260] = {};
    uint32_t floors = 0;
    uint32_t underLiquidFloors = 0; // under a WMO's liquid (MSUR bit 0x04)
    uint32_t neighborLinks = 0; // floors linked to a neighboring tile
    uint32_t portals = 0;
    uint32_t terrainCells = 0;
    uint32_t terrainCellsByKind[4] = {}; // walkable, steep, liquid, under an object
    uint32_t chunksWaiting = 0; // ADT chunks not loaded yet, whose cells are not draped yet
    uint32_t contacts = 0;
    uint32_t header[3] = {}; // MSHD a, b, c (meaning open; docs/PM4.md)
    uint32_t tilesInView = 0;
    uint32_t floorsInView = 0;
    uint32_t portalsInView = 0;
    uint32_t terrainCellsInView = 0;
    // The parts (vertex buffers) of the layers on in the tiles in view, those drawn (the others are out of the view
    // frustum), and what they drew.
    uint32_t partsInView = 0;
    uint32_t partsDrawn = 0;
    uint32_t drawCalls = 0;
    uint32_t trianglesDrawn = 0;
    uint32_t linesDrawn = 0;
};

const WowEditPathingInfo& WowEditGetPathingInfo();
// Registers the console commands: pathingState [n] (the destructible building state drawn, 0 intact by default, -1 all),
// pathingGraph [0|1] (the MSCN path graph layer: each polygon's point to its connections' portal points) and pathingCull
// [0|1] (the view frustum test, on by default; off draws every part within the far clip, to compare).
void WowEditPathingInitialize();

// From the world view each frame, after the scene and before GxuDebugDrawRender: draws the pathing of the tiles
// around the camera (viewOrigin: the view's origin, CWorldScene::s_activeWorldView) and queues its status line.
void WowEditDrawPathing(const C3Vector& camera, const C3Vector& viewOrigin);

#endif

#endif
