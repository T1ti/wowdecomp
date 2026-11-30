#ifndef WOWEDIT_SOURCE_APP_WOWEDITINPUT_H
#define WOWEDIT_SOURCE_APP_WOWEDITINPUT_H

// WowEdit: the world view's input layer (port).
//
// The engine's input events (keys, mouse, focus) for the world view, routed to what uses them:
//   - the camera controls (WowEditCamera.h): the movement keys, right mouse button held to look around, the wheel;
//   - the left button: a click selects what the editor's modes make selectable (WowEditSelection.h; Shift adds or
//     removes), and goes on to the tool that is up (the Area List tool paints or, with Ctrl, samples) — the cursor
//     mode works alongside the other tools. The terrain brush reads the button itself (WowEditTerrain.cpp).
// Clicks are queued here and applied in the world update (WowEditWorldView.cpp), where the editor camera's projection
// is set for the pick ray. Losing the focus drops queued clicks, held keys and looking, whose release events go
// elsewhere.

#ifdef WOWDECOMP_TOOL_FEATURES

class CWowEditAreaEdits;

void WowEditInputInitialize(CWowEditAreaEdits& areaEdits);
void WowEditInputShutdown();
bool WowEditInputHasFocus();

#endif

#endif
