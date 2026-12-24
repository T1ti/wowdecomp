#include "WowEdit/Source/App/WowEditMapStitcher.h"

#ifdef WOWDECOMP_TOOL_FEATURES

#include <cmath>
#include <cstdio>
#include <cstring>
#include "Engine/Source/BLPFile/blp.h"
#include "Engine/Source/ConsoleBase/ConsoleCommand.h"
#include "Engine/Source/ConsoleBase/IConsole.h"
#include "Engine/Source/Gx/Gx.h"
#include "Engine/Source/Gxu/GxuDebugDraw.h"
#include "Engine/Source/Model2/M2Model.h"
#include "Engine/Source/Model2/M2Shared.h"
#include "Engine/Source/Os/OsFile.h"
#include "Engine/Source/Os/TimeManager.h"
#include "Engine/Source/Services/Texture.h"
#include "Engine/Source/Storm/H/stpl.h"
#include "Engine/Source/Storm/H/storm.h"
#include "Engine/Source/Tempest/C3Vector.h"
#include "Engine/Source/Tempest/CImVector.h"
#include "Engine/Source/Tempest/CiRect.h"
#include "WoW/Common/MapDefs.h"
#include "WoW/Source/DB/DBClient/DBClient.h"
#include "WoW/Source/DB/Rec/LiquidTypeRec.h"
#include "WoW/Source/DB/Rec/MapRec.h"
#include "WoW/Source/LiquidSystem/Liquid.h"
#include "WoW/Source/WorldClient/CMap.h"
#include "WoW/Source/WorldClient/CMapChunk.h"
#include "WoW/Source/WorldClient/CMapObj.h"
#include "WoW/Source/WorldClient/DayNight__DNInfo.h"
#include "WoW/Source/WorldClient/MapDoodadDef.h"
#include "WoW/Source/WorldClient/MapObjDef.h"
#include "WoW/Source/WorldClient/MapObjGroup.h"
#include "WoW/Source/WorldClient/MapRenderChunk.h"
#include "WoW/Source/WorldClient/Types.h"
#include "WoW/Source/WorldClient/World.h"
#include "WoW/Source/WorldClient/WorldEditHooks.h"
#include "WowEdit/Source/App/WowEditAdtFile.h"
#include "WowEdit/Source/App/WowEditAssets.h"
#include "WowEdit/Source/App/WowEditLowDetailFile.h"
#include "WowEdit/Source/App/WowEditPlacement.h"
#include "WowEdit/Source/App/WowEditRenderDistance.h"
#include "WowEdit/Source/App/WowEditSettings.h"
#include "WowEdit/Source/App/WowEditSpawns.h"
#include "WowEdit/Source/App/WowEditViewToggles.h"
#include "WowEdit/Source/App/WowEditWorldView.h"

// See WowEditMapStitcher.h.

static const int32_t NOON = 12 * 60;
static const CImVector STITCH_DIFFUSE(0xC8, 0xC8, 0xC8, 0xFF);
static const CImVector STITCH_AMBIENT(0x80, 0x80, 0x80, 0xFF);
static const float MIN_DOODAD_RADIUS = 6.25f;
// Over the ground and the sea: the lowest that Blizzard left out is at 63 yards, the highest building that is in at 32.
static const float MIN_FLYING_HEIGHT = 48.0f;
static const uint8_t MAPOBJ_WATER_ALPHA = 0xBF; // 75%
// Frames in a row with everything loaded before a tile is taken: a file that has loaded can ask for others (a model its
// textures) when it is next drawn.
static const uint32_t COMPLETE_FRAMES = 3;
// A tile that is still loading then is given up.
static const uint32_t MAX_FRAMES = 300;
static const uint32_t RESULT_MS = 8000;

static TSGrowableArray<uint32_t> s_tiles;
static uint32_t s_next;
static uint32_t s_failed;
static uint32_t s_frames;
static uint32_t s_completeFrames;
static bool s_running;
static char s_result[128];
static uint32_t s_resultTime;
// The map's default light at noon.
static DayNight::CurrentLight s_mapLight;
static HTEXTURE s_whiteTexture;
static HTEXTURE s_blackTexture;
static HTEXTURE s_terrainTexture;

// The view as it was.
static struct {
    bool toggles[NUM_WOWEDITVIEWS];
    bool gameView;
    uint32_t enables;
    int32_t timeOfDay;
    WORLDEDITTERRAINPASS terrainPass;
} s_saved;

