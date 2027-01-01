#include "WowEdit/Source/App/WowEditViewToggles.h"

#ifdef WOWDECOMP_TOOL_FEATURES

#include "WoW/Source/Console/ConsoleVar.h"
#include "Engine/Source/Gx/CGxDevice/CGxDevice.h"
#include "Engine/Source/Gx/Gx.h"
#include "Engine/Source/Storm/H/storm.h"
#ifdef WOWDECOMP_DEBUG_FEATURES
#include "Engine/Source/Scrn/Perf.h"
#endif
#include "Engine/Source/ShaderEffect/ShadowCache.h"
#include "Engine/Source/Tempest/CImVector.h"
#include "Engine/Source/Tempest/cmath.h"
#include "WoW/Source/WorldClient/DayNight__DNInfo.h"
#include "WoW/Source/WorldClient/CMap.h"
#include "WoW/Source/WorldClient/CMapChunk.h"
#include "WoW/Source/WorldClient/MapRenderChunk.h"
#include "WoW/Source/WorldClient/Types.h"
#include "WoW/Source/WorldClient/World.h"
#include "WoW/Source/WorldClient/WorldEditHooks.h"
#include "WowEdit/Source/App/WowEditOverlays.h"
#include "WowEdit/Source/App/WowEditCameraTools.h"
#include "WowEdit/Source/App/WowEditCollision.h"
#include "WowEdit/Source/App/WowEditPathing.h"
#include "WowEdit/Source/App/WowEditRenderDistance.h"
#include "WowEdit/Source/App/WowEditStats.h"
#include "WowEdit/Source/App/WowEditWorldView.h"
#include "WowEdit/Source/WowEdit.h"
#include "WowEdit/Source/WowEditTerrain.h"

// See WowEditViewToggles.h.

// CWorld::enables as the game left it after start-up (cvars applied).
static uint32_t s_gameEnables;
static EShadowMode s_shadowModeBeforeToggle;
static bool s_fog;
// The editor's background color with the sky off, where the game clears to black (WoWEdit's light blue).
static const CImVector EDITOR_BACKGROUND(0xB6, 0x7D, 0x69, 0xFF);

// ---- CWorld::enables switches

template <uint32_t FLAG>
static bool GetEnable() {
    return (CWorld::enables & FLAG) != 0;
}

template <uint32_t FLAG>
static void SetEnable(bool on) {
    if (on) {
        CWorld::enables |= FLAG;
    } else {
        CWorld::enables &= ~FLAG;
    }
}

// A quality level's extShadowQuality on this device: FrameXML's quality levels clamp it to Script_GetCVarMax's, the
// highest mode the device takes.
static EShadowMode DeviceShadowMode(int32_t quality) {
    const uint32_t maxMode = CShadowCache::GetMaxShadowMode();
    uint32_t mode = 0;

    while (mode <= maxMode && mode < NUM_SHADOW_MODES && CShadowCache::ValidateShadowMode(static_cast<EShadowMode>(mode))) {
        mode++;
    }

    const int32_t best = mode ? static_cast<int32_t>(mode) - 1 : 0;
    return static_cast<EShadowMode>(quality < 0 ? 0 : (quality > best ? best : quality));
}

// The editor's shadows are dynamic only: the baked ones (the ADT tiles' MCSH maps) were cast by the terrain and
// objects as they were when the map was last baked, and go stale as they are edited. Their quality is the graphics
// quality's (WowEditRenderDistance.h); from the full environmental modes up (SHADOW_MEDIUM_HIGH: "Full environmental
// and PC/NPC shadows", High and Ultra) the world casts them as it is now, the lower modes shadow only characters.

static bool GetShadows() {
    return GetEnable<Enables::Enable_Shadow>() || CShadowCache::s_shadowMode != SHADOW_LOWEST;
}

static void ApplyShadows(bool baked, EShadowMode dynamicMode) {
    const bool refreshTerrain = baked != GetEnable<Enables::Enable_Shadow>();
    SetEnable<Enables::Enable_Shadow>(baked);
    if (CShadowCache::s_shadowMode != dynamicMode) {
        CShadowCache::SetShadowMode(dynamicMode);
    }

    if (refreshTerrain) {
        // The terrain shader texture packs the baked shadow mask with the layer weights.
        for (CMapChunk* chunk = CMap::ToolChunkList().Head(); chunk; chunk = CMap::ToolChunkList().Next(chunk)) {
            if (chunk->m_renderChunk) {
                chunk->m_renderChunk->m_layerFlags |= CMapRenderChunk::RENDER_FLAGS::FLAG_LAYER_TEXTURES_DIRTY;
            }
        }
    }
}

