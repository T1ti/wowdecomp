#include "WowEdit/Source/App/WowEditInput.h"
#include "WowEdit/Source/App/WowEditMapStitcher.h"

#ifdef WOWDECOMP_TOOL_FEATURES

#include "Engine/Source/Event/Event.h"
#include "Engine/Source/Os/Gui.h"
#include "WowEdit/Source/App/WowEditAreaEdits.h"
#include "WowEdit/Source/App/WowEditCamera.h"
#include "WowEdit/Source/App/WowEditChunkEdits.h"
#include "WowEdit/Source/App/WowEditSelection.h"
#include "WowEdit/Source/App/WowEditTerrainEdits.h"
#include "WowEdit/Source/App/WowEditWorldView.h"
#include "WowEdit/Source/WowEditTerrain.h"

// See WowEditInput.h.

static CWowEditAreaEdits* s_areaEdits;
static CWowEditTerrainEdits* s_terrainEdits;
static CWowEditChunkEdits* s_chunkEdits;
static bool s_hasFocus = true;

bool WowEditInputHasFocus() {
    return s_hasFocus;
}

static void CancelClicks() {
    if (s_areaEdits) {
        s_areaEdits->CancelPicks();
    }

    // The button's release goes elsewhere: the stroke ends here, as an undo step.
    if (s_terrainEdits) {
        s_terrainEdits->EndStroke();
    }

    if (s_chunkEdits) {
        s_chunkEdits->EndStroke();
    }

    WowEditCancelSelect();
}

static int32_t OnKeyDown(const void* data, void* param) {
    return WowEditCameraKey(static_cast<const EVENT_DATA_KEY*>(data)->key, true) ? 0 : 1;
}

static int32_t OnKeyUp(const void* data, void* param) {
    return WowEditCameraKey(static_cast<const EVENT_DATA_KEY*>(data)->key, false) ? 0 : 1;
}

// Losing the focus (a control bar, another program) loses the key-up events too.
static int32_t OnFocus(const void* data, void* param) {
    s_hasFocus = static_cast<const EVENT_DATA_FOCUS*>(data)->focus != 0;

    if (!s_hasFocus) {
        CancelClicks();
        WowEditCancelDrag();
        WowEditCameraReleaseKeys();
        WowEditCameraStopLook();
    }

    return 1;
}

// The modifiers held at a click. The event layer forgets them when the focus changes (IEvtDispatchFocusChanged) and
// learns them again from key-downs only, so Shift or Ctrl pressed while a tool window had the keyboard, held through
// the click that brings the focus back, would be missing from the click: the keyboard's own state is added to the
// event's.
static uint32_t ClickMetaKeys(const EVENT_DATA_MOUSE* mouse) {
    uint32_t keys = mouse->metaKeyState;

    if (OsGuiIsModifierKeyDown(OSGUI_KEY_SHIFT)) {
        keys |= META_KEY_LSHIFT;
    }

    if (OsGuiIsModifierKeyDown(OSGUI_KEY_CONTROL)) {
        keys |= META_KEY_LCONTROL;
    }

    if (OsGuiIsModifierKeyDown(OSGUI_KEY_ALT)) {
        keys |= META_KEY_LALT;
    }

    return keys;
}

static int32_t OnMouseDown(const void* data, void* param) {
    const EVENT_DATA_MOUSE* mouse = static_cast<const EVENT_DATA_MOUSE*>(data);

    if (mouse->button == MOUSE_BUTTON_RIGHT) {
        CancelClicks();
        WowEditCameraStartLook(mouse->x, mouse->y);
        return 0;
    }

    // The view shows a minimap tile, not what the tools would pick.
    if (WowEditMapStitcherIsRunning()) {
        return 0;
    }

    if (mouse->button == MOUSE_BUTTON_MIDDLE) {
        if (!WowEditGetDragOn() || !s_hasFocus || WowEditCameraIsLooking() || WowEditWorldGetMapId() < 0) {
            return 1;
        }

        WowEditBeginDrag(mouse->x, mouse->y);
        return 0;
    }

    if (mouse->button != MOUSE_BUTTON_LEFT || !s_hasFocus || WowEditCameraIsLooking() || WowEditWorldGetMapId() < 0) {
        return 1;
    }

    bool handled = false;
    const uint32_t metaKeys = ClickMetaKeys(mouse);

    if (WowEditGetSelectKinds()) {
        WowEditQueueSelect(mouse->x, mouse->y, (metaKeys & META_KEY_SHIFT) != 0);
        handled = true;
    }

    if (s_areaEdits && s_areaEdits->IsPainting()) {
        s_areaEdits->QueuePick(mouse->x, mouse->y, (metaKeys & META_KEY_CONTROL) != 0);
        handled = true;
    }

    if (s_terrainEdits && WowEditTerrainGetBrush().enabled) {
        s_terrainEdits->BeginStroke((metaKeys & META_KEY_CONTROL) != 0);
        handled = true;
    }

    // The Holes and Impassable Terrain tools: with the brush on, Shift sets and Ctrl clears, a plain click leaving the
    // ground as it is; with it off, any click toggles the hole or chunk under the cursor.
    const int32_t chunkTool = WowEditTerrainGetChunkTool();
    if (s_chunkEdits && chunkTool != WOWEDITCHUNKTOOL_NONE
        && (!WowEditTerrainGetChunkBrushOn(chunkTool) || (metaKeys & (META_KEY_SHIFT | META_KEY_CONTROL)))) {
        s_chunkEdits->BeginStroke((metaKeys & META_KEY_CONTROL) != 0);
        handled = true;
    }

    return handled ? 0 : 1;
}