// The map is of The Burning Crusade: Outland, and the dungeons and battlegrounds that came with it.
static bool IsBurningCrusade() {
    const MapRec* map = g_mapDB.GetRecord(WowEditWorldGetMapId());
    return map && map->m_expansionID == 1;
}

// Between WowEditMapStitcherBeginTile and EndTile.
static bool s_rendering;

struct TakenColors {
    CMapObjGroup* group;
    CImVector* colors;
};

static TSGrowableArray<TakenColors> s_takenColors;
// The horizon's terrain, for the height of the ground on any tile.
static CWowEditLowDetail* s_lowDetail;

// The client's, while tiles render.
static struct {
    CShaderEffect* environment;
    CShaderEffect* environmentMetal;
    HTEXTURE defaultTexture;
} s_client;

static void RefillVertices(CMapObjGroup* group) {
    if (group->vertsBlock && group->vertsBlock->buf) {
        group->vertsBlock->buf->m_hasData = 0;
    }
}

static void ApplyStitchLight(DNLightInfo& light) {
    light.dir = WowEditGetNoonSunDirection();
    light.diffuse = STITCH_DIFFUSE;
    light.ambient = STITCH_AMBIENT;
    // The WMO DAY_NIGHT_MID lighting mode's pair, as DayNight::SetLightColors makes it from these two.
    light.mid0 = CImVector(0xA4, 0xA4, 0xA4, 0xFF);
    light.mid1 = CImVector(0xB4, 0xB4, 0xB4, 0xFF);
}

static void ApplyStitchLights(DayNight::DNInfo* info) {
    ApplyStitchLight(info->light0);
    ApplyStitchLight(info->light1);
    // The highlights are of the map's default sun too, not of the place's.
    info->bands.sunCloudColors[0] = s_mapLight.sunCloudColors[0];
}

// To the first frame of its animations, so that a tile is the same whenever it is made: they go on from when the model
// was loaded, and the scene's clock stands still while tiles render.
static void RestartAnimations(CM2Model* model) {
    const uint32_t now = model->m_scene->m_time;
    model->m_loopOrigin = now;

    if (model->m_bones) {
        auto& sequence = model->m_bones->sequence;
        sequence.m_endTime += now - sequence.m_startTime;
        sequence.m_startTime = now;
        sequence.m_startOffset = 0;
    }
}

static bool HideDoodad(const CMapDoodadDef* doodadDef) {
    RestartAnimations(doodadDef->model);
    const char* name = doodadDef->model->m_shared->m_fileName;
    return doodadDef->sphere.r < MIN_DOODAD_RADIUS || SStrStrI(name, "tree") || SStrStrI(name, "bush");
}

// A WMO with an interior that hangs in the air (Dalaran, the necropolises): not a ship, which is over deep water.
static bool IsFlyingWithInterior(const CMapObjDef* mapObjDef) {
    const CMapObj* mapObj = mapObjDef->mapObj;
    const CAaBox& bounds = mapObjDef->bbox;
    float ground;

    if (bounds.b.z <= MIN_FLYING_HEIGHT || !s_lowDetail->GetHeight((bounds.b + bounds.t) * 0.5f, ground) || bounds.b.z - ground < MIN_FLYING_HEIGHT) {
        return false;
    }

    for (int32_t i = 0; i < mapObj->groupInfoCount; i++) {
        if (mapObj->groupInfo[i].flags & CMapObjGroup::MOGP_FLAGS::F_UNKNOWN_0x2000) {
            return true;
        }
    }

    return false;
}

// The exterior groups of the WMOs with NO_VERTEX_ALPHA_FIX draw without the light in their vertex colors: for a group
// without colors, CMapObjGroup::FillVertexVB writes black. They get them back after the tile's frame
// (ReturnVertexColors), so none is left without when its WMO unloads.
static void TakeVertexColors(const CMapObj* mapObj, uint32_t groupNum) {
    CMapObjGroup* group = mapObj->groupPtrList[groupNum];

    if (!s_rendering || !group || !group->cvertexList || !(group->flags & CMapObjGroup::MOGP_FLAGS::F_EXTERIOR_CLASSIFICATION_MASK)
        || !(mapObj->header->flags & SMOHeader::FLAGS::NO_VERTEX_ALPHA_FIX)) {
        return;
    }

    const TakenColors taken = { group, group->cvertexList };
    s_takenColors.Add(1, &taken);
    group->cvertexList = nullptr;
    RefillVertices(group);
}

