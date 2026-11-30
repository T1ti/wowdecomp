#include "WowEdit/Source/App/WowEditWorldView.h"

#ifdef WOWDECOMP_TOOL_FEATURES

#include <cmath>
#include "Engine/Source/Base/Coordinate.h"
#include "Engine/Source/ConsoleBase/ConsoleVar.h"
#include "Engine/Source/ConsoleBase/IConsole.h"
#include "Engine/Source/Event/Event.h"
#include "Engine/Source/Model2/M2Model.h"
#include "Engine/Source/Gx/CGxDevice/CGxDevice.h"
#include "Engine/Source/Gx/Gx.h"
#include "Engine/Source/Gxu/GxuDebugDraw.h"
#include "Engine/Source/Model2/M2Scene.h"
#include "Engine/Source/Os/Time.h"
#include "Engine/Source/Scrn/Scrn.h"
#include "Engine/Source/Services/Camera.h"
#include "Engine/Source/ShaderEffect/ShaderEffect.h"
#include "Engine/Source/Storm/H/storm.h"
#include "Engine/Source/Tempest/C44Matrix.h"
#include "Engine/Source/Tempest/CRect.h"
#include "WoW/Common/TextureCache.h"
#include "WoW/Source/DB/Rec/MapRec.h"
#include "WoW/Source/SoundInterface/SoundInterface2.h"
#include "WoW/Source/UIUtil/CSimpleCamera.h"
#include "WoW/Source/WorldClient/Barrier.h"
#include "WoW/Source/WorldClient/DayNight.h"
#include "WoW/Source/WorldClient/DayNight__DNInfo.h"
#include "WoW/Source/WorldClient/Map.h"
#include "WoW/Source/WorldClient/MapChunk.h"
#include "WoW/Source/WorldClient/MapWeather.h"
#include "WoW/Source/WorldClient/Types.h"
#include "WoW/Source/WorldClient/World.h"
#include "WoW/Source/WorldClient/WorldConstants.h"
#include "WoW/Source/WorldClient/WorldEditHooks.h"
#include "WowEdit/Source/App/WowEditAreaEdits.h"
#include "WowEdit/Source/App/WowEditCamera.h"
#include "WowEdit/Source/App/WowEditInput.h"
#include "WowEdit/Source/App/WowEditLocationInfo.h"
#include "WowEdit/Source/App/WowEditMapSession.h"
#include "WowEdit/Source/App/WowEditOverlays.h"
#include "WowEdit/Source/App/WowEditRenderDistance.h"
#include "WowEdit/Source/App/WowEditSelection.h"
#include "WowEdit/Source/App/WowEditViewToggles.h"
#include "WowEdit/Source/WowEdit.h"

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
//   RenderFootprints, units, name plates, spells         skipped: no game objects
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
static int32_t s_timeOfDay = 12 * 60;
// Drop the camera onto the ground once the terrain under it has loaded (a map opened without a position).
static bool s_dropToGround;

// Northshire Abbey, the default start on map 0.
static const C3Vector NORTHSHIRE(-8949.95f, -132.49f, 103.53f);
static const float NORTHSHIRE_YAW = 0.0f;
static const float DROP_HEIGHT = 40.0f; // yards above the ground after a drop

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
        camera->m_position.z = hit.z + DROP_HEIGHT;
        s_dropToGround = false;
    }
}

// CGWorldFrame::UpdateDayNight without the game objects: the camera is the light reference, and the time of day is
// the editor's (the game takes it from the server).
static void UpdateDayNight(const C3Vector& forward, float elapsedSec) {
    CSimpleCamera* camera = Camera();
    DayNight::DNInfo* info = DayNight::GetInfo();
    info->farClip = camera->m_clipRange.h;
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

bool WowEditWorldGetBrushRay(C3Vector& start, C3Vector& end) {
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

    // Terrain passes use the same camera-relative projection as the world this frame.
    CameraGetLineSegment(x, y, &start, &end);
    start += CWorldScene::s_activeWorldView;
    end += CWorldScene::s_activeWorldView;
    return true;
}

static WorldStreamingView UpdateViewInputs(const C3Vector& forward) {
    CSimpleCamera& camera = *Camera();
    const C3Vector& position = camera.m_position;
    const float base = World::farClip;
    const float farZ = camera.m_clipRange.h;
    WorldStreamingView streaming = { &camera, base, position.z - base };
    s_view.m_horizonFarClip = World::s_horizonFarClipScale * base + fmaxf(farZ - base, 0.0f);
    s_view.m_terrainBounds.minX = position.x - base;
    s_view.m_terrainBounds.minY = position.y - base;
    s_view.m_terrainBounds.maxX = position.x + base;
    s_view.m_terrainBounds.maxY = position.y + base;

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
        streaming.m_objectMinZ = fminf(streaming.m_objectMinZ, bottomZ);
    }

    // Budget for the whole draw square and a paired chunk at each edge.
    uint32_t radius = 1 + static_cast<uint32_t>(base * OO_COORD_TO_CHUNK);
    uint32_t diameter = 2 * radius + 4;
    s_view.m_terrainBufferCount = diameter * diameter;
    // The horizontal occlusion buffer is inactive at steep pitches.
    s_view.m_useTerrainOcclusion = fabsf(forward.z) <= 0.9f;
    return streaming;
}

