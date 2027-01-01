#ifndef WOWEDIT_SOURCE_WOWEDITTERRAIN_H
#define WOWEDIT_SOURCE_WOWEDITTERRAIN_H

// WowEdit: terrain overlays (port).
//
// The editor draws its terrain overlays the way the 8.1 editor shaders show: the terrain mesh again, after the
// terrain, with an editor pixel shader and alpha blending (WowEditShaders.h). The client offers the terrain mesh
// through the terrain pass hook (WoW/Source/WorldClient/WorldEditHooks.h): every render chunk drawn this frame, with
// its vertex and index buffers. Each enabled overlay is one more draw of each chunk, depth tested against the
// terrain (no depth write, a small depth bias so it wins against the terrain it repeats).
//
// The closest thing in the client is CMap::RenderFootprints, which also lays a blended layer on the ground with no
// depth write and a depth bias; it builds its own geometry rather than redrawing the terrain.

#include "WoW/Common/MapDefs.h"
#include <cstdint>

// Grid overlay: an 8.1 woweditgrid permutation (0..3), or -1 for none.
static const int32_t WOWEDITGRID_OFF = -1;
static const int32_t WOWEDITGRID_PERMUTATIONS = 4;

void WowEditTerrainSetGrid(int32_t permutation);
int32_t WowEditTerrainGetGrid();
void WowEditTerrainSetSlopes(bool show);
bool WowEditTerrainGetSlopes();
// Overlays: the 8.1 overlays shader (per-chunk and per-cell colors) showing 3.3.5 terrain data.
enum WOWEDITOVERLAY : int32_t {
    WOWEDITOVERLAY_OFF = 0,
    WOWEDITOVERLAY_AREAS = 1, // each chunk in a color of its area ID, and the area under the cursor named
    WOWEDITOVERLAY_IMPASSABLE = 2, // the impassable chunks (MCNK IMPASSABLE) in translucent red; the Impassable Terrain tool's
    NUM_WOWEDITOVERLAYS = 3,
};

void WowEditTerrainSetOverlay(int32_t overlay);
int32_t WowEditTerrainGetOverlay();
// The 8.1 terrain brush draws a dashed outer circle and a falloff circle at a fraction of that radius.
// Radius is in yards. The tool retains both settings when the preview is disabled.
// The mode and the strength are the Terrain window's choices, which the terrain edits read as they stroke
// (WowEditTerrainEdits.h).
enum WOWEDITBRUSHMODE : int32_t {
    WOWEDITBRUSHMODE_VERT = 0,
    WOWEDITBRUSHMODE_HILL_SOFT = 1,
    WOWEDITBRUSHMODE_HILL_MEDIUM = 2,
    WOWEDITBRUSHMODE_HILL_STRONG = 3,
    WOWEDITBRUSHMODE_PLATEAU = 4,
    WOWEDITBRUSHMODE_SMOOTH = 5,
    NUM_WOWEDITBRUSHMODES = 6,
};

struct WowEditBrushSettings {
    bool enabled;
    float radius;
    float innerFraction;
    int32_t mode;
    float strength; // 0 to 1
};

static const float WOWEDITBRUSH_MAX_RADIUS = MD_AREA_POLY_SIZE; // one map tile
void WowEditTerrainSetBrush(const WowEditBrushSettings& settings);
WowEditBrushSettings WowEditTerrainGetBrush();

// The Holes and Impassable Terrain tools (App/WowEditChunkEdits.h): the one up, if any, and each one's brush, on or
// off, and radius in yards, kept while it is down. The tool's brush draws as the terrain brush's outer circle, at the
// cursor's terrain point seen through holes; with the brush off, a circle fills the hole or chunk a click toggles.
// While Holes is up, its lines (WOWEDITSHADER_HOLE_GRID) are drawn, over the grid when the grid is on, unless turned
// off (WowEditTerrainSetHoleLines; on by default). Port (WoWEdit's tools are known by
// name only).
enum WOWEDITCHUNKTOOL : int32_t {
    WOWEDITCHUNKTOOL_NONE = 0,
    WOWEDITCHUNKTOOL_HOLES = 1,
    WOWEDITCHUNKTOOL_IMPASSABLE = 2,
    NUM_WOWEDITCHUNKTOOLS = 3,
};

static const float WOWEDITCHUNKBRUSH_MAX_RADIUS = 100.0f;
void WowEditTerrainSetChunkTool(int32_t tool);
int32_t WowEditTerrainGetChunkTool();
void WowEditTerrainSetChunkBrushRadius(int32_t tool, float radius);
float WowEditTerrainGetChunkBrushRadius(int32_t tool);
void WowEditTerrainSetChunkBrushOn(int32_t tool, bool on);
bool WowEditTerrainGetChunkBrushOn(int32_t tool);
void WowEditTerrainSetHoleLines(bool on);
bool WowEditTerrainGetHoleLines();

// Builds the shaders the enabled overlays need, so a failure shows in the console when the overlay is turned on;
// false when one is missing.
bool WowEditTerrainPrepare();

#endif
