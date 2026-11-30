#include "WoW/Source/WorldClient/WorldEditHooks.h"

#ifdef WOWDECOMP_TOOL_FEATURES

#include "Engine/Source/Storm/H/stpl.h"

// See WorldEditHooks.h. Everything here is a port addition.

static const WorldEditView* s_view;

void WorldEditSetView(const WorldEditView* view) {
    s_view = view;
}

const WorldEditView* WorldEditGetView() {
    return s_view;
}

// ---- Terrain pass

static WORLDEDITTERRAINPASS s_terrainPass;
static TSGrowableArray<CMapRenderChunk*> s_terrainChunks;

void WorldEditSetTerrainPass(WORLDEDITTERRAINPASS pass) {
    s_terrainPass = pass;
    WorldEditClearTerrainChunks();
}

void WorldEditClearTerrainChunks() {
    s_terrainChunks.SetCount(0);
}

void WorldEditCollectTerrainChunk(CMapRenderChunk* chunk) {
    if (s_terrainPass) {
        *s_terrainChunks.New() = chunk;
    }
}

void WorldEditRenderTerrainPass() {
    if (s_terrainPass) {
        s_terrainPass(s_terrainChunks.m_data, s_terrainChunks.m_count);
        WorldEditClearTerrainChunks();
    }
}

// ---- Background, lights and specular

static bool s_hasBackgroundColor;
static CImVector s_backgroundColor;
static WORLDEDITLIGHTS s_lights;
static bool s_terrainSpecular = true;

void WorldEditSetBackgroundColor(const CImVector* color) {
    s_hasBackgroundColor = color != nullptr;

    if (color) {
        s_backgroundColor = *color;
    }
}

void WorldEditGetBackgroundColor(CImVector& color) {
    if (s_hasBackgroundColor) {
        color = s_backgroundColor;
    }
}

void WorldEditSetLights(WORLDEDITLIGHTS lights) {
    s_lights = lights;
}

void WorldEditApplyLights(DayNight::DNInfo* info) {
    if (s_lights) {
        s_lights(info);
    }
}

void WorldEditSetTerrainSpecular(bool on) {
    s_terrainSpecular = on;
}

bool WorldEditUseTerrainSpecular(bool enableSpecularTerrain) {
    return enableSpecularTerrain && s_terrainSpecular;
}

#endif