static void ReturnVertexColors() {
    for (uint32_t i = 0; i < s_takenColors.Count(); i++) {
        s_takenColors[i].group->cvertexList = s_takenColors[i].colors;
        RefillVertices(s_takenColors[i].group);
    }

    s_takenColors.SetCount(0);
}

void WowEditMapStitcherBeginTile() {
    s_rendering = true;
}

void WowEditMapStitcherEndTile() {
    s_rendering = false;
    ReturnVertexColors();
}

static bool HideMapObjGroup(const CMapObjDef* mapObjDef, uint32_t groupNum) {
    if ((mapObjDef->mapObj->groupInfo[groupNum].flags & CMapObjGroup::MOGP_FLAGS::F_UNREACHABLE) || IsFlyingWithInterior(mapObjDef)) {
        return true;
    }

    TakeVertexColors(mapObjDef->mapObj, groupNum);
    return false;
}

static CImVector ChunkLiquidColor(const C3Vector& position, int32_t liquidType, uint8_t depth) {
    const LiquidTypeRec* type = g_liquidTypeDB.GetRecord(liquidType);

    if (!type || (type->m_basicType != LIQUID_BASIC_TYPE_WATER && type->m_basicType != LIQUID_BASIC_TYPE_OCEAN) || !DayNight::g_areaLights.m_count) {
        return CImVector(0xFF, 0xFF, 0xFF, 0xFF);
    }

    // DayNight::SetColors, for this place.
    DayNight::CurrentLight light = s_mapLight;

    if (!IsBurningCrusade()) {
        DayNight::DNInfo* info = DayNight::GetInfo();
        const C3Vector lightRefPos = info->lightRefPos;
        info->lightRefPos = position;
        DayNight::DoAreaLights(&light, 0);
        info->lightRefPos = lightRefPos;
    }

    // Rivers have the oceans' alphas and depth (CMap::s_depthCoordTable1), unlike in the client.
    const float t = depth * ONE_OVER_255;
    const int32_t band = type->m_basicType == LIQUID_BASIC_TYPE_WATER ? 2 : 0;
    const CImVector& shallow = light.waterColors[band];
    const CImVector& deep = light.waterColors[band + 1];
    CImVector color;
    color.b = static_cast<uint8_t>(shallow.b + (deep.b - shallow.b) * t);
    color.g = static_cast<uint8_t>(shallow.g + (deep.g - shallow.g) * t);
    color.r = static_cast<uint8_t>(shallow.r + (deep.r - shallow.r) * t);
    color.a = static_cast<uint8_t>((light.oceanShallowAlpha + (light.oceanDeepAlpha - light.oceanShallowAlpha) * t) * 255.0f);
    return color;
}

static CImVector MapObjLiquidColor(const CImVector& materialColor) {
    CImVector color = materialColor;
    color.a = MAPOBJ_WATER_ALPHA;
    return color;
}

// The loaded chunks' indices, with the holes or without them.
static void SetIgnoreHoles(bool on) {
    WorldEditSetIgnoreHoles(on);

    for (CMapChunk* chunk = CMap::ToolChunkList().Head(); chunk; chunk = CMap::ToolChunkList().Next(chunk)) {
        if (chunk->m_renderChunk && chunk->m_renderChunk->m_buf) {
            chunk->m_renderChunk->m_buf->m_indexBuf->m_hasData = 0;
        }
    }
}

static bool IsStitchedView(int32_t view) {
    return view == WOWEDITVIEW_TERRAIN || view == WOWEDITVIEW_WMOS || view == WOWEDITVIEW_WATER || view == WOWEDITVIEW_DOODADS || view == WOWEDITVIEW_SUN
        // Blizzard's tiles of Outland and its dungeons have no highlights. The old continents are mixed, and closer with them.
        || (view == WOWEDITVIEW_SPECULAR && !IsBurningCrusade());
}

