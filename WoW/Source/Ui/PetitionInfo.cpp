#include "PetitionInfo.h"
#include "WoW/Source/WowSvcs/WowSvcsClient/ClientServices.h"
#include "Engine/Source/Base/CDataStore.h"
#include "Engine/Source/FrameScript/FrameScript.h"
#include "WoW/Source/DB/DBClient/DBCacheInstances.h"
#include "WoW/Source/Game/GameClient/NameCache.h"
#include "WoW/Source/Object/CGPetition.h"
#include "WoW/Source/ObjectMgrClient/ObjectMgrClient.h"
#include "WoW/Source/Ui/GameUI.h"
#include "WoW/Source/Ui/ScriptEvents.h"
#include "WoW/Source/Ui/Types.h"
#include <cstdint>
#include "Engine/Source/FrameScript/FrameScript_Object.h"
#include "WoW/Source/Object/ObjectClient/Player_C.h"
#include "Engine/Source/lua-5.1/src/lua.h"
#include "Engine/Source/lua-5.1/src/lauxlib.h"
#include "WoW/Source/Net/Types.h"
#include "WoW/Source/Object/Unit.h"
#include "WoW/Source/Object/ObjectClient/Unit_C.h"
#include "WoW/Source/Ui/GuildRegistrar.h"

// STATIC: 0x00C22B20
WOWGUID CGPetitionInfo::m_petitionGUID;

// STATIC: 0x00C22B28
WOWGUID CGPetitionInfo::m_petitionItem;

// STATIC: 0x00C22B30
uint32_t CGPetitionInfo::m_petitionId;

// STATIC: 0x00C22B34
int32_t CGPetitionInfo::m_signed;

// STATIC: 0x00C22B38
uint32_t CGPetitionInfo::m_numPetitionNames;

// STATIC: 0x00C22B3C
int32_t CGPetitionInfo::m_pendingNameQueries;

// STATIC: 0x00C22B40
CGPetition* CGPetitionInfo::m_petition;

// STATIC: 0x00C22B44
TSGrowableArray<PetitionSignerInfo> CGPetitionInfo::m_signers;

// VERIFY: 81bb7d5a auto
// OFFSET: 0x005CEA00
int32_t Packet_SMSG_OFFER_PETITION_ERROR(void* param, NETMESSAGE msgId, uint32_t time, CDataStore* msg) {
    WOWGUID guid;
    msg->Get(guid.m_guid);
    WOWGUID none = WOWGUID();
    NameCache* name = g_nameDBCache.GetRecord(guid.m_guid, none, nullptr, nullptr, false);

    if (name) {
        CGGameUI::DisplayError(ERR_ALREADY_IN_ARENA_TEAM_S, name->m_name);
    }

    return 1;
}

// VERIFY: 48b05410 auto
// OFFSET: 0x005CEA60
void CGPetitionInfo::SetPetitionStats(int32_t id) {
    if (CGPetitionInfo::m_petitionId != id) {
        return;
    }

    WOWGUID none = WOWGUID();
    CGPetitionInfo::m_petition = g_petitionCache.GetRecord(id, none, nullptr, nullptr, false);

    if (!CGPetitionInfo::m_pendingNameQueries && CGPetitionInfo::m_petition) {
        FrameScript_SignalEvent(SCRIPT_EVENT_PETITION_SHOW, nullptr);
    }
}

// VERIFY: 4cd799fe auto
// OFFSET: 0x005CEBF0
void SignatureNameQueryCallback(int32_t id, const WOWGUID& guid, void* param, bool success) {
    if (CGPetitionInfo::m_pendingNameQueries && !--CGPetitionInfo::m_pendingNameQueries && CGPetitionInfo::m_petition) {
        FrameScript_SignalEvent(SCRIPT_EVENT_PETITION_SHOW, nullptr);
    }
}

// VERIFY: 8d5349d7 auto
// OFFSET: 0x005CEC20
void PetitionQueryCallback(int32_t id, const WOWGUID& guid, void* param, bool success) {
    if (success) {
        CGPetitionInfo::SetPetitionStats(id);
    }
}

