#include "StableInfo.h"
#include <cstring>
#include "WoW/Source/WowSvcs/WowSvcsClient/ClientServices.h"
#include "Engine/Source/FrameScript/FrameScript.h"
#include "WoW/Source/Ui/GameUI.h"
#include "WoW/Source/Ui/Types.h"
#include "Engine/Source/Base/CDataStore.h"
#include "Engine/Source/Storm/H/storm.h"
#include "WoW/Source/Magic/MagicClient/SpellEnums.h"
#include "WoW/Source/Magic/MagicClient/Spell_C.h"
#include "WoW/Source/Object/ObjectClient/Player_C.h"
#include "WoW/Source/ObjectMgrClient/ObjectMgrClient.h"
#include <cstdint>
#include "Engine/Source/FrameScript/FrameScript_Object.h"
#include "Engine/Source/lua-5.1/src/lua.h"
#include "Engine/Source/lua-5.1/src/lauxlib.h"
#include "WoW/Source/DB/DBClient/DBClient.h"
#include "WoW/Source/DB/DBClient/DBCacheInstances.h"
#include "WoW/Source/DB/Rec/CreatureFamilyRec.h"
#include "WoW/Source/DB/Rec/ItemPetFoodRec.h"
#include "WoW/Source/DB/Rec/TalentTabRec.h"
#include "WoW/Source/DB/Rec/StableSlotPricesRec.h"
#include "WoW/Source/Object/CreatureStats.h"
#include "WoW/Source/Object/Unit.h"
#include "WoW/Source/Ui/CharacterModelBase.h"
#include "WoW/Source/Ui/PetInfo.h"
#include "WoW/Source/WowServices/WDataStore.h"

// STATIC: 0x00C0F480
StablePetInfo CGStableInfo::m_pets[6];

// STATIC: 0x00C0F6C0
WOWGUID CGStableInfo::m_stableMaster;

// STATIC: 0x00C0F6C8
uint32_t CGStableInfo::m_numPets;

// STATIC: 0x00C0F6CC
int32_t CGStableInfo::m_numSlots;

// STATIC: 0x00C0F6D0
int32_t CGStableInfo::m_selectedPet;

// VERIFY: ac9cd9fe manual
// OFFSET: 0x005A11A0
int32_t Packet_MSG_LIST_STABLED_PETS(void* param, NETMESSAGE msgId, uint32_t time, CDataStore* msg) {
    WOWGUID master;
    msg->Get(master.m_guid);
    WOWGUID npc = master;

    if (CGStableInfo::m_stableMaster != npc) {
        CGGameUI::SetInteractTarget(npc);
        CGStableInfo::m_stableMaster = npc;
    }

    CGStableInfo::m_selectedPet = 0;
    uint8_t numPets;
    uint8_t numSlots;
    msg->Get(numPets);
    msg->Get(numSlots);
    CGStableInfo::m_numPets = numPets;
    CGStableInfo::m_numSlots = numSlots;
    memset(&CGStableInfo::m_pets[0], 0, sizeof(CGStableInfo::m_pets[0]));

    for (uint32_t i = 0; i < CGStableInfo::m_numPets; i++) {
        StablePetInfo& pet = CGStableInfo::m_pets[i + 1];
        msg->Get(pet.m_petNumber);
        msg->Get(reinterpret_cast<uint32_t&>(pet.m_entry));
        msg->Get(pet.m_level);
        msg->GetString(pet.m_name, sizeof(pet.m_name));
        msg->Get(reinterpret_cast<uint8_t&>(pet.m_state));

        if (!(pet.m_state & STABLE_PET_STATE_STABLED)) {
            CGStableInfo::m_pets[0].m_entry = pet.m_entry;
            CGStableInfo::m_pets[0].m_petNumber = pet.m_petNumber;
            CGStableInfo::m_pets[0].m_level = pet.m_level;
            CGStableInfo::m_pets[0].m_state = pet.m_state;
            SStrCopy(CGStableInfo::m_pets[0].m_name, pet.m_name, sizeof(CGStableInfo::m_pets[0].m_name));
            CGStableInfo::m_numPets--;
            i--;
        }
    }

    FrameScript_SignalEvent(SCRIPT_EVENT_PET_STABLE_SHOW, nullptr);
    return 1;
}

