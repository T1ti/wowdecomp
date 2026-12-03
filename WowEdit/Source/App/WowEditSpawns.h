#ifndef WOWEDIT_SOURCE_APP_WOWEDITSPAWNS_H
#define WOWEDIT_SOURCE_APP_WOWEDITSPAWNS_H

// WowEdit: the server's spawns in the world view, for the Spawn Tool (Tools/WowEditApp/SpawnToolDlg.h) (port).
//
// The spawns are the emulator database's (creature, gameobject); the application reads them and hands the open map's
// here as points. Only the points near the camera are drawn (WOWEDIT_SPAWN_DRAW_RANGE), each as its model when the
// tool shows models (WowEditSetSpawnModels, on by default), else as Blizzard's editor draws a spawn (WowEditDraw.h): a
// directional sphere pointing along the spawn's facing, cyan for a creature and gold for a game object. A spawn
// without a model to show (no display, a WMO display, a missing file), or whose model is still loading, keeps its
// marker. A model past the distance the world fades a doodad of its size out at (CWorldView::s_fadeSize,
// CWorldScene::s_fadeDist) is its marker too, sized after the model. A near creature shown as its model has a small
// translucent blue disc at its feet, in the ground's slope. A selected spawn has a ring at its feet, wider the farther
// it is and drawn over everything, and its name over it, and its marker larger, in white; a selected creature's
// selection is a translucent blue sphere around it (WowEditSelection.cpp). A selected creature's waypoint path is
// drawn too, when the tool shows paths (WowEditAddSpawnPath).
//
// Models (WowEditModels.h): a creature's display is posed and scaled as a unit's (the display's scale times the
// server's object scale) and turned by its facing; a game object's by its rotation quaternion, as CGGameObject_C
// builds its matrix, or by its facing when the quaternion is not a unit one (TrinityCore turns such a spawn by its
// orientation). They stand (ANIM_STAND), unequipped and unmounted, lit as exterior doodads. They are made a few a
// frame as they come in range and let go a little past it.
//
// Selection: the spawns are a selection kind (WOWEDITSELECT_CREATURE, WOWEDITSELECT_GAMEOBJECT; WowEditSelection.h),
// keyed by their GUIDs, which the Spawn Tool makes selectable while it is up. A click picks a model by its triangles
// in its current pose (as the game picks units, WowEditPick.h) and a marker by its sphere; the selection's box is the
// model's bounds, or the marker's. The tool's tree sets the selection too (WowEditSelectSpawns) and follows it.
//
// The tool also asks the map about places: the area of the terrain under a point (each ADT chunk's MCNK area ID, the
// way TrinityCore fills creature.areaId when told to), read from the map's tile files, not from the tiles the view
// has loaded, so it answers for the whole map. WMO interiors (WMOAreaTable) are not looked at: a spawn inside one
// gets the terrain's area around it, or none in a map without terrain.

#ifdef WOWDECOMP_TOOL_FEATURES

#include <cstddef>
#include <cstdint>

class C3Vector;

static const float WOWEDIT_SPAWN_DRAW_RANGE = 500.0f;

enum WOWEDITSPAWNKIND : uint8_t {
    WOWEDITSPAWN_CREATURE = 0,
    WOWEDITSPAWN_GAMEOBJECT = 1,
};

enum WOWEDITSPAWNFLAGS : uint8_t {
    WOWEDITSPAWN_SHOWN = 0x1,
};

struct WowEditSpawnPoint {
    uint32_t guid;
    float x;
    float y;
    float z;
    float facing; // radians
    float rotation[4]; // a game object's, x y z w; turned by the facing when not a unit quaternion
    float scale; // the server's object scale: creature_template.scale, gameobject_template.size
    int32_t displayId; // CreatureDisplayInfo or GameObjectDisplayInfo; 0: none, drawn as its marker
    WOWEDITSPAWNKIND kind;
    uint8_t flags; // WOWEDITSPAWNFLAGS
    const char* name; // copied; shown over a selected point
};

// The spawns of a map, replacing those given before (and taking theirs out of the selection); the points are copied.
// They are drawn on that map only.
void WowEditSetSpawnPoints(int32_t mapId, const WowEditSpawnPoint* points, uint32_t count);
void WowEditSetSpawnFlags(uint32_t index, uint8_t flags);
// The spawn moved or turned (its row edited, or dragged); a game object's rotation (x y z w) with it, or nullptr.
void WowEditMoveSpawnPoint(uint32_t index, float x, float y, float z, float facing, const float* rotation = nullptr);
// No spawns drawn (the tool closed).
void WowEditClearSpawnPoints();

// The spawns' models (on by default); off, every spawn is its marker.
void WowEditSetSpawnModels(bool on);
bool WowEditGetSpawnModels();
// Lets go of the models (the world closing, assets reloading); the shown ones are made again as they are drawn.
void WowEditReleaseSpawnModels();

// Replaces the selection with these spawns (their indices in the points given).
void WowEditSelectSpawns(const uint32_t* indices, uint32_t count);

// The waypoint paths drawn (a selected creature's), each a line of points.
void WowEditClearSpawnPaths();
void WowEditAddSpawnPath(const C3Vector* points, uint32_t count);

// From the world update, before the scene's: the models near the camera made, placed and shown, the others let go.
void WowEditUpdateSpawnModels(const C3Vector& camera, int32_t mapId);
// From the world view, with the overlays: queues the markers, rings and names of the shown spawns near the camera.
void WowEditDrawSpawnPoints(const C3Vector& camera, int32_t mapId);

// The ground nearest under a point (WowEditPickGround: the terrain, a WMO's collision floor, an M2's collision mesh)
// from a little over the point down to well under it, where the tiles are loaded; false when there is none.
bool WowEditGetGroundNear(float x, float y, float z, float* ground);
// The highest ground between two heights at a place (WowEditPickGround, from 'top' down to 'bottom'); false when
// there is none, or the tiles there are not loaded.
bool WowEditGetGroundBetween(float x, float y, float top, float bottom, float* ground);
// The area (AreaTable ID) of the open map's terrain under a point; 0 off the map's tiles. Reads each tile file once
// for the map.
int32_t WowEditGetTerrainArea(float x, float y);
// "Zone - Area" for an area in a zone, the zone's name for a zone; false when the area is unknown.
bool WowEditGetAreaTitle(int32_t areaId, char* title, size_t size);
// The zone an area is in: its topmost parent (Northshire Valley: Elwynn Forest); the area itself for a zone, 0 for an
// unknown area.
int32_t WowEditGetZoneOf(int32_t areaId);
// A continent (Map.dbc: not instanced), whose spawns the tool sorts by zone rather than by subzone.
bool WowEditIsContinent(int32_t mapId);
// The map's name (Map.dbc); empty when unknown.
const char* WowEditGetMapName(int32_t mapId);
// The LockType a gathering lock asks the skill of (Lock.dbc: a key of type skill), 0 otherwise.
int32_t WowEditGetLockSkill(int32_t lockId);

#endif

#endif