// VERIFY: a4620e5c auto
// OFFSET: 0x005CEC40
void CGPetitionInfo::InitializeGame() {
    ClientServices::SetMessageHandler(SMSG_OFFER_PETITION_ERROR, Packet_SMSG_OFFER_PETITION_ERROR, nullptr);
}

// VERIFY: 9b0171ce auto
// OFFSET: 0x005CEC60
void CGPetitionInfo::ClearSignatures() {
    if (CGPetitionInfo::m_pendingNameQueries) {
        for (uint32_t i = 0; i < CGPetitionInfo::m_numPetitionNames; i++) {
            g_nameDBCache.CancelCallback(CGPetitionInfo::m_signers.m_data[i].guid.m_guid, SignatureNameQueryCallback, nullptr);
        }
    }

    CGPetitionInfo::m_numPetitionNames = 0;
    CGPetitionInfo::m_pendingNameQueries = 0;
}

// VERIFY: 1e070bc4 manual
// OFFSET: 0x005CEEF0
void CGPetitionInfo::SetPetition(WOWGUID petition, int32_t id, WOWGUID item) {
    if (CGPetitionInfo::m_petitionGUID) {
        if (!CGPetitionInfo::m_signed && CGPetitionInfo::m_petition && CGPetitionInfo::m_petition->m_ownerGuid != ClntObjMgrGetActivePlayer()) {
            CDataStore msg;
            msg.Put(static_cast<uint32_t>(MSG_PETITION_DECLINE));
            msg.Put(CGPetitionInfo::m_petitionGUID.m_guid);
            msg.Finalize();
            ClientServices::Send2(&msg);
        }

        CGPetitionInfo::ClearSignatures();
        CGPetitionInfo::m_petitionGUID = WOWGUID();
        CGPetitionInfo::m_petitionItem = WOWGUID();
        FrameScript_SignalEvent(SCRIPT_EVENT_PETITION_CLOSED, nullptr);
    }

    CGPetitionInfo::m_petitionItem = item;
    CGPetitionInfo::m_petitionGUID = petition;
    CGPetitionInfo::m_petitionId = id;

    if (petition) {
        CGPetitionInfo::m_petition = g_petitionCache.GetRecord(id, petition, PetitionQueryCallback, nullptr, false);
        CGPetitionInfo::m_signed = 0;
    } else {
        CGPetitionInfo::m_petition = nullptr;
        CGPetitionInfo::m_signed = 0;
    }
}

// VERIFY: 0a010502 manual
// OFFSET: 0x005CF580
void CGPetitionInfo::EnterWorld() {
    CGPetitionInfo::m_petitionGUID = WOWGUID{ 0 };
    CGPetitionInfo::m_petitionItem = WOWGUID{ 0 };
    CGPetitionInfo::m_petitionId = 0;
    CGPetitionInfo::m_numPetitionNames = 0;
    CGPetitionInfo::m_pendingNameQueries = 0;
    CGPetitionInfo::m_petition = nullptr;
    CGPetitionInfo::m_signers.SetCount(10);
}

// VERIFY: 8452d77d auto
// OFFSET: 0x005CE9F0
void CGPetitionInfo::ShutdownGame() {
    ClientServices::ClearMessageHandler(SMSG_OFFER_PETITION_ERROR);
}

// VERIFY: c20958fb auto
// OFFSET: 0x005CF650
void CGPetitionInfo::SetSignatures(uint8_t count, const WOWGUID* guids, const uint32_t* choices) {
    CGPetitionInfo::ClearSignatures();

    if (CGPetitionInfo::m_signers.m_count < count) {
        CGPetitionInfo::m_signers.SetCount(count);
    }

    CGPetitionInfo::m_numPetitionNames = count;

    for (uint32_t i = 0; i < count; i++) {
        CGPetitionInfo::m_signers.m_data[i].guid = guids[i];
        CGPetitionInfo::m_signers.m_data[i].unused_0008 = choices[i];

        if (!g_nameDBCache.GetRecord(guids[i].m_guid, guids[i], SignatureNameQueryCallback, nullptr, false)) {
            CGPetitionInfo::m_pendingNameQueries++;
        }
    }

    if (!CGPetitionInfo::m_pendingNameQueries && CGPetitionInfo::m_petition) {
        FrameScript_SignalEvent(SCRIPT_EVENT_PETITION_SHOW, nullptr);
    }
}

