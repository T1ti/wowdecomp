#include "WowEdit/Source/App/WowEditRenderDistance.h"

#ifdef WOWDECOMP_TOOL_FEATURES

#include <cstdio>
#include "Engine/Source/ConsoleBase/ConsoleVar.h"
#include "WoW/Source/WorldClient/Types.h"
#include "WoW/Source/WorldClient/World.h"
#include "WoW/Source/WorldClient/WorldEditHooks.h"
#include "WowEdit/Source/App/WowEditSettings.h"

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

static const char* const WHOLE_TILES_KEY = "WholeTiles";
static const char* const TERRAIN_OCCLUSION_KEY = "TerrainOcclusion";
static const char* const TEXTURE_LIMIT_KEY = "TextureLimit";

static float s_values[NUM_WOWEDITDISTANCES];
static bool s_wholeTiles = true;
static bool s_textureLimit = true;

const WowEditDistanceInfo& WowEditGetDistanceInfo(int32_t distance) {
    return s_distances[distance];
}

float WowEditGetDistance(int32_t distance) {
    return s_values[distance];
}

void WowEditSetDistance(int32_t distance, float value) {
    const WowEditDistanceInfo& info = s_distances[distance];
    value = value < info.min ? info.min : (value > info.max ? info.max : value);
    s_values[distance] = value;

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

void WowEditSetWholeTiles(bool on) {
    s_wholeTiles = on;
}

bool WowEditGetWholeTiles() {
    return s_wholeTiles;
}

void WowEditSetTerrainOcclusion(bool on) {
    if (on) {
        CWorld::enables |= Enables::Enable_Culling;
    } else {
        CWorld::enables &= ~Enables::Enable_Culling;
    }
}

bool WowEditGetTerrainOcclusion() {
    return (CWorld::enables & Enables::Enable_Culling) != 0;
}

void WowEditSetTextureLimit(bool on) {
    s_textureLimit = on;
}

bool WowEditGetTextureLimit() {
    return s_textureLimit;
}

void WowEditRenderDistanceInitialize() {
    s_wholeTiles = WowEditSettingsGetFloat(WHOLE_TILES_KEY, 1.0f) != 0.0f;
    WowEditSetTerrainOcclusion(WowEditSettingsGetFloat(TERRAIN_OCCLUSION_KEY, 0.0f) != 0.0f);
    s_textureLimit = WowEditSettingsGetFloat(TEXTURE_LIMIT_KEY, 1.0f) != 0.0f;

    for (int32_t i = 0; i < NUM_WOWEDITDISTANCES; i++) {
        WowEditSetDistance(i, WowEditSettingsGetFloat(s_distances[i].key, s_distances[i].defaultValue));
    }
}

void WowEditRenderDistanceSave() {
    WowEditSettingsSetFloat(WHOLE_TILES_KEY, s_wholeTiles ? 1.0f : 0.0f);
    WowEditSettingsSetFloat(TERRAIN_OCCLUSION_KEY, WowEditGetTerrainOcclusion() ? 1.0f : 0.0f);
    WowEditSettingsSetFloat(TEXTURE_LIMIT_KEY, s_textureLimit ? 1.0f : 0.0f);

    for (int32_t i = 0; i < NUM_WOWEDITDISTANCES; i++) {
        WowEditSettingsSetFloat(s_distances[i].key, s_values[i]);
    }
}

#endif
