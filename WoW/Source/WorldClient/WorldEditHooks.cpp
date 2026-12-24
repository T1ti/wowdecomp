#include "WoW/Source/WorldClient/WorldEditHooks.h"

#ifdef WOWDECOMP_TOOL_FEATURES

#include "Engine/Source/Storm/H/stpl.h"
#include "WoW/Source/WorldClient/CMapObj.h"
#include "WoW/Source/WorldClient/MapObjDef.h"
#include "WoW/Source/WorldClient/MapObjGroup.h"
#include "WoW/Source/WorldClient/World.h"
#include "WoW/Common/MapDefs.h"
#include "WoW/Source/WorldClient/WorldView.h"

// See WorldEditHooks.h. Everything here is a port addition.

static const WorldEditView* s_view;

WorldEditTerrainStats g_worldEditTerrainStats;

void WorldEditSetView(const WorldEditView* view) {
    s_view = view;
}

const WorldEditView* WorldEditGetView() {
    return s_view;
}

float WorldEditSortDivisor() {
    if (s_view && s_view->m_sortDistance > 0.0f) {
        return 64.0f / s_view->m_sortDistance;
    }

    return CBDIVISOR;
}

void WorldEditScaleFadeDistances(float scale) {
    for (uint32_t i = 0; i < 5; i++) {
        CWorldView::s_fadeSize[i] = CWorldScene::s_fadeSizeDefault[i];
        CWorldScene::s_fadeDist[i] = CWorldScene::s_fadeDistDefault[i] * scale; // capped in normal client : (i ? scale : 1.0f);
        CWorldScene::s_fadeDistMin[i] = CWorldScene::s_fadeDist[i] - CWorldScene::s_fadeRangeDefault[i];
        CWorldView::s_fadeDistSqr[i] = CWorldScene::s_fadeDist[i] * CWorldScene::s_fadeDist[i];
        CWorldScene::s_fadeDistMinSqr[i] = CWorldScene::s_fadeDistMin[i] * CWorldScene::s_fadeDistMin[i];
    }
}

// ---- Terrain pass

static WORLDEDITTERRAINPASS s_terrainPass;
static TSGrowableArray<CMapRenderChunk*> s_terrainChunks;

void WorldEditSetTerrainPass(WORLDEDITTERRAINPASS pass) {
    s_terrainPass = pass;
    WorldEditClearTerrainChunks();
}

