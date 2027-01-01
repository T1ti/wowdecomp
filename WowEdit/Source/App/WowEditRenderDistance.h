#ifndef WOWEDIT_SOURCE_APP_WOWEDITRENDERDISTANCE_H
#define WOWEDIT_SOURCE_APP_WOWEDITRENDERDISTANCE_H

// WowEdit: render distances (port; see App/WowEditEngine.h).
//
// The client's draw distances are graphics cvars; the editor sets them from WowEdit.ini (WowEditSettings.h), the
// Render Distance bar and the Project Settings window of the application, saving them back at exit:
//   ViewDistance     farclip: the base far clip and horizontal draw budget, 183.3 to 6400 yards. Default 2400.
//                    Downward views can extend the projection to reach the ground at altitude. Streaming and
//                    terrain buffer sizing use the base distance. With whole terrain tiles, it is the WMOs' load
//                    range (CWorld::s_objectAreaOfInterest) and the far clip short of the tiles'.
//   DoodadDistance   the scale of the doodads' fade distances by size class, 0.5 to 8 (the game's environmentDetail
//                    goes from 0.5 to 1.5 and leaves the smallest class at 30 yards, the largest at 1250;
//                    WorldEditScaleFadeDistances scales them all). Default 3.
//   GroundClutter    groundEffectDist: the detail doodads (grass), in yards, 0 to 140. Default: the quality's (Ultra:
//                    140); picking a quality sets it.
//   HorizonDistance  horizonFarclipScale: how far the low detail terrain (WDL) reaches, times the view distance,
//                    3 to 6; drawn only with the fog on (WowEditViewToggles.h). Default 4, the game's.
//   TerrainTiles     with whole terrain tiles: how many ADT tiles out from the camera's the terrain loads and draws, 1
//                    to 15 (8: 17 by 17 tiles; CMap::PreUpdateAreas takes up to 1024). Default 8.
//   TextureLimit     1: the frame binds no more than 8000 textures (WOWEDIT_TEXTURE_LIMIT), under the about 8192 past which
//                    the Direct3D 9 driver draws them black. Each terrain render chunk binds a blend texture of its own
//                    (a pair of chunks shares one), the rest of the frame (doodads, WMOs, the terrain's own textures,
//                    sky, water) its own few hundred: the terrain gets what the rest of the last frame left
//                    (WorldEditView::m_terrainChunkBudget). With whole terrain tiles, the tiles nearest to the camera
//                    draw whole and the farther ones (with their water) are left out; without, the terrain stops at the
//                    limit. Default 1.
//   TerrainOcclusion 1: the client's terrain culling (Enables::Enable_Culling, the switch the showCull command
//                    flips): the terrain, water and objects a horizon of nearer terrain hides are skipped. Faster when
//                    looking along the ground, but it leaves holes that flicker while moving in hilly terrain at the
//                    editor's distances. Default 0.
//   PortalCulling    1: the client's WMO portal culling, as the game draws (WorldEditSetPortalCulling,
//                    WorldEditHooks.h); 0: every WMO group in view draws, as with the debug build's portalVis command,
//                    the exterior shells kept. See-Through WMOs turns it off while on and puts this back when it ends;
//                    game view turns it on. The portalVis command can still flip it at any time. Default 0.
//   Quality          the client's graphics quality (Video Options, FrameXML GraphicsQualityLevels), 1 Low to 5
//                    Ultra: its ground clutter density and radius, particle density, weather density, projected
//                    textures and the dynamic shadows' quality (the Shadows toggle's). The view and doodad distances
//                    stay the editor's, which go past the client's ranges, but the fog ends at the quality's view
//                    distance as in the game (WowEditWorldView.cpp); game view takes the quality's whole
//                    (WowEditViewToggles.h). The settings the client applies only after a restart or a logout
//                    (terrain and texture detail, anisotropic filtering, specular) are not part of it. Default 5.
//   WholeTiles       1: the terrain is whole ADT tiles around the camera's tile, each drawn whole or not at all,
//                    the far clip and the sort buckets reaching past the farthest corner (WorldEditHooks.h); 0: the
//                    game's square the view distance gives. Default 1.

#ifdef WOWDECOMP_TOOL_FEATURES

#include <cstdint>

enum WOWEDITDISTANCE : int32_t {
    WOWEDITDISTANCE_VIEW = 0,
    WOWEDITDISTANCE_DOODADS = 1,
    WOWEDITDISTANCE_GROUND_CLUTTER = 2,
    WOWEDITDISTANCE_HORIZON = 3,
    WOWEDITDISTANCE_TERRAIN_TILES = 4,
    NUM_WOWEDITDISTANCES = 5,
};

struct WowEditDistanceInfo {
    const char* key; // in WowEdit.ini
    const char* cvar; // nullptr: applied through the world hooks
    const char* label; // printf format of the value, for the Render Distance bar
    float min;
    float max;
    float defaultValue;
    float sliderScale; // slider steps per unit
};

const WowEditDistanceInfo& WowEditGetDistanceInfo(int32_t distance);
float WowEditGetDistance(int32_t distance);
// Clamps and applies the value to its cvar.
void WowEditSetDistance(int32_t distance, float value);

void WowEditSetWholeTiles(bool on);
bool WowEditGetWholeTiles();
void WowEditSetTerrainOcclusion(bool on);
bool WowEditGetTerrainOcclusion();
void WowEditSetPortalCulling(bool on);
bool WowEditGetPortalCulling();
// The textures a frame may bind (TextureLimit).
static const uint32_t WOWEDIT_TEXTURE_LIMIT = 8000;
void WowEditSetTextureLimit(bool on);
bool WowEditGetTextureLimit();

// The client's graphics quality levels (FrameXML GraphicsQualityLevels.lua), as the Video Options' sliders set
// their cvars.
enum WOWEDITQUALITY : int32_t {
    WOWEDITQUALITY_LOW = 1,
    WOWEDITQUALITY_FAIR = 2,
    WOWEDITQUALITY_GOOD = 3,
    WOWEDITQUALITY_HIGH = 4,
    WOWEDITQUALITY_ULTRA = 5,
};

struct WowEditQualityLevel {
    const char* name; // VIDEO_QUALITY_LABELn
    const char* farClip; // farclip (game view), and where the editor's fog ends
    const char* environmentDetail; // environmentDetail (game view only)
    const char* groundEffectDensity;
    float groundEffectDist;
    const char* particleDensity;
    const char* weatherDensity;
    const char* projectedTextures;
    int32_t shadowQuality; // extShadowQuality, before the device's limit
};

const WowEditQualityLevel& WowEditGetQualityLevel(int32_t quality);
int32_t WowEditGetQuality();
// Applies the quality's settings, its ground clutter radius among them (outside game view).
void WowEditSetQuality(int32_t quality);

// Before the first map: set the editor view distance limit and apply the distances from WowEdit.ini.
void WowEditRenderDistanceInitialize();
// After game view (WowEditViewToggles.h), which has the game's distances while on: the editor's back (the portal
// culling setting among them).
void WowEditRenderDistanceApply();
// At exit: into WowEdit.ini.
void WowEditRenderDistanceSave();

#endif

#endif
