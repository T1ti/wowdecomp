#include "WowEdit/Source/App/WowEditWorldView.h"

#ifdef WOWDECOMP_TOOL_FEATURES

#include <cfloat>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include "Engine/Source/Base/Coordinate.h"
#include "Engine/Source/BlizzardCore/SFile2-Core.h"
#include "Engine/Source/Tempest/cmath.h"
#include "WoW/Source/Console/ConsoleVar.h"
#include "WoW/Source/Console/IConsole.h"
#include "Engine/Source/Event/Event.h"
#include "Engine/Source/Model2/M2Model.h"
#include "Engine/Source/Model2/M2Cache.h"
#include "Engine/Source/Gx/CGxDevice/CGxDevice.h"
#include "Engine/Source/Gx/Gx.h"
#include "Engine/Source/Gxu/Gxu.h"
#include "Engine/Source/Gxu/GxuDebugDraw.h"
#include "Engine/Source/Model2/M2Scene.h"
#include "Engine/Source/Os/Time.h"
#include "Engine/Source/Scrn/Scrn.h"
#include "Engine/Source/Os/TimeManager.h"
#include "Engine/Source/Services/Camera.h"
#include "Engine/Source/Services/AsyncFile.h"
#include "Engine/Source/Services/Texture.h"
#include "Engine/Source/ShaderEffect/CShaderEffect.h"
#include "Engine/Source/Storm/H/storm.h"
#include "Engine/Source/Tempest/C44Matrix.h"
#include "Engine/Source/Tempest/CRect.h"
#include "Engine/Source/Tempest/CiRect.h"
#include "WoW/Common/TextureCache.h"
#include "WoW/Source/DB/Rec/MapRec.h"
#include "WoW/Source/SoundInterface/SoundInterface2.h"
#include "WoW/Source/UIUtil/CSimpleCamera.h"
#include "WoW/Source/WorldClient/Barrier.h"
#include "WoW/Source/WorldClient/CMapBaseObjLink.h"
#include "WoW/Source/WorldClient/DayNight.h"
#include "WoW/Source/WorldClient/DayNight__DNInfo.h"
#include "WoW/Source/WorldClient/FrameTime.h"
#include "WoW/Source/WorldClient/CMap.h"
#include "WoW/Source/WorldClient/CMapArea.h"
#include "WoW/Source/WorldClient/CMapChunk.h"
#include "WoW/Source/WorldClient/CMapObj.h"
#include "WoW/Source/WorldClient/MapObjDef.h"
#include "WoW/Source/WorldClient/MapRenderChunk.h"
#include "WoW/Source/WorldClient/MapWeather.h"
#include "WoW/Source/WorldClient/Types.h"
#include "WoW/Source/WorldClient/World.h"
#include "WoW/Common/MapDefs.h"
#include "WoW/Source/WorldClient/WorldEditHooks.h"
#include "WowEdit/Source/App/WowEditAreaEdits.h"
#include "WowEdit/Source/App/WowEditTerrainEdits.h"
#include "WowEdit/Source/App/WowEditChunkEdits.h"
#include "WowEdit/Source/App/WowEditCamera.h"
#include "WowEdit/Source/App/WowEditCameraTools.h"
#include "WowEdit/Source/App/WowEditDoodads.h"
#include "WowEdit/Source/App/WowEditPick.h"
#include "WowEdit/Source/App/WowEditInput.h"
#include "WowEdit/Source/App/WowEditLocationInfo.h"
#include "WowEdit/Source/App/WowEditMapSession.h"
#include "WowEdit/Source/App/WowEditOverlays.h"
#include "WowEdit/Source/App/WowEditMapStitcher.h"
#include "WowEdit/Source/App/WowEditPlacement.h"
#include "WowEdit/Source/App/WowEditRenderDistance.h"
#include "WowEdit/Source/App/WowEditPathing.h"
#include "WowEdit/Source/App/WowEditSelection.h"
#include "WowEdit/Source/App/WowEditSpawns.h"
#include "WowEdit/Source/App/WowEditStats.h"
#include "WowEdit/Source/App/WowEditViewToggles.h"
#include "WowEdit/Source/WowEdit.h"
#include "WowEdit/Source/WowEditTerrain.h"

#ifdef WOWDECOMP_DEBUG_FEATURES
#include "WoW/Source/DebugFeatures.h"
#endif

// See WowEditWorldView.h.
//
// The host contract: what CGWorldFrame::OnWorldUpdate / OnWorldRender do each frame for the world, and what the
// editor's frame does instead. The client's shared world code expects its host to do these, in this order.
//
//   CGWorldFrame::OnWorldUpdate                          WowEdit (UpdateWorld)
//   CBarrier::SetViewerPos (the active mover)            the camera's position (no mover)
//   CWorldScene::SetCameraTarget (the camera target)     no target: camTransportView, the M2 hit test's view
//   CGCamera set-up, projection and view                 the free camera (WowEditCamera.h), the same clip ranges
//   UpdateDayNight (the server's time)                   the editor's time of day, the camera as light reference
//   World::SetObjectCollisionCallback                    skipped: no game objects
//   CWorld::Update (the player's position)               the camera's position, with the editor's view inputs
//   SI2::SetListenerAttributes (the camera)              the same
//
//   CGWorldFrame::OnWorldRender                          WowEdit (RenderWorld)
//   UpdateScreenEffectParams, FFX::Start / Finish        skipped: the full-screen glow and effects
//   CM2Model::SetDebugWorldCollision (debug builds)      the same
//   CWorld::Render                                       CWorldScene::Render: not CheckAndSendBotDetected, which
//                                                        reports to the server
//   RenderFootprints, units, name plates, spells         skipped: no game objects (the Spawn Tool's models,
//                                                        WowEditSpawns.h, are the editor's own in the M2 scene)
//   the M2 passes, detail doodads, liquids, weather,     the same, in the same order
//   barriers, particulates, glares
//   WorldDebugRenderLate (debug builds)                  the same (it draws the portal planes CMapObj defers)
//   RenderCollisionInfo (debug builds)                   skipped: the player's collision
//   GxuDebugDrawRender                                   the same, after the editor overlays
//
// The input (WowEditInput.h) and the camera's controls (WowEditCamera.h) are modules of their own; the editor's
// overlays (WowEditOverlays.h, WowEditSelection.h, WowEditLocationInfo.h) are queued on the Gxu debug draw here.

static WorldEditView s_view;
static HLAYER s_layer;
static CWowEditMapSession s_map;
static CWowEditAreaEdits* s_areaEdits;
static CWowEditTerrainEdits* s_terrainEdits;
static CWowEditChunkEdits* s_chunkEdits;
static int32_t s_timeOfDay = 12 * 60;
// How far the fog reaches (DayNight's farClip, which DayNight::UpdateFog ends the fog at): with the fog on, the game's
// view distance at the editor's quality (GameFarClip) when it is nearer than the editor's; the editor's view distance
// without; or the terrain tiles' nearest edge when that is nearer. Not the camera's far clip, which the editor extends
// past the tiles' farthest corner and down to the ground: the fog would thin out with it and leave the terrain's edge
// bare before the horizon.
static float s_fogReach;
// Drop the camera onto the ground once the terrain under it has loaded (a map opened without a position).
static bool s_dropToGround;