WORLDEDITTERRAINPASS WorldEditGetTerrainPass() {
    return s_terrainPass;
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

// ---- Chunk creation

static WORLDEDITCHUNKCREATED s_chunkCreated;

void WorldEditSetChunkCreated(WORLDEDITCHUNKCREATED callback) {
    s_chunkCreated = callback;
}

void WorldEditChunkCreated(CMapChunk* chunk) {
    if (s_chunkCreated) {
        s_chunkCreated(chunk);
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

// ---- See-through WMOs: the world's portal culling switch (CWorld::NoPortalCulling), and on top of it the shells
// hidden, which only this toggle asks for (portalVis turns the culling off alone).

static bool s_seeThroughMapObjs;
// The culling switch as it was before See-Through WMOs turned it off (CWorld::NoPortalCulling), put back when it ends.
static bool s_noPortalCullingBeforeSeeThrough;

// On while the toggle is on and the culling still off: whatever turns the culling back on (portalVis) ends it too, so a
// later portalVis does not bring the shell hiding back (and the culling stays as portalVis left it).
static bool SeeThroughMapObjs() {
    if (s_seeThroughMapObjs && !CWorld::NoPortalCulling()) {
        s_seeThroughMapObjs = false;
    }

    return s_seeThroughMapObjs;
}

void WorldEditSetPortalCulling(bool on) {
    if (SeeThroughMapObjs()) {
        s_noPortalCullingBeforeSeeThrough = !on;
        return;
    }

    CWorld::SetNoPortalCulling(!on);
}

void WorldEditSetSeeThroughMapObjs(bool on) {
    if (on == SeeThroughMapObjs()) {
        return;
    }

    if (on) {
        s_noPortalCullingBeforeSeeThrough = CWorld::NoPortalCulling();
        s_seeThroughMapObjs = true;
        CWorld::SetNoPortalCulling(true);
    } else {
        s_seeThroughMapObjs = false;
        CWorld::SetNoPortalCulling(s_noPortalCullingBeforeSeeThrough);
    }
}

bool WorldEditGetSeeThroughMapObjs() {
    return SeeThroughMapObjs();
}

static const WORLDEDITLIQUIDCOLORS* s_liquidColors;
static uint32_t s_liquidColorsChanges;

void WorldEditSetLiquidColors(const WORLDEDITLIQUIDCOLORS* colors) {
    s_liquidColors = colors;
    s_liquidColorsChanges++;
}

const WORLDEDITLIQUIDCOLORS* WorldEditGetLiquidColors() {
    return s_liquidColors;
}

bool WorldEditLiquidColorsChanged(uint32_t& seen) {
    const bool changed = seen != s_liquidColorsChanges;
    seen = s_liquidColorsChanges;
    return changed;
}

static bool s_ignoreHoles;

void WorldEditSetIgnoreHoles(bool on) {
    s_ignoreHoles = on;
}

bool WorldEditIgnoresHoles() {
    return s_ignoreHoles;
}

static WORLDEDITHIDEDOODAD s_hideDoodad;

void WorldEditSetHideDoodad(WORLDEDITHIDEDOODAD hideDoodad) {
    s_hideDoodad = hideDoodad;
}

bool WorldEditHidesDoodad(const CMapDoodadDef* doodadDef) {
    return s_hideDoodad && s_hideDoodad(doodadDef);
}

static WORLDEDITHIDEMAPOBJGROUP s_hideMapObjGroup;

void WorldEditSetHideMapObjGroup(WORLDEDITHIDEMAPOBJGROUP hideMapObjGroup) {
    s_hideMapObjGroup = hideMapObjGroup;
}

static bool s_mapObjReflections = true;

void WorldEditSetMapObjReflections(bool on) {
    s_mapObjReflections = on;
}

uint32_t WorldEditGetMapObjShader(uint32_t shader) {
    // The first texture's alpha is how much it reflects, not how opaque it is.
    const bool reflects = shader == CMapObj::SHADER_TYPE::ENVIRONMENT || shader == CMapObj::SHADER_TYPE::ENVIRONMENT_METAL;
    return reflects && !s_mapObjReflections ? CMapObj::SHADER_TYPE::OPAQUE_EFFECT : shader;
}

static bool s_exteriorVertexColors = true;
static uint32_t s_exteriorVertexColorsChanges;

void WorldEditSetExteriorVertexColors(bool on) {
    s_exteriorVertexColors = on;
    s_exteriorVertexColorsChanges++;
}

bool WorldEditUsesVertexColors(const CMapObjGroup* group) {
    return s_exteriorVertexColors || !(group->flags & CMapObjGroup::MOGP_FLAGS::F_EXTERIOR_CLASSIFICATION_MASK)
        || !(group->parent->header->flags & SMOHeader::FLAGS::NO_VERTEX_ALPHA_FIX);
}

bool WorldEditExteriorVertexColorsChanged(uint32_t& seen) {
    const bool changed = seen != s_exteriorVertexColorsChanges;
    seen = s_exteriorVertexColorsChanges;
    return changed;
}

// Both bounds are the WMO's own (MOGI), in its space.
bool WorldEditHidesMapObjGroup(const CMapObjDef* mapObjDef, uint32_t groupNum) {
    if (s_hideMapObjGroup && s_hideMapObjGroup(mapObjDef, groupNum)) {
        return true;
    }

    const CMapObj* mapObj = mapObjDef->mapObj;

    if (!SeeThroughMapObjs() || !mapObj->isGroupLoaded) {
        return false;
    }

    const SMOGroupInfo& group = mapObj->groupInfo[groupNum];

    if ((group.flags & (CMapObjGroup::MOGP_FLAGS::F_EXTERIOR | CMapObjGroup::MOGP_FLAGS::F_ALWAYS_DRAW)) != CMapObjGroup::MOGP_FLAGS::F_EXTERIOR) {
        return false;
    }

    for (int32_t i = 0; i < mapObj->groupInfoCount; i++) {
        const SMOGroupInfo& other = mapObj->groupInfo[i];

        if (!(other.flags & (CMapObjGroup::MOGP_FLAGS::F_EXTERIOR | CMapObjGroup::MOGP_FLAGS::F_ALWAYS_DRAW)) && other.boundingBox.Intersects(group.boundingBox)) {
            return true;
        }
    }

    return false;
}

#endif