// VERIFY: 03f68cbf manual
// OFFSET: 0x005A17F0
int32_t Packet_SMSG_STABLE_RESULT(void* param, NETMESSAGE msgId, uint32_t time, CDataStore* msg) {
    STABLE_RESULT result;
    msg->Get(reinterpret_cast<uint8_t&>(result));

    switch (result) {
        case STABLE_RESULT_NOT_ENOUGH_MONEY:
            CGGameUI::DisplayError(ERR_NOT_ENOUGH_MONEY);
            return 1;

        case STABLE_RESULT_SLOT_BOUGHT:
            CGStableInfo::m_numSlots++;

        case STABLE_RESULT_UNKNOWN_8:
        case STABLE_RESULT_UNKNOWN_9: {
            CGPlayer_C* player = ClntObjMgrGetActivePlayerObj();

            if (CGStableInfo::m_stableMaster || (player && player->HasAuraEffect(SPELL_AURA_OPEN_STABLE))) {
                CDataStore list;
                list.Put(static_cast<uint32_t>(MSG_LIST_STABLED_PETS));
                list.Put(CGStableInfo::m_stableMaster.m_guid);
                list.Finalize();
                ClientServices::Send2(&list);
            }

            return 1;
        }

        case STABLE_RESULT_UNKNOWN_11:
            FrameScript_SignalEvent(SCRIPT_EVENT_PET_STABLE_UPDATE, nullptr);
            return 1;

        case STABLE_RESULT_CANT_CONTROL_EXOTIC:
            Spell_C_PetTameFailure(PET_TAME_FAILURE::PET_TAME_CANT_CONTROL_EXOTIC);
            return 1;
    }

    return 1;
}

// VERIFY: da4c52c5 auto
// OFFSET: 0x005A1ED0
void CGStableInfo::InitializeGame() {
    ClientServices::SetMessageHandler(MSG_LIST_STABLED_PETS, Packet_MSG_LIST_STABLED_PETS, nullptr);
    ClientServices::SetMessageHandler(SMSG_STABLE_RESULT, Packet_SMSG_STABLE_RESULT, nullptr);
}

// VERIFY: 83895cc1 auto
// OFFSET: 0x005A0F10
void CGStableInfo::CloseStables(bool force) {
    if (!CGStableInfo::m_stableMaster && !force) {
        return;
    }

    CGGameUI::ClearInteractTarget(CGStableInfo::m_stableMaster, 0);
    CGStableInfo::m_stableMaster = WOWGUID();
    FrameScript_SignalEvent(SCRIPT_EVENT_PET_STABLE_CLOSED, nullptr);
}

// VERIFY: b8be7ac2 manual
// OFFSET: 0x0050F500
StablePetInfo* CGStableInfo::GetPet(uint32_t index) {
    if (index >= CGStableInfo::m_numPets) {
        return nullptr;
    }

    return &CGStableInfo::m_pets[index + 1];
}

// VERIFY: c546b46a auto
// OFFSET: 0x005A0E00
void CGStableInfo::SelectPet(uint32_t index) {
    if (index == static_cast<uint32_t>(-1)) {
        CGStableInfo::m_selectedPet = -1;
    } else if (index >= CGStableInfo::m_numPets) {
        CGStableInfo::m_selectedPet = 0;
    } else {
        CGStableInfo::m_selectedPet = CGStableInfo::m_pets[index + 1].m_petNumber;
    }
}

// VERIFY: 809d7448 auto
// OFFSET: 0x005A0E40
int32_t CGStableInfo::GetSelectedPetIndex() {
    if (CGStableInfo::m_selectedPet == -1) {
        return -1;
    }

    if (!CGStableInfo::m_selectedPet) {
        return -2;
    }

    for (uint32_t i = 0; i < CGStableInfo::m_numPets; i++) {
        if (CGStableInfo::m_pets[i + 1].m_petNumber == static_cast<uint32_t>(CGStableInfo::m_selectedPet)) {
            return i;
        }
    }

    return -2;
}