// Northshire Abbey, the default start on map 0.
static const C3Vector NORTHSHIRE(-8949.95f, -132.49f, 103.53f);
static const float NORTHSHIRE_YAW = 0.0f;
static const float DROP_HEIGHT = 40.0f; // yards above the ground after a drop
// The height above the ground of the pending drop (DROP_HEIGHT, or WowEditWorldGoTo's).
static float s_dropHeight = DROP_HEIGHT;

static CSimpleCamera* Camera() {
    return s_view.m_camera;
}

// ---- Update and render

static bool FindGroundBelow(const C3Vector& position, C3Vector& hit) {
    C3Vector start(position.x, position.y, 5000.0f);
    C3Vector end(position.x, position.y, -5000.0f);
    float distance = 1.0f;
    return World::Intersect(start, end, &hit, &distance, WORLD_QUERY_TERRAIN, nullptr) != 0;
}

// A map opened without a position: once the terrain under the camera has loaded, set the camera above it.
static void DropToGround() {
    CSimpleCamera* camera = Camera();
    C3Vector hit;

    if (FindGroundBelow(camera->m_position, hit)) {
        camera->m_position.z = hit.z + s_dropHeight;
        s_dropToGround = false;
    }
}

// CGWorldFrame::UpdateDayNight without the game objects: the camera is the light reference, and the time of day is
// the editor's (the game takes it from the server).
static void UpdateDayNight(const C3Vector& forward, float elapsedSec) {
    CSimpleCamera* camera = Camera();
    DayNight::DNInfo* info = DayNight::GetInfo();
    info->farClip = s_fogReach > 0.0f ? s_fogReach : camera->m_clipRange.h;
    info->deltaSec = elapsedSec;
    info->timeSec = OsGetAsyncTimeMs() * 0.001f;
    info->cameraPos = camera->m_position;
    info->cameraDir = forward;
    info->lightRefPos = camera->m_position;
    info->playerPos = camera->m_position;
    info->timeOfDay = s_timeOfDay;
    info->dayProgression = s_timeOfDay * (1.0f / 1440.0f);
    info->day = 0.0f;

    const MapRec* map = s_map.GetMap();

    if (map && map->m_timeOfDayOverride != -1) {
        float progression = map->m_timeOfDayOverride * (1.0f / 1440.0f);

        if (progression >= 0.0f && progression <= 1.0f) {
            info->timeOfDay = 0;
            info->dayProgression = progression;
        }
    }

    info->weatherIntensity = World::s_weather ? World::s_weather->m_densityBlend * World::s_weather->m_fogIntensity : 0.0f;
}

// The world ray under the cursor, from the view's origin; false off the view, without the focus or a map.
static bool CursorRay(const C3Vector& viewOrigin, C3Vector& start, C3Vector& end) {
    if (!WowEditInputHasFocus() || !s_map.GetMap()) {
        return false;
    }

    const float width = NDCToDDCWidth(1.0f);
    const float height = NDCToDDCHeight(1.0f);
    if (width <= 0.0f || height <= 0.0f) {
        return false;
    }

    float x = -1.0f;
    float y = -1.0f;
    EventInputGetMousePosition(&x, &y);
    x /= width;
    y /= height;
    if (!(x >= 0.0f && x <= 1.0f && y >= 0.0f && y <= 1.0f)) {
        return false;
    }

    CameraGetLineSegment(x, y, &start, &end);
    start += viewOrigin;
    end += viewOrigin;
    return true;
}

// Through holes: the Holes tool's cursor (WowEditPickTerrainThroughHoles), which can point at a hole to fill it.
static bool PickCursorTerrain(const C3Vector& viewOrigin, C3Vector& hit, bool throughHoles = false) {
    C3Vector start;
    C3Vector end;
    if (!CursorRay(viewOrigin, start, end)) {
        return false;
    }

    float fraction = 1.0f;
    if (throughHoles) {
        if (!WowEditPickTerrainThroughHoles(start, end, hit)) {
            return false;
        }
    } else if (!World::Intersect(start, end, &hit, &fraction, WORLD_QUERY_TERRAIN, nullptr) || !World::IsValidPosition(hit, 0.0f)) {
        return false;
    }

    const C2Vector xy(hit.x, hit.y);
    const CMapChunk* chunk = CMap::GetChunkAtPosition(&xy);
    return chunk && s_view.IncludesTerrain(chunk->bbox2);
}

// The cameras' fields of view: the projection's vertical angle is 0.6 of it (CSimpleCamera::SetGxProjectionAndView).
// WoWEdit's is 60 degrees, measured on its screenshots: 1.9.0 (Scholomance, 2004) and 4.0.0 (Telaar, 2010, on a wide
// screen). The game's is 54 (CGCamera), which game view takes.
static const float EDITOR_FOV = 60.0f * DEG_TO_RAD / 0.6f;
static const float GAME_FOV = HALF_PI;
static float s_fovBeforeGameView = EDITOR_FOV;

void WowEditWorldSetGameView(bool on) {
    if (on != s_view.m_gameView && s_view.m_camera) {
        if (on) {
            s_fovBeforeGameView = s_view.m_camera->m_fov;
        }

        s_view.m_camera->m_fov = on ? GAME_FOV : s_fovBeforeGameView;
    }

    s_view.m_gameView = on;
}

bool WowEditWorldGetGameView() {
    return s_view.m_gameView;
}

bool WowEditWorldPickTerrain(C3Vector& position, bool throughHoles) {
    // The terrain pass uses the active camera-relative world view.
    return PickCursorTerrain(CWorldScene::s_activeWorldView, position, throughHoles);
}

// Whole terrain tiles (WowEditRenderDistance.h): the ADT tiles out to TerrainTiles from the camera's.
struct TerrainTiles {
    CiRect chunkRect; // as CWorld::chunkRect: x along the ADT files' X (world -Y), y along their Y (world -X)
    CRect bounds; // in world X and Y, just inside the tiles' edges
    float farthest; // horizontally, from the camera to the farthest corner
    float nearest; // to the nearest edge
    float nearestInside; // to the nearest edge that has map past it (not the map's own edge); FLT_MAX for none
};

// The tile the terrain tiles are around (-1 before the first), and how far past its edge the camera goes before
// they follow it, in yards.
static int32_t s_tileX = -1;
static int32_t s_tileY = -1;
static const float TILE_HYSTERESIS = 64.0f;