static void SetUpView() {
    uint32_t count;
    const WowEditViewToggle* toggles = WowEditGetViewToggles(&count);

    s_saved.gameView = WowEditGetGameView();
    WowEditSetGameView(false);

    for (uint32_t i = 0; i < count; i++) {
        s_saved.toggles[toggles[i].view] = toggles[i].get();
    }

    // The ones that are off first: See-Through WMOs puts the portal culling back.
    for (uint32_t i = 0; i < count; i++) {
        if (!IsStitchedView(toggles[i].view) && toggles[i].get()) {
            toggles[i].set(false);
        }
    }

    for (uint32_t i = 0; i < count; i++) {
        if (IsStitchedView(toggles[i].view) && !toggles[i].get()) {
            toggles[i].set(true);
        }
    }

    s_saved.enables = static_cast<uint32_t>(CWorld::enables);
    CWorld::enables &= ~Enables::Enable_ObjectFade;
    s_saved.timeOfDay = WowEditWorldGetTimeOfDay();
    WowEditWorldSetTimeOfDay(NOON);
    s_saved.terrainPass = WorldEditGetTerrainPass();
    WorldEditSetTerrainPass(nullptr);

    WorldEditSetPortalCulling(false);
    // The camera is far above what it draws.
    WorldEditScaleFadeDistances(10000.0f);
    WorldEditSetBackgroundColor(nullptr);
    WorldEditSetLights(ApplyStitchLights);
    WorldEditSetHideDoodad(HideDoodad);
    WorldEditSetHideMapObjGroup(HideMapObjGroup);
    s_lowDetail = new CWowEditLowDetail();
    s_lowDetail->Load();

    // WMOs without what they reflect: their first texture's alpha is how much, not how opaque it is.
    CShaderEffect** shaders = CMapObj::s_unifiedShaders;
    s_client.environment = shaders[CMapObj::SHADER_TYPE::ENVIRONMENT];
    s_client.environmentMetal = shaders[CMapObj::SHADER_TYPE::ENVIRONMENT_METAL];
    shaders[CMapObj::SHADER_TYPE::ENVIRONMENT] = shaders[CMapObj::SHADER_TYPE::OPAQUE_EFFECT];
    shaders[CMapObj::SHADER_TYPE::ENVIRONMENT_METAL] = shaders[CMapObj::SHADER_TYPE::OPAQUE_EFFECT];
    SetIgnoreHoles(true);

    if (!s_whiteTexture) {
        s_whiteTexture = TextureCreateSolid(CImVector(0xFF, 0xFF, 0xFF, 0xFF));
        s_blackTexture = TextureCreateSolid(CImVector(0x00, 0x00, 0x00, 0x00));
        s_terrainTexture = TextureCreateSolid(CImVector(0xFF, 0xFF, 0xFF, 0x00));
    }

    // Terrain without a texture is this white in Blizzard's tiles, without highlights (the alpha), and gray in the client.
    s_client.defaultTexture = CWorldScene::s_defaultTexture;
    CWorldScene::s_defaultTexture = s_terrainTexture;

    if (DayNight::g_areaLights.m_count) {
        // The bands have two units to a minute.
        DayNight::CalcColors(2 * NOON, &s_mapLight, DayNight::GetLightParams(DayNight::g_areaLights.m_data[0].m_rec, 0));
    }

    static const WORLDEDITLIQUIDCOLORS colors = { ChunkLiquidColor, MapObjLiquidColor };
    WorldEditSetLiquidColors(&colors);
    Liquid::SetPlainWater(TextureGetGxTex(s_whiteTexture, 1, nullptr), TextureGetGxTex(s_blackTexture, 1, nullptr));

    // The editor's own models: the spawns come back with the next frame of the view.
    WowEditPlacementClear();
    WowEditReleaseSpawnModels();
}

static void RestoreView() {
    uint32_t count;
    const WowEditViewToggle* toggles = WowEditGetViewToggles(&count);

    Liquid::SetPlainWater(nullptr, nullptr);
    WorldEditSetLiquidColors(nullptr);
    SetIgnoreHoles(false);
    WorldEditSetHideDoodad(nullptr);
    WorldEditSetHideMapObjGroup(nullptr);
    CMapObj::s_unifiedShaders[CMapObj::SHADER_TYPE::ENVIRONMENT] = s_client.environment;
    CMapObj::s_unifiedShaders[CMapObj::SHADER_TYPE::ENVIRONMENT_METAL] = s_client.environmentMetal;
    CWorldScene::s_defaultTexture = s_client.defaultTexture;
    delete s_lowDetail;
    s_lowDetail = nullptr;
    WorldEditSetLights(nullptr);
    WorldEditSetTerrainPass(s_saved.terrainPass);
    WowEditWorldSetTimeOfDay(s_saved.timeOfDay);

    // Match In-Game View may have been turned on meanwhile.
    WowEditSetGameView(false);
    CWorld::enables = s_saved.enables;

    // The portal culling and the fade distances, before See-Through WMOs, and the background.
    WowEditRenderDistanceApply();
    WowEditResetBackgroundColor();

    for (uint32_t i = 0; i < count; i++) {
        if (toggles[i].get() != s_saved.toggles[toggles[i].view]) {
            toggles[i].set(s_saved.toggles[toggles[i].view]);
        }
    }

    WowEditSetGameView(s_saved.gameView);
}