// VERIFY: 083d15c1 auto
// OFFSET: 0x005A0EC0
void CGStableInfo::EnterWorld() {
    CGStableInfo::m_stableMaster = WOWGUID{ 0 };
    CGStableInfo::m_numPets = 0;
    CGStableInfo::m_numSlots = 0;
    CGStableInfo::m_selectedPet = 0;
    memset(&CGStableInfo::m_pets[0], 0, sizeof(CGStableInfo::m_pets[0]));
}

// VERIFY: c3ced28b auto
// OFFSET: 0x005A0EF0
void CGStableInfo::ShutdownGame() {
    ClientServices::ClearMessageHandler(MSG_LIST_STABLED_PETS);
    ClientServices::ClearMessageHandler(SMSG_STABLE_RESULT);
}

// VERIFY: 37d7284c auto
// OFFSET: 0x005A1160
void CGStableInfo::LeaveWorld() {
    CGStableInfo::CloseStables(false);
}

// VERIFY: 79ef9242 auto
// OFFSET: 0x005A0E80
static void CreatureStatsCallback(int32_t id, const WOWGUID& guid, void* param, bool success) {
    if (success) {
        FrameScript_SignalEvent(SCRIPT_EVENT_PET_STABLE_UPDATE, nullptr);
    }
}

// VERIFY: 578484fe auto
// OFFSET: 0x005A0EA0
static void CreatureStatsSelectCallback(int32_t id, const WOWGUID& guid, void* param, bool success) {
    if (success) {
        FrameScript_SignalEvent(SCRIPT_EVENT_PET_STABLE_UPDATE_PAPERDOLL, nullptr);
    }
}

// VERIFY: e307d8b0 manual
// OFFSET: 0x005A0F60
static int32_t Script_GetNumStablePets(lua_State* L) {
    lua_pushnumber(L, static_cast<int32_t>(CGStableInfo::m_numPets));
    return 1;
}

// VERIFY: 25cd41b2 manual
// OFFSET: 0x005A0FA0
static int32_t Script_GetNumStableSlots(lua_State* L) {
    lua_pushnumber(L, CGStableInfo::m_numSlots);
    return 1;
}

// VERIFY: ef5dfe07 auto
// OFFSET: 0x005A0FE0
static int32_t Script_PickupStablePet(lua_State* L) {
    if (!lua_isnumber(L, 1)) {
        luaL_error(L, "Usage: PickupStablePet(index)");
        return 0;
    }

    int32_t index = static_cast<int32_t>(lua_tonumber(L, 1)) - 1;
    StablePetInfo* pet = index >= 0 ? (static_cast<uint32_t>(index) >= CGStableInfo::m_numPets ? nullptr : &CGStableInfo::m_pets[index + 1]) : &CGStableInfo::m_pets[0];

    if (pet && pet->m_petNumber) {
        CGGameUI::SetCursorPet(index);
    }

    return 0;
}

// VERIFY: 257f7f1f auto
// OFFSET: 0x005A1060
static int32_t Script_GetSelectedStablePet(lua_State* L) {
    lua_pushnumber(L, CGStableInfo::GetSelectedPetIndex() + 1);
    return 1;
}

// VERIFY: 7667c9c1 auto
// OFFSET: 0x005A1090
static int32_t Script_IsAtStableMaster(lua_State* L) {
    if (CGStableInfo::m_stableMaster) {
        lua_pushboolean(L, 1);
    } else {
        lua_pushboolean(L, 0);
    }

    return 1;
}