static bool GetTerrainTiles(const C3Vector& position, TerrainTiles& tiles) {
    if (!WowEditGetWholeTiles()) {
        return false;
    }

    const int32_t reach = static_cast<int32_t>(WowEditGetDistance(WOWEDITDISTANCE_TERRAIN_TILES) + 0.5f);
    const float tileSize = HALF_WORLD_SIZE / 32.0f;
    // World::PrepareAreaOfInterest's indices, by tile: X from world Y, Y from world X, both from the map's corner.
    const float fromCornerX = (HALF_WORLD_SIZE - position.y) / tileSize;
    const float fromCornerY = (HALF_WORLD_SIZE - position.x) / tileSize;

    // The tiles follow the camera's tile once the camera is a little past its edge, so that moving along an edge
    // does not load and drop a row of tiles back and forth.
    const float margin = TILE_HYSTERESIS / tileSize;

    if (s_tileX < 0 || fromCornerX < s_tileX - margin || fromCornerX > s_tileX + 1 + margin || fromCornerY < s_tileY - margin || fromCornerY > s_tileY + 1 + margin) {
        s_tileX = static_cast<int32_t>(floorf(fromCornerX));
        s_tileY = static_cast<int32_t>(floorf(fromCornerY));
    }

    const int32_t tileX = s_tileX;
    const int32_t tileY = s_tileY;
    const int32_t minTileX = tileX - reach < 0 ? 0 : tileX - reach;
    const int32_t maxTileX = tileX + reach >= MAP_AREAS_PER_AXIS ? MAP_AREAS_PER_AXIS - 1 : tileX + reach;
    const int32_t minTileY = tileY - reach < 0 ? 0 : tileY - reach;
    const int32_t maxTileY = tileY + reach >= MAP_AREAS_PER_AXIS ? MAP_AREAS_PER_AXIS - 1 : tileY + reach;

    if (minTileX > maxTileX || minTileY > maxTileY) {
        return false;
    }

    tiles.chunkRect.minX = minTileX * MAP_CHUNKS_PER_AREA_AXIS;
    tiles.chunkRect.maxX = maxTileX * MAP_CHUNKS_PER_AREA_AXIS + MAP_CHUNKS_PER_AREA_AXIS - 1;
    tiles.chunkRect.minY = minTileY * MAP_CHUNKS_PER_AREA_AXIS;
    tiles.chunkRect.maxY = maxTileY * MAP_CHUNKS_PER_AREA_AXIS + MAP_CHUNKS_PER_AREA_AXIS - 1;

    // A yard inside, so that a chunk of the next tile, touching the edge, stays out.
    tiles.bounds.minX = HALF_WORLD_SIZE - (maxTileY + 1) * tileSize + 1.0f;
    tiles.bounds.maxX = HALF_WORLD_SIZE - minTileY * tileSize - 1.0f;
    tiles.bounds.minY = HALF_WORLD_SIZE - (maxTileX + 1) * tileSize + 1.0f;
    tiles.bounds.maxY = HALF_WORLD_SIZE - minTileX * tileSize - 1.0f;

    const float dx = fmaxf(position.x - tiles.bounds.minX, tiles.bounds.maxX - position.x);
    const float dy = fmaxf(position.y - tiles.bounds.minY, tiles.bounds.maxY - position.y);
    tiles.farthest = CMath::sqrt_(dx * dx + dy * dy);
    tiles.nearest = fmaxf(fminf(fminf(position.x - tiles.bounds.minX, tiles.bounds.maxX - position.x), fminf(position.y - tiles.bounds.minY, tiles.bounds.maxY - position.y)), 0.0f);

    // Bounds X from the tiles' Y indices, Y from their X indices (see above).
    float inside = FLT_MAX;
    if (maxTileY < MAP_AREAS_PER_AXIS - 1) {
        inside = fminf(inside, position.x - tiles.bounds.minX);
    }
    if (minTileY > 0) {
        inside = fminf(inside, tiles.bounds.maxX - position.x);
    }
    if (maxTileX < MAP_AREAS_PER_AXIS - 1) {
        inside = fminf(inside, position.y - tiles.bounds.minY);
    }
    if (minTileX > 0) {
        inside = fminf(inside, tiles.bounds.maxY - position.y);
    }
    tiles.nearestInside = inside < FLT_MAX ? fmaxf(inside, 0.0f) : FLT_MAX;
    return true;
}

// The view distance the game has at the editor's quality on this map: what game view sets farclip to.
static float GameFarClip() {
    const float farClip = static_cast<float>(atof(WowEditGetQualityLevel(WowEditGetQuality()).farClip));
    const MapRec* map = s_map.GetMap();

    if (!map) {
        return farClip;
    }

    // World::ValidateFarClip takes the editor's range unless the view is in game view.
    const bool gameView = s_view.m_gameView;
    s_view.m_gameView = true;
    const float validated = World::ValidateFarClip(farClip, map->m_ID);
    s_view.m_gameView = gameView;
    return validated;
}

static void UpdateViewInputs(const C3Vector& forward) {
    CSimpleCamera& camera = *Camera();
    const C3Vector& position = camera.m_position;
    const float farZ = camera.m_clipRange.h;
    TerrainTiles tiles;
    const bool gameView = s_view.m_gameView;
    const bool wholeTiles = !gameView && GetTerrainTiles(position, tiles);
    // The terrain's reach from the camera: the view distance's square, or the tiles' nearest edge.
    const float base = wholeTiles ? tiles.nearest : World::farClip;
    s_view.m_streamingFarClip = World::farClip;
    s_view.m_objectMinZ = position.z - World::farClip;
    s_view.m_objectMaxZ = position.z + World::farClip;
    s_fogReach = wholeTiles ? fminf(World::farClip, tiles.nearestInside) : World::farClip;

    // On the expansions' maps the fog ends at this distance, not at the zone's (DayNight::CalcColors). At the
    // editor's longer view distance it is thinner than the game's, and what it darkens is too bright: the additive
    // glow of Crystalsong Forest's trees.
    if (!gameView && GxMasterEnable(GxMasterEnable_Fog)) {
        s_fogReach = fminf(s_fogReach, GameFarClip());
    }

    s_view.m_horizonFarClip = World::s_horizonFarClipScale * World::farClip + fmaxf(farZ - World::farClip, 0.0f);

    if (wholeTiles) {
        s_view.m_terrainBounds = tiles.bounds;
    } else {
        s_view.m_terrainBounds.minX = position.x - base;
        s_view.m_terrainBounds.minY = position.y - base;
        s_view.m_terrainBounds.maxX = position.x + base;
        s_view.m_terrainBounds.maxY = position.y + base;
    }

    s_view.m_useTerrainTiles = wholeTiles;
    s_view.m_terrainChunkRect = wholeTiles ? tiles.chunkRect : CiRect();
    // The sort buckets reach past the farthest corner of the terrain, the tiles' or the view distance's square (they
    // cut the world at 2133 yards along the view otherwise).
    const float farthest = wholeTiles ? tiles.farthest : base * 1.4142136f;
    s_view.m_sortDistance = gameView ? 0.0f : fmaxf(64.0f / CBDIVISOR, farthest + 100.0f);
    // What the rest of the frame left of the texture limit: the most the rest bound in about the last second (a WMO
    // streaming in adds its textures at once), less a margin.
    static uint32_t s_othersPeak;
    static uint32_t s_othersHold;
    const uint32_t othersNow = WowEditStatsOtherTextures();

    if (othersNow >= s_othersPeak || !s_othersHold) {
        s_othersPeak = othersNow;
        s_othersHold = 60;
    } else {
        s_othersHold--;
    }

    const uint32_t others = s_othersPeak + 64;
    s_view.m_terrainChunkBudget = !gameView && WowEditGetTextureLimit() ? (others + 256 < WOWEDIT_TEXTURE_LIMIT ? WOWEDIT_TEXTURE_LIMIT - others : 256) : 0;

    const C3Vector right = camera.Right();
    const C3Vector up = camera.Up();
    const float halfHeight = tanf(camera.FOV() * 0.3f);
    const float halfWidth = halfHeight * camera.m_aspect;
    // At unit depth the corner rays bound the whole frustum horizontally. Start the WDL behind
    // the detailed pass before those rays can leave the horizontal terrain square.
    const float reachX = fabsf(forward.x) + halfWidth * fabsf(right.x) + halfHeight * fabsf(up.x);
    const float reachY = fabsf(forward.y) + halfWidth * fabsf(right.y) + halfHeight * fabsf(up.y);
    const float edgeDepth = base / fmaxf(reachX, reachY);
    s_view.m_horizonNearClip = fmaxf(camera.m_clipRange.l, fminf(farZ, edgeDepth) - 50.0f);

    if (farZ > base) {
        // The free camera has no roll. Project the bottom of its far plane onto world Z for WMO queries.
        float bottomZ = position.z + farZ * (forward.z - halfHeight * fabsf(up.z));
        s_view.m_objectMinZ = fminf(s_view.m_objectMinZ, bottomZ);
    }

    // Budget for the whole draw square and a paired chunk at each edge, or for the tiles' chunks.
    uint32_t bufferCount;

    if (gameView) {
        // CMapRenderChunk::UpdatePools's own count for the far clip.
        const int32_t radius = 1 - static_cast<int32_t>(World::farClip * -OO_COORD_TO_CHUNK);
        bufferCount = static_cast<uint32_t>(2 * radius * radius + 1) & ~1u;
    } else if (wholeTiles) {
        // With a ring of tiles to spare: when the camera crosses into another tile, a row of tiles comes in while
        // the one going out still holds its buffers (CMap::ProcessRenderChunkUpdateList frees them a quarter second later).
        const uint32_t width = static_cast<uint32_t>(tiles.chunkRect.maxX - tiles.chunkRect.minX + 1) + 2 * MAP_CHUNKS_PER_AREA_AXIS;
        const uint32_t height = static_cast<uint32_t>(tiles.chunkRect.maxY - tiles.chunkRect.minY + 1) + 2 * MAP_CHUNKS_PER_AREA_AXIS;
        bufferCount = width * height;
    } else {
        uint32_t radius = 1 + static_cast<uint32_t>(base * OO_COORD_TO_CHUNK);
        uint32_t diameter = 2 * radius + 4;
        bufferCount = diameter * diameter;
    }

    // The terrain buffers are pooled for that many chunks: a new count rebuilds the pools, as a new far clip does.
    if (bufferCount != s_view.m_terrainBufferCount) {
        s_view.m_terrainBufferCount = bufferCount;
        CMapRenderChunk::SetDirty();
    }
    // The horizontal occlusion buffer is inactive at steep pitches.
    s_view.m_useTerrainOcclusion = fabsf(forward.z) <= 0.9f;
}

