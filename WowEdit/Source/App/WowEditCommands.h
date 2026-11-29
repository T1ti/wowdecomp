#ifndef WOWEDIT_SOURCE_APP_WOWEDITCOMMANDS_H
#define WOWEDIT_SOURCE_APP_WOWEDITCOMMANDS_H

// Editor commands (port), run by the commander (WowEditCommander.h). The MFC application gives each command a
// resource id (ID_WOWEDIT_FIRST plus the command, Tools/WowEditApp/resource.h) for its menus, accelerators and control
// bars; commands that only touch the application's own windows (open, save, exit, about, showing a control bar) are
// the application's, not these. No engine types: the application includes this header.
#ifdef WOWDECOMP_TOOL_FEATURES

#include <cstdint>

enum WOWEDITCMD : int32_t {
    WOWEDITCMD_NONE = 0,
    // Edit (the commander's own)
    WOWEDITCMD_UNDO,
    WOWEDITCMD_REDO,
    // View (CWowEditViewModule): WoWEdit's view toggles (WowEditViewToggles.h) and the time of day
    WOWEDITCMD_VIEW_GAME,
    WOWEDITCMD_VIEW_GRID,
    WOWEDITCMD_VIEW_AREAS,
    WOWEDITCMD_VIEW_SLOPES,
    WOWEDITCMD_VIEW_TERRAIN,
    WOWEDITCMD_VIEW_SHADOWS,
    WOWEDITCMD_VIEW_FOG,
    WOWEDITCMD_VIEW_DOODADS,
    WOWEDITCMD_VIEW_DETAIL_DOODADS,
    WOWEDITCMD_VIEW_WMOS,
    WOWEDITCMD_VIEW_WATER,
    WOWEDITCMD_VIEW_SKY,
    WOWEDITCMD_VIEW_PARTICULATES,
    WOWEDITCMD_VIEW_WIREFRAME,
    WOWEDITCMD_VIEW_NORMALS,
    WOWEDITCMD_VIEW_COLLISION,
    WOWEDITCMD_VIEW_MARKERS,
    WOWEDITCMD_TIME_DAWN,
    WOWEDITCMD_TIME_NOON,
    WOWEDITCMD_TIME_DUSK,
    WOWEDITCMD_TIME_MIDNIGHT,
    WOWEDITCMD_VIEW_AZERTY, // the camera's movement keys (WowEditWorldView.h)
    // Tools (CWowEditTerrainModule)
    WOWEDITCMD_TOOL_BRUSH,
    // Tools (CWowEditAreaModule)
    WOWEDITCMD_AREA_PAINT,
    NUM_WOWEDITCMDS,
};

#endif

#endif