static void SetShadows(bool on) {
    if (!on) {
        s_shadowModeBeforeToggle = CShadowCache::s_shadowMode;
    }

    ApplyShadows(false, on ? s_shadowModeBeforeToggle : SHADOW_LOWEST);
}

// ---- Other switches

static bool GetFog() {
    return s_fog;
}

// The low detail terrain (the map's WDL, drawn past the far clip as the horizon) goes with the fog: it is drawn flat
// and white and the fog is what gives it its color, so without fog it would be a white band where the terrain ends.
static void SetFog(bool on) {
    s_fog = on;
    GxMasterEnableSet(GxMasterEnable_Fog, on ? Gx_Enable : Gx_Disable);

    if (on) {
        CWorld::enables |= s_gameEnables & Enables::Enable_LowDetail;
    } else {
        CWorld::enables &= ~Enables::Enable_LowDetail;
    }
}

static bool GetSky() {
    return DayNight::g_dnInfo.showSky != 0;
}

// With the sky on, the game's black: a skybox can have no opaque layer (Crystalsong Forest's DalaranSkyBox), and what
// the frame was cleared to shows through it.
static void SetSky(bool on) {
    DayNight::g_dnInfo.showSky = on;
    WowEditResetBackgroundColor();
}

// The 8.1 woweditgrid permutations as two switches: bit 1 the cell wireframe (permutation 1: every cell with its
// diagonals, the terrain triangles), bit 2 the chunk and map tile lines (permutation 2); both are permutation 3.
static const int32_t GRID_WIREFRAME = 1;
static const int32_t GRID_CHUNKS = 2;

static int32_t GetGridBits() {
    int32_t grid = WowEditTerrainGetGrid();
    return grid > 0 ? grid : 0;
}

static void SetGridBit(int32_t bit, bool on) {
    int32_t grid = on ? GetGridBits() | bit : GetGridBits() & ~bit;
    WowEditTerrainSetGrid(grid ? grid : WOWEDITGRID_OFF);

    if (grid) {
        WowEditPrepareTerrainOverlays();
    }
}

static bool GetGrid() {
    return (GetGridBits() & GRID_CHUNKS) != 0;
}

static void SetGrid(bool on) {
    SetGridBit(GRID_CHUNKS, on);
}

static bool GetWireframe() {
    return (GetGridBits() & GRID_WIREFRAME) != 0;
}

static void SetWireframe(bool on) {
    SetGridBit(GRID_WIREFRAME, on);
}

static bool GetSlopes() {
    return WowEditTerrainGetSlopes();
}

static void SetSlopes(bool on) {
    WowEditTerrainSetSlopes(on);

    if (on) {
        WowEditPrepareTerrainOverlays();
    }
}

static bool GetAreas() {
    return WowEditTerrainGetOverlay() == WOWEDITOVERLAY_AREAS;
}

static void SetAreas(bool on) {
    WowEditTerrainSetOverlay(on ? WOWEDITOVERLAY_AREAS : WOWEDITOVERLAY_OFF);

    if (on) {
        WowEditPrepareTerrainOverlays();
    }
}

// ---- Sun: "Switch between real game lights and cheezy lights"
//
// On (the default), the real game lights: the Light.dbc colors of the zone and time of day, with their warm
// directional sun. Off, the cheezy lights: flat and neutral, mostly ambient with a weak gray light from
// DayNight::SetDirection's noon direction, the same at every time of day and in every zone. From a WoWEdit
// comparison: with the sun, the ground facing it is about a third brighter and warmer while the shaded sides stay
// as they are; without, the picture is flatter and grayer. The sky, fog and shadow colors stay the game's.

static const float NOON_SUN_ELEVATION = 2.2165682f; // DayNight::SetDirection's elevation table at noon
static const float NOON_SUN_AZIMUTH = 3.926991f; // and its azimuth table (the same at every time)
static const CImVector CHEEZY_DIFFUSE(0x4C, 0x4C, 0x4C, 0xFF);
static const CImVector CHEEZY_AMBIENT(0x99, 0x99, 0x99, 0xFF);

static bool s_sun = true;