// VERIFY: cea8f24c manual
// OFFSET: 0x005A1330
static int32_t Script_GetStablePetInfo(lua_State* L) {
    if (!lua_isnumber(L, 1)) {
        luaL_error(L, "Usage: GetStablePetInfo(index)");
        return 0;
    }

    int32_t index = static_cast<int32_t>(lua_tonumber(L, 1)) - 1;
    StablePetInfo* pet = index >= 0 ? (static_cast<uint32_t>(index) >= CGStableInfo::m_numPets ? nullptr : &CGStableInfo::m_pets[index + 1]) : &CGStableInfo::m_pets[0];
    CreatureFamilyRec* family = nullptr;

    if (pet) {
        WOWGUID requester = ClntObjMgrGetActivePlayer();
        CreatureStats_C* stats = g_creatureDBCache.GetRecord(pet->m_entry, requester, &CreatureStatsCallback, nullptr, false);

        if (stats) {
            family = g_creatureFamilyDB.GetRecord(stats->m_family);
        }
    }

    if (!family) {
        lua_pushnil(L);
        lua_pushnil(L);
        lua_pushnumber(L, 0.0);
        return 3;
    }

    lua_pushstring(L, family->m_iconFile);
    lua_pushstring(L, pet->m_name);
    lua_pushnumber(L, pet->m_level);
    lua_pushstring(L, family->m_name);

    if (family->m_petTalentType < 0) {
        return 4;
    }

    for (int32_t i = 0; i < g_talentTabDB.GetNumRecords(); i++) {
        TalentTabRec* tab = g_talentTabDB.GetRecordByIndex(i);

        if ((1 << family->m_petTalentType) & tab->m_categoryEnumID) {
            lua_pushstring(L, tab->m_name);
            return 5;
        }
    }

    return 4;
}

// VERIFY: c2ffaa4d auto
// OFFSET: 0x005A14D0
static int32_t Script_GetNextStableSlotCost(lua_State* L) {
    StableSlotPricesRec* price = g_stableSlotPricesDB.GetRecord(CGStableInfo::m_numSlots + 1);
    lua_pushnumber(L, price ? price->m_cost : 0);
    return 1;
}

// VERIFY: 75685864 auto
// OFFSET: 0x005A1530
static int32_t Script_SetPetStablePaperdoll(lua_State* L) {
    if (lua_type(L, 1) != LUA_TTABLE) {
        luaL_error(L, "Usage: SetPetStablePaperdoll(characterModel)");
        return 0;
    }

    lua_rawgeti(L, 1, 0);
    CGCharacterModelBase* model = static_cast<CGCharacterModelBase*>(lua_touserdata(L, -1));
    lua_settop(L, -2);

    if (!model) {
        luaL_error(L, "SetPetStablePaperdoll(): Couldn't find 'this' in frame object");
        return 0;
    }

    if (!model->IsA(CGCharacterModelBase::GetObjectType())) {
        luaL_error(L, "SetPetStablePaperdoll(): Wrong object type, expected frame");
        return 0;
    }

    int32_t selected = CGStableInfo::GetSelectedPetIndex();
    const CreatureStats_C* stats;

    if (selected == -1) {
        CGUnit_C* pet = static_cast<CGUnit_C*>(ClntObjMgrObjectPtr(CGPetInfo::GetPet(0), TYPE_UNIT, __FILE__, __LINE__));

        if (pet && pet->CanGainXP() && pet->m_stats) {
            stats = pet->m_stats;
        } else {
            WOWGUID requester = ClntObjMgrGetActivePlayer();
            stats = g_creatureDBCache.GetRecord(CGStableInfo::m_pets[0].m_entry, requester, &CreatureStatsSelectCallback, nullptr, false);
        }
    } else {
        if (selected < 0) {
            return 0;
        }

        StablePetInfo* info = CGStableInfo::GetPet(selected);

        if (!info) {
            return 0;
        }

        WOWGUID requester = ClntObjMgrGetActivePlayer();
        stats = g_creatureDBCache.GetRecord(info->m_entry, requester, &CreatureStatsSelectCallback, nullptr, false);
    }

    if (stats) {
        model->SetCreature(stats);
    }

    return 0;
}