static bool IsInProject(uint32_t tile) {
    char project[260];
    char path[260];
    char file[520];
    WowEditGetProjectPath(project, sizeof(project));
    WowEditTilePath(tile, path);
    return project[0] && snprintf(file, sizeof(file), "%s%s", project, path) < static_cast<int>(sizeof(file)) && OsFileExists(file);
}

static void FindTiles(WOWEDITSTITCH which, TSGrowableArray<uint32_t>& tiles) {
    tiles.SetCount(0);

    if (WowEditWorldGetMapId() < 0) {
        return;
    }

    const uint32_t cameraTile = WowEditWorldGetCameraTile();

    for (int32_t y = 0; y < MAP_AREAS_PER_AXIS; y++) {
        for (int32_t x = 0; x < MAP_AREAS_PER_AXIS; x++) {
            const uint32_t tile = y * MAP_AREAS_PER_AXIS + x;

            if ((CMap::m_areaInfo[CMap::GetAreaIndex(x, y)].flags & SMAreaInfo::FLAG_EXISTS)
                && (which == WOWEDITSTITCH_MAP || (which == WOWEDITSTITCH_TILE ? tile == cameraTile : IsInProject(tile)))) {
                tiles.Add(1, &tile);
            }
        }
    }
}

uint32_t WowEditMapStitcherCount(WOWEDITSTITCH which) {
    TSGrowableArray<uint32_t> tiles;
    FindTiles(which, tiles);
    return tiles.Count();
}

// Renders s_tiles.
static bool Start() {
    char project[260];
    WowEditGetProjectPath(project, sizeof(project));

    if (!s_tiles.Count() || !project[0]) {
        ConsolePrintf(project[0] ? "WowEdit: no minimap tile to render" : "WowEdit: rendering the minimap needs a project folder");
        return false;
    }

    s_next = 0;
    s_failed = 0;
    s_frames = 0;
    s_completeFrames = 0;
    s_result[0] = '\0';
    s_running = true;
    SetUpView();
    return true;
}

bool WowEditMapStitcherStart(WOWEDITSTITCH which) {
    if (s_running) {
        return false;
    }

    FindTiles(which, s_tiles);
    return Start();
}

static void Finish(const char* reason) {
    s_running = false;
    RestoreView();

    const uint32_t rendered = s_next - s_failed;

    if (s_failed) {
        snprintf(s_result, sizeof(s_result), "Minimap%s: %u of %u tiles rendered, %u failed (see the console).", reason, rendered, s_tiles.Count(), s_failed);
    } else {
        snprintf(s_result, sizeof(s_result), "Minimap%s: %u of %u tiles rendered.", reason, rendered, s_tiles.Count());
    }

    s_resultTime = OsGetAsyncTimeMs();
    ConsolePrintf("WowEdit: %s", s_result);
}

void WowEditMapStitcherStop() {
    if (s_running) {
        Finish(" stopped");
    }
}

bool WowEditMapStitcherIsRunning() {
    return s_running;
}

bool WowEditMapStitcherGetTile(uint32_t& tile) {
    if (!s_running) {
        return false;
    }

    tile = s_tiles[s_next];
    return true;
}

static bool SaveTile(uint32_t tile) {
    TSGrowableArray<CImVector> pixels;
    CiRect rect;
    rect.minX = 0;
    rect.minY = 0;
    rect.maxX = WOWEDIT_MINIMAP_TILE_SIZE;
    rect.maxY = WOWEDIT_MINIMAP_TILE_SIZE;
    GxReadPixels(rect, pixels);

    CBLPFile blp;
    blp.SetHasMips(false);

    if (pixels.Count() != WOWEDIT_MINIMAP_TILE_SIZE * WOWEDIT_MINIMAP_TILE_SIZE
        || !blp.SetImage(&pixels[0], WOWEDIT_MINIMAP_TILE_SIZE, WOWEDIT_MINIMAP_TILE_SIZE, ALPHA_0, 0)) {
        return false;
    }

    char project[260];
    char path[260];
    char file[520];
    WowEditGetProjectPath(project, sizeof(project));
    snprintf(path, sizeof(path), "textures\\Minimap\\%s\\map%u_%02u.blp", CMap::mapName, tile % MAP_AREAS_PER_AXIS, tile / MAP_AREAS_PER_AXIS);

    if (snprintf(file, sizeof(file), "%s%s", project, path) >= static_cast<int>(sizeof(file))) {
        return false;
    }

    char* separator = strrchr(file, '\\');
    *separator = '\0';
    OsCreateDirectory(file, 1);
    *separator = '\\';

    if (!blp.Write(file, COLOR_DXT, PIXEL_DXT1)) {
        return false;
    }

    WowEditAssetsOwnWrite(path);
    return true;
}