C3Vector WowEditGetNoonSunDirection() {
    const float sinElevation = CMath::sin_(NOON_SUN_ELEVATION);
    return C3Vector(CMath::cos_(NOON_SUN_AZIMUTH) * sinElevation, sinElevation * CMath::sin_(NOON_SUN_AZIMUTH), CMath::cos_(NOON_SUN_ELEVATION));
}

static void ApplyCheezyLight(DNLightInfo& light) {
    light.dir = WowEditGetNoonSunDirection();
    light.diffuse = CHEEZY_DIFFUSE;
    light.ambient = CHEEZY_AMBIENT;
    // The WMO DAY_NIGHT_MID lighting mode's pair as DayNight::SetLightColors makes it from these two: halfway
    // between them, and that brightened by 0x10.
    light.mid0 = CImVector(0x72, 0x72, 0x72, 0xFF);
    light.mid1 = CImVector(0x82, 0x82, 0x82, 0xFF);
}

static void ApplyCheezyLights(DayNight::DNInfo* info) {
    ApplyCheezyLight(info->light0);
    ApplyCheezyLight(info->light1);
}

static bool GetSun() {
    return s_sun;
}

static void SetSun(bool on) {
    s_sun = on;
    WorldEditSetLights(on ? nullptr : ApplyCheezyLights);
}

#ifdef WOWDECOMP_DEBUG_FEATURES
// ---- Performance display: the 0.5.3 client's (Scrn/Perf.h), as its TogglePerformanceDisplay

static bool GetPerfDisplay() {
    return ScrnPerfIsEnabled() != 0;
}

static void SetPerfDisplay(bool on) {
    ScrnPerfEnable(on ? 1 : 0);
}
#endif

// ---- Specular: the terrain's specular highlights

static bool s_specular = true;

static bool GetSpecular() {
    return s_specular;
}

static void SetSpecular(bool on) {
    s_specular = on;
    WorldEditSetTerrainSpecular(on);
}

// ---- Doodads: animations and wireframe

static bool s_animations = true;
static bool s_doodadWireframe;

static bool GetAnimations() {
    return s_animations;
}

static void SetAnimations(bool on) {
    s_animations = on;
}

static bool GetDoodadWireframe() {
    return s_doodadWireframe;
}

static void SetDoodadWireframe(bool on) {
    s_doodadWireframe = on;
}

// ---- See-through WMOs (WorldEditHooks.h)

static bool GetSeeThroughMapObjs() {
    return WorldEditGetSeeThroughMapObjs();
}

static void SetSeeThroughMapObjs(bool on) {
    WorldEditSetSeeThroughMapObjs(on);
}

static bool GetMarkers() {
    return WowEditGetMarkers();
}

static void SetMarkers(bool on) {
    WowEditSetMarkers(on);
}

