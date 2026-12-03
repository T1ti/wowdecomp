#ifndef WOWEDIT_SOURCE_APP_WOWEDITSELECTION_H
#define WOWEDIT_SOURCE_APP_WOWEDITSELECTION_H

// WowEdit: selection (port).
//
// What a left click in the world view can select depends on the editor's modes. The cursor mode (the Location Info
// button) selects any map object, and stays on alongside the other tools; each tool can add the kinds it edits
// (WowEditSetToolSelectKinds: the Spawn Tool adds the spawns, a taxi tool would add its path nodes). With no kind
// selectable, a click selects nothing. Turning a kind off takes its entries out of the selection.
//
// Each kind is picked by a provider (WowEditRegisterSelectProvider): along the click's ray, each provider of a
// selectable kind returns its nearest hit, the terrain always blocks what is behind it, and the nearest hit wins
// (WowEditPick.h). The map objects' provider is built in: the WMOs and the M2 doodads placed in the ADTs or in a WMO's
// doodad set, as the client's own hit test finds them. The spawns' is WowEditSpawns.h's.
//
// A click replaces the selection with what it hits, or clears it on terrain or nothing; a Shift+click adds what it hits
// to the selection, or takes it out if it is in. A tool that acts where the ground is clicked (the Spawn Tool's Move)
// turns ground clicks on: then a plain click picks the tool's kinds only, and one that hits none of them keeps the
// selection and leaves the ground it hits (WowEditPickCursorGround: walkable collision, never behind what the view sees) for the tool to take
// (WowEditTakeGroundClick); a click on the sky does nothing. Each selected object is drawn with its bounding box (the WMO's MOHD
// box or the M2's bounds, in its placement) and its three local axes from its base (the bottom face's center), x red,
// y green, z blue (up), each 5 yards longer than the box along it; box and axes are depth tested.
//
// The editor owns its selection: each entry is keyed by its kind's own ID (the MDDF / MODF unique IDs for map objects),
// not by a pointer into the client, which frees map objects when their tiles stream out. Each frame the provider
// refreshes the entry from the live object while it is loaded; out of range, the entry keeps its last state.
//
// Clicks are queued by the input layer and applied in the world update, where the editor camera's projection is set
// for the pick ray. A tool's window can also set the selection (WowEditSetSelection: the Spawn Tool's tree), and
// follows it by its serial, which every change raises.

#ifdef WOWDECOMP_TOOL_FEATURES

#include <cstdint>
#include "Engine/Source/Tempest/C3Vector.h"
#include "Engine/Source/Tempest/C44Matrix.h"

enum WOWEDITSELECTKIND : uint32_t {
    WOWEDITSELECT_NONE = 0,
    WOWEDITSELECT_WMO = 0x1,
    WOWEDITSELECT_M2 = 0x2,
    // The server's spawns (WowEditSpawns.h).
    WOWEDITSELECT_CREATURE = 0x4,
    WOWEDITSELECT_GAMEOBJECT = 0x8,
    // The kinds the cursor mode selects.
    WOWEDITSELECT_MAP_OBJECTS = WOWEDITSELECT_WMO | WOWEDITSELECT_M2,
    // The kinds the Spawn Tool selects.
    WOWEDITSELECT_SPAWNS = WOWEDITSELECT_CREATURE | WOWEDITSELECT_GAMEOBJECT,
};

// One selected thing, as the editor keeps it.
struct WowEditSelectEntry {
    WOWEDITSELECTKIND kind;
    int32_t mapId;
    // The kind's key: the MODF unique ID of a WMO, the MDDF unique ID of an ADT's M2; for a WMO's M2, its index in the
    // WMO's doodads, with the WMO's MODF unique ID plus one in parentKey (as the client's doodadDefHash keys them); the
    // GUID of a spawn (the creature or gameobject row).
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
// The active tool's ground clicks (see above); off drops those not taken.
void WowEditSetGroundClicks(bool on);
// The oldest ground click not taken yet, as x y z; false when there is none.
bool WowEditTakeGroundClick(float* point);

// The drag: the middle button held over the world, the wheel turned meanwhile (WowEditInput.h); or the wheel alone over a
// selected object, which turns the selection in place until the wheel stops for a moment (a middle press then goes on
// as a held drag). A tool that moves its selection by dragging turns it on (the Spawn Tool). While the button is held,
// the world update finds the ground under the cursor once it has moved (WowEditPickCursorGround: walkable collision,
// never behind what the view sees); the tool reads it each frame and takes the drag once it is let go or cancelled.
struct WowEditDrag {
    bool active; // held or turning, or let go and not taken yet
    bool held; // the middle button is down (not a turn with the wheel alone)
    bool released; // let go: the tool keeps what it did
    bool cancelled; // the focus lost while held: the tool puts back what it did
    bool moved; // the cursor moved since the button went down
    bool hasGround; // the ground under the cursor (not the sky)
    C3Vector ground;
    float turn; // the wheel's turn since the button went down, in radians, counterclockwise from above
};
void WowEditSetDragOn(bool on);
bool WowEditGetDragOn();
// From the input layer: the cursor in NDC (0 to 1 across the view, y up), as the clicks.
void WowEditBeginDrag(float x, float y);
void WowEditDragCursor(float x, float y);
// A wheel notch: 15 degrees, or 1 degree fine (Shift).
void WowEditDragWheel(float distance, bool fine);
// A wheel notch with the middle button up: the drag's turn, or, in the world update, a turn of the selection under the
// cursor, or the camera's speed (WowEditCameraWheel) over anything else.
void WowEditQueueDragWheel(float x, float y, float distance, bool fine);
void WowEditReleaseDrag();
void WowEditCancelDrag();
// The button is held, or the wheel alone is turning the selection.
bool WowEditIsDragging();
const WowEditDrag& WowEditGetDrag();
// The tool has acted on the drag's end.
void WowEditTakeDrag();

// additive: Shift+click, toggles the object in the selection.
void WowEditQueueSelect(float x, float y, bool additive);
void WowEditCancelSelect();
// Called with the editor camera projection set, before the shared scene update.
void WowEditApplySelect(const C3Vector& cameraPosition, int32_t mapId);
void WowEditClearSelection();
// Replaces the selection; the entries of kinds not selectable are left out.
void WowEditSetSelection(const WowEditSelectEntry* entries, uint32_t count);
// Takes the entries of the kinds out.
void WowEditDeselectKinds(uint32_t kinds);
// Raised by every change of the selection.
uint32_t WowEditGetSelectionSerial();
uint32_t WowEditGetSelectionCount();
const WowEditSelectEntry* WowEditGetSelection(uint32_t index);
// Queues the selected objects' boxes and axes on the Gxu debug draw, for the current map.
void WowEditDrawSelection(int32_t mapId);

#endif

#endif