// CGWorldFrame::OnWorldUpdate, the world part.
static void UpdateWorld(const CRect& window, float elapsedSec) {
    CSimpleCamera* camera = Camera();
    C3Vector position = camera->m_position;
    C3Vector forward = WowEditCameraForward();
    camera->m_clipRange.l = World::s_nearClip;
    camera->m_clipRange.h = World::farClip;

    const C2Vector xy(position.x, position.y);
    const CMapChunk* chunk = World::IsValidPosition(position, 0.0f) ? CMap::GetChunkAtPosition(&xy) : nullptr;
    const float ground = chunk ? chunk->bbox2.b.z : 0.0f;
    TerrainTiles tiles;

    // Game view keeps the game camera's clip range (CGCamera: the near clip and World::farClip), which the fog and
    // the horizon are made for.
    if (!s_view.m_gameView && GetTerrainTiles(position, tiles)) {
        // Whole tiles: the far clip reaches past the farthest corner of the tiles, from the camera's height over the
        // ground, so that no tile is cut.
        const float height = fabsf(position.z - ground) + 200.0f;
        camera->m_clipRange.h = fmaxf(camera->m_clipRange.h, CMath::sqrt_(tiles.farthest * tiles.farthest + height * height));
    }

    if (forward.z < 0.0f && !s_view.m_gameView) {
        // Clip distances are along the view axis. Keep the base range beyond the depth spent reaching the ground.
        float groundDepth = fmaxf(position.z - ground, 0.0f) * -forward.z;
        camera->m_clipRange.h += groundDepth;
        // Recover depth precision for terrain and overlays when the camera is well above the ground.
        camera->m_clipRange.l = fmaxf(World::s_nearClip, fminf(groundDepth * 0.002f, 4.0f));
    }

    camera->SetGxProjectionAndView(window);

    // The barriers fade by the viewer's distance: the game's is the active mover, the editor's the camera.
    CBarrier::SetViewerPos(position);
    // No camera target: the M2 hit test takes its rays into the M2 scene's view space by camTransportView, which
    // this sets from the scene's view.
    CWorldScene::SetCameraTarget(nullptr, WOWGUID{ 0 });

    // The clicks queued since the last frame, now that the pick ray has the camera's projection.
    s_areaEdits->ApplyPending(position);

    // The terrain brush's stroke, at the ground under the cursor, for the time since the last frame.
    if (s_terrainEdits->IsStroking()) {
        C3Vector hit;
        const bool valid = !WowEditCameraIsLooking() && PickCursorTerrain(position, hit);
        s_terrainEdits->ApplyStroke(valid ? &hit : nullptr, elapsedSec);
    }

    // The Holes or Impassable Terrain tool's stroke, at the ground under the cursor seen through holes (it ends here
    // once the button is released).
    if (s_chunkEdits->IsStroking()) {
        C3Vector hit;
        const bool valid = !WowEditCameraIsLooking() && PickCursorTerrain(position, hit, true);
        s_chunkEdits->ApplyStroke(valid ? &hit : nullptr);
    }

    if (const MapRec* map = s_map.GetMap()) {
        WowEditApplySelect(position, map->m_ID);
    } else {
        WowEditCancelSelect();
    }

    // The Doodads tool's mouse over (WowEditDoodads.h), at the cursor's ray now that it has the camera's projection.
    if (WowEditGetMouseOverOn()) {
        C3Vector start;
        C3Vector end;
        const bool valid = !WowEditCameraIsLooking() && CursorRay(position, start, end);
        WowEditUpdateMouseOver(valid ? &start : nullptr, valid ? &end : nullptr);
    }

    UpdateViewInputs(forward);
    if (const MapRec* map = s_map.GetMap()) {
        WowEditUpdateSpawnModels(position, map->m_ID);
    }

    if (WowEditPlacementIsActive()) {
        C3Vector hit;
        const bool valid = !WowEditCameraIsLooking() && PickCursorTerrain(position, hit);
        WowEditPlacementUpdate(valid ? &hit : nullptr);
    }
    UpdateDayNight(forward, elapsedSec);

    C3Vector target = position + forward;
    CWorld::Update(&position, &target, &position);

    // The sounds are heard from the camera, as the game's free camera (CGWorldFrame::OnWorldUpdate).
    const C3Vector up = camera->Up();
    SI2::SetListenerAttributes(&position, &forward, &up, nullptr);
}

// A pass of the M2 scene; with Doodads Wireframe, its edges only (the Wireframe world view has the fill off already).
static void DrawM2Pass(CM2Scene* scene, M2PASS pass) {
    const bool wireframe = WowEditGetDoodadWireframe() && !(CWorld::enables & Enables::Enable_Wireframe);

    if (wireframe) {
        GxMasterEnableSet(GxMasterEnable_PolygonFill, Gx_Disable);
    }

    scene->Draw(pass);

    if (wireframe) {
        GxMasterEnableSet(GxMasterEnable_PolygonFill, Gx_Enable);
    }
}

