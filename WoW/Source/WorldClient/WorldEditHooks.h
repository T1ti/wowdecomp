#ifndef WOW_SOURCE_WORLDCLIENT_WORLDEDITHOOKS_H
#define WOW_SOURCE_WORLDCLIENT_WORLDEDITHOOKS_H

#ifdef WOWDECOMP_TOOL_FEATURES

#include <cstdint>
#include "Engine/Source/Tempest/CAaBox.h"
#include "Engine/Source/Tempest/CImVector.h"
#include "Engine/Source/Tempest/CRect.h"

// World renderer inputs and terrain geometry callback for WowEdit (port).
class CSimpleCamera;
class CMapRenderChunk;
namespace DayNight {
struct DNInfo;
}

// The camera and loading range used when preparing an editor view of the map.
struct WorldStreamingView {
    CSimpleCamera* m_camera;
    float m_farClip;
    float m_objectMinZ;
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
    bool m_allowPendingMapAssets;

    bool IncludesTerrain(const CAaBox& chunk) const {
        return chunk.t.x >= m_terrainBounds.minX && chunk.b.x <= m_terrainBounds.maxX &&
               chunk.t.y >= m_terrainBounds.minY && chunk.b.y <= m_terrainBounds.maxY;
    }
};

// The editor updates this data before loading or drawing a map and keeps it alive until shutdown.
void WorldEditSetView(const WorldEditView* view);
const WorldEditView* WorldEditGetView();

// After the terrain draws, the callback can redraw its chunks with the same view and projection.
typedef void (*WORLDEDITTERRAINPASS)(CMapRenderChunk* const* chunks, uint32_t count);
void WorldEditSetTerrainPass(WORLDEDITTERRAINPASS pass);
// Start of terrain rendering, or before releasing the current map.
void WorldEditClearTerrainChunks();
// From the terrain passes: records a chunk drawn this frame (only while a terrain pass is attached).
void WorldEditCollectTerrainChunk(CMapRenderChunk* chunk);
// From CWorldScene::RenderChunks after the terrain passes, including frames with no visible chunks.
void WorldEditRenderTerrainPass();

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

#endif

#endif