// VERIFY: 3e6bcccf manual
// OFFSET: 0x005CF710
void CGPetitionInfo::AddSignature(WOWGUID petition, WOWGUID signer) {
    uint32_t count = CGPetitionInfo::m_numPetitionNames;

    for (uint32_t i = 0; i < count; i++) {
        if (CGPetitionInfo::m_signers.m_data[i].guid == signer) {
            return;
        }
    }

    if (CGPetitionInfo::m_numPetitionNames == CGPetitionInfo::m_signers.Count()) {
        CGPetitionInfo::m_signers.SetCount(CGPetitionInfo::m_signers.Count() + 1);
    }

    CGPetitionInfo::m_signers.m_data[CGPetitionInfo::m_numPetitionNames].guid = signer;
    CGPetitionInfo::m_numPetitionNames++;
    NameCache* name = g_nameDBCache.GetRecord(signer.m_guid, signer, SignatureNameQueryCallback, nullptr, false);

    if (name) {
        CGGameUI::DisplayError(ERR_PETITION_SIGNED_S, name->m_name);
    } else {
        CGPetitionInfo::m_pendingNameQueries++;
    }

    if (!CGPetitionInfo::m_pendingNameQueries && CGPetitionInfo::m_petition) {
        FrameScript_SignalEvent(SCRIPT_EVENT_PETITION_SHOW, nullptr);
    }
}

// VERIFY: 3777712c auto
// OFFSET: 0x005CF610
void CGPetitionInfo::LeaveWorld() {
    CGPetitionInfo::m_signers.Clear();
}

// VERIFY: b24a9953 manual
// OFFSET: 0x005CEAC0
static int32_t Script_GetNumPetitionNames(lua_State* L) {
    lua_pushnumber(L, CGPetitionInfo::m_numPetitionNames);
    return 1;
}

// VERIFY: 7299a8b6 manual
// OFFSET: 0x005CF140
static int32_t Script_SignPetition(lua_State* L) {
    uint8_t slot = 1;

    if (lua_isnumber(L, 1)) {
        slot = static_cast<uint8_t>(lua_tonumber(L, 1));
    }

    WOWGUID petition = CGPetitionInfo::m_petitionGUID;

    if (petition) {
        CDataStore msg;
        msg.Put(static_cast<uint32_t>(CMSG_PETITION_SIGN));
        msg.Put(petition.m_guid);
        msg.Put(slot);
        msg.Finalize();
        ClientServices::Send2(&msg);
        CGPetitionInfo::m_signed = 1;
    }

    return 0;
}

// VERIFY: 5cff31d5 manual
// OFFSET: 0x005CF040
static int32_t Script_CanSignPetition(lua_State* L) {
    CGPetition* petition = CGPetitionInfo::m_petition;
    BOOL canSign = 1;

    if (petition) {
        if (petition->m_staticType == CGPetition::STATIC_TYPE_GUILD || petition->m_staticType == CGPetition::STATIC_TYPE_ARENA) {
            CGPlayer_C* player = static_cast<CGPlayer_C*>(ClntObjMgrObjectPtr(ClntObjMgrGetActivePlayer(), TYPE_PLAYER, __FILE__, __LINE__));

            if ((petition->m_staticType == CGPetition::STATIC_TYPE_GUILD && player && player->m_player->playerGuildid) || static_cast<int32_t>(CGPetitionInfo::m_numPetitionNames) >= static_cast<int32_t>(petition->m_maxSignatures)) {
                canSign = 0;
            }
        }

        if (petition->m_ownerGuid == ClntObjMgrGetActivePlayer() || !canSign) {
            lua_pushnil(L);
            return 1;
        }
    }

    for (uint32_t i = 0; i < CGPetitionInfo::m_numPetitionNames; i++) {
        PetitionSignerInfo* signer = i < CGPetitionInfo::m_numPetitionNames ? &CGPetitionInfo::m_signers.m_data[i] : nullptr;

        if (signer && signer->guid == ClntObjMgrGetActivePlayer()) {
            lua_pushnil(L);
            return 1;
        }
    }

    lua_pushnumber(L, 1.0);
    return 1;
}