// VERIFY: 9aaf1241 manual
// OFFSET: 0x005A16A0
static int32_t Script_GetStablePetFoodTypes(lua_State* L) {
    int32_t count = 0;

    if (!lua_isnumber(L, 1)) {
        luaL_error(L, "Usage: GetStablePetInfo(index)");
        return 0;
    }

    int32_t number = static_cast<int32_t>(lua_tonumber(L, 1));
    StablePetInfo* pet;

    if (number) {
        uint32_t index = number - 1;

        if (index >= CGStableInfo::m_numPets) {
            return count;
        }

        pet = &CGStableInfo::m_pets[index + 1];
    } else {
        pet = &CGStableInfo::m_pets[0];
    }

    WOWGUID requester = ClntObjMgrGetActivePlayer();
    CreatureStats_C* stats = g_creatureDBCache.GetRecord(pet->m_entry, requester, &CreatureStatsCallback, nullptr, false);

    if (!stats) {
        return count;
    }

    CreatureFamilyRec* family = g_creatureFamilyDB.GetRecord(stats->m_family);

    if (!family) {
        return count;
    }

    for (int32_t i = 0; i < g_itemPetFoodDB.GetNumRecords(); i++) {
        ItemPetFoodRec* food = g_itemPetFoodDB.GetRecordByIndex(i);

        if (food && ((1 << (food->m_id - 1)) & family->m_petFoodMask)) {
            lua_checkstack(L, 1);
            lua_pushstring(L, food->m_name);
            count++;
        }
    }

    return count;
}

// VERIFY: ab5803a7 manual
// OFFSET: 0x005A1950
static int32_t Script_ClosePetStables(lua_State* L) {
    CGPlayer_C* player = ClntObjMgrGetActivePlayerObj();

    if (player) {
        player->CancelOpenStable();
    }

    CGStableInfo::CloseStables(false);
    return 0;
}

// VERIFY: 7af7212e manual
// OFFSET: 0x005A19C0
static int32_t Script_StablePet(lua_State* L) {
    CGPlayer_C* player = ClntObjMgrGetActivePlayerObj();

    if (CGStableInfo::m_stableMaster || (player && player->HasAuraEffect(SPELL_AURA_OPEN_STABLE))) {
        WDataStore msg;
        msg.Put(static_cast<uint32_t>(CMSG_STABLE_PET));
        msg.Put(CGStableInfo::m_stableMaster.m_guid);
        msg.Finalize();
        ClientServices::Send2(&msg);
    }

    return 0;
}

// VERIFY: e3cae124 manual
// OFFSET: 0x005A1AC0
static int32_t Script_UnstablePet(lua_State* L) {
    if (!lua_isnumber(L, 1)) {
        luaL_error(L, "Usage: UnstablePet(index)");
        return 0;
    }

    CGPlayer_C* player = ClntObjMgrGetActivePlayerObj();

    if (!player || player->m_unit->unitFieldCharm || player->m_unit->unitFieldSummon) {
        return 0;
    }

    uint32_t index = static_cast<int32_t>(lua_tonumber(L, 1)) - 1;

    if (index >= CGStableInfo::m_numPets) {
        return 0;
    }

    StablePetInfo* pet = &CGStableInfo::m_pets[index + 1];
    WDataStore msg;
    msg.Put(static_cast<uint32_t>(CMSG_UNSTABLE_PET));
    msg.Put(CGStableInfo::m_stableMaster.m_guid);
    msg.Put(pet->m_petNumber);
    msg.Finalize();
    ClientServices::Send2(&msg);
    return 0;
}

// VERIFY: b462b5e5 manual
// OFFSET: 0x005A1BD0
static int32_t Script_BuyStableSlot(lua_State* L) {
    CGPlayer_C* player = ClntObjMgrGetActivePlayerObj();

    if (!player || !CGStableInfo::m_stableMaster || CGStableInfo::m_numSlots == 4) {
        return 0;
    }

    StableSlotPricesRec* price = g_stableSlotPricesDB.GetRecord(CGStableInfo::m_numSlots + 1);

    if (price && player->GetCoinage() >= static_cast<uint32_t>(price->m_cost)) {
        WDataStore msg;
        msg.Put(static_cast<uint32_t>(CMSG_BUY_STABLE_SLOT));
        msg.Put(CGStableInfo::m_stableMaster.m_guid);
        msg.Finalize();
        ClientServices::Send2(&msg);
    }

    return 0;
}

