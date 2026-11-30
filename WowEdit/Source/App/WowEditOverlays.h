#ifndef WOWEDIT_SOURCE_APP_WOWEDITOVERLAYS_H
#define WOWEDIT_SOURCE_APP_WOWEDITOVERLAYS_H

// WowEdit: the view overlays drawn on Gxu debug draw (port), each one a button of WoWEdit's Display bar:
//   - Layer Count ("Show the number of textures painted on terrain"): each terrain chunk's texture layer count (0-4)
//     over its center, as an outlined number within 300 yards of the camera and a dot (a disc facing the camera) out
//     to 1000 yards, in a color per count.
//     After screenshots of Blizzard's editor: 4 yellow, 3 dark blue, 2 light turquoise, 1 green, 0 dark gray.
//   - Death Plane ("View Death Plane"): the height under which the client gives up on the camera. That is the lower
//     plane of each map tile's flight bounds (the ADT MFBO chunk, CMapArea::flyingBbox, read by
//     World::GetFlightBoundsLower), and -500 where a tile has none, in dungeons, or is not loaded; drawn out to the
//     far clip. The camera code (CGCamera) holds the camera at that height and plays "SpaceDeathUniversal" when it
//     goes under. AreaTable.dbc's MinElevation (-500 for nearly every area) is not read by the 3.3.5 client.
//   - Taxi Paths ("Taxi paths"): the TaxiPathNode.dbc paths on the current map, flight paths and transport routes
//     alike, as the curves the client builds from them (ShipPath's legs, each a Catmull-Rom spline through its
//     nodes), with a cone at each node pointing along the path, and a sphere at each taxi node (TaxiNodes.dbc).
// And the Flight Bounds tool's view (the tools bar, not a Display toggle): both planes of the tiles' flight bounds,
// upper and lower, as translucent planes like the Death Plane's, or as 4.1's CMap::RenderFlightBounds drew them (a
// textured barrier over the 7 x 7 tiles around the camera).

#ifdef WOWDECOMP_TOOL_FEATURES

#include <cstdint>

class C3Vector;

void WowEditSetLayerCount(bool show);
bool WowEditGetLayerCount();
void WowEditSetDeathPlane(bool show);
bool WowEditGetDeathPlane();
void WowEditSetTaxiPaths(bool show);
bool WowEditGetTaxiPaths();
void WowEditSetFlightBounds(bool show);
bool WowEditGetFlightBounds();

enum WOWEDITFLIGHTBOUNDSSTYLE {
    WOWEDITFLIGHTBOUNDS_EDITOR, // translucent planes with outlines (the default)
    WOWEDITFLIGHTBOUNDS_4_1, // 4.1's CMap::RenderFlightBounds
};

void WowEditSetFlightBoundsStyle(WOWEDITFLIGHTBOUNDSSTYLE style);
WOWEDITFLIGHTBOUNDSSTYLE WowEditGetFlightBoundsStyle();

// From the world view each frame, after the scene and before GxuDebugDrawRender: queues the overlays that are on.
void WowEditDrawOverlays(const C3Vector& camera, int32_t mapId);

#endif

#endif
