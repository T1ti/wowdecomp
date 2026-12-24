#ifndef WOW_SOURCE_WORLDCLIENT_WORLDEDITHOOKS_H
#define WOW_SOURCE_WORLDCLIENT_WORLDEDITHOOKS_H

#ifdef WOWDECOMP_TOOL_FEATURES

#include <cstdint>
#include "Engine/Source/Tempest/CAaBox.h"
#include "Engine/Source/Tempest/CImVector.h"
#include "Engine/Source/Tempest/CRect.h"
#include "Engine/Source/Tempest/CiRect.h"

// World renderer inputs and terrain geometry callback for WowEdit (port).
class CSimpleCamera;
class CMapChunk;
class CMapDoodadDef;
class CMapObj;
class CMapObjDef;
class CMapObjGroup;
class CMapRenderChunk;
namespace DayNight {
struct DNInfo;
}

// The camera and loading range used when preparing an editor view of the map.
struct WorldStreamingView {
    CSimpleCamera* m_camera;
    float m_farClip;
    float m_objectMinZ;
    float m_objectMaxZ;
};

// Persistent view inputs for shared map streaming and terrain consumers.
struct WorldEditView {
    CSimpleCamera* m_camera;
    float m_minFarClip;
    float m_maxFarClip;
    float m_horizonNearClip;
    float m_horizonFarClip;
    CRect m_terrainBounds;
    uint32_t m_terrainBufferCount;
    bool m_useTerrainOcclusion;
    // The client's occlusion volumes (CWorldScene::CreateOcclusionVolumes) do not hide what is behind them.
    bool m_ignoreOcclusionVolumes = false;
    bool m_allowPendingMapAssets;
    // Whole terrain tiles: the chunks World::PrepareAreaOfInterest loads and draws are this rect (chunk indices, as
    // CWorld::chunkRect), not the square the view distance gives.
    bool m_useTerrainTiles;
    CiRect m_terrainChunkRect;
    // How far along the view the 64 sort buckets reach, in yards; 0 for the game's (64 / CBDIVISOR, 2133 yards).
    // The world drops what lies beyond the last bucket.
    float m_sortDistance;
    // The most terrain render chunks drawn in a frame; 0 for no limit. Each render chunk (one chunk, or a pair) binds a
    // blend texture of its own, and the Direct3D 9 driver draws the textures past about 8192 in a frame black: the
    // editor gives the terrain what the rest of the last frame left of its limit. With whole terrain tiles,
    // CWorldScene::CullSortTable takes whole tiles nearest to the camera first while they fit; CullChunks stops at the
    // limit whatever is left, in the sort buckets' order.
    uint32_t m_terrainChunkBudget;
    // Game view: the world draws as the game client does. The hooks that change what it draws step aside (the far
    // clip's range, the horizon's projection, the terrain occlusion, the terrain bounds); the editor sets the other
    // inputs to the game's (no whole tiles, the game's sort buckets, no chunk budget).
    bool m_gameView;

    // The editor's view inputs that the game does not have apply.
    bool OverridesGame() const {
        return !m_gameView;
    }

    bool IncludesTerrain(const CAaBox& chunk) const {
        return chunk.t.x >= m_terrainBounds.minX && chunk.b.x <= m_terrainBounds.maxX &&
               chunk.t.y >= m_terrainBounds.minY && chunk.b.y <= m_terrainBounds.maxY;
    }
};

// The editor updates this data before loading or drawing a map and keeps it alive until shutdown.
void WorldEditSetView(const WorldEditView* view);
const WorldEditView* WorldEditGetView();

// From CWorldScene's sorting (WorldScene.cpp, in place of CBDIVISOR): buckets per yard along the view.
float WorldEditSortDivisor();

