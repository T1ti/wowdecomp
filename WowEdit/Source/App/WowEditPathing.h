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
//   - 00_00 also holds destructible buildings (MDBH/MDBI/MDBF, MDOS/MDSF): a surface set per building state, of
//     which one is drawn (WowEditSetPathingBuildingState).
//
// Drawn: each kind of element is a layer in a color of its own (WOWEDITPATHINGLAYER; the colors: s_layers), in groups:
// the floors of the M2s and of the WMOs, translucent and outlined, with a white outline when they are linked to a
// neighboring tile; the links, as the portals between two floors (not collision: a 2-yard frame on the part of the edge
// they share, red for most, as the red frames of the 1.9.0 WoWEdit screenshot; a step up is drawn over the way back down)
// or as the edge shared whole; the path graph; the terrain cells on the ground or on their liquid; the ground contacts, a
// tick with a line to their floor. Depth tested, so a floor sunk into its
// object is hidden where it is inside it (WowEditSetPathingThrough). A tile's floors are built once, when it first comes into view, its terrain a block of
// 4x4 chunks at a time as the client loads the ADT's chunks, and both kept in static vertex buffers, each with its box:
// the boxes outside the view frustum are not drawn. Turning the view on reads the files again.
//
// The classic view (WowEditSetPathingClassic) is Blizzard's, after the only known picture of it (WoWEdit "Data 1.9.0",
// Scholomance): the pathing takes the place of the WMOs, M2s and terrain, which are not drawn, and the Display bar's
// toggles for them (WMOs, Doodads, Terrain, Water) switch their pathing instead. Opaque floors, light gray or dark blue
// under liquid, with white edges; the portals white, or red for a step up; a cyan line standing on each link's point. Its
// dotted lines are no pattern: the lines have no depth bias, and the floor hides part of them. The picture has no
// terrain and no M2s, so how those look is inferred from the WMOs. It is what the Display bar's button shows; the
// view with a color for each layer is the Pathing Tool's (CPathingTool).

#ifdef WOWDECOMP_TOOL_FEATURES

#include <cstdint>
#include "Engine/Source/Tempest/CImVector.h"

class C3Vector;

void WowEditSetPathing(bool show);
bool WowEditGetPathing();

// WoWEdit 1.9.0's look (on by default), or a color for each layer. The layers, fills, outlines and
// WowEditSetPathingThrough are the second's alone. Rebuilds the tiles.
void WowEditSetPathingClassic(bool on);
bool WowEditGetPathingClassic();
// The CWorld::enables the world is drawn without, as the classic view takes their place; 0 when it is not shown.
uint32_t WowEditGetPathingHiddenEnables();

// What the view's layers are of
enum WOWEDITPATHINGGROUP : int32_t {
    WOWEDITPATHINGGROUP_M2, // the M2s' floors
    WOWEDITPATHINGGROUP_WMO, // the WMOs' floors
    WOWEDITPATHINGGROUP_LINKS, // MSLK, with the portals (MSPV)
    WOWEDITPATHINGGROUP_GRAPH, // MSCN
    WOWEDITPATHINGGROUP_TERRAIN, // MPRR
    WOWEDITPATHINGGROUP_CONTACTS, // MPRL
    NUM_WOWEDITPATHINGGROUPS,
};

