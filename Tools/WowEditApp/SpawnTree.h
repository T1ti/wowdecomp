#ifndef TOOLS_WOWEDITAPP_SPAWNTREE_H
#define TOOLS_WOWEDITAPP_SPAWNTREE_H

// WowEdit application: the Spawn Tool's tree (SpawnToolDlg.h) of a map's server spawns: regions, folders in them,
// spawn groups in those, and the spawns of a group.
//
// Blizzard's server keeps all four: their designers make the regions ("Drak'Tharon Keep - Entry Hallway", "Herbs")
// and the folders ("Trolls", "Bat Riders") by hand, and a spawn group ("Drakkari Deathknight (2) Standing 000") holds
// the creatures that spawn together, with their random locations. The emulator's world database (TrinityCore 3.3.5)
// has none of the first two, so this tree makes them from what it has:
//
//   region   the spawn_group_template group a spawn is in, when it is not one of the server's own system groups
//            ("Onyxia's Lair - Onyxia", as Blizzard's "Boss 1 - Trollgore" regions are); else the spawn's area: the
//            areaId column when the server filled it, else the terrain's area under the spawn
//            (WowEditGetTerrainArea). On a continent its zone ("Elwynn Forest", Northshire Valley and Goldshire in it);
//            in an instance the area itself ("Zone - Area"). Else the map.
//   folder   Herbs, Mining or Fishing Pools for a gathering node (its lock's skill; a fishing hole), as Blizzard
//            gathers them in a Herbs region; else the creature type ("Humanoid", "Beast") or the game object type
//            ("Door", "Chest"); none in a spawn group's region.
//   group    the spawns that spawn together: a pool's (pool_members, one of them at a time: Blizzard's random
//            locations), else a formation's (creature_formations, which move with their leader: Blizzard's squads),
//            else one spawn alone. Named as Blizzard's tool names them: the first spawn's name (for a pool of several
//            kinds, its folder's for gathering nodes, "Herbs (164) Random 000", else the pool's description), the spawn count,
//            the pose (Patrol and Wander from the movement type; Sitting, Sleeping, Kneeling, Dead or Submerged from
//            creature_addon's stand state; Random for a pool; else Standing; none for a game object), and a number
//            among the groups of that name in the region.
//
// A spawn that is not always there goes in a region of its own beside its place's, named after what it is there
// with, and is not checked (drawn) at first: an event's ("Stormwind City - Hallow's End": game_event_creature,
// game_event_gameobject, or its pool's game_event_pool, with a positive entry; a negative one takes a spawn away
// during the event, so it stays with the others), or a phase's when it is not in the normal phase ("Dragonblight -
// Phase 2": phaseMask without bit 1, seen only by players a quest phased). Without that, a city's holiday spawns
// stand on top of each other and of the city's own.
//
// The tree is read for one map at a time, from the emulator database (WOWEDITDATABASE_EMULATOR).

#include <cstdint>
#include <map>
#include <string>
#include <unordered_map>
#include <vector>

class MySqlConnection;

// spawn_group.spawnType and pool_members.type.
enum SPAWNTYPE : uint8_t {
    SPAWNTYPE_CREATURE = 0,
    SPAWNTYPE_GAMEOBJECT = 1,
};

struct Spawn {
    SPAWNTYPE type;
    uint32_t guid;
    uint32_t entry;
    float x;
    float y;
    float z;
    float facing;
    std::string name;
    uint32_t pathId; // creature_addon.path_id: its waypoints (waypoint_data)
    // How it shows (WowEditSpawns.h): a creature's display (creature.modelid, else its template's first) and object
    // scale (creature_template.scale); a game object's (gameobject_template.displayId and size) and its rotation
    // (gameobject.rotation0 to rotation3).
    int32_t displayId;
    float scale;
    float rotation[4];
    uint32_t group;
    bool shown; // drawn in the world (its check box)
};

struct SpawnGroup {
    std::string name;
    std::vector<uint32_t> spawns;
    uint32_t region;
    int32_t folder; // -1: right in the region
};

struct SpawnFolder {
    std::string name;
    uint32_t region;
    std::vector<uint32_t> groups;
};

struct SpawnRegion {
    std::string name;
    std::vector<uint32_t> folders;
    std::vector<uint32_t> groups; // the groups in no folder
};

class SpawnTree {
    public:
    // The map's spawns. False with the reason (the tables missing, the server gone).
    bool Load(MySqlConnection& connection, int32_t mapId, std::string& error);
    void Clear();

    int32_t GetMapId() const {
        return this->m_mapId;
    }
    // The area region a place on the map is in (the camera's), as the spawns there are sorted; -1 for none.
    int32_t FindRegionAt(float x, float y);
    // A spawn by its GUID; -1 when the map has none.
    int32_t Find(SPAWNTYPE type, uint32_t guid) const;

    std::vector<Spawn> spawns;
    std::vector<SpawnGroup> groups;
    std::vector<SpawnFolder> folders;
    std::vector<SpawnRegion> regions; // sorted by name, as their folders and groups

    private:
    std::string AreaRegion(int32_t areaId);

    int32_t m_mapId = -1;
    bool m_continent = false;
    std::string m_mapRegion;
    std::map<int32_t, std::string> m_areaTitles;
    std::unordered_map<uint64_t, uint32_t> m_byKey; // the spawns by type and GUID
};

// Blizzard's filter: the pattern anywhere in the text, ignoring case; '*' any text, '?' one character.
bool SpawnMatch(const std::string& text, const std::string& pattern);

#endif
