#ifndef WOWEDIT_SOURCE_APP_WOWEDITSELECTION_H
#define WOWEDIT_SOURCE_APP_WOWEDITSELECTION_H

// WowEdit: selection (port).
//
// What a left click in the world view can select depends on the editor's modes. The cursor mode (the Location Info
// button) selects any map object, and stays on alongside the other tools; each tool can add the kinds it edits
// (WowEditSetToolSelectKinds; a taxi tool would add its path nodes). With no kind selectable, a click selects nothing.
//
// Map objects (WMOs, M2 doodads placed in the ADT or in a WMO's doodad set) are picked as the client picks them
// (CMap::Intersect's two passes: the WMOs and M2s through CMap::VectorIntersect, then the terrain and its chunks'
// doodads through CMap::VectorIntersectTerrain, each only nearer than the last hit), so terrain in front of an object
// hides it. A click replaces the selection with what it hits, or clears it on terrain or nothing; a Shift+click adds
// what it hits to the selection, or takes it out if it is in. Each selected object is drawn with its bounding box (the
// model's own box, the WMO's MOHD box or the M2's bounds, in its placement; the world box for an entity without one)
// and its three local axes from its base (the bottom face's center), x red, y green, z blue (up), each 5 yards longer
// than the box along it.
//
// Each entry keeps a copy of what it shows (name, box, placement), not the map object, which the client frees when
// its tile streams out; the same object is the same kind, file and placement. Clicks are queued by the view's input
// handlers and applied in the world update, where the editor camera's projection is set for the pick ray (as the Area
// List tool's).

#ifdef WOWDECOMP_TOOL_FEATURES

#include <cstdint>

class C3Vector;

enum WOWEDITSELECTKIND : uint32_t {
    WOWEDITSELECT_NONE = 0,
    WOWEDITSELECT_WMO = 0x1,
    WOWEDITSELECT_M2 = 0x2,
    // The kinds the cursor mode selects.
    WOWEDITSELECT_MAP_OBJECTS = WOWEDITSELECT_WMO | WOWEDITSELECT_M2,
};

// The cursor mode (Location Info): selects any map object.
void WowEditSetCursorMode(bool on);
bool WowEditGetCursorMode();
// The kinds the active tool selects, on top of the cursor mode's.
void WowEditSetToolSelectKinds(uint32_t kinds);
uint32_t WowEditGetSelectKinds();

// additive: Shift+click, toggles the object in the selection.
void WowEditQueueSelect(float x, float y, bool additive);
void WowEditCancelSelect();
// Called with the editor camera projection set, before the shared scene update.
void WowEditApplySelect(const C3Vector& cameraPosition, int32_t mapId);
void WowEditClearSelection();
uint32_t WowEditGetSelectionCount();
// Queues the selected objects' boxes and axes on the Gxu debug draw, for the current map.
void WowEditDrawSelection(int32_t mapId);

#endif

#endif
