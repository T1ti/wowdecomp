#include "StdAfx.h"
#include "SpawnTree.h"
#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <map>
#include <unordered_map>
#include "DbAccess.h"
#include "DbEnumNames.h"
#include "Tools/DbObject/DbQuery.h"
#include "WoW/Source/Object/GameObjectDef.h"
#include "WoW/Source/Object/ObjectClient/Types.h"
#include "WowEdit/Source/App/WowEditSettings.h"
#include "WowEdit/Source/App/WowEditSpawns.h"

// See SpawnTree.h.

// TrinityCore's SpawnGroupFlags: the server's own groups (every spawn's default group, the dynamic spawn rates).
static const uint32_t SPAWNGROUP_FLAG_SYSTEM = 0x1;
// LockType.dbc: the skills a gathering node's lock asks for.
static const int32_t LOCKTYPE_HERBALISM = 2;
static const int32_t LOCKTYPE_MINING = 3;
// TrinityCore's creature.MovementType.
static const int64_t MOVEMENT_RANDOM = 1;
static const int64_t MOVEMENT_WAYPOINT = 2;
// TrinityCore's PHASEMASK_NORMAL: the phase every player is in until a quest phases them.
static const uint32_t PHASEMASK_NORMAL = 0x1;

namespace {

struct NoCase {
    bool operator()(const std::string& a, const std::string& b) const {
        return _stricmp(a.c_str(), b.c_str()) < 0;
    }
};

// What placing a spawn in the tree needs, beyond what the tree keeps.
struct SpawnFacts {
    int32_t category; // the creature or game object type
    int32_t areaId; // as the server stored it
    int32_t lockId; // a game object's data0 (a chest's lock)
    int64_t movement;
    int64_t standState;
    int32_t pool; // -1: in none
    int32_t leader; // the spawn leading its formation; -1: in none
    int32_t encounter; // in s_encounters; -1: in none
    int32_t event; // the game event it spawns in (game_event_creature, _gameobject, _pool); 0: always there
    uint32_t phaseMask; // the phases it is in
};

} // namespace

static uint64_t SpawnKey(uint32_t type, uint32_t guid) {
    return (static_cast<uint64_t>(type) << 32) | guid;
}

static float ToFloat(const char* text) {
    return strtof(text, nullptr);
}

// The first of creature_template's display IDs (modelid1 to modelid4) that is set. The server picks one of them for
// each spawn as it comes; the first stands for them here. 0 in a schema without those columns (a newer TrinityCore's
// creature_template_model, not read): such a spawn shows a model only through its own creature.modelid.
static std::string TemplateModel(const DbTable& creatureTemplate) {
    if (creatureTemplate.FindColumn("modelid1") < 0) {
        return "0";
    }

    return "COALESCE(NULLIF(modelid1, 0), NULLIF(modelid2, 0), NULLIF(modelid3, 0), NULLIF(modelid4, 0), 0)";
}

// On a continent the zone (Elwynn Forest, with Northshire and Goldshire in it); in an instance the area itself.
std::string SpawnTree::AreaRegion(int32_t areaId) {
    const int32_t area = this->m_continent ? WowEditGetZoneOf(areaId) : areaId;
    auto title = this->m_areaTitles.find(area);

    if (title == this->m_areaTitles.end()) {
        char text[256];
        title = this->m_areaTitles.emplace(area, WowEditGetAreaTitle(area, text, sizeof(text)) ? text : this->m_mapRegion)
            .first;
    }

    return title->second;
}

int32_t SpawnTree::FindRegionAt(float x, float y) {
    if (this->m_mapId < 0) {
        return -1;
    }

    const std::string name = this->AreaRegion(WowEditGetTerrainArea(x, y));

    for (size_t i = 0; i < this->regions.size(); i++) {
        if (!_stricmp(this->regions[i].name.c_str(), name.c_str())) {
            return static_cast<int32_t>(i);
        }
    }

    return -1;
}

void SpawnTree::Clear() {
    this->spawns.clear();
    this->groups.clear();
    this->folders.clear();
    this->regions.clear();
    this->m_areaTitles.clear();
    this->m_byKey.clear();
    this->m_mapId = -1;
}