// The layers of the view: a kind of element each, with a color of its own. Each is on or off without reading the files
// again (the Pathing tool window's checkboxes).
enum WOWEDITPATHINGLAYER : int32_t {
    WOWEDITPATHINGLAYER_M2,
    WOWEDITPATHINGLAYER_M2_BORDER, // outline: linked to a neighboring tile
    WOWEDITPATHINGLAYER_WMO, // PATHSURFACE_WMO; from here on by the flags beside it (PATHSURFACE_FLAGS)
    WOWEDITPATHINGLAYER_WMO_0x01,
    WOWEDITPATHINGLAYER_WMO_EXTERIOR,
    WOWEDITPATHINGLAYER_WMO_EXTERIOR_0x01,
    WOWEDITPATHINGLAYER_WMO_LIQUID,
    WOWEDITPATHINGLAYER_WMO_LIQUID_0x01,
    WOWEDITPATHINGLAYER_WMO_LIQUID_EXTERIOR,
    WOWEDITPATHINGLAYER_WMO_LIQUID_EXTERIOR_0x01,
    WOWEDITPATHINGLAYER_WMO_BORDER, // outline: linked to a neighboring tile
    WOWEDITPATHINGLAYER_LINK_SHARED_EDGE, // PATHLINK_SHARED_EDGE: the edge itself, without a portal (off at first)
    WOWEDITPATHINGLAYER_LINK_COLLINEAR, // PATHLINK_COLLINEAR: the portal
    WOWEDITPATHINGLAYER_LINK_GAP, // PATHLINK_GAP
    WOWEDITPATHINGLAYER_LINK_STEP, // PATHLINK_STEP with the first
    WOWEDITPATHINGLAYER_LINK_GAP_STEP, // and with the second
    WOWEDITPATHINGLAYER_LINK_BUILDING, // PATHLINK_BUILDING, of any kind
    WOWEDITPATHINGLAYER_GRAPH_FLOORS, // each floor's point (the graph is off at first)
    WOWEDITPATHINGLAYER_GRAPH_CONNECTIONS, // each connection's
    WOWEDITPATHINGLAYER_GRAPH_LINES, // from the first to the second
    WOWEDITPATHINGLAYER_TERRAIN_WALKABLE, // PATHCELL_TYPE
    WOWEDITPATHINGLAYER_TERRAIN_STEEP,
    WOWEDITPATHINGLAYER_TERRAIN_LIQUID,
    WOWEDITPATHINGLAYER_TERRAIN_LIQUID_M2,
    WOWEDITPATHINGLAYER_TERRAIN_LIQUID_WMO,
    WOWEDITPATHINGLAYER_TERRAIN_COVERED,
    WOWEDITPATHINGLAYER_CONTACT_EDGE, // at a floor's edge
    WOWEDITPATHINGLAYER_CONTACT_INSIDE, // inside a floor
    WOWEDITPATHINGLAYER_CONTACT_LINES, // from the contact to its floor's point
    NUM_WOWEDITPATHINGLAYERS,
};

void WowEditSetPathingLayer(int32_t layer, bool on);
bool WowEditGetPathingLayer(int32_t layer);
WOWEDITPATHINGGROUP WowEditGetPathingLayerGroup(int32_t layer);
// The color it is drawn in, opaque
CImVector WowEditGetPathingLayerColor(int32_t layer);
// All of a group's layers
void WowEditSetPathingGroup(WOWEDITPATHINGGROUP group, bool on);
// Whether a group's polygons are filled, and whether they are outlined: the floors, the portals (outlined alone at first)
// and the terrain cells. What has only lines does not depend on them.
void WowEditSetPathingFill(WOWEDITPATHINGGROUP group, bool on);
bool WowEditGetPathingFill(WOWEDITPATHINGGROUP group);
void WowEditSetPathingOutlines(WOWEDITPATHINGGROUP group, bool on);
bool WowEditGetPathingOutlines(WOWEDITPATHINGGROUP group);
// Whether what lies behind the ground and the objects shows too
void WowEditSetPathingThrough(bool on);
bool WowEditGetPathingThrough();
// The view frustum test (on by default; off draws every part within the far clip, to compare)
void WowEditSetPathingCull(bool on);
bool WowEditGetPathingCull();
// The destructible building state drawn: a DESTRUCTIBLE_STATE, -1 all. Rebuilds the tiles.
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
    uint32_t portals = 0;
    uint32_t terrainCells = 0;
    uint32_t chunksWaiting = 0; // ADT chunks not loaded yet, whose cells are not draped yet
    uint32_t contacts = 0;
    uint32_t layerCounts[NUM_WOWEDITPATHINGLAYERS] = {}; // what the tile has for each layer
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
// pathingGraph [0|1] (the MSCN path graph's layers) and pathingCull
// [0|1] (WowEditSetPathingCull), pathingClassic [0|1] (WowEditSetPathingClassic).
void WowEditPathingInitialize();

// From the world view each frame, after the scene and before GxuDebugDrawRender: draws the pathing of the tiles
// around the camera (viewOrigin: the view's origin, CWorldScene::s_activeWorldView) and queues its status line.
void WowEditDrawPathing(const C3Vector& camera, const C3Vector& viewOrigin);

#endif

#endif
