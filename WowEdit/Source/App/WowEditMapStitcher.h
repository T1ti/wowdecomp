#ifndef WOWEDIT_SOURCE_APP_WOWEDITMAPSTITCHER_H
#define WOWEDIT_SOURCE_APP_WOWEDITMAPSTITCHER_H

// WowEdit: rendering the open map's minimap tiles, textures\Minimap\<map>\map<x>_<y>.blp (port).
//
// Blizzard's tool was Mapstitcher, by Tim Truesdale: it rendered a whole continent from above, terrain and buildings,
// and later the insides of the buildings too (The WoW Diary, John Staats). It was a tool of its own and nothing of it is
// in the client; here the editor's world view renders the tiles one after another. The insides
// (textures\Minimap\WMO\...) are not made.
//
// How the tiles look comes from comparing renders with Blizzard's (docs/Deployment.md has the figures):
//
// - Each is a map tile from straight above, north up, 256x256, DXT1 without mips. Black where there is nothing.
// - One gray light at every place, from where the game's sun is at noon. No fog or shadows. The terrain has its
//   highlights, but not on the maps of The Burning Crusade (MapRec::m_expansionID); the WMOs reflect nothing.
// - Terrain without a texture is white.
// - Models are at the first frame of their animations, so that a tile is the same whenever it is made.
// - The terrain has no holes.
// - Doodads with a bounding radius of 6.25 yards or more (3 pixels) are in, but not trees and bushes.
// - The groups of a WMO that players cannot reach (F_UNREACHABLE) are not in, nor are WMOs with an interior that
//   hang in the air (Dalaran, the necropolises). The light in the vertex colors of exterior groups is left out where the
//   client would use it as it is in the file (SMOHeader::NO_VERTEX_ALPHA_FIX).
// - The water has flat colors, without light or waves: Light.dbc's at noon, from the shallow to the deep one with the
//   depth in the ADT, rivers and oceans alike. It is the light at each place, but on the maps of The Burning Crusade
//   the map's default one. The
//   water of a WMO has its material's color (SMOMaterial::diffColor), at 75%.
//
// Tiles render with the map as the editor has it, with unsaved edits. MakePatch gives them their MD5 names
// (WoW/Tools/MakePatch).
//
// Console: renderMinimap [tile | project | map | x y].

#ifdef WOWDECOMP_TOOL_FEATURES

#include <cstdint>

static const uint32_t WOWEDIT_MINIMAP_TILE_SIZE = 256;

enum WOWEDITSTITCH {
    WOWEDITSTITCH_TILE,    // the one the camera is over
    WOWEDITSTITCH_PROJECT, // those with an ADT in the project
    WOWEDITSTITCH_MAP,
};

enum WOWEDITSTITCHFRAME {
    WOWEDITSTITCHFRAME_VIEW_TOO_SMALL,
    WOWEDITSTITCHFRAME_LOADING,
    WOWEDITSTITCHFRAME_COMPLETE, // drawn with everything loaded
};

// How many tiles that is, on the open map.
uint32_t WowEditMapStitcherCount(WOWEDITSTITCH which);
// The view shows the tiles as they render. False without a tile to render or a project.
bool WowEditMapStitcherStart(WOWEDITSTITCH which);
void WowEditMapStitcherStop();
bool WowEditMapStitcherIsRunning();

// From the world view: the tile to draw this frame (WowEditTilePath's key) in its top left corner, and then how that
// went.
bool WowEditMapStitcherGetTile(uint32_t& tile);
// Around the drawing of a tile.
void WowEditMapStitcherBeginTile();
void WowEditMapStitcherEndTile();
void WowEditMapStitcherFrame(WOWEDITSTITCHFRAME frame);
// The progress, and the result for a few seconds.
void WowEditMapStitcherDraw();

void WowEditMapStitcherInitialize();

#endif

#endif