// The editor's overlays, on the Gxu debug draw: the view toggles' and tools' (WowEditOverlays.h), the selection, the
// Location Info report, the sample markers and the Area List tool's status.
// In game view the view toggles' overlays are off, and the tools' displays stay.
static void QueueEditorOverlays(const CSimpleCamera& camera) {
    if (const MapRec* map = s_map.GetMap()) {
        WowEditDrawOverlays(camera.m_position, map->m_ID);
        WowEditDrawSelection(map->m_ID);
        WowEditDrawSpawnPoints(camera.m_position, map->m_ID);
    }

    if (WowEditGetCursorMode()) {
        WowEditLocationInfoDraw();
    }

    WowEditStatsDraw();
    WowEditCameraToolsDraw(camera);
    WowEditMapStitcherDraw();

    if (WowEditGetMarkers()) {
        C3Vector ground;

        if (FindGroundBelow(camera.m_position, ground)) {
            WowEditDrawSampleMarkers(ground, WowEditCameraYaw());
        }
    }

    if (s_areaEdits->IsPainting()) {
        const int32_t selectedArea = s_areaEdits->SelectedArea();
        char status[112];

        if (selectedArea) {
            SStrPrintf(status, sizeof(status), "Area %d: Click to paint a chunk. Ctrl-click to sample.", selectedArea);
        } else {
            SStrCopy(status, "Area paint: Ctrl-click terrain to sample an area.", sizeof(status));
        }

        GxuDebugDrawText(status, 0.02f, 0.14f, CImVector(0xFF, 0xFF, 0xFF, 0xFF));
    }

    const int32_t chunkTool = WowEditTerrainGetChunkTool();
    const bool chunkBrush = WowEditTerrainGetChunkBrushOn(chunkTool);

    switch (chunkTool) {
        case WOWEDITCHUNKTOOL_HOLES:
            GxuDebugDrawText(chunkBrush ? "Holes: Shift+drag to cut holes. Ctrl+drag to fill them." : "Holes: Click to cut or fill a hole.",
                0.02f, 0.14f, CImVector(0xFF, 0xFF, 0xFF, 0xFF));
            break;

        case WOWEDITCHUNKTOOL_IMPASSABLE:
            GxuDebugDrawText(chunkBrush ? "Impassable Terrain: Shift+drag to set chunks impassable. Ctrl+drag to clear them."
                                        : "Impassable Terrain: Click to toggle a chunk impassable.",
                0.02f, 0.14f, CImVector(0xFF, 0xFF, 0xFF, 0xFF));
            break;

        default:
            break;
    }
}

// CGWorldFrame::OnWorldRender, the world part (see the host contract above). Without overlays: the world alone, for the
// map stitcher.
static void RenderWorld(float elapsedSec, bool overlays) {
    CSimpleCamera* camera = Camera();

    GxRsPush();
    GxRsSet(GxRs_Multisample, 1);

    if (CWorld::enables & Enables::Enable_Wireframe) {
        GxMasterEnableSet(GxMasterEnable_PolygonFill, Gx_Disable);
    }

    float minX;
    float maxX;
    float minY;
    float maxY;
    float minZ;
    float maxZ;
    GxXformViewport(minX, maxX, minY, maxY, minZ, maxZ);
    GxXformSetViewport(minX, maxX, minY, maxY, minZ, CWorld::s_unk_ADEEE4);

    TextureCacheResetLoadCount();
    CShaderEffect::UpdateProjMatrix();

#ifdef WOWDECOMP_DEBUG_FEATURES
    // As OnWorldRender: the world collision displays (showCollision / showAABoxes).
    CM2Model::SetDebugWorldCollision((CWorld::enables & Enables::Enable_Collision) != 0, (CWorld::enables & Enables::Enable_AABoxes) != 0);
#endif

    // The classic Pathing view takes the place of the world's own objects and terrain. Their toggles stay as they are, for
    // the pathing.
    const auto enablesBefore = CWorld::enables;

    if (overlays) {
        CWorld::enables &= ~WowEditGetPathingHiddenEnables();
    }

    // Without Animations the M2 scene's clock stands still (CWorldScene::Render advances it by this time only).
    CWorldScene::Render(camera->m_position, WowEditGetAnimations() ? elapsedSec : 0.0f);

    CM2Scene* scene = World::s_m2Scene;

    if (scene) {
        scene->SetFloat18(-CWorld::s_unk_CD7758);
        scene->m_passMask = CWorld::m_M2PassMask;
        DrawM2Pass(scene, M2PASS_0);

        GxuSortDrawList(GxuCat_0, GxuSort_VtxStream, *World::GetCamPos());
        GxuFlushDrawList(GxuCat_0, *World::GetCamPos());
        CWorldScene::RenderDetailDoodads();

        if (World::SceneCamLiquidStatus(nullptr)) {
            CWorldScene::RenderBarriers(elapsedSec);
            DrawM2Pass(scene, M2PASS_1);
            CWorldScene::RenderWeather();
            CWorldScene::RenderLiquidPass();
            DrawM2Pass(scene, M2PASS_2);
        } else {
            DrawM2Pass(scene, M2PASS_2);
            CWorldScene::RenderLiquidPass();
            CWorldScene::RenderWeather();
            CWorldScene::RenderBarriers(elapsedSec);
            DrawM2Pass(scene, M2PASS_1);
        }

        CWorldScene::RenderParticulate();
        GxuSortDrawList(GxuCat_1, GxuSort_B2F, *World::GetCamPos());
        GxuFlushDrawList(GxuCat_1, *World::GetCamPos());
        if (overlays) {
            DayNight::RenderGlares();
        }

#ifdef WOWDECOMP_DEBUG_FEATURES
        // As OnWorldRender: the world debug overlays, among them the portal planes CMapObj holds back for this.
        WorldDebugRenderLate();
#endif

        CWorld::enables = enablesBefore;

        if (overlays && s_map.GetMap()) {
            WowEditDrawPathing(camera->m_position, CWorldScene::s_activeWorldView);
        }

        if (overlays) {
            QueueEditorOverlays(*camera);
            GxuDebugDrawRender(CWorldScene::s_activeWorldView);
        }
    }

    CWorld::enables = enablesBefore;

    if (CWorld::enables & Enables::Enable_Wireframe) {
        GxMasterEnableSet(GxMasterEnable_PolygonFill, Gx_Enable);
    }

    GxRsPop();
    GxXformSetViewport(minX, maxX, minY, maxY, minZ, maxZ);
}

// ---- The map stitcher's tiles (WowEditMapStitcher.h)

// Above and below everything on a map.
static const float STITCH_HEIGHT = 6000.0f;
// How far the picture is off the tile, in pixels east and north, for Blizzard's tiles (measured). Half a pixel is
// Direct3D 9's pixel centers.
static const float STITCH_OFFSET_X = 0.5f;
static const float STITCH_OFFSET_Y = -0.85f;
// How long the editor renders tiles between looking at its input.
static const uint32_t STITCH_PAINT_MS = 100;

