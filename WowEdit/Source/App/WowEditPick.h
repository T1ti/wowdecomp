#ifndef WOWEDIT_SOURCE_APP_WOWEDITPICK_H
#define WOWEDIT_SOURCE_APP_WOWEDITPICK_H

// WowEdit: picking in the world view (port).
//
// The one place the editor reaches into the client's ray queries. Everything here calls the client's own functions
// the way the client calls them (World::Intersect, and CMap::Intersect's two passes, CMap::VectorIntersect then
// CMap::VectorIntersectTerrain), so a change in how the client intersects reaches the editor through here alone.
//
// A pick is a ray from the cursor (WowEditPickRay), tested against each kind of thing the editor can pick; the
// nearest hit wins, and the terrain always blocks what is behind it (WowEditPickTerrain gives its distance). Distances
// are fractions of the ray, 0 at the camera and 1 at the far end, as the client's queries take and return them.
//
// Call these from the world update, with the editor camera's projection set (CameraGetLineSegment reads it) and
// after CWorldScene::SetCameraTarget, which sets the view the M2 hit test takes its rays into.
//
// With see-through WMOs on (WoW/Source/WorldClient/WorldEditHooks.h), the WMOs are picked as they are drawn: the
// exterior groups left out are not hit, and a WMO face is hit only from its front, so a ray from outside goes through
// the walls the view sees through and on to what is behind them (the client's queries hit a face from either side).

#ifdef WOWDECOMP_TOOL_FEATURES

#include <cstdint>
#include "Engine/Source/Tempest/C3Vector.h"
#include "WoW/Source/WorldClient/World.h"

class CM2Model;
class CMapBaseObj;
class CMapChunk;
class CMapObjDef;

// The world ray under a cursor position (NDC, 0 to 1 across the view, y up); false off the view.
bool WowEditPickRay(float x, float y, const C3Vector& cameraPosition, C3Vector& start, C3Vector& end);

// The terrain's distance along the ray, 1 if the ray misses it.
float WowEditPickTerrain(const C3Vector& start, const C3Vector& end, const CMapChunk** chunk = nullptr);

// The terrain along the ray as if it had no holes (the Holes tool's cursor, WowEditChunkEdits.h): the first point
// where the ray goes under the loaded chunks' heights, found by samples about a yard apart, or the terrain's hit when
// that is nearer. False on a miss.
bool WowEditPickTerrainThroughHoles(const C3Vector& start, const C3Vector& end, C3Vector& point);

// The ground along the ray, for what stands on it (a spawn moved or dropped, a marker): the terrain and the game's
// collision, the WMOs' collision faces and the M2s' collision meshes, as the game puts units on them, not the render
// faces. Only where a creature can stand counts, up to the client's slope limit for creatures (80 degrees; players 50): the WMO faces that
// face up, from either side, and the terrain and M2 collision whose slope (from two rays beside it) faces the ray's
// start; steeper surfaces let the ray go on. False on a miss; *distance, if given, the fraction of the ray.
bool WowEditPickGround(const C3Vector& start, const C3Vector& end, C3Vector& point, float* distance = nullptr);

// The ground under the cursor: WowEditPickGround up to just past the first surface the view sees along the ray (the
// terrain, the WMOs as drawn, the M2s' collision), never behind a wall. False when there is no ground there: then
// nothing moves.
bool WowEditPickCursorGround(const C3Vector& start, const C3Vector& end, C3Vector& point, float* distance = nullptr);

// The nearest map object along the ray, nearer than *distance (which it lowers): the WMOs (their render faces) and the
// M2 doodads, those placed in the ADTs and in the WMOs' doodad sets (their render batches), as the game's mouse hit
// test sees them. The terrain is not tested: see WowEditPickTerrain.
struct WowEditMapObjectHit {
    CMapObjDef* mapObjDef; // a WMO placement, or nullptr
    CMapBaseObj* doodad; // the M2's owner (a CMapDoodadDef), or nullptr
};
bool WowEditPickMapObject(const C3Vector& start, const C3Vector& end, bool wmos, bool m2s, float* distance, WowEditMapObjectHit& hit);

// The editor's own models (WowEditModels.h) along the ray, as the game picks the units and game objects under the
// cursor (CGWorldFrame::FindClosestModel): each model the caller adds between the begin and the end is tested by its
// render triangles in its current pose. A model not loaded yet is left out (CM2Model::AddToHitList). The end returns
// the owner of the nearest hit nearer than *distance (which it lowers), or null.
void WowEditBeginModelPick();
void WowEditAddModelPick(CM2Model* model, void* owner);
void* WowEditEndModelPick(const C3Vector& start, const C3Vector& end, float* distance);

// What the game's world hit test reports along the ray (World::Intersect with the hit-test debug info, as the
// client's debug display fills it), for Location Info.
struct WowEditLocation {
    C3Vector point;
    float distance;
    const CMapChunk* chunk; // the chunk under the point, nullptr off the loaded terrain
    // The model the point is on (m_numModels and m_numParents 0 when the point is on the terrain).
    World::HitTestDebug model;
};
bool WowEditPickLocation(const C3Vector& start, const C3Vector& end, WowEditLocation& location);

#endif

#endif