static const WowEditViewToggle s_toggles[] = {
    { WOWEDITVIEW_GRID, "Grid", "Chunk and map tile lines (woweditgrid 2)", GetGrid, SetGrid },
    { WOWEDITVIEW_AREAS, "Area IDs", "Each terrain chunk in a color of its area ID", GetAreas, SetAreas },
    { WOWEDITVIEW_SLOPES, "Impassable", "View impathable polygons based on angle", GetSlopes, SetSlopes },
    { WOWEDITVIEW_TERRAIN, "Terrain", "Turn on/off terrain", GetEnable<Enables::Enable_Chunks>, SetEnable<Enables::Enable_Chunks> },
    { WOWEDITVIEW_SHADOWS, "Shadows", "Dynamic shadows cast by the terrain and objects as they are now (not the baked ones, which edits leave stale)", GetShadows, SetShadows },
    { WOWEDITVIEW_FOG, "Fog", "Turn Distance Fog on/off", GetFog, SetFog },
    { WOWEDITVIEW_DOODADS, "Doodads", "Turn Doodads on/off", GetEnable<Enables::Enable_Doodads>, SetEnable<Enables::Enable_Doodads> },
    { WOWEDITVIEW_DETAIL_DOODADS, "Detail Doodads", "View Detail Doodads", GetEnable<Enables::Enable_DetailDoodads>, SetEnable<Enables::Enable_DetailDoodads> },
    { WOWEDITVIEW_WMOS, "WMOs", "Show / Hide WMO groups", GetEnable<Enables::Enable_MapObjs>, SetEnable<Enables::Enable_MapObjs> },
    { WOWEDITVIEW_WATER, "Water", "Turn on/off display of Water", GetEnable<Enables::Enable_Water>, SetEnable<Enables::Enable_Water> },
    { WOWEDITVIEW_SKY, "Sky", "View Sky", GetSky, SetSky },
    { WOWEDITVIEW_PARTICULATES, "Particulates", "Underwater particulates", GetEnable<Enables::Enable_Particulates>, SetEnable<Enables::Enable_Particulates> },
    { WOWEDITVIEW_WIREFRAME, "Wireframe", "Terrain cells and their diagonals over the textured ground (woweditgrid 1)", GetWireframe, SetWireframe },
    { WOWEDITVIEW_NORMALS, "Normals", "View Terrain Normals (3.3.5 draws WMO normals)", GetEnable<Enables::Enable_ShowNormals>, SetEnable<Enables::Enable_ShowNormals> },
    { WOWEDITVIEW_COLLISION, "Collision", "Show / Hide WMO Invisible Collision: the WMO groups drawn as all that collides in them, the invisible collision included", WowEditGetMapObjCollision, WowEditSetMapObjCollision },
    { WOWEDITVIEW_MARKERS, "Markers", "Sample editor markers (spawn points, paths)", GetMarkers, SetMarkers },
    { WOWEDITVIEW_SUN, "Sun", "Switch between real game lights and cheezy lights", GetSun, SetSun },
    { WOWEDITVIEW_DOODAD_WIREFRAME, "Doodads Wireframe", "Show all doodads in wireframe mode", GetDoodadWireframe, SetDoodadWireframe },
    { WOWEDITVIEW_ANIMATIONS, "Animations", "Show Animations", GetAnimations, SetAnimations },
    { WOWEDITVIEW_SPECULAR, "Specular", "Terrain specular highlights", GetSpecular, SetSpecular },
    { WOWEDITVIEW_LAYER_COUNT, "Layer Count", "Show the number of textures painted on terrain", WowEditGetLayerCount, WowEditSetLayerCount },
    { WOWEDITVIEW_DEATH_PLANE, "Death Plane", "View Death Plane", WowEditGetDeathPlane, WowEditSetDeathPlane },
    { WOWEDITVIEW_TAXI_PATHS, "Taxi Paths", "Taxi paths", WowEditGetTaxiPaths, WowEditSetTaxiPaths },
    { WOWEDITVIEW_FRAME_STATS, "Frame Stats", "Frame rate, memory, terrain counts and the textures against the limit (WowEditStats.h)", WowEditGetFrameStats, WowEditSetFrameStats },
#ifdef WOWDECOMP_DEBUG_FEATURES
    { WOWEDITVIEW_PERF_DISPLAY, "Performance Display", "The 0.5.3 client's performance display (TogglePerformanceDisplay)", GetPerfDisplay, SetPerfDisplay },
#endif
    { WOWEDITVIEW_SEE_THROUGH_WMOS, "See-Through WMOs", "See into WMO interiors through their exterior walls: portal culling off (as the portalVis command) and the exterior shells hidden; picking and placement go through them too", GetSeeThroughMapObjs, SetSeeThroughMapObjs },
    { WOWEDITVIEW_PATHING, "Pathing", "View Pathing: the server's navigation data from the map's PM4 files, in place of the WMOs, doodads and terrain; their toggles switch their pathing", WowEditGetPathing, WowEditSetPathing },
    { WOWEDITVIEW_CAMERA_INFO, "Camera Position", "The camera's position, facing, ADT tile and chunk and PM4 cell (port addition; see WowEditCameraTools.h for the camera commands)", WowEditGetCameraInfo, WowEditSetCameraInfo },
};

const WowEditViewToggle* WowEditGetViewToggles(uint32_t* count) {
    *count = sizeof(s_toggles) / sizeof(s_toggles[0]);
    return s_toggles;
}

const WowEditViewToggle* WowEditFindViewToggle(int32_t view) {
    for (const WowEditViewToggle& toggle : s_toggles) {
        if (toggle.view == view) {
            return &toggle;
        }
    }

    return nullptr;
}

