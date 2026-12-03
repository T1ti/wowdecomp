#include "WowEdit/Source/App/WowEditRenderDistance.h"

#ifdef WOWDECOMP_TOOL_FEATURES

#include <cstdio>
#include "Engine/Source/ConsoleBase/ConsoleVar.h"
#include "WoW/Source/WorldClient/Types.h"
#include "WoW/Source/WorldClient/World.h"
#include "WoW/Source/WorldClient/WorldEditHooks.h"
#include "WowEdit/Source/App/WowEditSettings.h"
#include "WowEdit/Source/App/WowEditViewToggles.h"
#include "WowEdit/Source/App/WowEditWorldView.h"

// See WowEditRenderDistance.h.

static const WowEditDistanceInfo s_distances[NUM_WOWEDITDISTANCES] = {
    { "ViewDistance", "farclip", "View distance: %.0f yards", 550.0f / 3.0f, 6400.0f, 2400.0f, 1.0f },
    // WorldEditScaleFadeDistances: past environmentDetail's 0.5 to 1.5.
    { "DoodadDistance", nullptr, "Doodad distance: %.2fx", 0.5f, 8.0f, 3.0f, 100.0f },
    // CWorldParam::GroundEffectDistCallback: 0 to 140 yards.
    { "GroundClutter", "groundEffectDist", "Ground clutter: %.0f yards", 0.0f, 140.0f, 70.0f, 1.0f },
    // CWorldParam::HorizonFarClipScaleCallback: 3 to 6.
    { "HorizonDistance", "horizonFarclipScale", "Horizon (with fog): %.1fx the view distance", 3.0f, 6.0f, 4.0f, 10.0f },
    // CMap::PreUpdateAreas sorts at most 1024 tiles: 15 out is 31 by 31, 961.
    { "TerrainTiles", nullptr, "Terrain: %.0f tiles out", 1.0f, 15.0f, 8.0f, 1.0f },
};

// FrameXML's GraphicsQualityLevels[1] to [5].
static const WowEditQualityLevel s_qualityLevels[] = {
    { "Low", "177", "0.5", "16", 70.0f, "0.1", "0", "0", 0 },
    { "Fair", "507", "0.75", "24", 80.0f, "0.4", "0", "0", 0 },
    { "Good", "727", "1.0", "48", 120.0f, "0.6", "2", "1", 1 },
    { "High", "1057", "1.25", "56", 130.0f, "0.8", "3", "1", 4 },
    { "Ultra", "1277", "1.5", "64", 140.0f, "1.0", "3", "1", 5 },
};

static const char* const QUALITY_KEY = "Quality";
static int32_t s_quality = WOWEDITQUALITY_ULTRA;

static const char* const WHOLE_TILES_KEY = "WholeTiles";
static const char* const TERRAIN_OCCLUSION_KEY = "TerrainOcclusion";
static const char* const TEXTURE_LIMIT_KEY = "TextureLimit";
static const char* const PORTAL_CULLING_KEY = "PortalCulling";

static float s_values[NUM_WOWEDITDISTANCES];
static bool s_wholeTiles = true;
static bool s_textureLimit = true;
static bool s_terrainOcclusion;
static bool s_portalCulling;

const WowEditDistanceInfo& WowEditGetDistanceInfo(int32_t distance) {
    return s_distances[distance];
}

float WowEditGetDistance(int32_t distance) {
    return s_values[distance];
}

// To the world: the doodads' fade distances, or the distance's cvar.
static void ApplyDistance(int32_t distance) {
    const WowEditDistanceInfo& info = s_distances[distance];
    const float value = s_values[distance];

    if (distance == WOWEDITDISTANCE_DOODADS) {
        WorldEditScaleFadeDistances(value);
        return;
    }

    if (!info.cvar) {
        return;
    }

    CVar* cvar = CVar::Lookup(info.cvar);

    if (!cvar) {
        return;
    }

    char text[32];

    snprintf(text, sizeof(text), "%f", value);

    cvar->Set(text, true, false, false, true);
}

static void ApplyTerrainOcclusion() {
    if (s_terrainOcclusion) {
        CWorld::enables |= Enables::Enable_Culling;
    } else {
        CWorld::enables &= ~Enables::Enable_Culling;
    }
}

// Through the hooks: while See-Through WMOs is on, it becomes the state See-Through WMOs puts back when it ends.
static void ApplyPortalCulling() {
    WorldEditSetPortalCulling(s_portalCulling);
}

// Game view keeps the values for when it ends: the world has the game's meanwhile.
void WowEditSetDistance(int32_t distance, float value) {
    const WowEditDistanceInfo& info = s_distances[distance];
    value = value < info.min ? info.min : (value > info.max ? info.max : value);
    s_values[distance] = value;

    if (!WowEditWorldGetGameView()) {
        ApplyDistance(distance);
    }
}

void WowEditSetWholeTiles(bool on) {
    s_wholeTiles = on;
}

bool WowEditGetWholeTiles() {
    return s_wholeTiles;
}

