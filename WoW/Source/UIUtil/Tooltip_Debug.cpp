#include "WoW/Source/DebugFeatures.h"
#include "WoW/Source/Console/ConsoleVar.h"
#include "WoW/Source/Console/IConsole.h"
#include "WoW/Source/DB/DBClient/DBClient.h"
#include "WoW/Source/Net/Types.h"
#include "WoW/Source/Object/ObjectClient/GameObject_C.h"
#include "WoW/Source/Object/ObjectClient/Types.h"
#include "WoW/Source/Object/ObjectClient/Unit_C.h"
#include "WoW/Source/ObjectMgrClient/ObjectMgrClient.h"
#include "WoW/Source/UIUtil/Tooltip.h"
#include "WoW/Source/WowSvcs/WowSvcsClient/ClientServices.h"
#include "Engine/Source/Base/CDataStore.h"
#include "Engine/Source/Frame/CScriptObject.h"
#include "Engine/Source/Storm/H/storm.h"

#ifdef WOWDECOMP_DEBUG_FEATURES

static CVar* s_cvDebugTargetInfo;
static CVar* s_cvShowGUIDs;

// 0.5.3 reference: DebugTargetInfoCallback (0x00402E20).
static bool DebugTargetInfoCallback(CVar* var, const char* oldValue, const char* value, void* arg) {
    ConsoleWrite(SStrToInt(value) ? "Debug target tooltips enabled" : "Debug target tooltips disabled", DEFAULT_COLOR);

    return true;
}

// 0.5.3 reference: DebugShowGUIDsCallback (0x00402E50).
static bool DebugShowGUIDsCallback(CVar* var, const char* oldValue, const char* value, void* arg) {
    ConsoleWrite(SStrToInt(value) ? "GUID tooltips enabled" : "GUID tooltips disabled", DEFAULT_COLOR);

    return true;
}

// The tooltip that last asked the server for a unit's AI state, and the unit: 0.5.3 CGTooltip::m_debugUnit, which the
// 3.3.5 layout has no field for.
static CGTooltip* s_debugTooltip;
static WOWGUID s_debugUnit;

static void RequestDebugAIState(CGTooltip* tooltip, const WOWGUID& guid) {
    CDataStore msg;
    msg.Put(static_cast<uint32_t>(CMSG_DEBUG_AISTATE));
    msg.Put(guid.m_guid);
    msg.Finalize();
    ClientServices::SendPacket(&msg);
    s_debugTooltip = tooltip;
    s_debugUnit = guid;
}

// Debug feature: the showGUIDs tooltip line, under the title's place at the top of unit and game object tooltips.
// 0.5.3 reference: CGTooltip::SetUnit (0x00530890) and CGTooltip::SetObject (0x00530FF0).
void TooltipDebugAddGUID(CGTooltip* tooltip, const WOWGUID& guid) {
    if (s_cvShowGUIDs && s_cvShowGUIDs->m_intValue) {
        char text[32];
        SStrPrintf(text, sizeof(text), "0x%016I64X", guid.m_guid);
        tooltip->AddLine(text, nullptr, 0);
    }
}

// Debug feature: the debugTargetInfo lines of a unit that is not a player: class, health and power, then whatever the
// server answers to CMSG_DEBUG_AISTATE (DebugAIStateHandler).
// 0.5.3 reference: CGTooltip::SetUnit (0x00530890).
void TooltipDebugAddUnitInfo(CGTooltip* tooltip, const WOWGUID& guid) {
    if (!s_cvDebugTargetInfo || !s_cvDebugTargetInfo->m_intValue || guid.IsPlayer()) {
        return;
    }

    CGUnit_C* unit = static_cast<CGUnit_C*>(ClntObjMgrObjectPtr(guid, TYPE_UNIT, __FILE__, __LINE__));

    if (!unit) {
        return;
    }

    const ChrClassesRec* classRec = g_chrClassesDB.GetRecord(unit->m_unit->classId);

    if (classRec) {
        tooltip->AddLine(classRec->m_name_lang, nullptr, 0);
    }

    uint32_t power = unit->m_unit->displayPower;

    if (power < POWER_TYPE::NUM_POWER_TYPES) {
        char text[128];
        SStrPrintf(text, sizeof(text), "Health: %d / %d, Power(%d): %d / %d", unit->m_unit->unitFieldHealth, unit->m_unit->unitFieldMaxhealth, power, unit->m_unit->unitFieldPower[power], unit->m_unit->unitFieldMaxpower[power]);
        tooltip->AddLine(text, nullptr, 0);
    }

    RequestDebugAIState(tooltip, guid);
}