void WowEditViewTogglesInitialize() {
    s_gameEnables = static_cast<uint32_t>(CWorld::enables);
    // The editor starts without shadows; the Shadows toggle brings the dynamic ones, at the quality's level
    // (WowEditSetShadowQuality).
    s_shadowModeBeforeToggle = SHADOW_LOWEST;
    ApplyShadows(false, SHADOW_LOWEST);
    // The editor starts without the distance fog (and so without the WDL horizon), to see the terrain as it is;
    // Fog or Game View brings both back as the game draws them.
    SetFog(false);
    // The editor starts without the detail doodads (ground clutter), which hide the terrain being edited; the Detail
    // Doodads toggle or Game View brings them back.
    SetEnable<Enables::Enable_DetailDoodads>(false);
    WowEditResetBackgroundColor();
}

// ---- Game view
//
// The game client at the editor's graphics quality (WowEditRenderDistance.h, FrameXML GraphicsQualityLevels), with the
// world switches the game starts with and every world feature drawn. The editor's settings come back as they were
// when it ends.

// What the world draws in the game: the game's switches with every world feature on and the debug displays off.
static const uint32_t GAME_VIEW_ENABLES = Enables::Enable_Doodads | Enables::Enable_Chunks | Enables::Enable_Sky |
                                          Enables::Enable_Shadow | Enables::Enable_MapObjs | Enables::Enable_DetailDoodads |
                                          Enables::Enable_Water | Enables::Enable_Particulates | Enables::Enable_LowDetail;
static const uint32_t GAME_VIEW_DEBUG_ENABLES = Enables::Enable_Collision | Enables::Enable_DebugBSP | Enables::Enable_ZoneBounds |
                                                Enables::Enable_CollisionDebug | Enables::Enable_AABoxes |
                                                Enables::Enable_Wireframe | Enables::Enable_ShowNormals;

// The quality's cvars that apply without a restart or logout, and the horizon's at its default (the Video Options
// have none). Game view takes the quality's view distance (farclip) too, which the editor otherwise overrides with its
// own; it goes first, to the game's range: World::ValidateFarClip's (791.7 yards on the old world maps, 1583.3 on the
// others).
static const char* const s_qualityCvars[] = {
    "farclip",
    "horizonFarclipScale",
    "environmentDetail",
    "groundEffectDensity",
    "groundEffectDist",
    "particleDensity",
    "weatherDensity",
    "projectedTextures",
};

static const uint32_t NUM_QUALITY_CVARS = sizeof(s_qualityCvars) / sizeof(s_qualityCvars[0]);

// s_qualityCvars[index]'s value at the quality; nullptr: the cvar's default.
static const char* QualityCvarValue(const WowEditQualityLevel& level, uint32_t index, char* buffer, uint32_t size) {
    switch (index) {
        case 0:
            return level.farClip;
        case 2:
            return level.environmentDetail;
        case 3:
            return level.groundEffectDensity;
        case 4:
            SStrPrintf(buffer, size, "%f", level.groundEffectDist);
            return buffer;
        case 5:
            return level.particleDensity;
        case 6:
            return level.weatherDensity;
        case 7:
            return level.projectedTextures;
        default:
            return nullptr;
    }
}

// The editor's state while game view is on.
static struct {
    bool toggles[NUM_WOWEDITVIEWS];
    // As game view set them: one that differs when it ends was changed by a tool (Area List's Area IDs overlay).
    bool gameViewToggles[NUM_WOWEDITVIEWS];
    uint32_t enables;
    bool bakedShadows;
    EShadowMode shadowMode;
    EShadowMode shadowModeBeforeToggle;
    char cvars[NUM_QUALITY_CVARS][32];
} s_editorView;

// Toggles that game view leaves alone: the frame statistics are drawn over the world, not in it.
static bool KeepsInGameView(int32_t view) {
    return view == WOWEDITVIEW_FRAME_STATS || view == WOWEDITVIEW_PERF_DISPLAY;
}