int32_t SpawnTree::Find(SPAWNTYPE type, uint32_t guid) const {
    const auto found = this->m_byKey.find(SpawnKey(type, guid));
    return found != this->m_byKey.end() ? static_cast<int32_t>(found->second) : -1;
}

static const char* PoseName(const Spawn& spawn, const SpawnFacts& facts, bool pooled) {
    if (pooled) {
        return "Random";
    }

    if (spawn.type != SPAWNTYPE_CREATURE) {
        return nullptr;
    }

    if (facts.movement == MOVEMENT_WAYPOINT) {
        return "Patrol";
    }

    if (facts.movement == MOVEMENT_RANDOM) {
        return "Wander";
    }

    switch (facts.standState) {
        case UNIT_SITTING:
        case UNIT_SITTINGCHAIR:
        case UNIT_SITTINGCHAIRLOW:
        case UNIT_SITTINGCHAIRMEDIUM:
        case UNIT_SITTINGCHAIRHIGH:
            return "Sitting";
        case UNIT_SLEEPING:
            return "Sleeping";
        case UNIT_DEAD:
            return "Dead";
        case UNIT_KNEEL:
            return "Kneeling";
        case UNIT_SUBMERGED:
            return "Submerged";
        default:
            return "Standing";
    }
}

// What a spawn that is not always there is there with: its event ("Hallow's End"), and the phases it is in when it is
// not in the normal one ("Phases 2, 4"). Empty for the others.
static std::string LayerName(const SpawnFacts& fact, const std::map<int64_t, std::string>& events) {
    std::string layer;

    if (fact.event > 0) {
        const auto found = events.find(fact.event);
        layer = found != events.end() && !found->second.empty() ? found->second : "Event " + std::to_string(fact.event);
    }

    if (fact.phaseMask && !(fact.phaseMask & PHASEMASK_NORMAL)) {
        std::string phases;
        uint32_t count = 0;

        for (uint32_t bit = 0; bit < 32; bit++) {
            if (fact.phaseMask & (1u << bit)) {
                phases += (count++ ? ", " : " ") + std::to_string(bit + 1);
            }
        }

        layer += (layer.empty() ? "" : ", ") + std::string(count > 1 ? "Phases" : "Phase") + phases;
    }

    return layer;
}

