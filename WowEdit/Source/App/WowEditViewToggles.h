#ifndef WOWEDIT_SOURCE_APP_WOWEDITVIEWTOGGLES_H
#define WOWEDIT_SOURCE_APP_WOWEDITVIEWTOGGLES_H

// WowEdit: the view toggles (port; see App/WowEditEngine.h).
//
// After the bottom toolbar of Blizzard's WoWEdit (wowdev.wiki/WoWEdit, from screenshots of the internal editor):
// "Toggle view settings to match in game view", "Turn Grids on/off", "Turn Distance Fog on/off", "Turn Doodads
// on/off", "Show / Hide WMO groups", "Turn on/off display of Water", "View Sky", "Toggle Wireframe Mode", "Turn on/off
// terrain", "View impathable polygons based on angle", "View Detail Doodads", ... Each is a command (View menu) and
// a button of the application's View bar, made from the 3.3.5 world's own switches (CWorld::enables, the
// sky and fog states) and the WowEdit library's overlays. Toolbar buttons with no 3.3.5 counterpart (area share
// mappings, texture counts, vertex colors, point lights, baked shadows, sea level, death plane, pathing, ...) are
// left out until there is something to show.

#ifdef WOWDECOMP_TOOL_FEATURES

#include <cstdint>

enum WOWEDITVIEW : int32_t {
    WOWEDITVIEW_GRID,
    WOWEDITVIEW_AREAS,
    WOWEDITVIEW_SLOPES,
    WOWEDITVIEW_TERRAIN,
    WOWEDITVIEW_SHADOWS,
    WOWEDITVIEW_FOG,
    WOWEDITVIEW_DOODADS,
    WOWEDITVIEW_DETAIL_DOODADS,
    WOWEDITVIEW_WMOS,
    WOWEDITVIEW_WATER,
    WOWEDITVIEW_SKY,
    WOWEDITVIEW_PARTICULATES,
    WOWEDITVIEW_WIREFRAME,
    WOWEDITVIEW_NORMALS,
    WOWEDITVIEW_COLLISION, // WOWDECOMP_DEBUG_FEATURES only
    WOWEDITVIEW_MARKERS,
    WOWEDITVIEW_SUN,
    WOWEDITVIEW_DOODAD_WIREFRAME,
    WOWEDITVIEW_ANIMATIONS,
    WOWEDITVIEW_SPECULAR,
    WOWEDITVIEW_LAYER_COUNT,
    WOWEDITVIEW_DEATH_PLANE,
    WOWEDITVIEW_TAXI_PATHS,
    WOWEDITVIEW_FRAME_STATS,
    WOWEDITVIEW_PERF_DISPLAY, // WOWDECOMP_DEBUG_FEATURES only
    NUM_WOWEDITVIEWS,
};

struct WowEditViewToggle {
    int32_t view; // WOWEDITVIEW
    const char* label; // button text
    const char* tooltip; // the WoWEdit tooltip it stands for, or a description
    bool (*get)();
    void (*set)(bool on);
};

const WowEditViewToggle* WowEditGetViewToggles(uint32_t* count);
// nullptr for a toggle this build does not have.
const WowEditViewToggle* WowEditFindViewToggle(int32_t view);

// From the world start-up: remembers the game's view settings for "match in game view".
void WowEditViewTogglesInitialize();
// "Toggle view settings to match in game view": the game's switches back, every editor overlay off.
void WowEditMatchGameView();

// The switches the world view reads as it draws.
// Animations: the doodads' animations, particles and ribbons play (off: CM2Scene time stands still).
bool WowEditGetAnimations();
// Doodads Wireframe: the M2 scene drawn with polygon fill off.
bool WowEditGetDoodadWireframe();

#endif

#endif