static void EnterGameView() {
    for (const WowEditViewToggle& toggle : s_toggles) {
        s_editorView.toggles[toggle.view] = toggle.get();
    }

    s_editorView.enables = static_cast<uint32_t>(CWorld::enables);
    s_editorView.bakedShadows = GetEnable<Enables::Enable_Shadow>();
    s_editorView.shadowMode = CShadowCache::s_shadowMode;
    s_editorView.shadowModeBeforeToggle = s_shadowModeBeforeToggle;

    for (const WowEditViewToggle& toggle : s_toggles) {
        if (!KeepsInGameView(toggle.view)) {
            toggle.set(false);
        }
    }

    SetFog(true);
    SetSky(true);
    SetSun(true);
    SetSpecular(true);
    SetAnimations(true);
    const WowEditQualityLevel& level = WowEditGetQualityLevel(WowEditGetQuality());
    ApplyShadows(true, DeviceShadowMode(level.shadowQuality));
    CWorld::enables = (s_gameEnables | GAME_VIEW_ENABLES) & ~GAME_VIEW_DEBUG_ENABLES;
    // The game culls WMO groups through their portals, whatever the editor's PortalCulling setting (See-Through WMOs,
    // turned off above, put that back): WowEditRenderDistanceApply puts the setting back when game view ends.
    WorldEditSetPortalCulling(true);

    for (const WowEditViewToggle& toggle : s_toggles) {
        s_editorView.gameViewToggles[toggle.view] = toggle.get();
    }

    // Before the cvars: the far clip goes through World::ValidateFarClip, the game's once the world view is in game view.
    WowEditWorldSetGameView(true);

    for (uint32_t i = 0; i < NUM_QUALITY_CVARS; i++) {
        s_editorView.cvars[i][0] = '\0';
        CVar* cvar = CVar::Lookup(s_qualityCvars[i]);

        if (!cvar) {
            continue;
        }

        SStrCopy(s_editorView.cvars[i], cvar->m_stringValue.m_str ? cvar->m_stringValue.m_str : "", sizeof(s_editorView.cvars[i]));
        char buffer[32];

        if (const char* value = QualityCvarValue(level, i, buffer, sizeof(buffer))) {
            cvar->Set(value, true, false, false, true);
        } else {
            cvar->Default();
        }
    }
}

static void LeaveGameView() {
    WowEditWorldSetGameView(false);

    for (uint32_t i = 0; i < NUM_QUALITY_CVARS; i++) {
        CVar* cvar = CVar::Lookup(s_qualityCvars[i]);

        if (cvar && s_editorView.cvars[i][0]) {
            cvar->Set(s_editorView.cvars[i], true, false, false, true);
        }
    }

    for (const WowEditViewToggle& toggle : s_toggles) {
        if (!KeepsInGameView(toggle.view) && toggle.get() == s_editorView.gameViewToggles[toggle.view]) {
            toggle.set(s_editorView.toggles[toggle.view]);
        }
    }

    ApplyShadows(s_editorView.bakedShadows, s_editorView.shadowMode);
    s_shadowModeBeforeToggle = s_editorView.shadowModeBeforeToggle;
    CWorld::enables = s_editorView.enables;
    // The editor's distances over the cvars put back (its view distance, ground clutter, horizon, doodad distance and
    // terrain occlusion, portal culling), in case they changed meanwhile. See-Through WMOs, if put back on above, keeps
    // the culling off and the setting for when it ends.
    WowEditRenderDistanceApply();
}

void WowEditSetShadowQuality(int32_t quality) {
    const EShadowMode mode = DeviceShadowMode(quality);

    if (WowEditGetGameView()) {
        // For when game view ends.
        if (s_editorView.shadowMode != SHADOW_LOWEST) {
            s_editorView.shadowMode = mode;
        }
        s_editorView.shadowModeBeforeToggle = mode;
        return;
    }

    if (CShadowCache::s_shadowMode != SHADOW_LOWEST) {
        ApplyShadows(false, mode);
    }
    s_shadowModeBeforeToggle = mode;
}

void WowEditResetBackgroundColor() {
    WorldEditSetBackgroundColor(GetSky() ? nullptr : &EDITOR_BACKGROUND);
}

bool WowEditGetGameView() {
    return WowEditWorldGetGameView();
}

bool WowEditIsViewToggleLocked(int32_t view) {
    return WowEditGetGameView() && !KeepsInGameView(view);
}

void WowEditViewTogglesMapOpened(bool wmoOnly) {
    if (WowEditGetGameView()) {
        s_editorView.toggles[WOWEDITVIEW_SEE_THROUGH_WMOS] = wmoOnly;
        return;
    }

    SetSeeThroughMapObjs(wmoOnly);
}

void WowEditSetGameView(bool on) {
    if (on == WowEditGetGameView()) {
        return;
    }

    if (on) {
        EnterGameView();
    } else {
        LeaveGameView();
    }
}

bool WowEditGetAnimations() {
    return s_animations;
}

bool WowEditGetDoodadWireframe() {
    return s_doodadWireframe;
}

#endif