static int32_t OnMouseUp(const void* data, void* param) {
    const EVENT_DATA_MOUSE* mouse = static_cast<const EVENT_DATA_MOUSE*>(data);

    if (mouse->button == MOUSE_BUTTON_RIGHT) {
        WowEditCameraStopLook();
        return 0;
    }

    if (mouse->button == MOUSE_BUTTON_MIDDLE && WowEditIsDragging()) {
        WowEditReleaseDrag();
        return 0;
    }

    if (mouse->button == MOUSE_BUTTON_LEFT && s_terrainEdits && s_terrainEdits->IsStroking()) {
        s_terrainEdits->EndStroke();
        return 0;
    }

    // Applied once more, then ended, in the next world update (CWowEditChunkEdits::ReleaseStroke).
    if (mouse->button == MOUSE_BUTTON_LEFT && s_chunkEdits && s_chunkEdits->IsStroking()) {
        s_chunkEdits->ReleaseStroke();
        return 0;
    }

    return 1;
}

static int32_t OnMouseMove(const void* data, void* param) {
    const EVENT_DATA_MOUSE* mouse = static_cast<const EVENT_DATA_MOUSE*>(data);
    WowEditDragCursor(mouse->x, mouse->y);
    return WowEditCameraLookTo(mouse->x, mouse->y) || WowEditIsDragging() ? 0 : 1;
}

// While dragging, the wheel turns what is dragged; over a selected object it turns it too (the world update tells);
// otherwise it sets the camera's speed.
static int32_t OnMouseWheel(const void* data, void* param) {
    const EVENT_DATA_MOUSE* mouse = static_cast<const EVENT_DATA_MOUSE*>(data);
    const bool fine = (mouse->metaKeyState & META_KEY_SHIFT) != 0;

    if (WowEditIsDragging()) {
        WowEditDragWheel(static_cast<float>(mouse->wheelDistance), fine);
        return 0;
    }

    if (WowEditGetDragOn() && s_hasFocus && !WowEditCameraIsLooking() && WowEditWorldGetMapId() >= 0) {
        WowEditQueueDragWheel(mouse->x, mouse->y, static_cast<float>(mouse->wheelDistance), fine);
        return 0;
    }

    WowEditCameraWheel(static_cast<float>(mouse->wheelDistance));
    return 0;
}

void WowEditInputInitialize(CWowEditAreaEdits& areaEdits, CWowEditTerrainEdits& terrainEdits, CWowEditChunkEdits& chunkEdits) {
    s_areaEdits = &areaEdits;
    s_terrainEdits = &terrainEdits;
    s_chunkEdits = &chunkEdits;
    s_hasFocus = true;

    EventRegisterEx(EVENT_ID_KEYDOWN, OnKeyDown, nullptr, EVENT_PRIORITY_NORMAL);
    EventRegisterEx(EVENT_ID_KEYUP, OnKeyUp, nullptr, EVENT_PRIORITY_NORMAL);
    EventRegisterEx(EVENT_ID_FOCUS, OnFocus, nullptr, EVENT_PRIORITY_NORMAL);
    EventRegisterEx(EVENT_ID_MOUSEDOWN, OnMouseDown, nullptr, EVENT_PRIORITY_NORMAL);
    EventRegisterEx(EVENT_ID_MOUSEUP, OnMouseUp, nullptr, EVENT_PRIORITY_NORMAL);
    EventRegisterEx(EVENT_ID_MOUSEMOVE, OnMouseMove, nullptr, EVENT_PRIORITY_NORMAL);
    EventRegisterEx(EVENT_ID_MOUSEWHEEL, OnMouseWheel, nullptr, EVENT_PRIORITY_NORMAL);
}

// The id, handler and parameter must all match (EventUnregisterEx's flags), as the client unregisters.
void WowEditInputShutdown() {
    EventUnregisterEx(EVENT_ID_KEYDOWN, OnKeyDown, nullptr, 0xFFFFFFFF);
    EventUnregisterEx(EVENT_ID_KEYUP, OnKeyUp, nullptr, 0xFFFFFFFF);
    EventUnregisterEx(EVENT_ID_FOCUS, OnFocus, nullptr, 0xFFFFFFFF);
    EventUnregisterEx(EVENT_ID_MOUSEDOWN, OnMouseDown, nullptr, 0xFFFFFFFF);
    EventUnregisterEx(EVENT_ID_MOUSEUP, OnMouseUp, nullptr, 0xFFFFFFFF);
    EventUnregisterEx(EVENT_ID_MOUSEMOVE, OnMouseMove, nullptr, 0xFFFFFFFF);
    EventUnregisterEx(EVENT_ID_MOUSEWHEEL, OnMouseWheel, nullptr, 0xFFFFFFFF);

    CancelClicks();
    WowEditCameraStopLook();
    WowEditCameraReleaseKeys();
    s_areaEdits = nullptr;
    s_terrainEdits = nullptr;
    s_chunkEdits = nullptr;
}

#endif
