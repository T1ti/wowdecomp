#ifndef WOWEDIT_SOURCE_APP_WOWEDITSELECTION_H
#define WOWEDIT_SOURCE_APP_WOWEDITSELECTION_H

// WowEdit: selection (port).
//
// What a left click in the world view can select depends on the editor's modes. The cursor mode (the Location Info
// button) selects any map object, and stays on alongside the other tools; each tool can add the kinds it edits
// (WowEditSetToolSelectKinds; a taxi tool would add its path nodes). With no kind selectable, a click selects nothing.
//
// Each kind is picked by a provider (WowEditRegisterSelectProvider): along the click's ray, each provider of a
// selectable kind returns its nearest hit, the terrain always blocks what is behind it, and the nearest hit wins
// (WowEditPick.h). The map objects' provider is built in: the WMOs and the M2 doodads placed in the ADTs or in a WMO's
// doodad set, as the client's own hit test finds them.
//
// A click replaces the selection with what it hits, or clears it on terrain or nothing; a Shift+click adds what it hits
// to the selection, or takes it out if it is in. Each selected object is drawn with its bounding box (the WMO's MOHD
// box or the M2's bounds, in its placement) and its three local axes from its base (the bottom face's center), x red,
// y green, z blue (up), each 5 yards longer than the box along it; box and axes are depth tested.
//
// The editor owns its selection: each entry is keyed by its kind's own ID (the MDDF / MODF unique IDs for map objects),
// not by a pointer into the client, which frees map objects when their tiles stream out. Each frame the provider
// refreshes the entry from the live object while it is loaded; out of range, the entry keeps its last state.
//
// Clicks are queued by the input layer and applied in the world update, where the editor camera's projection is set
// for the pick ray.

#ifdef WOWDECOMP_TOOL_FEATURES

#include <cstdint>
#include "Engine/Source/Tempest/C3Vector.h"
#include "Engine/Source/Tempest/C44Matrix.h"

enum WOWEDITSELECTKIND : uint32_t {
    WOWEDITSELECT_NONE = 0,
    WOWEDITSELECT_WMO = 0x1,
    WOWEDITSELECT_M2 = 0x2,
    // The kinds the cursor mode selects.
    WOWEDITSELECT_MAP_OBJECTS = WOWEDITSELECT_WMO | WOWEDITSELECT_M2,
};

// One selected thing, as the editor keeps it.
struct WowEditSelectEntry {
    WOWEDITSELECTKIND kind;
    int32_t mapId;
    // The kind's key: the MODF unique ID of a WMO, the MDDF unique ID of an ADT's M2; for a WMO's M2, its index in the
    // WMO's doodads, with the WMO's MODF unique ID plus one in parentKey (as the client's doodadDefHash keys them).
    uint32_t id;
    uint32_t parentKey;
    char name[260];
    C3Vector boxMin; // in the placement's space
    C3Vector boxMax;
    C44Matrix transform; // placement to world (row vectors)
};

// What the editor can select of some kinds.
struct WowEditSelectProvider {
    uint32_t kinds;
    // The nearest thing of the kinds asked along the ray, nearer than *distance (which it lowers); fills the entry but
    // its mapId.
    bool (*pick)(const C3Vector& start, const C3Vector& end, uint32_t kinds, float* distance, WowEditSelectEntry& entry);
    // Brings the entry up to date from the live thing; false while it is not loaded (the entry stays as it is).
    bool (*refresh)(WowEditSelectEntry& entry);
};

// The provider must outlive the editor session (a static).
void WowEditRegisterSelectProvider(const WowEditSelectProvider* provider);

// The cursor mode (Location Info): selects any map object, and reports where clicks land (WowEditLocationInfo.h).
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
const WowEditSelectEntry* WowEditGetSelection(uint32_t index);
// Queues the selected objects' boxes and axes on the Gxu debug draw, for the current map.
void WowEditDrawSelection(int32_t mapId);

#endif

#endif