void WowEditMapStitcherFrame(WOWEDITSTITCHFRAME frame) {
    if (frame == WOWEDITSTITCHFRAME_VIEW_TOO_SMALL) {
        ConsolePrintf("WowEdit: the view must be at least %u x %u pixels to render the minimap", WOWEDIT_MINIMAP_TILE_SIZE, WOWEDIT_MINIMAP_TILE_SIZE);
        Finish(" stopped, the view is too small");
        return;
    }

    s_frames++;
    s_completeFrames = frame == WOWEDITSTITCHFRAME_COMPLETE ? s_completeFrames + 1 : 0;

    if (s_completeFrames < COMPLETE_FRAMES && s_frames < MAX_FRAMES) {
        return;
    }

    const uint32_t tile = s_tiles[s_next];

    if (s_completeFrames < COMPLETE_FRAMES) {
        ConsolePrintf("WowEdit: minimap tile %u, %u did not finish loading", tile % MAP_AREAS_PER_AXIS, tile / MAP_AREAS_PER_AXIS);
        s_failed++;
    } else if (!SaveTile(tile)) {
        ConsolePrintf("WowEdit: could not write minimap tile %u, %u", tile % MAP_AREAS_PER_AXIS, tile / MAP_AREAS_PER_AXIS);
        s_failed++;
    }

    s_frames = 0;
    s_completeFrames = 0;

    if (++s_next == s_tiles.Count()) {
        Finish("");
    }
}

void WowEditMapStitcherDraw() {
    char progress[128];
    const char* text = s_result;

    if (s_running) {
        snprintf(progress, sizeof(progress), "Rendering the minimap: tile %u of %u. Esc stops.", s_next + 1, s_tiles.Count());
        text = progress;
    } else if (!s_result[0]) {
        return;
    } else if (OsGetAsyncTimeMs() - s_resultTime > RESULT_MS) {
        s_result[0] = '\0';
        return;
    }

    GxuDebugDrawText(text, 0.02f, 0.18f, CImVector(0xFF, 0xFF, 0xFF, 0xFF));
}

static int32_t CommandRenderMinimap(const char* command, const char* arguments) {
    uint32_t x;
    uint32_t y;

    if (s_running) {
        ConsolePrintf("WowEdit: already rendering the minimap");
    } else if (sscanf(arguments, "%u %u", &x, &y) == 2) {
        s_tiles.SetCount(0);

        if (WowEditWorldGetMapId() >= 0 && x < MAP_AREAS_PER_AXIS && y < MAP_AREAS_PER_AXIS && (CMap::m_areaInfo[CMap::GetAreaIndex(x, y)].flags & SMAreaInfo::FLAG_EXISTS)) {
            const uint32_t tile = y * MAP_AREAS_PER_AXIS + x;
            s_tiles.Add(1, &tile);
        }

        Start();
    } else if (!*arguments || !SStrCmpI(arguments, "tile", STORM_MAX_STR)) {
        WowEditMapStitcherStart(WOWEDITSTITCH_TILE);
    } else if (!SStrCmpI(arguments, "project", STORM_MAX_STR)) {
        WowEditMapStitcherStart(WOWEDITSTITCH_PROJECT);
    } else if (!SStrCmpI(arguments, "map", STORM_MAX_STR)) {
        WowEditMapStitcherStart(WOWEDITSTITCH_MAP);
    } else {
        ConsolePrintf("renderMinimap [tile | project | map | x y]");
    }

    return 1;
}

void WowEditMapStitcherInitialize() {
    ConsoleCommandRegister("renderMinimap", CommandRenderMinimap, CATEGORY_DEBUG, "WowEdit: renderMinimap [tile | project | map | x y]: render the open map's minimap tiles into the project");
}

#endif