// VERIFY: 4b99a298 auto
// OFFSET: 0x005CF020
static int32_t Script_ClosePetition(lua_State* L) {
    CGPetitionInfo::SetPetition(WOWGUID(), 0, WOWGUID());
    return 0;
}

// VERIFY: e8056899 manual
// OFFSET: 0x005CECE0
static int32_t Script_GetPetitionInfo(lua_State* L) {
    CGPetition* petition = CGPetitionInfo::m_petition;

    if (!petition) {
        lua_pushnil(L);
        lua_pushnil(L);
        lua_pushnil(L);
        lua_pushnumber(L, 0.0);
        lua_pushnil(L);
        lua_pushnil(L);
        lua_pushnumber(L, 0.0);
        return 7;
    }

    if (petition->m_staticType == CGPetition::STATIC_TYPE_GUILD) {
        lua_pushstring(L, "guild");
    } else if (petition->m_staticType == CGPetition::STATIC_TYPE_ARENA) {
        lua_pushstring(L, "arena");
    } else {
        lua_pushstring(L, "other");
    }

    lua_pushstring(L, petition->m_title);
    lua_pushstring(L, petition->m_bodyText);
    lua_pushnumber(L, petition->m_maxSignatures);
    WOWGUID none = WOWGUID();
    NameCache* name = g_nameDBCache.GetRecord(petition->m_ownerGuid.m_guid, none, nullptr, nullptr, false);

    if (name) {
        lua_pushstring(L, name->m_name);
    } else {
        lua_pushnil(L);
    }

    if (petition->m_ownerGuid == ClntObjMgrGetActivePlayer()) {
        lua_pushnumber(L, 1.0);
    } else {
        lua_pushnil(L);
    }

    lua_pushnumber(L, petition->m_minSignatures);
    return 7;
}

// VERIFY: c92110d9 auto
// OFFSET: 0x005CEE30
static int32_t Script_GetPetitionNameInfo(lua_State* L) {
    if (!lua_isnumber(L, 1)) {
        luaL_error(L, "Usage: GetPetitionNameInfo(index)");
        return 0;
    }

    uint32_t index = static_cast<uint32_t>(lua_tonumber(L, 1)) - 1;
    NameCache* name = nullptr;

    if (index < CGPetitionInfo::m_numPetitionNames) {
        PetitionSignerInfo* signer = &CGPetitionInfo::m_signers.m_data[index];

        if (signer) {
            WOWGUID none = WOWGUID();
            name = g_nameDBCache.GetRecord(signer->guid.m_guid, none, nullptr, nullptr, false);
        }
    }

    if (name) {
        lua_pushstring(L, name->m_name);
        return 1;
    }

    lua_pushnil(L);
    return 1;
}

