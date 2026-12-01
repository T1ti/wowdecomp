#include "WowEdit/Source/App/WowEditViewToggles.h"

#ifdef WOWDECOMP_TOOL_FEATURES

#include "Engine/Source/Gx/CGxDevice/CGxDevice.h"
#ifdef WOWDECOMP_DEBUG_FEATURES
#include "Engine/Source/Scrn/Perf.h"
#endif
#include "Engine/Source/ShaderEffect/ShadowCache.h"
#include "Engine/Source/Tempest/CImVector.h"
#include "Engine/Source/Tempest/CMath.h"
#include "WoW/Source/WorldClient/DayNight__DNInfo.h"
#include "WoW/Source/WorldClient/Map.h"
#include "WoW/Source/WorldClient/MapChunk.h"
#include "WoW/Source/WorldClient/MapRenderChunk.h"
#include "WoW/Source/WorldClient/Types.h"
#include "WoW/Source/WorldClient/World.h"
#include "WoW/Source/WorldClient/WorldEditHooks.h"
#include "WowEdit/Source/App/WowEditOverlays.h"
#include "WowEdit/Source/App/WowEditStats.h"
#include "WowEdit/Source/WowEdit.h"
#include "WowEdit/Source/WowEditTerrain.h"

// See WowEditViewToggles.h.

// CWorld::enables as the game left it after start-up (cvars applied).
static uint32_t s_gameEnables;
static EShadowMode s_gameShadowMode;
static EShadowMode s_shadowModeBeforeToggle;
static bool s_fog;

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

    ApplyShadows(on, on ? s_shadowModeBeforeToggle : SHADOW_LOWEST);
}

// ---- Other switches

static bool GetFog() {
    return s_fog;
}

// The low detail terrain (the map's WDL, drawn past the far clip as the horizon) goes with the fog: it is drawn flat
// and white and the fog is what gives it its color, so without fog it would be a white band where the terrain ends.
static void SetFog(bool on) {
    s_fog = on;
    g_theGxDevicePtr->MasterEnableSet(GxMasterEnable_Fog, on ? Gx_Enable : Gx_Disable);

    if (on) {
        CWorld::enables |= s_gameEnables & Enables::Enable_LowDetail;
    } else {
        CWorld::enables &= ~Enables::Enable_LowDetail;
    }
}

static bool GetSky() {
    return DayNight::g_dnInfo.showSky != 0;
}

static void SetSky(bool on) {
    DayNight::g_dnInfo.showSky = on;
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

static void ApplyCheezyLight(DNLightInfo& light) {
    const float sinElevation = CMath::sin_(NOON_SUN_ELEVATION);
    light.dir.x = CMath::cos_(NOON_SUN_AZIMUTH) * sinElevation;
    light.dir.y = sinElevation * CMath::sin_(NOON_SUN_AZIMUTH);
    light.dir.z = CMath::cos_(NOON_SUN_ELEVATION);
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
    { WOWEDITVIEW_SHADOWS, "Shadows", "Show baked terrain shadows and dynamic shadows", GetShadows, SetShadows },
    { WOWEDITVIEW_FOG, "Fog", "Turn Distance Fog on/off", GetFog, SetFog },
    { WOWEDITVIEW_DOODADS, "Doodads", "Turn Doodads on/off", GetEnable<Enables::Enable_Doodads>, SetEnable<Enables::Enable_Doodads> },
    { WOWEDITVIEW_DETAIL_DOODADS, "Detail Doodads", "View Detail Doodads", GetEnable<Enables::Enable_DetailDoodads>, SetEnable<Enables::Enable_DetailDoodads> },
    { WOWEDITVIEW_WMOS, "WMOs", "Show / Hide WMO groups", GetEnable<Enables::Enable_MapObjs>, SetEnable<Enables::Enable_MapObjs> },
    { WOWEDITVIEW_WATER, "Water", "Turn on/off display of Water", GetEnable<Enables::Enable_Water>, SetEnable<Enables::Enable_Water> },
    { WOWEDITVIEW_SKY, "Sky", "View Sky", GetSky, SetSky },
    { WOWEDITVIEW_PARTICULATES, "Particulates", "Underwater particulates", GetEnable<Enables::Enable_Particulates>, SetEnable<Enables::Enable_Particulates> },
    { WOWEDITVIEW_WIREFRAME, "Wireframe", "Terrain cells and their diagonals over the textured ground (woweditgrid 1)", GetWireframe, SetWireframe },
    { WOWEDITVIEW_NORMALS, "Normals", "View Terrain Normals (3.3.5 draws WMO normals)", GetEnable<Enables::Enable_ShowNormals>, SetEnable<Enables::Enable_ShowNormals> },
#ifdef WOWDECOMP_DEBUG_FEATURES
    { WOWEDITVIEW_COLLISION, "Collision", "Show / Hide WMO Invisible Collision (the showCollision display)", GetEnable<Enables::Enable_Collision>, SetEnable<Enables::Enable_Collision> },
#endif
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
    s_gameShadowMode = CShadowCache::s_shadowMode;
    s_shadowModeBeforeToggle = s_gameShadowMode;
    // The editor starts without the distance fog (and so without the WDL horizon), to see the terrain as it is;
    // Fog or Game View brings both back as the game draws them.
    SetFog(false);
    // With the sky off, the editor clears to a light blue where the game clears to black (WoWEdit's background).
    static const CImVector background(0xB6, 0x7D, 0x69, 0xFF);
    WorldEditSetBackgroundColor(&background);
}

void WowEditMatchGameView() {
    s_shadowModeBeforeToggle = s_gameShadowMode;
    ApplyShadows((s_gameEnables & Enables::Enable_Shadow) != 0, s_gameShadowMode);
    CWorld::enables = s_gameEnables;
    SetFog(true);
    SetSky(true);
    SetGrid(false);
    SetWireframe(false);
    SetSlopes(false);
    SetAreas(false);
    SetMarkers(false);
    SetSun(true);
    SetSpecular(true);
    SetAnimations(true);
    SetDoodadWireframe(false);
    WowEditSetLayerCount(false);
    WowEditSetDeathPlane(false);
    WowEditSetTaxiPaths(false);
    WowEditBrushSettings brush = WowEditTerrainGetBrush();
    brush.enabled = false;
    WowEditTerrainSetBrush(brush);
}

bool WowEditGetAnimations() {
    return s_animations;
}

bool WowEditGetDoodadWireframe() {
    return s_doodadWireframe;
}

#endif