// The doodads' fade distances (CWorldScene::s_fadeDist and the rest): the game's defaults times the scale, for every
// size class. CWorldScene::ScaleFadeDist scales only the middle three, within environmentDetail's 0.5 to 1.5: past
// that the largest class (1250 yards) would fade before the smaller ones, and the smallest (under a yard across) stays
// at 30 yards, out of sight from the editor's raised camera.
void WorldEditScaleFadeDistances(float scale);

// After the terrain draws, the callback can redraw its chunks with the same view and projection.
typedef void (*WORLDEDITTERRAINPASS)(CMapRenderChunk* const* chunks, uint32_t count);
void WorldEditSetTerrainPass(WORLDEDITTERRAINPASS pass);
WORLDEDITTERRAINPASS WorldEditGetTerrainPass();
// Start of terrain rendering, or before releasing the current map.
void WorldEditClearTerrainChunks();
// From the terrain passes: records a chunk drawn this frame (only while a terrain pass is attached).
void WorldEditCollectTerrainChunk(CMapRenderChunk* chunk);
// From CWorldScene::RenderChunks after the terrain passes, including frames with no visible chunks.
void WorldEditRenderTerrainPass();
// After CMapArea::PrepareChunk created a chunk from its area's ADT data, before it is batched or drawn: the editor
// puts its unsaved terrain edits back into a tile read again from its file. nullptr: none.
typedef void (*WORLDEDITCHUNKCREATED)(CMapChunk* chunk);
void WorldEditSetChunkCreated(WORLDEDITCHUNKCREATED callback);
// From CMapArea::PrepareChunk.
void WorldEditChunkCreated(CMapChunk* chunk);

// The color CWorldScene::Render clears the frame to where the game clears it to transparent black (no sky drawn, no
// fog override, not under liquid). nullptr: the game's black.
void WorldEditSetBackgroundColor(const CImVector* color);
// From CWorldScene::Render: replaces the game's clear color when the editor set one.
void WorldEditGetBackgroundColor(CImVector& color);

// Replaces the day/night light colors and direction after DayNight::UpdateLighting computed them, before
// DayNight::Update hands them to the map light and the objects. nullptr: the game's lights.
typedef void (*WORLDEDITLIGHTS)(DayNight::DNInfo* info);
void WorldEditSetLights(WORLDEDITLIGHTS lights);
// From DayNight::Update.
void WorldEditApplyLights(DayNight::DNInfo* info);

// Off: the terrain draws without its specular highlights (the shaders without them), whatever CMap::enableSpecular
// says. The textures stay as the map loaded them (with their _s.blp specular alpha when the game had specular on).
void WorldEditSetTerrainSpecular(bool on);
// From the terrain render: CMap::enableSpecularTerrain unless the editor turned specular off.
bool WorldEditUseTerrainSpecular(bool enableSpecularTerrain);

// See-through WMOs: the editor sees into buildings and dungeons from outside them. It builds on the world's portal
// culling switch, CWorld::NoPortalCulling (World.h), which the debug build's portalVis command toggles alone: turning
// See-Through WMOs on turns the culling off and, on top of that, leaves out the exterior shells around interior groups
// (WorldEditHidesMapObjGroup). A WMO's interior groups face inward (a room's walls, floor and ceiling face into the
// room) and its exterior groups are the shell around them, facing out; without the shell, the near walls of a room seen
// from outside are back faces and drop out, and the room shows as in a doll's house. portalVis never hides the
// shells, in the editor either. Turning See-Through WMOs off puts the culling back as it was before it was turned on
// (the editor's PortalCulling setting, or what portalVis left), not always on; turning the culling back on with portalVis
// meanwhile ends See-Through WMOs and leaves the culling on. The editor's picking (WowEdit/Source/App/WowEditPick.h)
// follows See-Through WMOs.
void WorldEditSetSeeThroughMapObjs(bool on);
bool WorldEditGetSeeThroughMapObjs();
// The editor's portal culling setting (WowEditRenderDistance.h): on, the world culls WMO groups through their portals
// as the game does. While See-Through WMOs is on, the culling stays off and the setting is what See-Through WMOs puts
// back when it ends.
void WorldEditSetPortalCulling(bool on);
// The groups See-Through WMOs leaves out: an exterior group (not always drawn) whose bounds meet those of an interior
// group of the same WMO.
bool WorldEditHidesMapObjGroup(const CMapObjDef* mapObjDef, uint32_t groupNum);