// VERIFY: 9fd1ab6e manual
// OFFSET: 0x005CF220
static int32_t Script_OfferPetition(lua_State* L) {
    WOWGUID petitionGuid = CGPetitionInfo::m_petitionGUID;

    if (!petitionGuid || !CGGameUI::m_lockedTarget) {
        return 0;
    }

    CGPlayer_C* player = ClntObjMgrGetActivePlayerObj();

    if (!player) {
        return 0;
    }

    CGPetition* petition = CGPetitionInfo::m_petition;

    if (!petition) {
        return 0;
    }

    CGUnit_C* target = static_cast<CGUnit_C*>(ClntObjMgrObjectPtr(CGGameUI::m_lockedTarget, TYPE_UNIT, __FILE__, __LINE__));

    if (!target) {
        CGGameUI::DisplayError(ERR_OUT_OF_RANGE);
        return 0;
    }

    if (!target->IsA(TYPE_PLAYER)) {
        return 0;
    }

    if (player == target) {
        CGGameUI::DisplayError(ERR_PETITION_CREATOR);
        return 0;
    }

    if (!player->CanCooperate(target)) {
        CGGameUI::DisplayError(ERR_GUILD_NOT_ALLIED);
        return 0;
    }

    if (!petition->m_staticType && static_cast<CGPlayer_C*>(target)->m_player->playerGuildid) {
        CGGameUI::DisplayError(ERR_ALREADY_IN_GUILD_S, target->GetUnitName(nullptr, 1));
        return 0;
    }

    int32_t minLevel = petition->m_allowedMinLevel;

    if (minLevel > 0 && target->m_unit->unitFieldLevel < minLevel) {
        CGGameUI::DisplayError(ERR_ARENA_TEAM_TARGET_TOO_LOW_S, target->GetUnitName(nullptr, 1));
        return 0;
    }

    int32_t maxLevel = petition->m_allowedMaxLevel;

    if (maxLevel > 0 && target->m_unit->unitFieldLevel > maxLevel) {
        CGGameUI::DisplayError(ERR_ARENA_TEAM_TARGET_TOO_HIGH_S, target->GetUnitName(nullptr, 1));
        return 0;
    }

    CDataStore msg;
    msg.Put(static_cast<uint32_t>(CMSG_OFFER_PETITION));

    if (petition->m_staticType == CGPetition::STATIC_TYPE_ARENA) {
        msg.Put(static_cast<uint32_t>(petition->m_minSignatures + 1));
    } else {
        msg.Put(static_cast<uint32_t>(0));
    }

    msg.Put(petitionGuid.m_guid);
    msg.Put(target->m_obj->m_guid.m_guid);
    msg.Finalize();
    ClientServices::Send2(&msg);
    CGGameUI::DisplayError(ERR_PETITION_OFFERED_S, target->GetUnitName(nullptr, 1));
    return 0;
}

// VERIFY: d967f9f8 auto
// OFFSET: 0x005CF450
static int32_t Script_RenamePetition(lua_State* L) {
    if (!lua_isstring(L, 1)) {
        luaL_error(L, "Usage(RenamePetition(\"name\")");
        return 0;
    }

    WOWGUID petition = CGPetitionInfo::m_petitionGUID;

    if (!petition) {
        return 0;
    }

    const char* name = lua_tolstring(L, 1, nullptr);

    if (CGGuildRegistrar::ValidateAndReportGuildName(name)) {
        CDataStore msg;
        msg.Put(static_cast<uint32_t>(MSG_PETITION_RENAME));
        msg.Put(petition.m_guid);
        msg.PutString(name);
        msg.Finalize();
        ClientServices::Send2(&msg);
    }

    return 0;
}

// STATIC: 0x00AD0A60
static FrameScript_Method s_ScriptFunctions[] = {
    { "ClosePetition", &Script_ClosePetition },
    { "GetPetitionInfo", &Script_GetPetitionInfo },
    { "GetNumPetitionNames", &Script_GetNumPetitionNames },
    { "GetPetitionNameInfo", &Script_GetPetitionNameInfo },
    { "CanSignPetition", &Script_CanSignPetition },
    { "SignPetition", &Script_SignPetition },
    { "OfferPetition", &Script_OfferPetition },
    { "RenamePetition", &Script_RenamePetition },
};

// VERIFY: 6bda2f35 auto
// OFFSET: 0x005CEB00
void PetitionInfoRegisterScriptFunctions() {
    for (uint32_t i = 0; i < sizeof(s_ScriptFunctions) / sizeof(s_ScriptFunctions[0]); i++) {
        FrameScript_RegisterFunction(s_ScriptFunctions[i].name, s_ScriptFunctions[i].method);
    }
}

// VERIFY: 92e8a70d auto
// OFFSET: 0x005CEB30
void PetitionInfoUnregisterScriptFunctions() {
    for (uint32_t i = 0; i < sizeof(s_ScriptFunctions) / sizeof(s_ScriptFunctions[0]); i++) {
        FrameScript_UnregisterFunction(s_ScriptFunctions[i].name);
    }
}
