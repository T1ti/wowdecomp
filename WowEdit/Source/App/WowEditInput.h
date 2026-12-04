#ifndef WOWEDIT_SOURCE_APP_WOWEDITINPUT_H
#define WOWEDIT_SOURCE_APP_WOWEDITINPUT_H

// WowEdit: the world view's input layer (port).
//
// The engine's input events (keys, mouse, focus) for the world view, routed to what uses them:
//   - the camera controls (WowEditCamera.h): the movement keys, right mouse button held to look around, the wheel;
//   - the middle button: held, drags the selection for a tool that has the drag on (the Spawn Tool), the wheel turning
//     it meanwhile (WowEditSelection.h, WowEditDrag); for such a tool the wheel alone over a selected object turns
//     the selection too, and sets the camera's speed over anything else;
//   - the left button: a click selects what the editor's modes make selectable (WowEditSelection.h; Shift adds or
//     removes), and goes on to the tool that is up (the Area List tool paints or, with Ctrl, samples) — the cursor
//     mode works alongside the other tools. With the terrain brush on, the button held is a stroke
//     (WowEditTerrainEdits.h; Ctrl lowers), which ends on its release, a right click or a loss of focus. With the
//     Holes or Impassable Terrain tool up, the button held with Shift or Ctrl is a stroke of that tool
//     (WowEditChunkEdits.h; Shift sets, Ctrl clears), which ends the same way.
// Clicks are queued here and applied in the world update (WowEditWorldView.cpp), where the editor camera's projection
// is set for the pick ray. Losing the focus drops queued clicks, held keys and looking, and cancels a drag, whose
// release events go elsewhere.

#ifdef WOWDECOMP_TOOL_FEATURES

class CWowEditAreaEdits;
class CWowEditChunkEdits;
class CWowEditTerrainEdits;

void WowEditInputInitialize(CWowEditAreaEdits& areaEdits, CWowEditTerrainEdits& terrainEdits, CWowEditChunkEdits& chunkEdits);
void WowEditInputShutdown();
bool WowEditInputHasFocus();

#endif

#endif
