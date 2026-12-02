#ifndef WOWEDIT_SOURCE_APP_WOWEDITSPAWNS_H
#define WOWEDIT_SOURCE_APP_WOWEDITSPAWNS_H

// WowEdit: the server's spawns in the world view, for the Spawn Tool (Tools/WowEditApp/SpawnToolDlg.h) (port).
//
// The spawns are the emulator database's (creature, gameobject); the application reads them and hands the open map's
// here as points. Each shown point is drawn as Blizzard's editor draws a spawn (WowEditDraw.h): a directional sphere
// pointing along the spawn's facing, cyan for a creature and gold for a game object; a selected one larger, in white,
// with its orientation ring and its name over it. Only the points near the camera are drawn (WOWEDIT_SPAWN_DRAW_RANGE).
// A selected creature's waypoint path is drawn too, when the tool shows paths (WowEditAddSpawnPath).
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
    WOWEDITSPAWN_SELECTED = 0x2,
};

struct WowEditSpawnPoint {
    float x;
    float y;
    float z;
    float facing; // radians
    WOWEDITSPAWNKIND kind;
    uint8_t flags; // WOWEDITSPAWNFLAGS
    const char* name; // copied; shown over a selected point
};

// The spawns of a map, replacing those given before; the points are copied. They are drawn on that map only.
void WowEditSetSpawnPoints(int32_t mapId, const WowEditSpawnPoint* points, uint32_t count);
void WowEditSetSpawnFlags(uint32_t index, uint8_t flags);
// No spawns drawn (the tool closed).
void WowEditClearSpawnPoints();

// The waypoint paths drawn (a selected creature's), each a line of points.
void WowEditClearSpawnPaths();
void WowEditAddSpawnPath(const C3Vector* points, uint32_t count);

// From the world view, with the overlays: queues the shown spawns near the camera.
void WowEditDrawSpawnPoints(const C3Vector& camera, int32_t mapId);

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