bool SpawnTree::Load(MySqlConnection& connection, int32_t mapId, std::string& error) {
    this->Clear();

    const char* names[] = { "creature", "creature_template", "creature_addon", "gameobject", "gameobject_template",
        "spawn_group", "spawn_group_template", "pool_members", "creature_formations", "pool_template", "game_event",
        "game_event_creature", "game_event_gameobject", "game_event_pool" };
    const DbTable* tables[sizeof(names) / sizeof(names[0])];

    for (size_t i = 0; i < sizeof(names) / sizeof(names[0]); i++) {
        tables[i] = WowEditDbGetTable(WOWEDITDATABASE_EMULATOR, names[i], error);

        if (!tables[i]) {
            return false;
        }
    }

    const DbTable& creature = *tables[0];
    const DbTable& creatureTemplate = *tables[1];
    const DbTable& creatureAddon = *tables[2];
    const DbTable& gameObject = *tables[3];
    const DbTable& gameObjectTemplate = *tables[4];
    const DbTable& spawnGroup = *tables[5];
    const DbTable& spawnGroupTemplate = *tables[6];
    const DbTable& poolMembers = *tables[7];
    const DbTable& formations = *tables[8];
    const DbTable& poolTemplate = *tables[9];
    const DbTable& gameEvent = *tables[10];
    const DbTable& gameEventCreature = *tables[11];
    const DbTable& gameEventGameObject = *tables[12];
    const DbTable& gameEventPool = *tables[13];

    std::vector<SpawnFacts> facts;
    std::unordered_map<uint64_t, uint32_t>& byKey = this->m_byKey;

    // ---- The spawns, creatures then game objects, each by GUID.
    {
        DbQuery query(creature);
        const std::string guid = creature.Qualify("guid");
        const std::string entry = creature.Qualify("id");
        query.AddColumn(guid);
        query.AddColumn(entry);
        query.AddColumn(creature.Qualify("position_x"));
        query.AddColumn(creature.Qualify("position_y"));
        query.AddColumn(creature.Qualify("position_z"));
        query.AddColumn(creature.Qualify("orientation"));
        query.AddColumn(creature.Qualify("areaId"));
        query.AddColumn(creature.Qualify("MovementType"));
        query.AddColumn(DbLookup(creatureTemplate, "name", entry));
        query.AddColumn(DbLookup(creatureTemplate, "type", entry));
        query.AddColumn(DbLookup(creatureAddon, "StandState", guid));
        query.AddColumn(DbLookup(creatureAddon, "path_id", guid));
        query.AddColumn(creature.Qualify("modelid"));
        query.AddColumn(DbLookup(creatureTemplate, TemplateModel(creatureTemplate), entry));
        query.AddColumn(DbLookup(creatureTemplate, "scale", entry));
        query.AddColumn(creature.Qualify("phaseMask"));
        query.AddCondition(DbEquals(creature.Qualify("map"), mapId));
        query.SetOrder(guid, false);

        DbRows rows;

        if (!query.Run(connection, rows, error)) {
            return false;
        }

        for (size_t row = 0; row < rows.GetNumRows(); row++) {
            Spawn spawn;
            spawn.type = SPAWNTYPE_CREATURE;
            spawn.guid = static_cast<uint32_t>(rows.GetInt(row, 0));
            spawn.entry = static_cast<uint32_t>(rows.GetInt(row, 1));
            spawn.x = ToFloat(rows.Get(row, 2));
            spawn.y = ToFloat(rows.Get(row, 3));
            spawn.z = ToFloat(rows.Get(row, 4));
            spawn.facing = ToFloat(rows.Get(row, 5));
            spawn.name = rows.Get(row, 8);
            spawn.pathId = static_cast<uint32_t>(rows.GetInt(row, 11));
            const int64_t model = rows.GetInt(row, 12);
            spawn.displayId = static_cast<int32_t>(model ? model : rows.GetInt(row, 13));
            spawn.scale = ToFloat(rows.Get(row, 14));
            spawn.rotation[0] = spawn.rotation[1] = spawn.rotation[2] = spawn.rotation[3] = 0.0f;
            spawn.group = 0;
            spawn.shown = true;

            if (spawn.name.empty()) {
                spawn.name = "Creature " + std::to_string(spawn.entry);
            }

            SpawnFacts fact = {};
            fact.areaId = static_cast<int32_t>(rows.GetInt(row, 6));
            fact.movement = rows.GetInt(row, 7);
            fact.category = static_cast<int32_t>(rows.GetInt(row, 9));
            fact.standState = rows.GetInt(row, 10);
            fact.phaseMask = static_cast<uint32_t>(rows.GetInt(row, 15));
            fact.pool = fact.leader = fact.encounter = -1;

            byKey[SpawnKey(SPAWNTYPE_CREATURE, spawn.guid)] = static_cast<uint32_t>(this->spawns.size());
            this->spawns.push_back(std::move(spawn));
            facts.push_back(fact);
        }
    }

    {
        DbQuery query(gameObject);
        const std::string guid = gameObject.Qualify("guid");
        const std::string entry = gameObject.Qualify("id");
        query.AddColumn(guid);
        query.AddColumn(entry);
        query.AddColumn(gameObject.Qualify("position_x"));
        query.AddColumn(gameObject.Qualify("position_y"));
        query.AddColumn(gameObject.Qualify("position_z"));
        query.AddColumn(gameObject.Qualify("orientation"));
        query.AddColumn(gameObject.Qualify("areaId"));
        query.AddColumn(DbLookup(gameObjectTemplate, "name", entry));
        query.AddColumn(DbLookup(gameObjectTemplate, "type", entry));
        query.AddColumn(DbLookup(gameObjectTemplate, "Data0", entry));
        query.AddColumn(DbLookup(gameObjectTemplate, "displayId", entry));
        query.AddColumn(DbLookup(gameObjectTemplate, "size", entry));
        query.AddColumn(gameObject.Qualify("rotation0"));
        query.AddColumn(gameObject.Qualify("rotation1"));
        query.AddColumn(gameObject.Qualify("rotation2"));
        query.AddColumn(gameObject.Qualify("rotation3"));
        query.AddColumn(gameObject.Qualify("phaseMask"));
        query.AddCondition(DbEquals(gameObject.Qualify("map"), mapId));
        query.SetOrder(guid, false);

        DbRows rows;

        if (!query.Run(connection, rows, error)) {
            return false;
        }

        for (size_t row = 0; row < rows.GetNumRows(); row++) {
            Spawn spawn;
            spawn.type = SPAWNTYPE_GAMEOBJECT;
            spawn.guid = static_cast<uint32_t>(rows.GetInt(row, 0));
            spawn.entry = static_cast<uint32_t>(rows.GetInt(row, 1));
            spawn.x = ToFloat(rows.Get(row, 2));
            spawn.y = ToFloat(rows.Get(row, 3));
            spawn.z = ToFloat(rows.Get(row, 4));
            spawn.facing = ToFloat(rows.Get(row, 5));
            spawn.name = rows.Get(row, 7);
            spawn.pathId = 0;
            spawn.displayId = static_cast<int32_t>(rows.GetInt(row, 10));
            spawn.scale = ToFloat(rows.Get(row, 11));

            for (int i = 0; i < 4; i++) {
                spawn.rotation[i] = ToFloat(rows.Get(row, 12 + i));
            }

            spawn.group = 0;
            spawn.shown = true;

            if (spawn.name.empty()) {
                spawn.name = "Object " + std::to_string(spawn.entry);
            }

            SpawnFacts fact = {};
            fact.areaId = static_cast<int32_t>(rows.GetInt(row, 6));
            fact.category = static_cast<int32_t>(rows.GetInt(row, 8));
            fact.lockId = static_cast<int32_t>(rows.GetInt(row, 9));
            fact.phaseMask = static_cast<uint32_t>(rows.GetInt(row, 16));
            fact.pool = fact.leader = fact.encounter = -1;

            byKey[SpawnKey(SPAWNTYPE_GAMEOBJECT, spawn.guid)] = static_cast<uint32_t>(this->spawns.size());
            this->spawns.push_back(std::move(spawn));
            facts.push_back(fact);
        }
    }

    // ---- The spawn groups the spawns are in: the designers' (not the server's system groups).
    std::vector<std::string> encounters;
    {
        DbQuery query(spawnGroup);
        const std::string groupId = spawnGroup.Qualify("groupId");
        query.AddColumn(groupId);
        query.AddColumn(spawnGroup.Qualify("spawnType"));
        query.AddColumn(spawnGroup.Qualify("spawnId"));
        query.AddColumn(DbLookup(spawnGroupTemplate, "groupName", groupId));
        query.AddCondition(DbFlags(DbLookup(spawnGroupTemplate, "groupFlags", groupId), SPAWNGROUP_FLAG_SYSTEM,
            DBFLAGMATCH_NONE));

        DbRows rows;

        if (!query.Run(connection, rows, error)) {
            return false;
        }

        std::map<int64_t, int32_t> encounterIndex;

        for (size_t row = 0; row < rows.GetNumRows(); row++) {
            const auto found = byKey.find(
                SpawnKey(static_cast<uint32_t>(rows.GetInt(row, 1)), static_cast<uint32_t>(rows.GetInt(row, 2))));

            if (found == byKey.end()) {
                continue;
            }

            const int64_t id = rows.GetInt(row, 0);
            auto known = encounterIndex.find(id);

            if (known == encounterIndex.end()) {
                std::string name = rows.Get(row, 3);
                known = encounterIndex.emplace(id, static_cast<int32_t>(encounters.size())).first;
                encounters.push_back(name.empty() ? "Spawn Group " + std::to_string(id) : name);
            }

            facts[found->second].encounter = known->second;
        }
    }

    // ---- Pools (one member spawned at a time) and formations (members following their leader).
    std::map<int64_t, std::string> poolNames; // pool_template.description
    std::map<int64_t, int64_t> motherPools; // a pool in another pool (pool_members type 2): the other
    {
        DbQuery query(poolMembers);
        query.AddColumn(poolMembers.Qualify("type"));
        query.AddColumn(poolMembers.Qualify("spawnId"));
        query.AddColumn(poolMembers.Qualify("poolSpawnId"));
        query.AddColumn(DbLookup(poolTemplate, "description", poolMembers.Qualify("poolSpawnId")));

        DbRows rows;

        if (!query.Run(connection, rows, error)) {
            return false;
        }

        for (size_t row = 0; row < rows.GetNumRows(); row++) {
            const int64_t type = rows.GetInt(row, 0);

            // Type 2 puts a pool in another pool: its spawns are grouped by their own pool.
            if (type != SPAWNTYPE_CREATURE && type != SPAWNTYPE_GAMEOBJECT) {
                motherPools.emplace(rows.GetInt(row, 1), rows.GetInt(row, 2));
                continue;
            }

            const auto found = byKey.find(
                SpawnKey(static_cast<uint32_t>(type), static_cast<uint32_t>(rows.GetInt(row, 1))));

            if (found != byKey.end()) {
                facts[found->second].pool = static_cast<int32_t>(rows.GetInt(row, 2));
                poolNames.emplace(rows.GetInt(row, 2), rows.Get(row, 3));
            }
        }
    }

    {
        DbQuery query(formations);
        query.AddColumn(formations.Qualify("leaderGUID"));
        query.AddColumn(formations.Qualify("memberGUID"));

        DbRows rows;

        if (!query.Run(connection, rows, error)) {
            return false;
        }

        for (size_t row = 0; row < rows.GetNumRows(); row++) {
            const auto leader = byKey.find(SpawnKey(SPAWNTYPE_CREATURE, static_cast<uint32_t>(rows.GetInt(row, 0))));
            const auto member = byKey.find(SpawnKey(SPAWNTYPE_CREATURE, static_cast<uint32_t>(rows.GetInt(row, 1))));

            if (leader != byKey.end() && member != byKey.end()) {
                facts[member->second].leader = static_cast<int32_t>(leader->second);
                facts[leader->second].leader = static_cast<int32_t>(leader->second);
            }
        }
    }

    // ---- Game events. A spawn listed with an event spawns only while it runs (a negative entry: the spawn goes away
    // while it runs, and is there the rest of the time). A pool's event is its spawns', or its mother pool's.
    std::map<int64_t, std::string> events; // game_event.description
    {
        DbQuery query(gameEvent);
        query.AddColumn(gameEvent.Qualify("eventEntry"));
        query.AddColumn(gameEvent.Qualify("description"));

        DbRows rows;

        if (!query.Run(connection, rows, error)) {
            return false;
        }

        for (size_t row = 0; row < rows.GetNumRows(); row++) {
            events.emplace(rows.GetInt(row, 0), rows.Get(row, 1));
        }
    }

    const std::pair<const DbTable*, SPAWNTYPE> eventSpawns[] = {
        { &gameEventCreature, SPAWNTYPE_CREATURE },
        { &gameEventGameObject, SPAWNTYPE_GAMEOBJECT },
    };

    for (const auto& table : eventSpawns) {
        DbQuery query(*table.first);
        query.AddColumn(table.first->Qualify("eventEntry"));
        query.AddColumn(table.first->Qualify("guid"));

        DbRows rows;

        if (!query.Run(connection, rows, error)) {
            return false;
        }

        for (size_t row = 0; row < rows.GetNumRows(); row++) {
            const int64_t event = rows.GetInt(row, 0);
            const auto found = byKey.find(SpawnKey(table.second, static_cast<uint32_t>(rows.GetInt(row, 1))));

            // In several events: the first stands for them.
            if (event > 0 && found != byKey.end() && !facts[found->second].event) {
                facts[found->second].event = static_cast<int32_t>(event);
            }
        }
    }

    {
        DbQuery query(gameEventPool);
        query.AddColumn(gameEventPool.Qualify("eventEntry"));
        query.AddColumn(gameEventPool.Qualify("pool_entry"));

        DbRows rows;

        if (!query.Run(connection, rows, error)) {
            return false;
        }

        std::map<int64_t, int32_t> poolEvents;

        for (size_t row = 0; row < rows.GetNumRows(); row++) {
            if (rows.GetInt(row, 0) > 0) {
                poolEvents.emplace(rows.GetInt(row, 1), static_cast<int32_t>(rows.GetInt(row, 0)));
            }
        }

        for (SpawnFacts& fact : facts) {
            if (fact.event || fact.pool < 0) {
                continue;
            }

            auto found = poolEvents.find(fact.pool);
            const auto mother = motherPools.find(fact.pool);

            if (found == poolEvents.end() && mother != motherPools.end()) {
                found = poolEvents.find(mother->second);
            }

            if (found != poolEvents.end()) {
                fact.event = found->second;
            }
        }
    }

    // ---- Groups: a pool's spawns, a formation's, or a spawn alone, in the order their first spawn comes.
    {
        std::map<int64_t, uint32_t> poolGroups;
        std::map<int32_t, uint32_t> formationGroups;

        for (uint32_t i = 0; i < this->spawns.size(); i++) {
            const SpawnFacts& fact = facts[i];
            uint32_t group = static_cast<uint32_t>(this->groups.size());

            if (fact.pool >= 0) {
                group = poolGroups.emplace(fact.pool, group).first->second;
            } else if (fact.leader >= 0) {
                group = formationGroups.emplace(fact.leader, group).first->second;
            }

            if (group == this->groups.size()) {
                this->groups.emplace_back();
                this->groups.back().region = 0;
                this->groups.back().folder = -1;
            }

            // A formation's leader first.
            std::vector<uint32_t>& members = this->groups[group].spawns;

            if (fact.pool < 0 && fact.leader == static_cast<int32_t>(i)) {
                members.insert(members.begin(), i);
            } else {
                members.push_back(i);
            }

            this->spawns[i].group = group;
        }
    }

    // ---- Each group's region, folder and name, from its first spawn.
    std::map<std::string, uint32_t, NoCase> regionIndex;
    std::map<std::pair<uint32_t, std::string>, uint32_t> folderIndex;
    std::map<std::pair<uint32_t, std::string>, uint32_t> nameCounts;
    std::vector<std::string> regionOf(this->groups.size());
    std::vector<std::string> folderOf(this->groups.size());

    const char* mapName = WowEditGetMapName(mapId);
    this->m_mapRegion = mapName[0] ? mapName : "Map " + std::to_string(mapId);
    this->m_continent = WowEditIsContinent(mapId);

    for (uint32_t g = 0; g < this->groups.size(); g++) {
        SpawnGroup& group = this->groups[g];
        const Spawn& first = this->spawns[group.spawns.front()];
        const SpawnFacts& fact = facts[group.spawns.front()];
        std::string& region = regionOf[g];
        std::string& folder = folderOf[g];

        if (fact.encounter >= 0) {
            region = encounters[fact.encounter];
        } else {
            region = this->AreaRegion(fact.areaId ? fact.areaId : WowEditGetTerrainArea(first.x, first.y));

            // Gathering nodes together in their zone; the others by type.
            const int32_t skill = first.type == SPAWNTYPE_GAMEOBJECT && fact.category == TYPE_CHEST
                ? WowEditGetLockSkill(fact.lockId) : 0;

            if (skill == LOCKTYPE_HERBALISM) {
                folder = "Herbs";
            } else if (skill == LOCKTYPE_MINING) {
                folder = "Mining";
            } else if (first.type == SPAWNTYPE_GAMEOBJECT && fact.category == TYPE_FISHINGHOLE) {
                folder = "Fishing Pools";
            } else {
                const DbEnum& types = first.type == SPAWNTYPE_CREATURE ? g_creatureTypeNames : g_gameObjectTypeNames;
                const char* typeName = DbEnumFind(types, fact.category);
                folder = typeName ? typeName : "Type " + std::to_string(fact.category);
            }
        }

        // An event's or a phase's spawns in a region of their own beside the place's, not drawn at first: a city's
        // Hallow's End, Winter Veil and Midsummer spawns stand on top of each other and of the city's own.
        const std::string layer = LayerName(fact, events);

        if (!layer.empty()) {
            region += " - " + layer;

            for (uint32_t spawn : group.spawns) {
                this->spawns[spawn].shown = false;
            }
        }

        regionIndex.emplace(region, 0);
    }

    // The regions in order of name.
    for (auto& entry : regionIndex) {
        entry.second = static_cast<uint32_t>(this->regions.size());
        this->regions.emplace_back();
        this->regions.back().name = entry.first;
    }

    for (uint32_t g = 0; g < this->groups.size(); g++) {
        SpawnGroup& group = this->groups[g];
        group.region = regionIndex[regionOf[g]];
        SpawnRegion& region = this->regions[group.region];

        if (!folderOf[g].empty()) {
            const auto key = std::make_pair(group.region, folderOf[g]);
            auto folder = folderIndex.find(key);

            if (folder == folderIndex.end()) {
                folder = folderIndex.emplace(key, static_cast<uint32_t>(this->folders.size())).first;
                this->folders.emplace_back();
                this->folders.back().name = folderOf[g];
                this->folders.back().region = group.region;
                region.folders.push_back(folder->second);
            }

            group.folder = static_cast<int32_t>(folder->second);
            this->folders[folder->second].groups.push_back(g);
        } else {
            region.groups.push_back(g);
        }

        // "Drakkari Deathknight (2) Standing 000": numbered among the groups of that name in the region.
        const Spawn& first = this->spawns[group.spawns.front()];
        const SpawnFacts& fact = facts[group.spawns.front()];
        std::string name = first.name;

        // A pool of several kinds (a zone's herbs: Peacebloom, Silverleaf, Earthroot...) is named after its folder
        // when it is a gathering one, else after the pool.
        for (uint32_t spawn : group.spawns) {
            if (this->spawns[spawn].name != first.name) {
                const auto pool = poolNames.find(fact.pool);
                const bool gathering = folderOf[g] == "Herbs" || folderOf[g] == "Mining" || folderOf[g] == "Fishing Pools";

                if (gathering) {
                    name = folderOf[g];
                } else if (pool != poolNames.end() && !pool->second.empty()) {
                    name = pool->second;
                }

                break;
            }
        }

        name += " (" + std::to_string(group.spawns.size()) + ")";

        if (const char* pose = PoseName(first, fact, fact.pool >= 0)) {
            name += ' ';
            name += pose;
        }

        const uint32_t number = nameCounts[std::make_pair(group.region, name)]++;
        char suffix[16];
        snprintf(suffix, sizeof(suffix), " %03u", number);
        group.name = name + suffix;
    }

    // Folders and groups in order of name.
    const auto byGroupName = [this](uint32_t a, uint32_t b) {
        return NoCase()(this->groups[a].name, this->groups[b].name);
    };

    for (SpawnRegion& region : this->regions) {
        std::sort(region.groups.begin(), region.groups.end(), byGroupName);
        std::sort(region.folders.begin(), region.folders.end(),
            [this](uint32_t a, uint32_t b) { return NoCase()(this->folders[a].name, this->folders[b].name); });
    }

    for (SpawnFolder& folder : this->folders) {
        std::sort(folder.groups.begin(), folder.groups.end(), byGroupName);
    }

    this->m_mapId = mapId;
    return true;
}

// ---- The filter

static bool MatchFrom(const char* text, const char* pattern) {
    // Iterative wildcard match, remembering the last '*' to back up to.
    const char* star = nullptr;
    const char* resume = nullptr;

    while (*text) {
        if (*pattern == '*') {
            star = pattern++;
            resume = text;
        } else if (*pattern == '?'
            || tolower(static_cast<unsigned char>(*pattern)) == tolower(static_cast<unsigned char>(*text))) {
            pattern++;
            text++;
        } else if (star) {
            pattern = star + 1;
            text = ++resume;
        } else {
            return false;
        }
    }

    while (*pattern == '*') {
        pattern++;
    }

    return !*pattern;
}

bool SpawnMatch(const std::string& text, const std::string& pattern) {
    if (pattern.empty()) {
        return true;
    }

    // Anywhere in the text.
    return MatchFrom(text.c_str(), ("*" + pattern + "*").c_str());
}