// A map tile from straight above, in the view's top left corner. The camera and the view are as before afterwards.
static WOWEDITSTITCHFRAME RenderTile(uint32_t tile, const CRect& window) {
    const float size = static_cast<float>(WOWEDIT_MINIMAP_TILE_SIZE);
    const float width = window.maxX - window.minX;
    const float height = window.maxY - window.minY;

    if (width < size || height < size) {
        return WOWEDITSTITCHFRAME_VIEW_TOO_SMALL;
    }

    CSimpleCamera* camera = Camera();
    const C3Vector positionBefore = camera->m_position;
    const C33Matrix facingBefore = camera->m_facing;
    const CRange clipRangeBefore = camera->m_clipRange;
    const float aspectBefore = camera->m_aspect;
    const WorldEditView viewBefore = s_view;
    const float farClip = World::farClip;
    const float tileSize = HALF_WORLD_SIZE / (MAP_AREAS_PER_AXIS / 2);
    const int32_t tileX = tile % MAP_AREAS_PER_AXIS;
    const int32_t tileY = tile / MAP_AREAS_PER_AXIS;
    // CMap::PrepareArea: the Y index runs along world X and the X index along world Y.
    C3Vector ground(HALF_WORLD_SIZE - (tileY + 0.5f) * tileSize, HALF_WORLD_SIZE - (tileX + 0.5f) * tileSize, 0.0f);
    C3Vector position(ground.x, ground.y, STITCH_HEIGHT);
    camera->m_position = position;
    camera->SetFacing(C3Vector(0.0f, 0.0f, -1.0f), C3Vector(1.0f, 0.0f, 0.0f));
    camera->m_clipRange.l = 1.0f;
    camera->m_clipRange.h = 2.0f * STITCH_HEIGHT;
    camera->m_aspect = 1.0f;
    World::farClip = tileSize;
    World::s_prevFarClip = tileSize;

    s_view.m_useTerrainTiles = true;
    s_view.m_terrainChunkRect.minX = tileX * MAP_CHUNKS_PER_AREA_AXIS;
    s_view.m_terrainChunkRect.maxX = tileX * MAP_CHUNKS_PER_AREA_AXIS + MAP_CHUNKS_PER_AREA_AXIS - 1;
    s_view.m_terrainChunkRect.minY = tileY * MAP_CHUNKS_PER_AREA_AXIS;
    s_view.m_terrainChunkRect.maxY = tileY * MAP_CHUNKS_PER_AREA_AXIS + MAP_CHUNKS_PER_AREA_AXIS - 1;
    s_view.m_terrainBounds.minX = ground.x - tileSize;
    s_view.m_terrainBounds.maxX = ground.x + tileSize;
    s_view.m_terrainBounds.minY = ground.y - tileSize;
    s_view.m_terrainBounds.maxY = ground.y + tileSize;
    s_view.m_terrainChunkBudget = 0;
    s_view.m_sortDistance = 2.0f * STITCH_HEIGHT;
    s_view.m_useTerrainOcclusion = false;
    // Two of them are sheets under Dalaran, and would leave holes in the ground.
    s_view.m_ignoreOcclusionVolumes = true;
    s_view.m_allowPendingMapAssets = false;

    const float half = 0.5f * tileSize;
    C44Matrix projection;
    const float shiftX = STITCH_OFFSET_X * tileSize / size;
    const float shiftY = STITCH_OFFSET_Y * tileSize / size;
    GxuXformCreateOrtho(-half + shiftX, half + shiftX, -half + shiftY, half + shiftY, camera->m_clipRange.l, camera->m_clipRange.h, projection);
    GxXformSetProjection(projection);
    C44Matrix view;
    GxuXformCreateLookAtSgCompat(C3Vector(0.0f, 0.0f, 0.0f), camera->Forward(), camera->Up(), view);
    GxXformSetView(view);

    float minX;
    float maxX;
    float minY;
    float maxY;
    float minZ;
    float maxZ;
    GxXformViewport(minX, maxX, minY, maxY, minZ, maxZ);
    GxXformSetViewport(0.0f, size / width, 1.0f - size / height, 1.0f, minZ, maxZ);

    CBarrier::SetViewerPos(position);
    CWorldScene::SetCameraTarget(nullptr, WOWGUID{ 0 });
    UpdateDayNight(camera->Forward(), 0.0f);
    // Everything over the tile, however high (Tempest Keep is far above its terrain).
    s_view.m_streamingFarClip = tileSize;
    s_view.m_objectMinZ = -STITCH_HEIGHT;
    s_view.m_objectMaxZ = STITCH_HEIGHT;
    C3Vector target = position + camera->Forward();
    // With the files it asks for loaded before it goes on.
    CMap::bPreload = 1;
    CWorld::Update(&position, &target, &ground);
    CMap::bPreload = 0;
    RenderWorld(0.0f, false);
    const bool loaded = !AsyncFileReadIsReading();
    AsyncFileReadWaitAll();

    GxXformSetViewport(minX, maxX, minY, maxY, minZ, maxZ);
    camera->m_position = positionBefore;
    camera->m_facing = facingBefore;
    camera->m_clipRange = clipRangeBefore;
    camera->m_aspect = aspectBefore;
    s_view = viewBefore;
    World::farClip = farClip;
    World::s_prevFarClip = farClip;
    return loaded ? WOWEDITSTITCHFRAME_COMPLETE : WOWEDITSTITCHFRAME_LOADING;
}

// The longest a frame advances the world. A modal dialog or a window drag stops the editor's frames, and the next one
// would age the world by the whole stall: the terrain's render chunks expire after 2 seconds undrawn and rebuild
// (CMap::ProcessRenderChunkUpdateList), and the models' animations jump. Well under the 2 seconds, and over any frame
// the editor still works at (2 FPS), so that slow frames keep real time.
static const float MAX_FRAME_SEC = 0.5f;

// The screen layer: the whole frame, as CGWorldFrame::RenderWorld does it from its frame batch.
static void PaintWorld(void* param, const RECTF* rect, const RECTF* visible, float elapsedSec) {
    elapsedSec = fminf(elapsedSec, MAX_FRAME_SEC);
    FrameTime::s_tickTimeSec = fminf(FrameTime::s_tickTimeSec, MAX_FRAME_SEC);
    FrameTime::s_tickTimeMs = FrameTime::s_tickTimeMs < 500 ? FrameTime::s_tickTimeMs : 500;
    CImVector black;
    black.b = 0x00;
    black.g = 0x00;
    black.r = 0x00;
    black.a = 0xFF;
    GxSceneClear(GxBufferBit_Color | GxBufferBit_Depth, black);
    WowEditStatsBeginFrame(elapsedSec);

    CSimpleCamera* camera = Camera();

    if (!s_map.GetMap() || !camera) {
        return;
    }

    CRect window = { 0.0f, 0.0f, 0.0f, 0.0f };
    GxCapsWindowSize(window);

    if (window.maxX - window.minX <= 0.0f || window.maxY - window.minY <= 0.0f) {
        return;
    }

    WowEditCameraMove(elapsedSec);

    if (s_dropToGround) {
        DropToGround();
    }

    C44Matrix projection;
    GxXformProjection(projection);
    C44Matrix view;
    GxXformView(view);

    uint32_t tile;

    if (WowEditMapStitcherGetTile(tile)) {
        // As many as go in STITCH_PAINT_MS: one a paint would wait for the screen's refresh each time. The tiles are taken
        // before the progress is drawn over them.
        const uint32_t start = OsGetAsyncTimeMs();

        do {
            WowEditMapStitcherBeginTile();
            const WOWEDITSTITCHFRAME frame = RenderTile(tile, window);
            WowEditMapStitcherEndTile();
            WowEditMapStitcherFrame(frame);
        } while (WowEditMapStitcherGetTile(tile) && OsGetAsyncTimeMs() - start < STITCH_PAINT_MS);

        WowEditMapStitcherDraw();
        GxuDebugDrawRender(CWorldScene::s_activeWorldView);
    } else {
        UpdateWorld(window, elapsedSec);
        RenderWorld(elapsedSec, true);
    }

    GxXformSetProjection(projection);
    GxXformSetView(view);
    CShaderEffect::UpdateProjMatrix();
}

