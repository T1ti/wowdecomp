#include "PathBuildings.h"
#include <cctype>
#include "PathData.h"
#include "WoW/Source/DB/Rec/DestructibleModelDataRec.h"
#include "WoW/Source/DB/Rec/GameObjectDisplayInfoRec.h"
#include "WoW/Source/DB/WowClientDB.h"

static WowClientDB<DestructibleModelDataRec>* s_destructibleModelDataDB;
static WowClientDB<GameObjectDisplayInfoRec>* s_gameObjectDisplayInfoDB;

void PathBuildingsLoad() {
    if (SFile::FileExists(DestructibleModelDataRec::GetFilename()) && SFile::FileExists(GameObjectDisplayInfoRec::GetFilename())) {
        s_destructibleModelDataDB = new WowClientDB<DestructibleModelDataRec>;
        s_gameObjectDisplayInfoDB = new WowClientDB<GameObjectDisplayInfoRec>;
        s_destructibleModelDataDB->Load(__FILE__, __LINE__);
        s_gameObjectDisplayInfoDB->Load(__FILE__, __LINE__);
    } else {
        PathReport("no DestructibleModelData.dbc: destructible buildings stay intact");
    }
}

void PathBuildingsUnload() {
    delete s_destructibleModelDataDB;
    delete s_gameObjectDisplayInfoDB;
    s_destructibleModelDataDB = nullptr;
    s_gameObjectDisplayInfoDB = nullptr;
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

void PathGetBuildingStates(const char* mapObjName, PATHBUILDING& building) {
    memset(building.states, 0, sizeof(building.states));

    for (int32_t i = 0; s_destructibleModelDataDB && i < s_destructibleModelDataDB->GetNumRecords(); i++) {
        const DestructibleModelDataRec* rec = s_destructibleModelDataDB->GetRecordByIndex(i);

        if (IsStateOf(GetStateName(rec->m_state1WMO), mapObjName)) {
            SStrCopy(building.states[0], GetStateName(rec->m_state1WMO), sizeof(building.states[0]));
            SStrCopy(building.states[1], GetStateName(rec->m_state2WMO), sizeof(building.states[1]));
            SStrCopy(building.states[2], GetStateName(rec->m_state3WMO), sizeof(building.states[2]));
            return;
        }
    }
}
