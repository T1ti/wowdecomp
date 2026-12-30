#ifndef WOWEDIT_SOURCE_APP_WOWEDITPATHING_H
#define WOWEDIT_SOURCE_APP_WOWEDITPATHING_H

// WowEdit: the Pathing view (port), a button of WoWEdit's Display bar ("View Pathing"): the server's pathing mesh of
// the map tiles around the camera, read from the map's PM4 files.
//
// The data: PM4 files, one per map tile, named as the tile's ADT (World\Maps\<map>\<map>_<x>_<y>.pm4). Blizzard's own
// are only known for the development map (server map data, MVER 12304, between 3.3.3 and 3.3.5a); MakePathing
// (WoW/Tools/MakePathing) makes them for any map. They are read through the client's file system: the project folder
// (loose files) or the MPQs. The structures are in WoW/Common/PathingDefs.h, the full format, the evidence for each
// field and the open questions in docs/PM4.md. Two parts:
//   - The objects' floors (WMOs and M2 doodads): a navigation mesh of flat convex polygons (MSUR), their links to their
//     neighbors (MSLK), the portals of links on a partly shared or stepped edge (MSPV, a 2-yard vertical quad on the
//     shared part of the edge), and the path graph's points (MSCN: each polygon's, then each connection's);
//   - The terrain: a quadtree of square cells (MPRR) over a 512-cell grid a tile side (4 cells to an ADT cell), each
//     cell walkable ground, too steep, liquid (its height in the cell) or under an object; the heights come from the
//     ADT. MPRL: the points where the ground meets a floor polygon, which join the two parts.
//   - 00_00 also holds destructible buildings (MDBH/MDBI/MDBF, MDOS/MDSF): a surface set per building state, all of
//     them drawn here on top of each other.
//
// Drawn: the floor polygons, translucent and outlined, in a color per class (an M2's blue; a WMO's yellow
// or orange indoors, green or magenta outdoors; violet under a liquid); the portals as outlines, with translucent planes on request (not collision: the crossings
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
    WOWEDITPATHINGLAYER_FLOORS_M2, // M2 doodads' floors
    WOWEDITPATHINGLAYER_FLOORS_WMO, // placed WMOs' floors (PATHSURFACE_WMO)
    WOWEDITPATHINGLAYER_FLOORS_UNDER_LIQUID, // floors under a WMO's liquid (PATHSURFACE_UNDER_LIQUID)
    WOWEDITPATHINGLAYER_PORTALS, // MSPV/MSPI: the crossings between floors
    WOWEDITPATHINGLAYER_GRAPH, // MSCN: each floor's point to its connections' portal points (off at first)
    WOWEDITPATHINGLAYER_CONTACTS, // MPRL: where the ground meets a floor
    WOWEDITPATHINGLAYER_TERRAIN_WALKABLE, // MPRR cells, by PATHCELL_TYPE
    WOWEDITPATHINGLAYER_TERRAIN_STEEP,
    WOWEDITPATHINGLAYER_TERRAIN_LIQUID, // with PATHCELL_FLAG_LIQUID
    WOWEDITPATHINGLAYER_TERRAIN_OBJECT, // PATHCELL_COVERED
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
    uint32_t header[3] = {}; // SMPathHeader::size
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