// ---- Set-up

void WowEditWorldInitialize(CWowEditAreaEdits& areaEdits, CWowEditTerrainEdits& terrainEdits, CWowEditChunkEdits& chunkEdits) {
    s_areaEdits = &areaEdits;
    s_terrainEdits = &terrainEdits;
    s_chunkEdits = &chunkEdits;

    // A free camera, as the game's (CGCamera) without a target: the world's clip range and a 90 degree field of view.
    s_view.m_camera = new (__FILE__, __LINE__) CSimpleCamera(World::s_nearClip, World::farClip, EDITOR_FOV);
    const WowEditDistanceInfo& viewDistance = WowEditGetDistanceInfo(WOWEDITDISTANCE_VIEW);
    s_view.m_minFarClip = viewDistance.min;
    s_view.m_maxFarClip = viewDistance.max;
    s_view.m_allowPendingMapAssets = true;
    WorldEditSetView(&s_view);

    // Under the console (6, 7), the system messages and the 0.5.3 performance display (2, Scrn/Perf.h).
    ScrnLayerCreate(nullptr, 1.5f, SCRN_LAYER_FULLSCREEN_VIEWPORT, nullptr, PaintWorld, &s_layer);

    WowEditCameraAttach(s_view.m_camera);
    WowEditCameraToolsInitialize(*s_view.m_camera);
    WowEditInputInitialize(areaEdits, terrainEdits, chunkEdits);
}

void WowEditWorldShutdown() {
    WowEditMapStitcherStop();
    WowEditInputShutdown();
    WowEditCameraAttach(nullptr);
    s_areaEdits = nullptr;
    s_terrainEdits = nullptr;
    s_chunkEdits = nullptr;

    WowEditPlacementClear();
    WowEditReleaseSpawnModels();
    s_map.Close();

    WorldEditSetView(nullptr);
    delete s_view.m_camera;
    s_view.m_camera = nullptr;
}

uint32_t WowEditWorldGetCameraTile() {
    const float tileSize = HALF_WORLD_SIZE / (MAP_AREAS_PER_AXIS / 2);
    const C3Vector& position = Camera()->m_position;
    const float last = MAP_AREAS_PER_AXIS - 1;
    const uint32_t x = static_cast<uint32_t>(CMath::clamp_((HALF_WORLD_SIZE - position.y) / tileSize, 0.0f, last));
    const uint32_t y = static_cast<uint32_t>(CMath::clamp_((HALF_WORLD_SIZE - position.x) / tileSize, 0.0f, last));
    return y * MAP_AREAS_PER_AXIS + x;
}

int32_t WowEditWorldGetAreaId(const CMapChunk& chunk) {
    return s_areaEdits->AreaId(chunk);
}

static bool LoadMap(int32_t mapId, const C3Vector* position, bool reloadAssets, bool keepPlacement) {
    CSimpleCamera* camera = Camera();
    if (!camera) {
        return false;
    }

    const MapRec* map = CWowEditMapSession::FindAvailableMap(mapId);
    if (!map) {
        return false;
    }

    WowEditMapStitcherStop();

    if (!keepPlacement) {
        WowEditPlacementClear();
    }
    const int32_t previousMapId = s_map.GetMap() ? s_map.GetMap()->m_ID : -1;
    s_map.Close();
    if (reloadAssets) {
        WowEditReleaseSpawnModels();
        AsyncFileReadWaitAll();
        if (World::s_m2Scene) {
            World::s_m2Scene->m_cache->ClearSharedHash();
        }
        TextureInvalidateFileCache();
    }
    WowEditLocationInfoClear();
    s_tileX = -1;
    s_tileY = -1;

    C3Vector start = position ? *position : (mapId == 0 ? NORTHSHIRE : C3Vector(0.0f, 0.0f, 300.0f));
    camera->m_position = start;

    if (!position) {
        WowEditCameraSetFacing(mapId == 0 ? NORTHSHIRE_YAW : 0.0f, -0.25f);
    }

    camera->m_clipRange.l = World::s_nearClip;
    camera->m_clipRange.h = World::farClip;
    UpdateViewInputs(WowEditCameraForward());
    s_map.Open(*map, start);
    // Each map turns the sky on as it loads (DayNight::LoadMap).
    WowEditResetBackgroundColor();
    s_dropToGround = false;

    // Another map (not the same one opened again for its assets): WMO-only maps start seen through their walls.
    if (mapId != previousMapId) {
        WowEditViewTogglesMapOpened((CMap::header.flags & SMMapHeader::MAP_FLAGS::HAS_GLOBAL_WMO) != 0);
    }

    // No position on a map other than Azeroth: the middle of the terrain the map's WDT lists, then the ground.
    if (!position && mapId != 0) {
        int32_t count = 0;
        float sumX = 0.0f;
        float sumY = 0.0f;

        for (int32_t areaY = 0; areaY < MAP_AREAS_PER_AXIS; areaY++) {
            for (int32_t areaX = 0; areaX < MAP_AREAS_PER_AXIS; areaX++) {
                if (CMap::m_areaInfo[CMap::GetAreaIndex(areaX, areaY)].flags & SMAreaInfo::FLAG_EXISTS) {
                    sumX += areaX;
                    sumY += areaY;
                    count++;
                }
            }
        }

        if (count) {
            // CMap::PrepareArea: an area's corner is HALF_WORLD_SIZE minus its index times the area size, Y index
            // along world X and X index along world Y.
            const float areaSize = HALF_WORLD_SIZE / 32.0f;
            camera->m_position.x = HALF_WORLD_SIZE - (sumY / count + 0.5f) * areaSize;
            camera->m_position.y = HALF_WORLD_SIZE - (sumX / count + 0.5f) * areaSize;
            camera->m_position.z = 300.0f;
            s_dropToGround = true;
            s_dropHeight = DROP_HEIGHT;
        }
    }

    ConsolePrintf("WowEdit: map %d (%s) at %.1f %.1f %.1f", mapId, map->m_Directory, camera->m_position.x, camera->m_position.y, camera->m_position.z);
    return true;
}

void WowEditWorldLookAt(const C3Vector& target) {
    CSimpleCamera* camera = Camera();

    if (!camera || !s_map.GetMap()) {
        return;
    }

    // High enough to see the spawns around it and a patrol's path.
    const float back = 22.0f;
    const float up = 14.0f;
    const float yaw = WowEditCameraYaw();
    camera->m_position = C3Vector(target.x - cosf(yaw) * back, target.y - sinf(yaw) * back, target.z + up);
    WowEditCameraSetFacing(yaw, -atan2f(up, back));
    s_dropToGround = false;
}

bool WowEditWorldLoadMap(int32_t mapId, const C3Vector* position) {
    return LoadMap(mapId, position, false, false);
}