// CGWorldFrame::OnWorldUpdate, the world part.
static void UpdateWorld(const CRect& window, float elapsedSec) {
    CSimpleCamera* camera = Camera();
    C3Vector position = camera->m_position;
    C3Vector forward = WowEditCameraForward();
    camera->m_clipRange.l = World::s_nearClip;
    camera->m_clipRange.h = World::farClip;

    if (forward.z < 0.0f) {
        const C2Vector xy(position.x, position.y);
        const CMapChunk* chunk = World::IsValidPosition(position, 0.0f) ? CMap::GetChunkAtPosition(&xy) : nullptr;
        float ground = chunk ? chunk->bbox2.b.z : 0.0f;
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

    if (const MapRec* map = s_map.GetMap()) {
        WowEditApplySelect(position, map->m_id);
    } else {
        WowEditCancelSelect();
    }

    const WorldStreamingView streaming = UpdateViewInputs(forward);
    UpdateDayNight(forward, elapsedSec);

    C3Vector target = position + forward;
    CWorld::Update(&position, &target, &position, &streaming);

    // The sounds are heard from the camera, as the game's free camera (CGWorldFrame::OnWorldUpdate).
    const C3Vector up = camera->Up();
    SI2::SetListenerAttributes(&position, &forward, &up, nullptr);
}

// A pass of the M2 scene; with Doodads Wireframe, its edges only (the Wireframe world view has the fill off already).
static void DrawM2Pass(CM2Scene* scene, M2PASS pass) {
    const bool wireframe = WowEditGetDoodadWireframe() && !(CWorld::enables & Enables::Enable_Wireframe);

    if (wireframe) {
        g_theGxDevicePtr->MasterEnableSet(GxMasterEnable_PolygonFill, Gx_Disable);
    }

    scene->Draw(pass);

    if (wireframe) {
        g_theGxDevicePtr->MasterEnableSet(GxMasterEnable_PolygonFill, Gx_Enable);
    }
}

// The editor's overlays, on the Gxu debug draw: the view toggles' and tools' (WowEditOverlays.h), the selection, the
// Location Info report, the sample markers and the Area List tool's status.
static void QueueEditorOverlays(const CSimpleCamera& camera) {
    if (const MapRec* map = s_map.GetMap()) {
        WowEditDrawOverlays(camera.m_position, map->m_id);
        WowEditDrawSelection(map->m_id);
    }

    if (WowEditGetCursorMode()) {
        WowEditLocationInfoDraw();
    }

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
}

// CGWorldFrame::OnWorldRender, the world part (see the host contract above).
static void RenderWorld(float elapsedSec) {
    CSimpleCamera* camera = Camera();

    g_theGxDevicePtr->RsPush();
    GxRsSet(GxRs_Multisample, 1);

    if (CWorld::enables & Enables::Enable_Wireframe) {
        g_theGxDevicePtr->MasterEnableSet(GxMasterEnable_PolygonFill, Gx_Disable);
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

    // Without Animations the M2 scene's clock stands still (CWorldScene::Render advances it by this time only).
    CWorldScene::Render(camera->m_position, WowEditGetAnimations() ? elapsedSec : 0.0f, camera);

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
        DayNight::RenderGlares();

#ifdef WOWDECOMP_DEBUG_FEATURES
        // As OnWorldRender: the world debug overlays, among them the portal planes CMapObj holds back for this.
        WorldDebugRenderLate();
#endif

        QueueEditorOverlays(*camera);
        GxuDebugDrawRender(CWorldScene::s_activeWorldView);
    }

    if (CWorld::enables & Enables::Enable_Wireframe) {
        g_theGxDevicePtr->MasterEnableSet(GxMasterEnable_PolygonFill, Gx_Enable);
    }

    g_theGxDevicePtr->RsPop();
    GxXformSetViewport(minX, maxX, minY, maxY, minZ, maxZ);
}

// The screen layer: the whole frame, as CGWorldFrame::RenderWorld does it from its frame batch.
static void PaintWorld(void* param, const RECTF* rect, const RECTF* visible, float elapsedSec) {
    CImVector black;
    black.b = 0x00;
    black.g = 0x00;
    black.r = 0x00;
    black.a = 0xFF;
    GxSceneClear(GxBufferBit_Color | GxBufferBit_Depth, black);

    CSimpleCamera* camera = Camera();

    if (!s_map.GetMap() || !camera) {
        return;
    }

    CRect window = { 0.0f, 0.0f, 0.0f, 0.0f };
    g_theGxDevicePtr->CapsWindowSize(window);

    if (window.maxX - window.minX <= 0.0f || window.maxY - window.minY <= 0.0f) {
        return;
    }

    WowEditCameraMove(elapsedSec);

    if (s_dropToGround) {
        DropToGround();
    }

    C44Matrix projection = g_theGxDevicePtr->m_projection;
    C44Matrix view;
    GxXformView(view);

    UpdateWorld(window, elapsedSec);
    RenderWorld(elapsedSec);

    g_theGxDevicePtr->XformSetProjection(projection);
    g_theGxDevicePtr->XformSetView(view);
    CShaderEffect::UpdateProjMatrix();
}

// ---- Set-up

void WowEditWorldInitialize(CWowEditAreaEdits& areaEdits) {
    s_areaEdits = &areaEdits;

    // A free camera, as the game's (CGCamera) without a target: the world's clip range and a 90 degree field of view.
    s_view.m_camera = new (__FILE__, __LINE__) CSimpleCamera(World::s_nearClip, World::farClip, HALF_PI);
    const WowEditDistanceInfo& viewDistance = WowEditGetDistanceInfo(WOWEDITDISTANCE_VIEW);
    s_view.m_minFarClip = viewDistance.min;
    s_view.m_maxFarClip = viewDistance.max;
    s_view.m_allowPendingMapAssets = true;
    WorldEditSetView(&s_view);

    // Under the console (6, 7) and the system messages.
    ScrnLayerCreate(nullptr, 2.0f, SCRN_LAYER_FULLSCREEN_VIEWPORT, nullptr, PaintWorld, &s_layer);

    WowEditCameraAttach(s_view.m_camera);
    WowEditInputInitialize(areaEdits);
}

void WowEditWorldShutdown() {
    WowEditInputShutdown();
    WowEditCameraAttach(nullptr);
    s_areaEdits = nullptr;

    s_map.Close();

    WorldEditSetView(nullptr);
    delete s_view.m_camera;
    s_view.m_camera = nullptr;
}

int32_t WowEditWorldGetAreaId(const CMapChunk& chunk) {
    return s_areaEdits->AreaId(chunk);
}

bool WowEditWorldLoadMap(int32_t mapId, const C3Vector* position) {
    CSimpleCamera* camera = Camera();
    if (!camera) {
        return false;
    }

    const MapRec* map = CWowEditMapSession::FindAvailableMap(mapId);
    if (!map) {
        return false;
    }

    s_map.Close();
    WowEditLocationInfoClear();

    C3Vector start = position ? *position : (mapId == 0 ? NORTHSHIRE : C3Vector(0.0f, 0.0f, 300.0f));
    camera->m_position = start;

    if (!position) {
        WowEditCameraSetFacing(mapId == 0 ? NORTHSHIRE_YAW : 0.0f, -0.25f);
    }

    camera->m_clipRange.l = World::s_nearClip;
    camera->m_clipRange.h = World::farClip;
    const WorldStreamingView streaming = UpdateViewInputs(WowEditCameraForward());
    s_map.Open(*map, start, streaming);
    s_dropToGround = false;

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
        }
    }

    ConsolePrintf("WowEdit: map %d (%s) at %.1f %.1f %.1f", mapId, map->m_directory, camera->m_position.x, camera->m_position.y, camera->m_position.z);
    return true;
}

int32_t WowEditWorldGetMapId() {
    const MapRec* map = s_map.GetMap();
    return map ? map->m_id : -1;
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
