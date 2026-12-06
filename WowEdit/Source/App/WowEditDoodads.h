#ifndef WOWEDIT_SOURCE_APP_WOWEDITDOODADS_H
#define WOWEDIT_SOURCE_APP_WOWEDITDOODADS_H

#ifdef WOWDECOMP_TOOL_FEATURES

#include <cstdint>

class C3Vector;

// WowEdit: the Doodads tool's world side (port addition, port-made names; the tool and its window are
// Tools/WowEditApp/EditTools.h's CDoodadsTool and DoodadsDlg.h). WoWEdit's own doodad tools are not known yet.
//
// Mouse over: while it is on (the tool is up), the world update picks the map object under the cursor each frame, as
// a selection click would (WowEditPickMapObject: the M2 doodads by their render batches and the WMOs by their render
// faces, the terrain blocking what is behind it), and keeps what it found for the status bar.
struct WowEditMouseOver {
    char path[260]; // the model's file
    bool m2; // an M2 doodad; else a WMO
    float scale; // the doodad's scale, 1 at 100% (M2)
    bool skinLoaded; // the batches and faces are known (M2: its skin profile has loaded)
    uint32_t batches; // the skin profile's batches (M2)
    uint32_t faces; // the skin profile's triangles (M2)
    uint32_t groups; // the WMO's groups (MOHD)
};
void WowEditSetMouseOverOn(bool on);
bool WowEditGetMouseOverOn();
// From the world update, with the editor camera's projection set: the ray under the cursor, or null when the cursor
// is off the view, the camera is turning or no map is open.
void WowEditUpdateMouseOver(const C3Vector* start, const C3Vector* end);
// What is under the cursor; false when nothing is, or mouse over is off.
bool WowEditGetMouseOver(WowEditMouseOver& info);

#endif

#endif