void WowEditWorldReloadAssets() {
    const MapRec* map = s_map.GetMap();
    CSimpleCamera* camera = Camera();
    if (map && camera) {
        const C3Vector position = camera->m_position;
        if (LoadMap(map->m_ID, &position, true, true)) {
            WowEditPlacementRefresh();
            ConsolePrintf("WowEdit: refreshed map assets");
        }
    }
}

static bool MatchAssetPath(const char* path, const char* name, size_t length) {
    for (size_t i = 0; i < length; i++) {
        const char a = path[i];
        char b = name[i];
        if (b == '/') {
            b = '\\';
        } else if (b >= 'A' && b <= 'Z') {
            b += 'a' - 'A';
        }
        if (!a || a != b) {
            return false;
        }
    }
    return true;
}

static bool MatchAssetFamily(const char* path, const char* extension, const char* name) {
    const char* nameExtension = strrchr(name, '.');
    if (!nameExtension) {
        return false;
    }
    const size_t stem = nameExtension - name;
    if (!MatchAssetPath(path, name, stem) || extension < path + stem) {
        return false;
    }
    const char* suffix = path + stem;
    if (extension == suffix) {
        return !SStrCmpI(extension, nameExtension, STORM_MAX_STR);
    }
    if (!strcmp(extension, ".skin")) {
        return extension - suffix == 2 && strspn(suffix, "0123456789") == 2;
    }
    if (!strcmp(extension, ".anim")) {
        const size_t idLength = strspn(suffix, "0123456789");
        return (idLength == 4 || idLength == 5) && extension - suffix == idLength + 3
            && suffix[idLength] == '-' && strspn(suffix + idLength + 1, "0123456789") == 2;
    }
    return !strcmp(extension, ".wmo") && extension - suffix == 4
        && suffix[0] == '_' && strspn(suffix + 1, "0123456789") == 3;
}

// A texture by its whole name, or by the name without its extension as TextureCreate keeps an implicit one.
static bool MatchTexturePath(const char* path, const char* extension, const char* name) {
    const size_t length = strlen(name);
    return length && MatchAssetPath(path, name, length) && (!path[length] || path + length == extension);
}

// Takes the matching models out of the model cache, so the next request loads them again. True if a model other than
// the placement preview still uses one.
template <typename Match>
static bool UnlinkSharedModels(Match match) {
    if (!World::s_m2Scene) {
        return false;
    }

    bool used = false;
    const CM2Shared* preview = WowEditPlacementSharedModel();
    for (CM2Shared*& bucket : World::s_m2Scene->m_cache->m_shared) {
        for (CM2Shared* shared = bucket; shared;) {
            CM2Shared* next = shared->m_next;
            if (match(shared)) {
                used |= shared->m_refCount > (shared == preview ? 1u : 0u);
                *shared->m_previous = next;
                if (next) {
                    next->m_previous = shared->m_previous;
                }
                shared->m_previous = nullptr;
                shared->m_next = nullptr;
            }
            shared = next;
        }
    }
    return used;
}

void WowEditWorldReloadAsset(const char* path, bool& reopenMap, bool& refreshPlacement) {
    // The spawns' models let go of theirs first, so they do not hold the map open: they are made again from the files
    // as they are drawn.
    WowEditReleaseSpawnModels();

    const char* extension = strrchr(path, '.');
    if (!extension) {
        return;
    }

    if (!strcmp(extension, ".blp") || !strcmp(extension, ".tga")) {
        if (TextureReloadFile(path)) {
            // A texture created again: the cached models hold the old one, so they are loaded again too.
            UnlinkSharedModels([&](const CM2Shared* shared) {
                if (!shared->m_textures || !shared->m_data) {
                    return false;
                }
                for (uint32_t i = 0; i < shared->m_data->textures.count; i++) {
                    const HTEXTURE texture = shared->m_textures[i];
                    if (texture && MatchTexturePath(path, extension, TextureGetFilename(texture))) {
                        return true;
                    }
                }
                return false;
            });
            reopenMap = true;
            refreshPlacement = true;
        }
    } else if (!strcmp(extension, ".m2") || !strcmp(extension, ".skin") || !strcmp(extension, ".anim")) {
        refreshPlacement |= MatchAssetFamily(path, extension, WowEditPlacementModelPath());
        reopenMap |= UnlinkSharedModels([&](const CM2Shared* shared) {
            return MatchAssetFamily(path, extension, shared->m_fileName);
        });
    } else if (!strcmp(extension, ".wmo")) {
        for (CMapObjDef* def = CMap::mapObjDefHash.Head(); def; def = CMap::mapObjDefHash.Next(def)) {
            if (def->mapObj && MatchAssetFamily(path, extension, def->mapObj->wmoName)) {
                reopenMap = true;
                break;
            }
        }
    } else if (s_map.GetMap()) {
        char name[260];
        if (!strcmp(extension, ".adt") && SFile::FileExists(path)) {
            for (CMapBaseObjLink* link = CMap::areaLinkList.Head(); link; link = CMap::areaLinkList.Next(link)) {
                auto* area = static_cast<CMapArea*>(link->owner);
                SStrPrintf(name, sizeof(name), "%s\\%s_%d_%d.adt", CMap::mapPath, CMap::mapName, area->index.x, area->index.y);
                if (!SStrCmpI(name, path, sizeof(name))) {
                    CMap::FreeBaseObjLink(link);
                    CMap::PurgeArea(area);
                    WowEditLocationInfoClear();
                    ConsolePrintf("WowEdit: refreshing terrain tile %s", path);
                    break;
                }
            }
        } else if (!strcmp(extension, ".wdt") || !strcmp(extension, ".wdl")) {
            SStrPrintf(name, sizeof(name), "%s\\%s%s", CMap::mapPath, CMap::mapName, extension);
            reopenMap |= !SStrCmpI(name, path, sizeof(name));
        }
    }
}

void WowEditWorldFinishAssetReload(bool reopenMap, bool refreshPlacement) {
    const MapRec* map = s_map.GetMap();
    CSimpleCamera* camera = Camera();
    if (reopenMap && map && camera) {
        const C3Vector position = camera->m_position;
        if (LoadMap(map->m_ID, &position, false, true)) {
            ConsolePrintf("WowEdit: refreshed map for changed project assets");
        }
    }
    if (refreshPlacement) {
        WowEditPlacementRefresh();
    }
}

void WowEditWorldGoTo(const C3Vector& position, float aboveGround) {
    CSimpleCamera* camera = Camera();

    if (!camera) {
        return;
    }

    camera->m_position = position;
    s_dropToGround = aboveGround >= 0.0f;
    s_dropHeight = aboveGround;
}

int32_t WowEditWorldGetMapId() {
    const MapRec* map = s_map.GetMap();
    return map ? map->m_ID : -1;
}

void WowEditWorldGetCameraPosition(float* position) {
    CSimpleCamera* camera = Camera();
    position[0] = camera ? camera->m_position.x : 0.0f;
    position[1] = camera ? camera->m_position.y : 0.0f;
    position[2] = camera ? camera->m_position.z : 0.0f;
}

void WowEditWorldSetTimeOfDay(int32_t minutes) {
    s_timeOfDay = ((minutes % 1440) + 1440) % 1440;
}

int32_t WowEditWorldGetTimeOfDay() {
    return s_timeOfDay;
}

void WowEditWorldSetAzerty(bool azerty) {
    WowEditCameraSetAzerty(azerty);
}

bool WowEditWorldGetAzerty() {
    return WowEditCameraGetAzerty();
}

#endif