// Debug feature: the debugTargetInfo lines of a game object: its debug status, then the server's answer.
// 0.5.3 reference: CGTooltip::SetObject (0x00530FF0). 0.5.3 also named the object's type (CGameObjectDef::
// NameFromTypeId), of which the port has no counterpart.
void TooltipDebugAddObjectInfo(CGTooltip* tooltip, const WOWGUID& guid) {
    if (!s_cvDebugTargetInfo || !s_cvDebugTargetInfo->m_intValue) {
        return;
    }

    CGGameObject_C* object = static_cast<CGGameObject_C*>(ClntObjMgrObjectPtr(guid, TYPE_GAMEOBJECT, __FILE__, __LINE__));

    if (!object) {
        return;
    }

    const char* status = object->GetDebugStatus();

    if (status) {
        tooltip->AddLine(status, nullptr, 0);
    }

    RequestDebugAIState(tooltip, guid);
}

// Debug feature: server debug message handler for SMSG_DEBUG_AISTATE (0x02F, the same opcode in 0.5.3 and 3.3.5).
// Adds the message's text lines to the game tooltip, if it still is the one that asked about that unit. The payload is
// the 0.5.3 one (guid, line count, lines); 3.3.5 registers no handler for it.
// 0.5.3 reference: DebugAIStateHandler (0x004015D0), registered by 0.5.3 ClientInitializeGame.
int32_t DebugAIStateHandler(void* param, NETMESSAGE msgId, uint32_t time, CDataStore* msg) {
    // 0.5.3 CGGameUI::m_gameTooltip, looked up by name as CGGameUI does.
    CGTooltip* tooltip = static_cast<CGTooltip*>(CScriptObject::GetScriptObjectByName("GameTooltip", CGTooltip::GetObjectType()));
    WOWGUID guid;
    msg->Get(guid.m_guid);

    if (tooltip && (tooltip != s_debugTooltip || guid != s_debugUnit)) {
        tooltip = nullptr;
    }

    int32_t count = 0;
    msg->Get(count);

    // Port: stops at the end of the message, whatever the count says.
    for (int32_t i = 0; i < count && msg->Tell() < msg->Size(); i++) {
        char line[128];
        msg->GetString(line, sizeof(line));

        if (tooltip) {
            tooltip->AddLine(line, nullptr, 0);
        }
    }

    if (tooltip) {
        tooltip->CalculateSize();
        s_debugUnit = WOWGUID();
    }

    return 1;
}

// Debug feature: the debug tooltip CVars. 0.5.3 registered them from ClientRegisterConsoleCommands.
void TooltipDebugInitialize() {
    s_cvDebugTargetInfo = CVar::Register("debugTargetInfo", "Toggle debug target tooltips on or off", CVAR_FLAGS::CVAR_NONE, "0", DebugTargetInfoCallback, CATEGORY_DEBUG, false, nullptr, false);
    s_cvShowGUIDs = CVar::Register("showGUIDs", "Toggle debug GUID tooltips on or off", CVAR_FLAGS::CVAR_NONE, "0", DebugShowGUIDsCallback, CATEGORY_DEBUG, false, nullptr, false);
}

#endif
