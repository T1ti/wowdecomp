#include "PathBuildings.h"
#include <cctype>
#include <cstdio>
#include "PathData.h"
#include "WoW/Source/DB/Rec/DestructibleModelDataRec.h"
#include "WoW/Source/DB/Rec/GameObjectDisplayInfoRec.h"
#include "WoW/Source/DB/WowClientDB.h"
#include "WoW/Source/WorldClient/CMap.h"

static WowClientDB<DestructibleModelDataRec>* s_destructibleModelDataDB;
static WowClientDB<GameObjectDisplayInfoRec>* s_gameObjectDisplayInfoDB;

// A game object of a building; the display is that of the intact model
struct BUILDINGOBJECT {
    C3Vector position; // a spawn's
    int32_t displayId;
    int32_t row; // 0: none
};

static TSGrowableArray<BUILDINGOBJECT> s_spawns;
static TSGrowableArray<BUILDINGOBJECT> s_templates;

static void LoadObjects(const char* map) {
    char name[PATHDATA_MAX_NAME];
    CPathData file;
    SStrPrintf(name, sizeof(name), "World\\Maps\\%s\\%s.buildings", map, map);

    if (!file.Load(name)) {
        return;
    }

    const char* text = reinterpret_cast<const char*>(file.m_data);
    const char* end = text + file.m_size;

    while (text < end) {
        char line[256];
        uint32_t length = 0;

        for (; text < end && *text != '\n'; text++) {
            if (length + 1 < sizeof(line)) {
                line[length++] = *text;
            }
        }

        text++;
        line[length] = 0;
        BUILDINGOBJECT object;

        if (sscanf_s(line, "spawn %f %f %f %d %d", &object.position.x, &object.position.y, &object.position.z, &object.displayId, &object.row) == 5) {
            *s_spawns.New() = object;
        } else if (sscanf_s(line, "template %d %d", &object.displayId, &object.row) == 2) {
            *s_templates.New() = object;
        }
    }
}

void PathBuildingsLoad(const char* map) {
    if (SFile::FileExists(DestructibleModelDataRec::GetFilename()) && SFile::FileExists(GameObjectDisplayInfoRec::GetFilename())) {
        s_destructibleModelDataDB = new WowClientDB<DestructibleModelDataRec>;
        s_gameObjectDisplayInfoDB = new WowClientDB<GameObjectDisplayInfoRec>;
        s_destructibleModelDataDB->Load(__FILE__, __LINE__);
        s_gameObjectDisplayInfoDB->Load(__FILE__, __LINE__);
        LoadObjects(map);
    } else {
        PathReport("no DestructibleModelData.dbc: destructible buildings stay intact");
    }
}

void PathBuildingsUnload() {
    delete s_destructibleModelDataDB;
    delete s_gameObjectDisplayInfoDB;
    s_destructibleModelDataDB = nullptr;
    s_gameObjectDisplayInfoDB = nullptr;
    s_spawns.Clear();
    s_templates.Clear();
}

static const char* GetStateName(int32_t displayId) {
    const GameObjectDisplayInfoRec* info = displayId ? s_gameObjectDisplayInfoDB->GetRecord(displayId) : nullptr;
    const char* extension = info ? SStrChrR(info->m_modelName, '.') : nullptr;

    // A few rows have an M2, which has no floors of its own.
    return extension && !SStrCmpI(extension, ".wmo", STORM_MAX_STR) ? info->m_modelName : "";
}

// The name without directory and extension, and how long it is
static const char* GetBaseName(const char* path, uint32_t& length) {
    const char* name = SStrChrR(path, '\\');
    name = name ? name + 1 : path;
    const char* extension = SStrChrR(name, '.');
    length = static_cast<uint32_t>(extension ? extension - name : SStrLen(name));
    return name;
}

// WG_Gate01C, GuardTower_damaged (of GuardTower_intact), or the intact WMO itself
static bool IsStateOf(const char* stateName, const char* mapObjName) {
    static const char s_intact[] = "_intact";
    static const uint32_t INTACT_LENGTH = sizeof(s_intact) - 1;
    uint32_t stateLength;
    uint32_t length;
    const char* state = GetBaseName(stateName, stateLength);
    const char* name = GetBaseName(mapObjName, length);

    if (length > INTACT_LENGTH && !SStrCmpI(name + length - INTACT_LENGTH, s_intact, INTACT_LENGTH)) {
        length -= INTACT_LENGTH;
    }

    if (!length || stateLength < length || SStrCmpI(state, name, length)) {
        return false;
    }

    const char* rest = state + length;
    uint32_t restLength = stateLength - length;
    return !restLength || (restLength == 1 && isalpha(static_cast<uint8_t>(rest[0]))) || !SStrCmpI(rest, "_d", 2);
}

static bool IsOfModel(const BUILDINGOBJECT& object, const char* mapObjName) {
    const char* name = GetStateName(object.displayId);
    return name[0] && !SStrCmpI(name, mapObjName, STORM_MAX_STR);
}

// The game object that stands for a placement; null when the server has none of its model
static const BUILDINGOBJECT* FindObject(const char* mapObjName, const SMMapObjDef& def) {
    C3Vector position(HALF_WORLD_SIZE - def.pos.z, HALF_WORLD_SIZE - def.pos.x, def.pos.y);
    const BUILDINGOBJECT* found = nullptr;
    float nearest = BUILDING_SPAWN_DISTANCE;

    for (uint32_t i = 0; i < s_spawns.m_count; i++) {
        const BUILDINGOBJECT& object = s_spawns.m_data[i];
        float distance = C3Vector::Distance(object.position, position);

        if (distance < nearest && IsOfModel(object, mapObjName)) {
            nearest = distance;
            found = &object;
        }
    }

    for (uint32_t i = 0; i < s_templates.m_count && !(found && (found->row || nearest < BUILDING_SPAWN_DISTANCE)); i++) {
        const BUILDINGOBJECT& object = s_templates.m_data[i];

        if ((!found || object.row) && IsOfModel(object, mapObjName)) {
            found = &object;
        }
    }

    return found;
}

static const DestructibleModelDataRec* FindRow(const char* mapObjName, const SMMapObjDef& def) {
    if (!s_destructibleModelDataDB) {
        return nullptr;
    }

    const BUILDINGOBJECT* object = FindObject(mapObjName, def);

    if (object) {
        return object->row ? s_destructibleModelDataDB->GetRecord(object->row) : nullptr;
    }

    for (int32_t i = 0; i < s_destructibleModelDataDB->GetNumRecords(); i++) {
        const DestructibleModelDataRec* rec = s_destructibleModelDataDB->GetRecordByIndex(i);

        if (IsStateOf(GetStateName(rec->m_state1WMO), mapObjName)) {
            return rec;
        }
    }

    return nullptr;
}

void PathGetBuildingStates(const char* mapObjName, const SMMapObjDef& def, PATHBUILDING& building) {
    const DestructibleModelDataRec* rec = FindRow(mapObjName, def);
    memset(building.states, 0, sizeof(building.states));

    if (rec) {
        SStrCopy(building.states[0], GetStateName(rec->m_state1WMO), sizeof(building.states[0]));
        SStrCopy(building.states[1], GetStateName(rec->m_state2WMO), sizeof(building.states[1]));
        SStrCopy(building.states[2], GetStateName(rec->m_state3WMO), sizeof(building.states[2]));
    }
}