// The colors of the water's vertices, for the map stitcher (WowEditMapStitcher.h; Liquid::SetPlainWater draws them
// alone). The liquids already drawn are filled again when this changes. nullptr: the client's, white or for WMO interiors
// the WMO's.
struct WORLDEDITLIQUIDCOLORS {
    // The map's liquids, from a vertex's place and its depth in the ADT. LiquidType.dbc ID.
    CImVector (*chunk)(const C3Vector& position, int32_t liquidType, uint8_t depth);
    // The WMOs', from the group's liquid material (SMOMaterial::diffColor).
    CImVector (*mapObj)(const CImVector& materialColor);
};
void WorldEditSetLiquidColors(const WORLDEDITLIQUIDCOLORS* colors);
// From the liquids' geometry (LiquidGeomFactories.cpp, CChunkLiquid::BuildVertices).
const WORLDEDITLIQUIDCOLORS* WorldEditGetLiquidColors();
// Whether they were set since the last call with this counter, which starts at 0.
bool WorldEditLiquidColorsChanged(uint32_t& seen);

// The terrain without its holes, for the map stitcher (WowEditMapStitcher.h). Chunks that have their indices already
// keep them until they are filled again.
void WorldEditSetIgnoreHoles(bool on);
// From CMapChunk::CreateIndices.
bool WorldEditIgnoresHoles();

// Leaves doodads out of the scene, for the map stitcher (WowEditMapStitcher.h). nullptr: all of them draw.
typedef bool (*WORLDEDITHIDEDOODAD)(const CMapDoodadDef* doodadDef);
void WorldEditSetHideDoodad(WORLDEDITHIDEDOODAD hideDoodad);
// From CWorldScene::AddDoodadDefModelToModelScene.
bool WorldEditHidesDoodad(const CMapDoodadDef* doodadDef);

// Leaves WMO groups out, with their water and doodads, for the map stitcher (WorldEditHidesMapObjGroup). nullptr: only
// See-Through WMOs does.
typedef bool (*WORLDEDITHIDEMAPOBJGROUP)(const CMapObjDef* mapObjDef, uint32_t groupNum);
void WorldEditSetHideMapObjGroup(WORLDEDITHIDEMAPOBJGROUP hideMapObjGroup);

// The WMOs without what they reflect (SMOMaterial::MAPID_ENV), for the map stitcher.
void WorldEditSetMapObjReflections(bool on);
// From the WMOs' render: the shader to draw a material with. CMapObj::SHADER_TYPE.
uint32_t WorldEditGetMapObjShader(uint32_t shader);

// The exterior groups of the WMOs with SMOHeader::NO_VERTEX_ALPHA_FIX without the light in their vertex colors (MOCV),
// for the map stitcher.
void WorldEditSetExteriorVertexColors(bool on);
// From CMapObjGroup::SetVertexVB.
bool WorldEditUsesVertexColors(const CMapObjGroup* group);
// Whether that was set since the last call with this counter, which starts at 0.
bool WorldEditExteriorVertexColorsChanged(uint32_t& seen);

// The terrain's counts of the last frame against the limit, for the editor's frame stats; cleared by the editor.
struct WorldEditTerrainStats {
    // Render chunks drawn.
    uint32_t renderChunksDrawn;
    // Chunks in view left out: in the tiles past the limit, and at the limit itself.
    uint32_t chunksInTilesLeftOut;
    uint32_t chunksAtLimit;
};

extern WorldEditTerrainStats g_worldEditTerrainStats;

#endif

#endif