// VERIFY: 0ca22339 manual
// OFFSET: 0x005A1CA0
static int32_t Script_ClickStablePet(lua_State* L) {
    if (!lua_isnumber(L, 1)) {
        luaL_error(L, "Usage: ClickStablePet(index)");
        return 0;
    }

    double number = lua_tonumber(L, 1);
    uint32_t index = static_cast<int32_t>(number) - 1;

    if (CGGameUI::m_cursorItemType != UICURSOR_PET) {
        CGStableInfo::SelectPet(static_cast<int32_t>(number) - 1);
        lua_pushnumber(L, 1.0);
        return 1;
    }

    if (CGGameUI::m_cursorPet == static_cast<int32_t>(index)) {
        CGGameUI::ClearCursor(1, 1);
        lua_pushnil(L);
        return 1;
    }

    if (CGGameUI::m_cursorPet != -1) {
        if (!number) {
            StablePetInfo* pet = CGStableInfo::GetPet(CGGameUI::m_cursorPet);

            if (pet && pet->m_petNumber) {
                WDataStore msg;
                msg.Put(static_cast<uint32_t>(CGPetInfo::GetPet(0) ? CMSG_STABLE_SWAP_PET : CMSG_UNSTABLE_PET));
                msg.Put(CGStableInfo::m_stableMaster.m_guid);
                msg.Put(pet->m_petNumber);
                msg.Finalize();
                ClientServices::Send2(&msg);
            }
        }
    } else {
        StablePetInfo* pet = CGStableInfo::GetPet(static_cast<int32_t>(number) - 1);

        if (pet && pet->m_petNumber) {
            WDataStore msg;
            msg.Put(static_cast<uint32_t>(CMSG_STABLE_SWAP_PET));
            msg.Put(CGStableInfo::m_stableMaster.m_guid);
            msg.Put(pet->m_petNumber);
            msg.Finalize();
            ClientServices::Send2(&msg);
        } else if (index < static_cast<uint32_t>(CGStableInfo::m_numSlots)) {
            WDataStore msg;
            msg.Put(static_cast<uint32_t>(CMSG_STABLE_PET));
            msg.Put(CGStableInfo::m_stableMaster.m_guid);
            msg.Finalize();
            ClientServices::Send2(&msg);
        }
    }

    CGGameUI::ClearCursor(1, 1);
    lua_pushnil(L);
    return 1;
}

// STATIC: 0x00ACF768
static FrameScript_Method s_ScriptFunctions[] = {
    { "ClosePetStables", &Script_ClosePetStables },
    { "StablePet", &Script_StablePet },
    { "UnstablePet", &Script_UnstablePet },
    { "BuyStableSlot", &Script_BuyStableSlot },
    { "GetNumStablePets", &Script_GetNumStablePets },
    { "GetNumStableSlots", &Script_GetNumStableSlots },
    { "GetStablePetInfo", &Script_GetStablePetInfo },
    { "GetNextStableSlotCost", &Script_GetNextStableSlotCost },
    { "ClickStablePet", &Script_ClickStablePet },
    { "PickupStablePet", &Script_PickupStablePet },
    { "GetSelectedStablePet", &Script_GetSelectedStablePet },
    { "SetPetStablePaperdoll", &Script_SetPetStablePaperdoll },
    { "GetStablePetFoodTypes", &Script_GetStablePetFoodTypes },
    { "IsAtStableMaster", &Script_IsAtStableMaster },
};

// VERIFY: 11c70b44 auto
// OFFSET: 0x005A10D0
void StableInfoRegisterScriptFunctions() {
    for (uint32_t i = 0; i < sizeof(s_ScriptFunctions) / sizeof(s_ScriptFunctions[0]); i++) {
        FrameScript_RegisterFunction(s_ScriptFunctions[i].name, s_ScriptFunctions[i].method);
    }
}

// VERIFY: 27892ca3 auto
// OFFSET: 0x005A1100
void StableInfoUnregisterScriptFunctions() {
    for (uint32_t i = 0; i < sizeof(s_ScriptFunctions) / sizeof(s_ScriptFunctions[0]); i++) {
        FrameScript_UnregisterFunction(s_ScriptFunctions[i].name);
    }
}