void WowEditSetTerrainOcclusion(bool on) {
    s_terrainOcclusion = on;

    if (!WowEditWorldGetGameView()) {
        ApplyTerrainOcclusion();
    }
}

bool WowEditGetTerrainOcclusion() {
    return s_terrainOcclusion;
}

void WowEditSetPortalCulling(bool on) {
    s_portalCulling = on;

    if (!WowEditWorldGetGameView()) {
        ApplyPortalCulling();
    }
}

bool WowEditGetPortalCulling() {
    return s_portalCulling;
}

void WowEditSetTextureLimit(bool on) {
    s_textureLimit = on;
}

bool WowEditGetTextureLimit() {
    return s_textureLimit;
}

const WowEditQualityLevel& WowEditGetQualityLevel(int32_t quality) {
    quality = quality < WOWEDITQUALITY_LOW ? WOWEDITQUALITY_LOW : (quality > WOWEDITQUALITY_ULTRA ? WOWEDITQUALITY_ULTRA : quality);
    return s_qualityLevels[quality - WOWEDITQUALITY_LOW];
}

int32_t WowEditGetQuality() {
    return s_quality;
}

static void SetCVar(const char* name, const char* value) {
    if (CVar* cvar = CVar::Lookup(name)) {
        cvar->Set(value, true, false, false, true);
    }
}

// The quality's cvars the editor shares with the game, and the Shadows toggle's quality.
static void ApplyQuality() {
    const WowEditQualityLevel& level = WowEditGetQualityLevel(s_quality);
    SetCVar("groundEffectDensity", level.groundEffectDensity);
    SetCVar("particleDensity", level.particleDensity);
    SetCVar("weatherDensity", level.weatherDensity);
    SetCVar("projectedTextures", level.projectedTextures);
    WowEditSetShadowQuality(level.shadowQuality);
}

void WowEditSetQuality(int32_t quality) {
    s_quality = quality < WOWEDITQUALITY_LOW ? WOWEDITQUALITY_LOW : (quality > WOWEDITQUALITY_ULTRA ? WOWEDITQUALITY_ULTRA : quality);

    if (WowEditWorldGetGameView()) {
        return;
    }

    ApplyQuality();
    WowEditSetDistance(WOWEDITDISTANCE_GROUND_CLUTTER, WowEditGetQualityLevel(s_quality).groundEffectDist);
}

void WowEditRenderDistanceInitialize() {
    s_wholeTiles = WowEditSettingsGetFloat(WHOLE_TILES_KEY, 1.0f) != 0.0f;
    WowEditSetTerrainOcclusion(WowEditSettingsGetFloat(TERRAIN_OCCLUSION_KEY, 0.0f) != 0.0f);
    WowEditSetPortalCulling(WowEditSettingsGetFloat(PORTAL_CULLING_KEY, 0.0f) != 0.0f);
    s_textureLimit = WowEditSettingsGetFloat(TEXTURE_LIMIT_KEY, 1.0f) != 0.0f;

    s_quality = static_cast<int32_t>(WowEditSettingsGetFloat(QUALITY_KEY, static_cast<float>(WOWEDITQUALITY_ULTRA)) + 0.5f);
    s_quality = s_quality < WOWEDITQUALITY_LOW ? WOWEDITQUALITY_LOW : (s_quality > WOWEDITQUALITY_ULTRA ? WOWEDITQUALITY_ULTRA : s_quality);
    ApplyQuality();

    for (int32_t i = 0; i < NUM_WOWEDITDISTANCES; i++) {
        // The ground clutter's radius is the quality's unless WowEdit.ini has one.
        const float defaultValue = i == WOWEDITDISTANCE_GROUND_CLUTTER ? WowEditGetQualityLevel(s_quality).groundEffectDist : s_distances[i].defaultValue;
        WowEditSetDistance(i, WowEditSettingsGetFloat(s_distances[i].key, defaultValue));
    }
}

void WowEditRenderDistanceApply() {
    ApplyQuality();
    ApplyTerrainOcclusion();
    ApplyPortalCulling();

    for (int32_t i = 0; i < NUM_WOWEDITDISTANCES; i++) {
        ApplyDistance(i);
    }
}

void WowEditRenderDistanceSave() {
    WowEditSettingsSetFloat(WHOLE_TILES_KEY, s_wholeTiles ? 1.0f : 0.0f);
    WowEditSettingsSetFloat(TERRAIN_OCCLUSION_KEY, WowEditGetTerrainOcclusion() ? 1.0f : 0.0f);
    WowEditSettingsSetFloat(PORTAL_CULLING_KEY, s_portalCulling ? 1.0f : 0.0f);
    WowEditSettingsSetFloat(TEXTURE_LIMIT_KEY, s_textureLimit ? 1.0f : 0.0f);
    WowEditSettingsSetFloat(QUALITY_KEY, static_cast<float>(s_quality));

    for (int32_t i = 0; i < NUM_WOWEDITDISTANCES; i++) {
        WowEditSettingsSetFloat(s_distances[i].key, s_values[i]);
    }
}

#endif
