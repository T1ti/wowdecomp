#ifndef WOWEDIT_SOURCE_APP_WOWEDITWORLDVIEW_H
#define WOWEDIT_SOURCE_APP_WOWEDITWORLDVIEW_H

// WowEdit: the world view (port; see App/WowEditEngine.h).
//
// The editor draws the world itself, with no player logged in and no game interface (CGWorldFrame). It is a
// screen layer of its own (ScrnLayerCreate, under the console) that each frame updates the world around a free camera
// and draws it, the world part of CGWorldFrame::OnWorldUpdate / OnWorldRender: CWorld::Update, the day and night
// state, CWorld::Render, the model passes, detail doodads, liquids, weather, glares, and the editor overlays and the
// Gxu debug-draw queue on top.
//
// The screen layer owns the camera and supplies the shared world routines with the view inputs for the map.
// Brush picking uses the camera-relative projection during the terrain pass. WowEditWorldView.cpp lists what the
// game's world frame does each frame and what this frame does instead (the host contract).
//
// The input routing (WowEditInput.h), the camera's controls (WowEditCamera.h), picking (WowEditPick.h) and selection
// (WowEditSelection.h) are modules of their own.

#ifdef WOWDECOMP_TOOL_FEATURES

#include <cstdint>

class C3Vector;
class CMapChunk;
class CWowEditAreaEdits;
class CWowEditChunkEdits;
class CWowEditTerrainEdits;

// The session owns the camera and the screen layer, and sets up the input layer.
void WowEditWorldInitialize(CWowEditAreaEdits& areaEdits, CWowEditTerrainEdits& terrainEdits, CWowEditChunkEdits& chunkEdits);
void WowEditWorldShutdown();

// Opens a map (Map.dbc ID); position nullptr picks a default (Northshire on map 0, the middle of the map's terrain on
// the others, the camera dropped onto the ground once it has loaded). False if its map data is unavailable.
bool WowEditWorldLoadMap(int32_t mapId, const C3Vector* position);
void WowEditWorldReloadAssets();
void WowEditWorldReloadAsset(const char* path, bool& reopenMap, bool& refreshPlacement);
void WowEditWorldFinishAssetReload(bool reopenMap, bool refreshPlacement);
int32_t WowEditWorldGetAreaId(const CMapChunk& chunk);
int32_t WowEditWorldGetMapId(); // -1 before the first map
void WowEditWorldGetCameraPosition(float* position);
// The map tile under the camera (WowEditTilePath's key).
uint32_t WowEditWorldGetCameraTile();
// Puts the camera a few yards back from a point of the open map, looking down at it along the camera's heading (the
// Spawn Tool's Snap Camera).
void WowEditWorldLookAt(const C3Vector& target);
// Moves the camera (WowEditCameraTools.h); with aboveGround 0 or more, it is then dropped onto the ground under it,
// once loaded, and lifted that many yards.
void WowEditWorldGoTo(const C3Vector& position, float aboveGround);
// From a terrain draw pass, while the world's view and projection are active. Through holes: the terrain as if it had
// none (WowEditPickTerrainThroughHoles).
bool WowEditWorldPickTerrain(C3Vector& position, bool throughHoles = false);

// Game view (WowEditViewToggles.h): the world drawn with the game camera's clip range and without the editor's view
// inputs and overlays.
void WowEditWorldSetGameView(bool on);
bool WowEditWorldGetGameView();

// Time of day for the lighting, in minutes since midnight (the game takes it from the server).
void WowEditWorldSetTimeOfDay(int32_t minutes);
int32_t WowEditWorldGetTimeOfDay();

// Movement keys: QWERTY (W A S D, E up, Q down) or AZERTY (Z Q S D, E up, A down); the arrow keys work in both.
void WowEditWorldSetAzerty(bool azerty);
bool WowEditWorldGetAzerty();

#endif

#endif
