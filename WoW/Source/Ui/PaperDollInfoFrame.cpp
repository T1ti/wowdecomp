#include "PaperDollInfoFrame.h"
#include "Engine/Source/Storm/H/storm.h"
#include "Engine/Source/lua-5.1/src/lauxlib.h"
#include "Engine/Source/lua-5.1/src/lua.h"
#include "WoW/Source/DB/DBClient/DBClient.h"
#include "Engine/Source/FrameScript/FrameScript.h"
#include "WoW/Source/Object/ObjectClient/Player_C.h"
#include "WoW/Source/ObjectMgrClient/ObjectMgrClient.h"
#include "WoW/Source/Ui/Types.h"
#include "WoW/Source/WowSvcs/WowSvcsClient/ClientServices.h"
#include "WoW/Source/Ui/TalentInfo.h"
#include "WoW/Source/Object/ObjectClient/Item_C.h"
#include "Engine/Source/Base/CDataStore.h"
#include "WoW/Source/DB/DBClient/DBCacheInstances.h"
#include "WoW/Source/Magic/MagicClient/Spell_C.h"
#include "WoW/Source/Object/ItemStats.h"
#include "WoW/Source/Object/ObjectClient/Bag_C.h"
#include "WoW/Source/SoundInterface/SoundInterface2.h"
#include "WoW/Source/UIUtil/Cursor.h"
#include "WoW/Source/Ui/CGBankInfo.h"
#include "WoW/Source/Ui/GameUI.h"
#include "WoW/Source/Ui/MerchantFrame.h"
#include "WoW/Source/Net/Types.h"
#include "WoW/Source/Object/Unit.h"
#include "WoW/Source/Ui/Tutorial.h"
#include "WoW/Source/Ui/ScriptEvents.h"
#include "WoW/Source/Ui/ActionBarFrame.h"
#include "WoW/Source/DB/Rec/ChrRacesRec.h"
#include "WoW/Source/DB/Rec/ChrClassesRec.h"
#include "WoW/Source/Ui/ItemSocketInfo.h"
#include "WoW/Source/Ui/ReputationInfo.h"
#include "WoW/Source/WowServices/WDataStore.h"
#include "WoW/Common/ComponentCore/Types.h"
#include "WoW/Source/Object/ObjectClient/VisibleItem_C.h"
#include <cstdint>
#include "Engine/Source/FrameScript/FrameScript_Object.h"
#include "WoW/Source/DB/Rec/PaperDollItemFrameRec.h"
#include "WoW/Source/DB/Rec/ItemSubClassRec.h"
#include "WoW/Source/Object/Item.h"
#include "WoW/Source/Object/Types.h"
#include "WoW/Source/Object/ObjectClient/GuildStats_C.h"
#include <cstdlib>
#include "WoW/Source/DB/Rec/SpellItemEnchantmentRec.h"
#include "WoW/Source/Object/ArenaTeamCache.h"
#include "WoW/Source/UIUtil/PortraitButton.h"
#include "WoW/Source/UIUtil/Tooltip.h"
#include "WoW/Source/Ui/ContainerFrame.h"
#include "Engine/Source/Frame/CSimpleTexture.h"

// STATIC: 0x00A1CE4C
static const int32_t s_inventoryAlertSlots[12] = { 0, 2, 4, 5, 6, 7, 8, 9, 15, 16, 17, -1 };

// STATIC: 0x00C24230
TSFixedArray<int32_t> CGCharacterInfo::m_invAlertStatus;

// STATIC: 0x00C24220
WOWGUID CGCharacterInfo::m_inspectTarget;

// STATIC: 0x00C24228
int32_t CGCharacterInfo::m_hasHonorData = -1;

// STATIC: 0x00C241C0
InspectArenaTeam CGCharacterInfo::m_inspectArenaTeams[MAX_ARENA_TEAMS];

// STATIC: 0x00C24208
uint32_t CGCharacterInfo::m_inspectLifetimeHonorableKills;

// STATIC: 0x00C2420C
uint32_t CGCharacterInfo::m_inspectYesterdayHonor;

// STATIC: 0x00C24210
uint32_t CGCharacterInfo::m_inspectTodayHonor;

// STATIC: 0x00C24214
uint16_t CGCharacterInfo::m_inspectYesterdayHonorableKills;

// STATIC: 0x00C24216
uint8_t CGCharacterInfo::m_inspectLifetimeHighestRank;

// STATIC: 0x00C24218
uint16_t CGCharacterInfo::m_inspectTodayHonorableKills;

// STATIC: 0x00C2422C
int32_t CGCharacterInfo::m_honorRequestPending;

// VERIFY: d0d1018f manual
// OFFSET: 0x005E83E0
int32_t PlayerEquipmentChangedHandler(WOWGUID guid, uint32_t fieldOffset, uint32_t fieldSize, const void* oldValue, void* param) {
    CGPlayer_C* player = static_cast<CGPlayer_C*>(ClntObjMgrObjectPtr(ClntObjMgrGetActivePlayer(), TYPE_PLAYER, __FILE__, __LINE__));

    if (player) {
        player->UpdateAmmoModel(player->GetEquippedAmmoDisplayId(), INVTYPE_AMMO);
        CGActionBar::UpdateUsable();
        FrameScript_SignalEvent(SCRIPT_EVENT_UNIT_INVENTORY_CHANGED, "%s", "player");
    }

    return 1;
}

// VERIFY: eebb5365 manual
// OFFSET: 0x005E8330
int32_t PlayerCharacterPointsUpdateHandler(WOWGUID guid, uint32_t fieldOffset, uint32_t fieldSize, const void* oldValue, void* param) {
    CGPlayer_C* player = static_cast<CGPlayer_C*>(ClntObjMgrObjectPtr(ClntObjMgrGetActivePlayer(), TYPE_PLAYER, __FILE__, __LINE__));

    if (player) {
        const int32_t* oldPoints = static_cast<const int32_t*>(oldValue);
        int32_t points2 = player->IsActivePlayer() ? player->m_player->m_playerCharacterPoints[1] : 0;
        int32_t points1 = player->IsActivePlayer() ? player->m_player->m_playerCharacterPoints[0] : 0;
        FrameScript_SignalEvent(SCRIPT_EVENT_CHARACTER_POINTS_CHANGED, "%d%d", points1 - oldPoints[0], points2 - oldPoints[1]);
    }

    return 1;
}

// VERIFY: 37e279b1 auto
// OFFSET: 0x005E8440
void CGCharacterInfo::InitializeGame() {
    ClientServices::SetMessageHandler(MSG_INSPECT_HONOR_STATS, Packet_MSG_INSPECT_HONOR_STATS, nullptr);
    ClientServices::SetMessageHandler(MSG_INSPECT_ARENA_TEAMS, Packet_MSG_INSPECT_ARENA_TEAMS, nullptr);
}

// VERIFY: 174a574b auto
// OFFSET: 0x005E8470
void CGCharacterInfo::RegisterMirrorHandlers(WOWGUID guid) {
    if (!guid) {
        return;
    }

    ClntObjMgrSetObjMirrorHandler(guid, ID_PLAYER, 0xDA0, 8, PlayerCharacterPointsUpdateHandler, nullptr, HANDLER_PRIORITY_NORMAL, 0);
    ClntObjMgrSetObjMirrorHandler(guid, ID_PLAYER, 0x1068, 4, PlayerEquipmentChangedHandler, nullptr, HANDLER_PRIORITY_NORMAL, 0);
}

// VERIFY: 18a6a029 manual
// OFFSET: 0x005E90D0
void CGCharacterInfo::UpdateInventoryAlerts() {
    CGPlayer_C* player = static_cast<CGPlayer_C*>(ClntObjMgrObjectPtr(ClntObjMgrGetActivePlayer(), TYPE_PLAYER, __FILE__, __LINE__));

    if (!player) {
        return;
    }

    bool changed = false;

    for (uint32_t i = 0; i < 12; i++) {
        int32_t status = CGCharacterInfo::CalculateInventoryAlertStatus(player, i);

        if (status != CGCharacterInfo::m_invAlertStatus.m_data[i]) {
            CGCharacterInfo::m_invAlertStatus.m_data[i] = status;
            changed = true;
        }
    }

    if (changed) {
        FrameScript_SignalEvent(SCRIPT_EVENT_UPDATE_INVENTORY_ALERTS, nullptr);
    }

    FrameScript_SignalEvent(SCRIPT_EVENT_UPDATE_INVENTORY_DURABILITY, nullptr);
}

// VERIFY: 315ec719 auto
// OFFSET: 0x005EAF30
void CGCharacterInfo::EnterWorld() {
    CGCharacterInfo::RegisterMirrorHandlers(ClntObjMgrGetActivePlayer());
    CGCharacterInfo::m_invAlertStatus.SetCount(12);
    CGCharacterInfo::UpdateInventoryAlerts();
}

// VERIFY: e09601e2 auto
// OFFSET: 0x005E7660
void UnitInventoryChangedCallback(int32_t id, const WOWGUID& guid, void* param, bool success) {
    if (success) {
        FrameScript_SignalEvent(SCRIPT_EVENT_UNIT_INVENTORY_CHANGED, "%s", "player");
    }
}

// VERIFY: 45ff113c manual
// OFFSET: 0x005E7A00
BOOL CGCharacterInfo::CanInspect(const CGPlayer_C* unit) {
    if (!unit) {
        return 0;
    }

    return unit->IsActivePlayer() || unit->m_obj->m_guid == CGCharacterInfo::m_inspectTarget;
}

// VERIFY: 97f574c5 manual
// OFFSET: 0x005E7C00
int32_t ResolveInventorySlotArg(lua_State* L, int32_t index, int32_t& slot) {
    if (lua_isnumber(L, index)) {
        slot = static_cast<int32_t>(lua_tonumber(L, index)) - 1;
    } else if (lua_isstring(L, index)) {
        const char* name = lua_tolstring(L, index, nullptr);

        for (int32_t i = 0; i < g_paperDollItemFrameDB.GetNumRecords(); i++) {
            PaperDollItemFrameRec* rec = i >= 0 && i < g_paperDollItemFrameDB.GetNumRecords() ? &g_paperDollItemFrameDB.m_records[i] : nullptr;

            if (!SStrCmpI(rec->m_itemButtonName, name, STORM_MAX_STR)) {
                slot = rec->m_slotNumber;
                break;
            }
        }
    }

    return (slot >= EQUIPPED_FIRST && slot <= INVSLOT_BAG3) || (slot >= BANKGENERIC_FIRST && slot <= BANKGENERIC_LAST) || (slot >= BANKBAG_FIRST && slot <= BANKBAG_LAST) || slot == INVSLOT_AMMO || (slot >= KEYRING_FIRST && slot <= KEYRING_LAST);
}

// VERIFY: f340d760 auto
// OFFSET: 0x005E7CF0
int32_t GetUnitAndSlotFromLua(lua_State* L, const char*& unit, int32_t& slot) {
    if (!lua_isstring(L, 1)) {
        char buffer[1024];
        luaL_error(L, "Usage: %s(unit, slot)", FrameScript_GetCurrentFunction(L, buffer, sizeof(buffer)));
    }

    unit = lua_tolstring(L, 1, nullptr);
    return ResolveInventorySlotArg(L, 2, slot);
}

// VERIFY: d19c5b13 manual
// OFFSET: 0x005E8300
int32_t CGCharacterInfo::GetActivePlayerAmmoID(const CGPlayer_C* player) {
    if (player->IsActivePlayer()) {
        return player->m_player->m_playerAmmoId;
    }

    return 0;
}

// VERIFY: b07082fe auto
// OFFSET: 0x005E7A50
int32_t Packet_MSG_INSPECT_HONOR_STATS(void* param, NETMESSAGE msgId, uint32_t time, CDataStore* msg) {
    WOWGUID guid;
    msg->Get(guid.m_guid);

    if (guid != CGCharacterInfo::m_inspectTarget) {
        msg->m_read = msg->m_size;
        return 1;
    }

    msg->Get(CGCharacterInfo::m_inspectLifetimeHighestRank);
    msg->Get(CGCharacterInfo::m_inspectTodayHonorableKills);
    msg->Get(CGCharacterInfo::m_inspectYesterdayHonorableKills);
    msg->Get(CGCharacterInfo::m_inspectTodayHonor);
    msg->Get(CGCharacterInfo::m_inspectYesterdayHonor);
    msg->Get(CGCharacterInfo::m_inspectLifetimeHonorableKills);
    CGCharacterInfo::m_hasHonorData = 1;
    CGCharacterInfo::m_honorRequestPending = 0;
    FrameScript_SignalEvent(SCRIPT_EVENT_INSPECT_HONOR_UPDATE, nullptr);
    return 1;
}

// VERIFY: f1172d97 auto
// OFFSET: 0x005E7B00
int32_t Packet_MSG_INSPECT_ARENA_TEAMS(void* param, NETMESSAGE msgId, uint32_t time, CDataStore* msg) {
    WOWGUID guid;
    msg->Get(guid.m_guid);

    if (guid != CGCharacterInfo::m_inspectTarget) {
        msg->m_read = msg->m_size;
        return 1;
    }

    uint8_t slot;
    msg->Get(slot);

    if (slot > MAX_ARENA_TEAMS) { // the binary lets slot == MAX_ARENA_TEAMS through
        msg->m_read = msg->m_size;
        return 1;
    }

    msg->Get(CGCharacterInfo::m_inspectArenaTeams[slot].m_teamId);
    msg->Get(CGCharacterInfo::m_inspectArenaTeams[slot].m_rating);
    msg->Get(CGCharacterInfo::m_inspectArenaTeams[slot].m_weekGames);
    msg->Get(CGCharacterInfo::m_inspectArenaTeams[slot].m_weekWins);
    msg->Get(CGCharacterInfo::m_inspectArenaTeams[slot].m_seasonGames);
    msg->Get(CGCharacterInfo::m_inspectArenaTeams[slot].m_personalRating);
    FrameScript_SignalEvent(SCRIPT_EVENT_INSPECT_HONOR_UPDATE, nullptr);
    return 1;
}

// VERIFY: aedc8113 auto
// OFFSET: 0x005E76B0
void CGCharacterInfo::SetInspectTarget(const WOWGUID& guid) {
    if (guid == CGCharacterInfo::m_inspectTarget) {
        return;
    }

    CGCharacterInfo::m_inspectTarget = guid;
    CGCharacterInfo::m_hasHonorData = 0;
    CGCharacterInfo::m_honorRequestPending = 0;

    for (uint32_t i = 0; i < MAX_ARENA_TEAMS; i++) {
        CGCharacterInfo::m_inspectArenaTeams[i].m_teamId = 0;
    }

    CGTalentInfo_Inspect::SetInspectTarget(guid);
}

// VERIFY: dcb1d352 manual
// OFFSET: 0x005E84C0
void CGCharacterInfo::UpdateItem(WOWGUID guid) {
    CGPlayer_C* player = static_cast<CGPlayer_C*>(ClntObjMgrObjectPtr(ClntObjMgrGetActivePlayer(), TYPE_PLAYER, __FILE__, __LINE__));

    if (!player) {
        return;
    }

    CGItem_C* item = static_cast<CGItem_C*>(ClntObjMgrObjectPtr(guid, TYPE_ITEM, __FILE__, __LINE__));
    int32_t slot = player->m_bag.FindItemSlot(guid);

    if (slot == INVSLOT_NONE && item && item->m_item->m_itemFieldContained != ClntObjMgrGetActivePlayer()) {
        slot = player->m_bag.FindItemSlot(item->m_item->m_itemFieldContained);
    }

    if (static_cast<uint32_t>(slot) > 22) {
        if ((slot >= BANKGENERIC_FIRST && slot <= BANKGENERIC_LAST) || (slot >= BANKBAG_FIRST && slot <= BANKBAG_LAST)) {
            FrameScript_SignalEvent(SCRIPT_EVENT_PLAYERBANKSLOTS_CHANGED, "%d", slot - 38);
        }

        if (!item || item->m_obj->m_entryID != CGCharacterInfo::GetActivePlayerAmmoID(player)) {
            return;
        }
    }

    FrameScript_SignalEvent(SCRIPT_EVENT_UNIT_INVENTORY_CHANGED, "%s", "player");
}

// VERIFY: 8ae9eb90 auto
// OFFSET: 0x005E79D0
static void BuyItemInBag(WOWGUID merchant, const MerchantItem* item, uint32_t count, WOWGUID bag) {
    CGPlayer_C::BuyItemInSlot(merchant, item, count, bag, 0xFF);
}

// VERIFY: 0f75a387 manual
// OFFSET: 0x005E85D0
void CGCharacterInfo::PickupInventoryItem(int32_t slot) {
    CGPlayer_C* player = static_cast<CGPlayer_C*>(ClntObjMgrObjectPtr(ClntObjMgrGetActivePlayer(), TYPE_PLAYER, __FILE__, __LINE__));

    if (!player || (!CGGameUI::m_hasControl && !(player->m_unit->unitFieldFlags & UNIT_FLAGS::UNIT_FLAG_ON_TAXI))) {
        return;
    }

    if (((slot >= BANKGENERIC_FIRST && slot <= BANKGENERIC_LAST) || (slot >= BANKBAG_FIRST && slot <= BANKBAG_LAST)) && !CGBankInfo::m_banker) {
        return;
    }

    WOWGUID cursorItem;
    WOWGUID cursorContainer;
    uint32_t cursorSlot;
    CGGameUI::GetCursorItem(cursorItem, cursorContainer, cursorSlot);
    int32_t virtualId;
    int32_t virtualSlot;
    CGGameUI::GetCursorVirtualItem(virtualId, virtualSlot);

    if (slot == INVSLOT_AMMO) {
        if (cursorItem) {
            CGItem_C* item = static_cast<CGItem_C*>(ClntObjMgrObjectPtr(cursorItem, TYPE_ITEM, __FILE__, __LINE__));

            if (item && item->GetClassID() == ITEM_CLASS::ITEM_CLASS_PROJECTILE) {
                CDataStore msg;
                msg.Put(static_cast<uint32_t>(CMSG_SET_AMMO));
                msg.Put(static_cast<uint32_t>(item->m_obj->m_entryID));
                msg.Finalize();
                ClientServices::Send2(&msg);
                CGGameUI::ClearCursor(1, 1);
                return;
            }

            player->AutoEquipCursorItem(0);
            CGGameUI::ClearCursor(1, 1);
            return;
        }

        if (virtualId && CGGameUI::m_cursorItemType == UICURSOR_AMMO) {
            CDataStore msg;
            msg.Put(static_cast<uint32_t>(CMSG_SET_AMMO));
            msg.Put(static_cast<uint32_t>(virtualId));
            msg.Finalize();
            ClientServices::Send2(&msg);
            CGGameUI::ClearCursor(1, 1);
            return;
        }

        int32_t ammo = CGCharacterInfo::GetActivePlayerAmmoID(player);

        if (!ammo || !player->GetBag()->GetItemTypeCount(ammo, BAG_SEARCH_NONE)) {
            CGGameUI::ClearCursor(1, 1);
            return;
        }

        WOWGUID none = WOWGUID();
        ItemStats_C* stats = g_itemDBCache.GetRecord(ammo, none, nullptr, nullptr, false);

        if (stats) {
            CGGameUI::SetCursorVirtualItem(ammo, stats->m_displayId, 0, UICURSOR_AMMO, 0);
        }

        CDataStore msg;
        msg.Put(static_cast<uint32_t>(CMSG_SET_AMMO));
        msg.Put(static_cast<uint32_t>(0));
        msg.Finalize();
        ClientServices::Send2(&msg);
        return;
    }

    WOWGUID itemGuid;
    itemGuid.m_guid = player->m_bag.GetItemGuid(slot);

    if (cursorItem) {
        if (itemGuid == cursorItem) {
            CGGameUI::ClearCursor(1, 1);
            return;
        }

        CGItem_C* item = static_cast<CGItem_C*>(ClntObjMgrObjectPtr(itemGuid, TYPE_ITEM, __FILE__, __LINE__));

        if (item && (item->m_itemFlags & CGItem_C::ITEM_CLIENT_FLAGS::ITEM_CLIENT_LOCKED)) {
            return;
        }

        if (!player->ValidateSlot(slot, cursorItem)) {
            if (cursorContainer == player->m_obj->m_guid && cursorSlot < INVSLOT_BAG0) {
                CGGameUI::ClearCursor(1, 1);
                return;
            }

            player->AutoEquipCursorItem(0);
        } else {
            player->SwapItems(cursorItem, cursorContainer, cursorSlot, player->m_obj->m_guid, slot, 0);
            CGGameUI::LockItem(itemGuid);
        }

        return;
    }

    if (virtualId) {
        if (CGGameUI::m_cursorItemType == UICURSOR_MERCHANT && CGMerchantInfo::m_merchant) {
            MerchantItem* merchantItem = CGMerchantInfo::GetItem(virtualSlot);

            if (merchantItem) {
                CGPlayer_C::BuyItemInSlot(CGMerchantInfo::m_merchant, merchantItem, 1, player->m_obj->m_guid, slot);
                CGGameUI::ClearCursor(1, 1);
            }
        }

        return;
    }

    if (!itemGuid) {
        return;
    }

    CGItem_C* item = static_cast<CGItem_C*>(ClntObjMgrObjectPtr(itemGuid, TYPE_ITEM, __FILE__, __LINE__));

    if (item && (item->m_itemFlags & CGItem_C::ITEM_CLIENT_FLAGS::ITEM_CLIENT_LOCKED)) {
        return;
    }

    if (Spell_C_IsTargeting() && Spell_C_CanTargetItems()) {
        CGGameUI::CastItemSpell(itemGuid, 0);
        return;
    }

    if (item && CursorGetResetMode() == REPAIR_CURSOR && CGMerchantInfo::CanRepair()) {
        uint32_t cost = CGMerchantInfo::GetRepairCost(item);

        if (cost > player->GetCoinage()) {
            CGGameUI::DisplayError(ERR_NOT_ENOUGH_MONEY);
            return;
        }

        SI2::PlaySoundKit("ITEM_REPAIR", nullptr, nullptr, nullptr);
        CDataStore msg;
        msg.Put(static_cast<uint32_t>(CMSG_REPAIR_ITEM));
        msg.Put(CGMerchantInfo::m_merchant.m_guid);
        msg.Put(itemGuid.m_guid);
        msg.Put(static_cast<uint8_t>(0));
        msg.Finalize();
        ClientServices::Send2(&msg);
        return;
    }

    CGGameUI::SetCursorItem(itemGuid, player->m_obj->m_guid, slot, 1, 0, 1);
    CGGameUI::LockItem(itemGuid);
}

// VERIFY: f443ce5b manual
// OFFSET: 0x005E8A60
void CGCharacterInfo::UseItem(int32_t slot, WOWGUID* target) {
    CGPlayer_C* player = ClntObjMgrGetActivePlayerObj();

    if (!player) {
        return;
    }

    CGGameUI::ClearCursor(1, 1);
    CGItem_C* item = player->m_bag.GetItemPointer(slot);

    if (!item) {
        return;
    }

    if (Spell_C_IsTargeting() && !Spell_C_CanTargetItems()) {
        Spell_C_StopTargeting();
    }

    if (Spell_C_IsTargeting()) {
        CGGameUI::CastItemSpell(item->m_obj->m_guid, 0);
    } else if (CursorGetResetMode() == REPAIR_CURSOR && CGMerchantInfo::CanRepair()) {
        uint32_t cost = CGMerchantInfo::GetRepairCost(item);

        if (cost <= player->GetCoinage()) {
            SI2::PlaySoundKit("ITEM_REPAIR", nullptr, nullptr, nullptr);
            WDataStore msg;
            msg.Put(static_cast<uint32_t>(CMSG_REPAIR_ITEM));
            msg.Put(CGMerchantInfo::m_merchant.m_guid);
            msg.Put(item->m_obj->m_guid.m_guid);
            msg.Put(static_cast<uint8_t>(0));
            msg.Finalize();
            ClientServices::Send2(&msg);
        } else {
            CGGameUI::DisplayError(ERR_NOT_ENOUGH_MONEY);
        }
    } else {
        item->UseItem(target, 0);
    }
}

// VERIFY: 4fffb962 manual
// OFFSET: 0x005E8BC0
void CGCharacterInfo::SocketInventoryItem(int32_t slot) {
    CGPlayer_C* player = ClntObjMgrGetActivePlayerObj();

    if (!player) {
        return;
    }

    CGItem_C* item = player->m_bag.GetItemPointer(slot);

    if (item && !(item->m_itemFlags & CGItem_C::ITEM_CLIENT_FLAGS::ITEM_CLIENT_LOCKED) && item->GetNumSockets()) {
        CGItemSocketInfo::SetItem(item->m_obj->m_guid);
    }
}

// VERIFY: e40f790d manual
// OFFSET: 0x005E8C30
void CGCharacterInfo::PickupBag(uint32_t slot) {
    STORM_ASSERT(((slot >= INVSLOT_BAG0) && (slot <= INVSLOT_BAG3)) || ((slot >= BANKBAG_FIRST) && (slot <= BANKBAG_LAST))); // 12213: "( ( ( slot >= INVSLOT_BAGFIRST ) && ( slot <= INVSLOT_BAGLAST ) ) || ( ( slot >= BANKBAG_FIRST ) && ( slot <= BANKBAG_LAST ) ) )"

    CGPlayer_C* player = ClntObjMgrGetActivePlayerObj();

    if (!player || !CGGameUI::m_hasControl || (slot - BANKBAG_FIRST <= BANKBAG_LAST - BANKBAG_FIRST && !CGBankInfo::m_banker)) {
        return;
    }

    WOWGUID cursorItem;
    WOWGUID cursorContainer;
    uint32_t cursorSlot;
    CGGameUI::GetCursorItem(cursorItem, cursorContainer, cursorSlot);

    if (cursorItem) {
        CGGameUI::ClearCursor(1, 1);
    }

    WOWGUID bag = static_cast<int32_t>(slot) < player->m_bag.m_numSlots ? player->m_bag.m_slots[slot] : WOWGUID();

    if (!bag) {
        CGCharacterInfo::PickupInventoryItem(slot);
        return;
    }

    CGItem_C* container = static_cast<CGItem_C*>(ClntObjMgrObjectPtr(bag, TYPE_CONTAINER, __FILE__, __LINE__));
    STORM_ASSERT(container);

    if (container && !(container->m_itemFlags & CGItem_C::ITEM_CLIENT_FLAGS::ITEM_CLIENT_LOCKED)) {
        CGGameUI::SetCursorItem(bag, player->m_obj->m_guid, slot, 1, 0, 1);
        CGGameUI::LockItem(bag);
    }
}

// VERIFY: 5e4c7a87 manual
// OFFSET: 0x005E9140
void CGCharacterInfo::RequestInspectHonorData() {
    if (CGCharacterInfo::m_hasHonorData || CGCharacterInfo::m_honorRequestPending || !CGCharacterInfo::m_inspectTarget) {
        return;
    }

    CDataStore honor;
    honor.Put(static_cast<uint32_t>(MSG_INSPECT_HONOR_STATS));
    honor.Put(CGCharacterInfo::m_inspectTarget.m_guid);
    honor.Finalize();
    ClientServices::Send2(&honor);
    CDataStore arena;
    arena.Put(static_cast<uint32_t>(MSG_INSPECT_ARENA_TEAMS));
    arena.Put(CGCharacterInfo::m_inspectTarget.m_guid);
    arena.Finalize();
    ClientServices::Send2(&arena);
    CGCharacterInfo::m_honorRequestPending = 1;
}

// VERIFY: 957733e3 manual
// OFFSET: 0x005E9250
bool CGCharacterInfo::CanEquipItemInSlot(const ItemStats_C* stats, uint32_t slot) {
    CGPlayer_C* player = ClntObjMgrGetActivePlayerObj();

    if (!player) {
        return false;
    }

    if (stats->m_requiredLevel > 1 && static_cast<int32_t>(stats->m_requiredLevel) > player->m_unit->unitFieldLevel) {
        return false;
    }

    uint32_t proficiency = CGPlayer_C::GetProficiency(static_cast<uint8_t>(stats->m_class));

    if (proficiency && !((1 << stats->m_subClass) & proficiency)) {
        return false;
    }

    if (slot == INVSLOT_OFFHAND && (stats->m_inventoryType == INVTYPE_WEAPONOFFHAND || stats->m_inventoryType == INVTYPE_WEAPON) && !CGPlayer_C::CanDualWield()) {
        return false;
    }

    int32_t allowed = 1;

    if (!((stats->m_allowableRace - 1) & stats->m_allowableRace) && !((stats->m_allowableClass - 1) & stats->m_allowableClass)) {
        for (int32_t i = 0; i < g_chrRacesDB.GetNumRecords(); i++) {
            ChrRacesRec* race = g_chrRacesDB.GetRecordByIndex(i);

            if (race && !(race->m_flags & ChrRacesRec::RACE_FLAGS::NON_PLAYABLE) && ((1 << (race->m_id - 1)) & stats->m_allowableRace) && player->m_unit->raceID != race->m_id) {
                return false;
            }
        }

        for (int32_t i = 0; i < g_chrClassesDB.GetNumRecords(); i++) {
            ChrClassesRec* chrClass = g_chrClassesDB.GetRecordByIndex(i);

            if (chrClass && ((1 << (chrClass->m_id - 1)) & stats->m_allowableClass) && player->m_unit->classId != chrClass->m_id) {
                return false;
            }
        }

        return !stats->m_requiredReputationFaction || GetRepListRepValue(stats->m_requiredReputationFaction) >= CGReputationInfo::m_reactionThresholds[stats->m_requiredReputationRank];
    }

    int32_t allRaces = 1;
    int32_t allClasses = 1;

    for (int32_t i = 0; i < g_chrRacesDB.GetNumRecords(); i++) {
        ChrRacesRec* race = g_chrRacesDB.GetRecordByIndex(i);

        if (race && !(race->m_flags & ChrRacesRec::RACE_FLAGS::NON_PLAYABLE) && !((1 << (race->m_id - 1)) & stats->m_allowableRace)) {
            allRaces = 0;
            break;
        }
    }

    for (int32_t i = 0; i < g_chrClassesDB.GetNumRecords(); i++) {
        ChrClassesRec* chrClass = g_chrClassesDB.GetRecordByIndex(i);

        if (chrClass && !((1 << (chrClass->m_id - 1)) & stats->m_allowableClass)) {
            allClasses = 0;
            break;
        }
    }

    if (!allRaces) {
        allowed = 0;

        for (int32_t i = 0; i < g_chrRacesDB.GetNumRecords(); i++) {
            ChrRacesRec* race = g_chrRacesDB.GetRecordByIndex(i);

            if (race && !(race->m_flags & ChrRacesRec::RACE_FLAGS::NON_PLAYABLE) && ((1 << (race->m_id - 1)) & stats->m_allowableRace) && player->m_unit->raceID == race->m_id) {
                allowed = 1;
            }
        }

        if (!allowed) {
            return false;
        }
    }

    if (!allClasses) {
        allowed = 0;

        for (int32_t i = 0; i < g_chrClassesDB.GetNumRecords(); i++) {
            ChrClassesRec* chrClass = g_chrClassesDB.GetRecordByIndex(i);

            if (chrClass && ((1 << (chrClass->m_id - 1)) & stats->m_allowableClass) && player->m_unit->classId == chrClass->m_id) {
                allowed = 1;
            }
        }
    }

    if (!allowed) {
        return false;
    }

    return !stats->m_requiredReputationFaction || GetRepListRepValue(stats->m_requiredReputationFaction) >= CGReputationInfo::m_reactionThresholds[stats->m_requiredReputationRank];
}

// VERIFY: a84d2b4c manual
// OFFSET: 0x005E9570
bool CGCharacterInfo::CanEquipItem(CGItem_C* item, uint32_t slot) {
    WOWGUID none = WOWGUID();
    ItemStats_C* stats = g_itemDBCache.GetRecord(item->m_obj->m_entryID, none, nullptr, nullptr, false);

    if (stats) {
        return CGCharacterInfo::CanEquipItemInSlot(stats, slot);
    }

    return false;
}

// VERIFY: a708b631 manual
// OFFSET: 0x005E8D30
int32_t CGCharacterInfo::PutItemInBag(uint32_t slot) {
#if defined(WOWDECOMP_ASSERTIONS)
    if (slot != 0xFF) {
        STORM_ASSERT(((slot >= INVSLOT_BAG0) && (slot <= INVSLOT_BAG3)) || ((slot >= BANKBAG_FIRST) && (slot <= BANKBAG_LAST))); // 12213: "( ( ( slot >= INVSLOT_BAGFIRST ) && ( slot <= INVSLOT_BAGLAST ) ) || ( ( slot >= BANKBAG_FIRST ) && ( slot <= BANKBAG_LAST ) ) )"
    }
#endif

    CGPlayer_C* player = static_cast<CGPlayer_C*>(ClntObjMgrObjectPtr(ClntObjMgrGetActivePlayer(), TYPE_PLAYER, __FILE__, __LINE__));

    if (!player || !CGGameUI::m_hasControl) {
        return 0;
    }

    if (slot - BANKBAG_FIRST <= BANKBAG_LAST - BANKBAG_FIRST && !CGBankInfo::m_banker) {
        return 0;
    }

    WOWGUID cursorItem;
    WOWGUID cursorContainer;
    uint32_t cursorSlot;
    CGGameUI::GetCursorItem(cursorItem, cursorContainer, cursorSlot);
    int32_t virtualId;
    int32_t virtualSlot;
    CGGameUI::GetCursorVirtualItem(virtualId, virtualSlot);
    WOWGUID bag;

    if (slot == 0xFF) {
        bag = player->m_obj->m_guid;
    } else {
        if (slot >= static_cast<uint32_t>(player->m_bag.m_numSlots)) {
            CGCharacterInfo::PickupInventoryItem(slot);
            return 0;
        }

        bag = player->m_bag.m_slots[slot];
    }

    if (!bag) {
        CGCharacterInfo::PickupInventoryItem(slot);
        return 0;
    }

    CGItem_C* bagItem = static_cast<CGItem_C*>(ClntObjMgrObjectPtr(bag, TYPE_ITEM, __FILE__, __LINE__));

    if ((bagItem && (bagItem->m_itemFlags & CGItem_C::ITEM_CLIENT_FLAGS::ITEM_CLIENT_LOCKED)) || cursorItem == bag) {
        CGGameUI::ClearCursor(1, 1);
        return 1;
    }

    if (!cursorItem && !virtualId) {
        CGGameUI::ClearCursor(1, 1);
        return 0;
    }

    if (cursorContainer == bag && (cursorContainer != player->m_obj->m_guid || (cursorSlot >= BACKPACK_FIRST && cursorSlot <= BACKPACK_LAST))) {
        CGGameUI::ClearCursor(1, 1);
        return 1;
    }

    if (!cursorItem) {
        if (CGGameUI::m_cursorItemType == UICURSOR_MERCHANT && CGMerchantInfo::m_merchant) {
            BuyItemInBag(CGMerchantInfo::m_merchant, CGMerchantInfo::GetItem(virtualSlot), 1, bag);
        }

        CGGameUI::ClearCursor(1, 1);
        return 0;
    }

    if (slot != 0xFF) {
        CGItem_C* cursorObject;

        if ((cursorContainer == player->m_obj->m_guid && (cursorSlot >= INVSLOT_BAG0 && cursorSlot <= INVSLOT_BAG3)) || ((cursorObject = static_cast<CGItem_C*>(ClntObjMgrObjectPtr(cursorItem, TYPE_ITEM, __FILE__, __LINE__))) && (cursorObject->m_obj->m_type & TYPE_CONTAINER))) {
            CGGameUI::LockItem(bag);
            player->SwapItems(cursorItem, cursorContainer, cursorSlot, player->m_obj->m_guid, slot, 0);
            return 1;
        }
    }

    if (CGGameUI::m_stackSplit) {
        player->SplitItem(cursorItem, cursorContainer, cursorSlot, bag, 0xFF, CGGameUI::m_stackSplit);
    } else {
        player->AutoStoreItemInBag(cursorItem, cursorContainer, cursorSlot, bag, 0);
    }

    CGGameUI::ClearCursor(0, 1);
    return 1;
}

// VERIFY: 19ee11f0 manual
// OFFSET: 0x005E8FE0
int32_t CGCharacterInfo::CalculateInventoryAlertStatus(CGPlayer_C* player, uint32_t slot) {
    if (s_inventoryAlertSlots[slot] == -1) {
        if (player->m_obj->m_guid != ClntObjMgrGetActivePlayer()) {
            return 0;
        }

        uint32_t ammo = player->m_player->m_playerAmmoId;

        if (!ammo) {
            return 0;
        }

        return static_cast<uint32_t>(player->m_bag.GetItemTypeCount(ammo, BAG_SEARCH_NONE)) <= 20;
    }

    CGItem_C* item = player->m_bag.GetItemPointer(s_inventoryAlertSlots[slot]);

    if (!item) {
        return 0;
    }

    if (item->m_item->m_itemFieldFlags & ITEM_DYNAMIC_FLAGS::ITEM_DFLAG_UNUSABLE) {
        return 2;
    }

    if ((item->m_item->m_itemFieldFlags & ITEM_DYNAMIC_FLAGS::ITEM_DFLAG_WRAPPED) || !item->m_item->m_itemFieldMaxdurability) {
        return 0;
    }

    if (!(item->m_item->m_itemFieldFlags & ITEM_DYNAMIC_FLAGS::ITEM_DFLAG_WRAPPED) && item->m_item->m_itemFieldDurability) {
        if (item->GetDurability() > 5) {
            return 0;
        }

        CGTutorial::TriggerTutorial(TUTORIAL::TUTORIAL_DAMAGED_ITEMS);
        return 1;
    }

    CGTutorial::TriggerTutorial(TUTORIAL::TUTORIAL_BROKEN_ITEMS);
    return 2;
}

// VERIFY: d40125b4 auto
// OFFSET: 0x005E7690
void CGCharacterInfo::ShutdownGame() {
    ClientServices::ClearMessageHandler(MSG_INSPECT_HONOR_STATS);
    ClientServices::ClearMessageHandler(MSG_INSPECT_ARENA_TEAMS);
}

// VERIFY: fbee3a82 auto
// OFFSET: 0x005E7760
void GuildNameCallback(int32_t id, const WOWGUID& guid, void* param, bool success) {
    if (success) {
        Script_SendUnitSignal(guid, SCRIPT_EVENT_PLAYER_GUILD_UPDATE);
    }
}

// VERIFY: 610b1ef3 manual
// OFFSET: 0x005EAF70
void CGCharacterInfo::LeaveWorld() {
    WOWGUID guid = ClntObjMgrGetActivePlayer();

    if (guid) {
        ClntObjMgrUnsetObjMirrorHandler(guid, ID_PLAYER, 0xDA0, PlayerCharacterPointsUpdateHandler, nullptr);
        ClntObjMgrUnsetObjMirrorHandler(guid, ID_PLAYER, 0x1068, PlayerEquipmentChangedHandler, nullptr);
    }

    CGCharacterInfo::m_invAlertStatus.Clear();
    WOWGUID none = { 0 };

    if (CGCharacterInfo::m_inspectTarget) {
        CGCharacterInfo::m_inspectTarget = WOWGUID();
        CGCharacterInfo::m_hasHonorData = 0;
        CGCharacterInfo::m_honorRequestPending = 0;

        for (uint32_t i = 0; i < MAX_ARENA_TEAMS; i++) {
            CGCharacterInfo::m_inspectArenaTeams[i].m_teamId = 0;
        }

        CGTalentInfo_Inspect::SetInspectTarget(none);
    }
}

// VERIFY: c886e670 auto
// OFFSET: 0x005E9BC0
static int32_t Script_GetInventoryItemTexture(lua_State* L) {
    const char* token;
    int32_t slot = 0;

    if (!GetUnitAndSlotFromLua(L, token, slot)) {
        return 0;
    }

    CGPlayer_C* unit = static_cast<CGPlayer_C*>(GetUnitFromName(token));

    if (CGCharacterInfo::CanInspect(unit)) {
        int32_t displayId = 0;

        if (slot == INVSLOT_AMMO) {
            if (unit->IsActivePlayer()) {
                int32_t ammoId = CGCharacterInfo::GetActivePlayerAmmoID(unit);

                if (ammoId && unit->GetBag()->GetItemTypeCount(ammoId, BAG_SEARCH_NONE)) {
                    WOWGUID requester = unit->m_obj->m_guid;
                    ItemStats_C* stats = g_itemDBCache.GetRecord(ammoId, requester, UnitInventoryChangedCallback, nullptr, false);

                    if (stats) {
                        displayId = stats->m_displayId;
                    }
                }
            }
        } else {
            const VisibleItem_C* visible = unit->GetVisibleItem(slot);

            if (visible && visible->m_itemId) {
                displayId = const_cast<VisibleItem_C*>(visible)->GetDisplayID();
            } else {
                const CGItem_C* item = static_cast<const CGBag_C*>(unit->GetBag())->GetItemPointer(slot);

                if (item && !(item->m_modelFlags & OBJECT_MODEL_FLAGS::OBJECT_MODEL_FLAG_DISABLED)) {
                    displayId = item->GetDisplayID();
                }
            }
        }

        if (displayId) {
            char texture[260];
            CGItem_C::GetInventoryArtPath(texture, sizeof(texture), displayId);
            lua_pushstring(L, texture);
            return 1;
        }
    }

    lua_pushnil(L);
    return 1;
}

// VERIFY: cfe5fc3d auto
// OFFSET: 0x005EAC00
static int32_t Script_UpdateInventoryAlertStatus(lua_State* L) {
    CGCharacterInfo::UpdateInventoryAlerts();
    return 0;
}

// VERIFY: 3d87fc58 auto
// OFFSET: 0x005E7780
static int32_t Script_HasInspectHonorData(lua_State* L) {
    if (CGCharacterInfo::m_hasHonorData) {
        lua_pushnumber(L, 1.0);
    } else {
        lua_pushnil(L);
    }

    return 1;
}

// VERIFY: 6245d206 auto
// OFFSET: 0x005E7700
static int32_t Script_KeyRingButtonIDToInvSlotID(lua_State* L) {
    if (!lua_isnumber(L, 1)) {
        luaL_error(L, "Usage: KeyRingButtonIDToInvSlotID(buttonID)");
        return 0;
    }

    lua_pushnumber(L, static_cast<int32_t>(lua_tonumber(L, 1)) + 86);
    return 1;
}

// VERIFY: eec95ec5 manual
// OFFSET: 0x005EAC10
static int32_t Script_OffhandHasWeapon(lua_State* L) {
    CGPlayer_C* player = static_cast<CGPlayer_C*>(ClntObjMgrObjectPtr(ClntObjMgrGetActivePlayer(), TYPE_PLAYER, __FILE__, __LINE__));
    CGItem_C* item = player ? player->m_bag.GetItemPointer(INVSLOT_OFFHAND) : nullptr;

    if (item && item->GetClassID() == ITEM_CLASS::ITEM_CLASS_WEAPON) {
        lua_pushnumber(L, 1.0);
    } else {
        lua_pushnil(L);
    }

    return 1;
}

// VERIFY: a7d955ef manual
// OFFSET: 0x005E7FA0
static int32_t Script_GetInventoryAlertStatus(lua_State* L) {
    if (!lua_isnumber(L, 1)) {
        luaL_error(L, "Usage: GetInventoryAlertStatus(index)");
        return 0;
    }

    uint32_t index = static_cast<uint32_t>(lua_tonumber(L, 1)) - 1;
    int32_t status = index >= CGCharacterInfo::m_invAlertStatus.m_count ? 0 : CGCharacterInfo::m_invAlertStatus.m_data[index];
    lua_pushnumber(L, status);
    return 1;
}

// VERIFY: cd7a1415 manual
// OFFSET: 0x005EAE90
static int32_t Script_HasWandEquipped(lua_State* L) {
    CGPlayer_C* player = static_cast<CGPlayer_C*>(ClntObjMgrObjectPtr(ClntObjMgrGetActivePlayer(), TYPE_PLAYER, __FILE__, __LINE__));

    if (player && static_cast<uint32_t>(player->m_bag.m_numSlots) > INVSLOT_RANGED && player->m_bag.m_slots[INVSLOT_RANGED]) {
        CGItem_C* item = static_cast<CGItem_C*>(ClntObjMgrObjectPtr(player->m_bag.m_slots[INVSLOT_RANGED], TYPE_ITEM, __FILE__, __LINE__));

        if (item && item->GetSubtypeID() == ITEM_SUBCLASS_WEAPON::ITEM_SUBCLASS_WEAPON_WAND) {
            lua_pushnumber(L, 1.0);
            return 1;
        }
    }

    lua_pushnil(L);
    return 1;
}

// VERIFY: ee365ef7 manual
// OFFSET: 0x005E77C0
static int32_t Script_GetInspectHonorData(lua_State* L) {
    lua_pushnumber(L, CGCharacterInfo::m_inspectTodayHonorableKills);
    lua_pushnumber(L, CGCharacterInfo::m_inspectTodayHonor);
    lua_pushnumber(L, CGCharacterInfo::m_inspectYesterdayHonorableKills);
    lua_pushnumber(L, CGCharacterInfo::m_inspectYesterdayHonor);
    lua_pushnumber(L, CGCharacterInfo::m_inspectLifetimeHonorableKills);
    lua_pushnumber(L, CGCharacterInfo::m_inspectLifetimeHighestRank);
    return 6;
}

// VERIFY: 10a2b29c manual
// OFFSET: 0x005E7D60
static int32_t Script_GetInventorySlotInfo(lua_State* L) {
    if (lua_isstring(L, 1)) {
        const char* name = lua_tolstring(L, 1, nullptr);
        int32_t count = g_paperDollItemFrameDB.GetNumRecords();

        for (int32_t i = 0; i < count; i++) {
            PaperDollItemFrameRec* rec = i < 0 || i >= g_paperDollItemFrameDB.GetNumRecords() ? nullptr : &g_paperDollItemFrameDB.m_records[i];

            if (rec && !SStrCmpI(rec->m_itemButtonName, name, STORM_MAX_STR)) {
                lua_pushnumber(L, rec->m_slotNumber);
                lua_pushstring(L, rec->m_slotIcon);

                // PaperDollItemFrame slot numbers are one-based (the Lua inventory slot IDs).
                if (rec->m_slotNumber == INVSLOT_RANGED + 1) {
                    lua_pushnumber(L, 1.0);
                } else {
                    lua_pushnil(L);
                }

                return 3;
            }
        }
    }

    luaL_error(L, "Invalid inventory slot in GetInventorySlotInfo");
    return 0;
}

// VERIFY: 3c72664e manual
// OFFSET: 0x005EA6E0
static int32_t Script_IsInventoryItemLocked(lua_State* L) {
    int32_t slot = 0;

    if (!ResolveInventorySlotArg(L, 1, slot)) {
        return 0;
    }

    CGPlayer_C* player = slot != -1 ? static_cast<CGPlayer_C*>(ClntObjMgrObjectPtr(ClntObjMgrGetActivePlayer(), TYPE_PLAYER, __FILE__, __LINE__)) : nullptr;
    const CGItem_C* item = player ? static_cast<const CGBag_C*>(&player->m_bag)->GetItemPointer(slot) : nullptr;

    if (item && (item->m_itemFlags & CGItem_C::ITEM_CLIENT_FLAGS::ITEM_CLIENT_LOCKED)) {
        lua_pushnumber(L, 1.0);
    } else {
        lua_pushnil(L);
    }

    return 1;
}

// VERIFY: 2fff9517 manual
// OFFSET: 0x005E7E60
static int32_t Script_GetInventoryItemCooldown(lua_State* L) {
    const char* unitName;
    int32_t slot = 0;

    if (!GetUnitAndSlotFromLua(L, unitName, slot)) {
        return 0;
    }

    CGPlayer_C* unit;
    CGItem_C* item;

    if (slot != -1 && CGCharacterInfo::CanInspect(unit = static_cast<CGPlayer_C*>(GetUnitFromName(unitName))) && (item = unit->m_bag.GetItemPointer(slot)) && item->GetEnchantmentSpell(SPELL_EFFECT_NONE) && (!item->GetUsableSpellCharges() || item->GetCurrentSpellCharges())) {
        uint32_t start = 0;
        uint32_t duration = 0;
        uint32_t enable = 0;
        Spell_C_GetItemCooldown(item, &duration, &start, &enable);
        lua_pushnumber(L, start * 0.001);
        lua_pushnumber(L, duration * 0.001);
        lua_pushnumber(L, enable);
    } else {
        lua_pushnumber(L, 0.0);
        lua_pushnumber(L, 0.0);
        lua_pushnumber(L, 0.0);
    }

    return 3;
}

// VERIFY: fa692082 manual
// OFFSET: 0x005E9D80
static int32_t Script_GetInventoryItemBroken(lua_State* L) {
    const char* unitName;
    int32_t slot = 0;

    if (!GetUnitAndSlotFromLua(L, unitName, slot)) {
        return 0;
    }

    CGPlayer_C* unit = static_cast<CGPlayer_C*>(GetUnitFromName(unitName));
    CGItem_C* item;

    if (!CGCharacterInfo::CanInspect(unit) || slot == INVSLOT_AMMO || !(item = unit->m_bag.GetItemPointer(slot)) || (item->m_item->m_itemFieldFlags & ITEM_DYNAMIC_FLAGS::ITEM_DFLAG_WRAPPED) || !item->m_item->m_itemFieldMaxdurability || item->GetDurability()) {
        lua_pushnil(L);
        return 1;
    }

    lua_pushnumber(L, 1.0);
    return 1;
}

// VERIFY: 7734206d manual
// OFFSET: 0x005E9E40
static int32_t Script_GetInventoryItemCount(lua_State* L) {
    const char* unitName;
    int32_t slot = 0;

    if (!GetUnitAndSlotFromLua(L, unitName, slot)) {
        return 0;
    }

    CGPlayer_C* unit = static_cast<CGPlayer_C*>(GetUnitFromName(unitName));

    if (!CGCharacterInfo::CanInspect(unit)) {
        lua_pushnumber(L, 1.0);
        return 1;
    }

    if (slot == INVSLOT_AMMO) {
        if (unit->IsActivePlayer()) {
            int32_t ammo = CGCharacterInfo::GetActivePlayerAmmoID(unit);

            if (ammo) {
                lua_pushnumber(L, unit->GetBag()->GetItemTypeCount(ammo, BAG_SEARCH_NONE));
                return 1;
            }
        }

        lua_pushnumber(L, 1.0);
        return 1;
    }

    CGItem_C* item = unit->m_bag.GetItemPointer(slot);

    if (!item) {
        lua_pushnumber(L, 1.0);
        return 1;
    }

    if (!(item->m_obj->m_type & TYPE_CONTAINER)) {
        lua_pushnumber(L, item->m_item->m_itemFieldStackCount);
        return 1;
    }

    if (slot > INVSLOT_BAG3) {
        lua_pushnumber(L, 0.0);
        return 1;
    }

    for (int32_t i = 0; i < g_itemSubClassDB.GetNumRecords(); i++) {
        ItemSubClassRec* rec = g_itemSubClassDB.GetRecordByIndex(i);

        if (rec->m_classID != static_cast<int32_t>(item->GetClassID()) || rec->m_subClassID != static_cast<int32_t>(item->GetSubtypeID())) {
            continue;
        }

        if (!(rec->m_displayFlags & ITEM_SUBCLASS_DISPLAY_FLAG_SHOW_CONTENTS_COUNT)) {
            break;
        }

        if (item->GetBag()->GetItemTypeCount(-1, BAG_SEARCH_NONE) <= 0) {
            lua_pushnumber(L, 0.0);
        } else {
            lua_pushnumber(L, item->GetBag()->GetItemTypeCount(-1, BAG_SEARCH_NONE));
        }

        return 1;
    }

    lua_pushnumber(L, 0.0);
    return 1;
}

// VERIFY: 864b2e9b auto
// OFFSET: 0x005EA5F0
static int32_t Script_PickupInventoryItem(lua_State* L) {
    int32_t slot = 0;

    if (ResolveInventorySlotArg(L, 1, slot)) {
        CGCharacterInfo::PickupInventoryItem(slot);
    }

    return 0;
}

// VERIFY: c662896d auto
// OFFSET: 0x005EA7F0
static int32_t Script_PutItemInBackpack(lua_State* L) {
    if (CGCharacterInfo::PutItemInBag(0xFF)) {
        lua_pushnumber(L, 1.0);
    } else {
        lua_pushnil(L);
    }

    return 1;
}

// VERIFY: 307bdc3f manual
// OFFSET: 0x005EA880
static int32_t Script_CursorCanGoInSlot(lua_State* L) {
    int32_t slot = 0;

    if (!ResolveInventorySlotArg(L, 1, slot)) {
        return 0;
    }

    CGPlayer_C* player = static_cast<CGPlayer_C*>(ClntObjMgrObjectPtr(ClntObjMgrGetActivePlayer(), TYPE_PLAYER, __FILE__, __LINE__));

    if ((player && player->ValidateSlot(slot, CGGameUI::GetCursorItem())) || (slot == INVSLOT_AMMO && CGGameUI::m_cursorItemType == UICURSOR_AMMO)) {
        lua_pushnumber(L, 1.0);
    } else {
        lua_pushnil(L);
    }

    return 1;
}

// VERIFY: f4825e25 manual
// OFFSET: 0x005EACA0
static int32_t Script_GetWeaponEnchantInfo(lua_State* L) {
    CGPlayer_C* player = static_cast<CGPlayer_C*>(ClntObjMgrObjectPtr(ClntObjMgrGetActivePlayer(), TYPE_PLAYER, __FILE__, __LINE__));

    if (!player) {
        lua_pushnil(L);
        lua_pushnil(L);
        lua_pushnil(L);
        lua_pushnil(L);
        lua_pushnil(L);
        lua_pushnil(L);
        return 6;
    }

    for (int32_t slot = INVSLOT_MAINHAND; slot <= INVSLOT_OFFHAND; slot++) {
        CGItem_C* item = player->m_bag.GetItemPointer(slot);

        if (item && item->GetEnchantmentId(CGItemData::ENCHANTMENT_SLOT::TEMPORARY)) {
            lua_pushnumber(L, 1.0);

            if (item->GetEnchantmentDuration(CGItemData::ENCHANTMENT_SLOT::TEMPORARY)) {
                lua_pushnumber(L, item->GetEnchantmentTimeLeft(1));
            } else {
                lua_pushnil(L);
            }

            lua_pushnumber(L, item->GetEnchantmentCharges(CGItemData::ENCHANTMENT_SLOT::TEMPORARY));
        } else {
            lua_pushnil(L);
            lua_pushnil(L);
            lua_pushnil(L);
        }
    }

    return 6;
}

// VERIFY: d5cfb323 manual
// OFFSET: 0x005EAAF0
static int32_t Script_GetGuildInfo(lua_State* L) {
    if (!lua_isstring(L, 1)) {
        luaL_error(L, "Usage: GetGuildInfo(\"unit\")");
        return 0;
    }

    CGUnit_C* unit = GetUnitFromName(lua_tolstring(L, 1, nullptr));

    if (unit && (unit->m_obj->m_type & TYPE_PLAYER)) {
        CGPlayer_C* player = static_cast<CGPlayer_C*>(unit);
        int32_t guildId = player->m_player->playerGuildid;

        if (guildId) {
            WOWGUID guid = unit->m_obj->m_guid;
            GuildStats_C* guild = g_guildInfoCache.GetRecord(guildId, guid, GuildNameCallback, nullptr, false);

            if (guild) {
                char rankName[64];
                SStrCopy(rankName, guild->m_rankNames[player->m_player->playerGuildrank], STORM_MAX_STR);
                lua_pushstring(L, guild->m_name);
                lua_pushstring(L, rankName);
                lua_pushnumber(L, player->m_player->playerGuildrank);
                return 3;
            }
        }
    }

    lua_pushnil(L);
    lua_pushnil(L);
    lua_pushnumber(L, 0.0);
    return 3;
}

// VERIFY: f2ea1f12 auto
// OFFSET: 0x005EA780
static int32_t Script_PutItemInBag(lua_State* L) {
    int32_t slot = 0;

    if (!ResolveInventorySlotArg(L, 1, slot) || slot < INVSLOT_BAG0) {
        return 0;
    }

    if (CGCharacterInfo::PutItemInBag(slot)) {
        lua_pushnumber(L, 1.0);
    } else {
        lua_pushnil(L);
    }

    return 1;
}

// STATIC: 0x00AD1270
// VERIFY: 092345f5 auto
// OFFSET: 0x005E7640
static void InspectArenaTeamCacheCallback(int32_t id, const WOWGUID& guid, void* param, bool success) {
    if (success) {
        FrameScript_SignalEvent(SCRIPT_EVENT_INSPECT_HONOR_UPDATE, nullptr);
    }
}

// VERIFY: f116b920 manual
// OFFSET: 0x005E7890
static int32_t Script_ClearInspectPlayer(lua_State* L) {
    WOWGUID none = WOWGUID();

    if (CGCharacterInfo::m_inspectTarget) {
        CGCharacterInfo::m_inspectTarget = WOWGUID();
        CGCharacterInfo::m_hasHonorData = 0;
        CGCharacterInfo::m_honorRequestPending = 0;
        CGCharacterInfo::m_inspectArenaTeams[0].m_teamId = 0;
        CGCharacterInfo::m_inspectArenaTeams[1].m_teamId = 0;
        CGCharacterInfo::m_inspectArenaTeams[2].m_teamId = 0;
        CGTalentInfo_Inspect::SetInspectTarget(none);
    }

    return 0;
}

// VERIFY: 626f663f manual
// OFFSET: 0x005E8030
static int32_t Script_GetInspectArenaTeamData(lua_State* L) {
    if (!lua_isnumber(L, 1)) {
        luaL_error(L, "Usage: GetInspectArenaTeamData(index)");
        return 0;
    }

    uint32_t index = static_cast<int32_t>(lua_tonumber(L, 1)) - 1;

    if (index >= MAX_ARENA_TEAMS) {
        return 0;
    }

    InspectArenaTeam* team = &CGCharacterInfo::m_inspectArenaTeams[index];

    if (!team || !team->m_teamId) {
        return 0;
    }

    WOWGUID requester = CGCharacterInfo::m_inspectTarget;
    ArenaTeamCache* cache = g_arenaTeamCache.GetRecord(team->m_teamId, requester, &InspectArenaTeamCacheCallback, nullptr, false);

    if (!cache) {
        return 0;
    }

    lua_pushstring(L, cache->m_name);
    lua_pushnumber(L, static_cast<int32_t>(cache->m_type));
    lua_pushnumber(L, static_cast<int32_t>(team->m_rating));
    lua_pushnumber(L, static_cast<int32_t>(team->m_weekGames));
    lua_pushnumber(L, static_cast<int32_t>(team->m_weekWins));
    lua_pushnumber(L, static_cast<int32_t>(team->m_seasonGames));
    lua_pushnumber(L, static_cast<int32_t>(team->m_personalRating));
    uint32_t color = cache->m_backgroundColor;
    lua_pushnumber(L, static_cast<uint8_t>(color >> 16) * 0.0039215689);
    lua_pushnumber(L, static_cast<uint8_t>(color >> 8) * 0.0039215689);
    lua_pushnumber(L, static_cast<uint8_t>(color) * 0.0039215689);
    lua_pushnumber(L, static_cast<int32_t>(cache->m_emblemStyle));
    color = cache->m_emblemColor;
    lua_pushnumber(L, static_cast<uint8_t>(color >> 16) * 0.0039215689);
    lua_pushnumber(L, static_cast<uint8_t>(color >> 8) * 0.0039215689);
    lua_pushnumber(L, static_cast<uint8_t>(color) * 0.0039215689);
    lua_pushnumber(L, static_cast<int32_t>(cache->m_borderStyle));
    color = cache->m_borderColor;
    lua_pushnumber(L, static_cast<uint8_t>(color >> 16) * 0.0039215689);
    lua_pushnumber(L, static_cast<uint8_t>(color >> 8) * 0.0039215689);
    lua_pushnumber(L, static_cast<uint8_t>(color) * 0.0039215689);
    return 18;
}

// VERIFY: 795ba989 manual
// OFFSET: 0x005E95C0
static int32_t Script_GetInventoryItemsForSlot(lua_State* L) {
    uint32_t slot = 0;

    if (lua_isnumber(L, 1)) {
        slot = static_cast<int32_t>(lua_tonumber(L, 1) - 1.0);

        if (slot > EQUIPPED_LAST) {
            return 0;
        }
    } else {
        if (lua_isstring(L, 1)) {
            const char* name = lua_tolstring(L, 1, nullptr);

            for (int32_t i = 0; i < g_paperDollItemFrameDB.GetNumRecords(); i++) {
                PaperDollItemFrameRec* rec = i >= 0 && i < g_paperDollItemFrameDB.GetNumRecords() ? &g_paperDollItemFrameDB.m_records[i] : nullptr;

                if (rec && !SStrCmpI(rec->m_itemButtonName, name, STORM_MAX_STR)) {
                    slot = rec->m_slotNumber;
                }
            }
        }

        if (!slot) {
            luaL_error(L, "Usage: GetInventoryItemsForSlot(slot [, returnTable])");
            return 0;
        }
    }

    if (lua_type(L, 2) != LUA_TTABLE) {
        lua_createtable(L, 0, 0);
    }

    CGPlayer_C* player = ClntObjMgrGetActivePlayerObj();

    if (!player) {
        return 0;
    }

    CGBag_C* inventory = player->GetBag();
    ChrClassesRec* chrClass = g_chrClassesDB.GetRecord(player->m_unit->classId);

    if (!chrClass) {
        return 0;
    }

    int32_t bypass = (chrClass->m_flags & ChrClassesRec::CLASS_FLAGS::HAS_RELIC_SLOT) != 0;

    for (int32_t i = EQUIPPED_FIRST; i <= EQUIPPED_LAST; i++) {
        CGItem_C* item = inventory->GetItemPointer(i);

        if (item && item->CanGoInSlot(slot, bypass) && CGCharacterInfo::CanEquipItem(item, slot)) {
            lua_checkstack(L, 2);
            lua_pushnumber(L, i + 0x100001);
            lua_pushnumber(L, static_cast<int32_t>(item->m_obj->m_entryID));
            lua_settable(L, -3);
        }
    }

    for (int32_t i = BACKPACK_FIRST; i <= BACKPACK_LAST; i++) {
        CGItem_C* item = inventory->GetItemPointer(i);

        if (item && item->CanGoInSlot(slot, bypass)) {
            WOWGUID none = WOWGUID();
            ItemStats_C* stats = g_itemDBCache.GetRecord(item->m_obj->m_entryID, none, nullptr, nullptr, false);

            if (stats && CGCharacterInfo::CanEquipItemInSlot(stats, slot)) {
                lua_checkstack(L, 2);
                lua_pushnumber(L, i + 0x2FFFEA);
                lua_pushnumber(L, static_cast<int32_t>(item->m_obj->m_entryID));
                lua_settable(L, -3);
            }
        }
    }

    for (uint32_t bagIndex = 0; bagIndex < 4; bagIndex++) {
        CGObject_C* container = ClntObjMgrObjectPtr(GetBagAtIndex(bagIndex), TYPE_CONTAINER, __FILE__, __LINE__);

        if (!container) {
            continue;
        }

        CGBag_C* bag = container->GetBag();
        int32_t location = ((bagIndex + 1) << 8) | 0x300000;

        for (int32_t i = 0; i <= bag->m_numSlots; i++) {
            CGItem_C* item = bag->GetItemPointer(i);

            if (item && item->CanGoInSlot(slot, bypass)) {
                WOWGUID none = WOWGUID();
                ItemStats_C* stats = g_itemDBCache.GetRecord(item->m_obj->m_entryID, none, nullptr, nullptr, false);

                if (stats && CGCharacterInfo::CanEquipItemInSlot(stats, slot)) {
                    lua_checkstack(L, 2);
                    lua_pushnumber(L, i + location + 1);
                    lua_pushnumber(L, static_cast<int32_t>(item->m_obj->m_entryID));
                    lua_settable(L, -3);
                }
            }
        }
    }

    if (!CGBankInfo::m_banker) {
        return 1;
    }

    for (int32_t i = BANKGENERIC_FIRST; i <= BANKGENERIC_LAST; i++) {
        CGItem_C* item = inventory->GetItemPointer(i);

        if (item && item->CanGoInSlot(slot, bypass)) {
            WOWGUID none = WOWGUID();
            ItemStats_C* stats = g_itemDBCache.GetRecord(item->m_obj->m_entryID, none, nullptr, nullptr, false);

            if (stats && CGCharacterInfo::CanEquipItemInSlot(stats, slot)) {
                lua_checkstack(L, 2);
                lua_pushnumber(L, i + 0x400001);
                lua_pushnumber(L, static_cast<int32_t>(item->m_obj->m_entryID));
                lua_settable(L, -3);
            }
        }
    }

    for (uint32_t bagIndex = 4; bagIndex < 11; bagIndex++) {
        CGObject_C* container = ClntObjMgrObjectPtr(GetBagAtIndex(bagIndex), TYPE_CONTAINER, __FILE__, __LINE__);

        if (!container) {
            continue;
        }

        CGBag_C* bag = container->GetBag();

        for (int32_t i = 0; i <= bag->m_numSlots; i++) {
            CGItem_C* item = bag->GetItemPointer(i);

            if (item && item->CanGoInSlot(slot, bypass)) {
                WOWGUID none = WOWGUID();
                ItemStats_C* stats = g_itemDBCache.GetRecord(item->m_obj->m_entryID, none, nullptr, nullptr, false);

                if (stats && CGCharacterInfo::CanEquipItemInSlot(stats, slot)) {
                    lua_checkstack(L, 2);
                    lua_pushnumber(L, static_cast<int32_t>((((bagIndex - 3) | 0x6000) << 8) + i + 1));
                    lua_pushnumber(L, static_cast<int32_t>(item->m_obj->m_entryID));
                    lua_settable(L, -3);
                }
            }
        }
    }

    return 1;
}

// VERIFY: 07e57135 manual
// OFFSET: 0x005EA040
static int32_t Script_GetInventoryItemQuality(lua_State* L) {
    const char* token;
    int32_t slot = 0;

    if (!GetUnitAndSlotFromLua(L, token, slot)) {
        return 0;
    }

    CGPlayer_C* unit = static_cast<CGPlayer_C*>(GetUnitFromName(token));

    if (!CGCharacterInfo::CanInspect(unit)) {
        lua_pushnil(L);
        return 1;
    }

    ItemStats_C* stats;

    if (slot != -1) {
        CGItem_C* item = unit->m_bag.GetItemPointer(slot);

        if (!item) {
            lua_pushnil(L);
            return 1;
        }

        WOWGUID none = WOWGUID();
        stats = g_itemDBCache.GetRecord(item->m_obj->m_entryID, none, nullptr, nullptr, false);
    } else {
        if (unit->m_obj->m_guid != ClntObjMgrGetActivePlayer()) {
            lua_pushnil(L);
            return 1;
        }

        int32_t ammo = CGCharacterInfo::GetActivePlayerAmmoID(unit);

        if (!ammo) {
            lua_pushnil(L);
            return 1;
        }

        WOWGUID requester = unit->m_obj->m_guid;
        stats = g_itemDBCache.GetRecord(ammo, requester, &UnitInventoryChangedCallback, nullptr, false);
    }

    if (!stats) {
        lua_pushnil(L);
        return 1;
    }

    lua_pushnumber(L, stats->m_inventoryType ? static_cast<int32_t>(stats->m_quality) : -1);
    return 1;
}

// VERIFY: 57bc036f manual
// OFFSET: 0x005EA170
static int32_t Script_GetInventoryItemDurability(lua_State* L) {
    if (!lua_isnumber(L, 1)) {
        luaL_error(L, "Usage: GetInventoryItemDurability(slot)");
        return 0;
    }

    int32_t slot = 0;

    if (!ResolveInventorySlotArg(L, 1, slot) || slot == INVSLOT_AMMO) {
        return 0;
    }

    CGPlayer_C* player = ClntObjMgrGetActivePlayerObj();

    if (!player) {
        return 0;
    }

    CGItem_C* item = player->m_bag.GetItemPointer(slot);

    if (!item) {
        return 0;
    }

    int32_t maxDurability = item->GetMaxDurability();

    if (!maxDurability) {
        return 0;
    }

    lua_pushnumber(L, static_cast<int32_t>(item->GetDurability()));
    lua_pushnumber(L, maxDurability);
    return 2;
}

// VERIFY: ab73b077 manual
// OFFSET: 0x005EA270
static int32_t Script_GetInventoryItemLink(lua_State* L) {
    const char* token;
    int32_t slot = 0;

    if (!GetUnitAndSlotFromLua(L, token, slot)) {
        return 0;
    }

    CGPlayer_C* unit = static_cast<CGPlayer_C*>(GetUnitFromName(token));

    if (!CGCharacterInfo::CanInspect(unit)) {
        return 0;
    }

    WOWGUID guid = unit->m_obj->m_guid;
    WOWGUID activePlayer = ClntObjMgrGetActivePlayer();

    if (slot == INVSLOT_AMMO) {
        int32_t ammo = guid == activePlayer ? CGCharacterInfo::GetActivePlayerAmmoID(unit) : 0;
        WOWGUID none = WOWGUID();
        ItemStats_C* stats = g_itemDBCache.GetRecord(ammo, none, nullptr, nullptr, false);

        if (stats) {
            lua_pushstring(L, CGTooltip::GetItemHyperlinkString(ammo, stats->m_quality, 0, 0, 0));
            return 1;
        }
    } else if (guid == activePlayer) {
        CGItem_C* item = unit->m_bag.GetItemPointer(slot);

        if (item) {
            lua_pushstring(L, CGTooltip::GetItemHyperlinkString(item));
            return 1;
        }
    } else {
        InspectItem* inspected = unit->GetInspectedItem(slot);

        if (inspected && inspected->m_itemId) {
            WOWGUID none = WOWGUID();
            ItemStats_C* stats = g_itemDBCache.GetRecord(inspected->m_itemId, none, nullptr, nullptr, false);

            if (stats) {
                lua_pushstring(L, CGTooltip::CreateItemLink(inspected->m_itemId, stats->m_quality, inspected->m_enchants[CGItemData::ENCHANTMENT_SLOT::PERMANENT], &inspected->m_enchants[CGItemData::ENCHANTMENT_SLOT::SOCKET_1], static_cast<uint16_t>(inspected->m_randomPropertiesId), inspected->m_propertySeed));
                return 1;
            }
        }
    }

    return 0;
}

// VERIFY: 69e24afc manual
// OFFSET: 0x005EA3E0
static int32_t Script_GetInventoryItemID(lua_State* L) {
    const char* token;
    int32_t slot = 0;

    if (!GetUnitAndSlotFromLua(L, token, slot)) {
        return 0;
    }

    CGPlayer_C* unit = static_cast<CGPlayer_C*>(GetUnitFromName(token));

    if (!CGCharacterInfo::CanInspect(unit)) {
        return 0;
    }

    WOWGUID guid = unit->m_obj->m_guid;
    WOWGUID activePlayer = ClntObjMgrGetActivePlayer();

    if (slot == INVSLOT_AMMO) {
        if (guid == activePlayer) {
            int32_t ammo = CGCharacterInfo::GetActivePlayerAmmoID(unit);

            if (ammo) {
                lua_pushnumber(L, ammo);
                return 1;
            }
        }
    } else if (guid == activePlayer) {
        CGItem_C* item = unit->m_bag.GetItemPointer(slot);

        if (item) {
            lua_pushnumber(L, static_cast<int32_t>(item->m_obj->m_entryID));
            return 1;
        }
    } else {
        const VisibleItem_C* visible = unit->GetVisibleItem(slot);

        if (visible) {
            int32_t itemId = abs(visible->m_itemId);

            if (itemId) {
                lua_pushnumber(L, itemId);
                return 1;
            }
        }
    }

    return 0;
}

// VERIFY: b474e23d manual
// OFFSET: 0x005EA4F0
static int32_t Script_GetInventoryItemGems(lua_State* L) {
    int32_t slot;

    if (!lua_isnumber(L, 1) || (slot = 0, !ResolveInventorySlotArg(L, 1, slot))) {
        luaL_error(L, "Usage: GetInventoryItemGems(slot)");
        return 0;
    }

    if (slot == INVSLOT_AMMO) {
        return 0;
    }

    CGPlayer_C* player = ClntObjMgrGetActivePlayerObj();

    if (!player) {
        return 3;
    }

    CGItem_C* item = player->m_bag.GetItemPointer(slot);

    if (!item) {
        return 0;
    }

    for (int32_t i = 0; i < 3; i++) {
        SpellItemEnchantmentRec* enchant = g_spellItemEnchantmentDB.GetRecord(item->GetEnchantmentId(i + 2));

        if (enchant && enchant->m_srcItemID) {
            lua_pushnumber(L, enchant->m_srcItemID);
        } else {
            lua_pushnil(L);
        }
    }

    return 3;
}

// VERIFY: 3c11a723 auto
// OFFSET: 0x005EA630
static int32_t Script_UseInventoryItem(lua_State* L) {
    int32_t slot = 0;

    if (!ResolveInventorySlotArg(L, 1, slot) || slot == INVSLOT_AMMO) {
        return 0;
    }

    WOWGUID target;

    if (Script_GetGUIDFromToken(lua_tolstring(L, 2, nullptr), target, true)) {
        CGCharacterInfo::UseItem(slot, &target);
    }

    return 0;
}

// VERIFY: 8abca478 auto
// OFFSET: 0x005EA6A0
static int32_t Script_SocketInventoryItem(lua_State* L) {
    int32_t slot = 0;

    if (ResolveInventorySlotArg(L, 1, slot) && slot != -1) {
        CGCharacterInfo::SocketInventoryItem(slot);
    }

    return 0;
}

// VERIFY: d7ebadef auto
// OFFSET: 0x005EA840
static int32_t Script_PickupBagFromSlot(lua_State* L) {
    int32_t slot = 0;

    if (ResolveInventorySlotArg(L, 1, slot) && slot >= INVSLOT_BAG0) {
        CGCharacterInfo::PickupBag(slot);
    }

    return 0;
}

// VERIFY: 6371d69b auto
// OFFSET: 0x005EA930
static int32_t Script_ShowInventorySellCursor(lua_State* L) {
    if (Spell_C_IsTargeting() || CursorGetResetMode() != POINT_CURSOR) {
        return 0;
    }

    int32_t slot = 0;

    if (!ResolveInventorySlotArg(L, 1, slot) || slot == INVSLOT_AMMO) {
        return 0;
    }

    CGPlayer_C* player = ClntObjMgrGetActivePlayerObj();

    if (!player) {
        return 0;
    }

    CGItem_C* item = player->GetBag()->GetItemPointer(slot);

    if (item && !(item->m_itemFlags & CGItem_C::ITEM_CLIENT_FLAGS::ITEM_CLIENT_LOCKED)) {
        CursorSetMode(BUY_CURSOR);
    }

    return 0;
}

// VERIFY: 8c2943fb manual
// OFFSET: 0x005EA9B0
static int32_t Script_SetInventoryPortraitTexture(lua_State* L) {
    CSimpleTexture* texture = static_cast<CSimpleTexture*>(FrameScript_GetObjectThis(L, CSimpleTexture::GetObjectType()));
    texture->SetTexture(static_cast<CTexture*>(nullptr));
    int32_t slot = 0;

    if (!lua_isstring(L, 2)) {
        luaL_error(L, "Usage: SetInventoryPortraitTexture(texture, unit, slot)");
        return 0;
    }

    if (!ResolveInventorySlotArg(L, 3, slot)) {
        return 0;
    }

    CGUnit_C* unit = GetUnitFromName(lua_tolstring(L, 2, nullptr));

    if (!unit || !(unit->m_obj->m_type & TYPE_PLAYER)) {
        return 0;
    }

    CGPlayer_C* player = static_cast<CGPlayer_C*>(unit);
    CGItem_C* item = slot == INVSLOT_AMMO ? player->m_bag.FindItemOfType(CGCharacterInfo::GetActivePlayerAmmoID(player), BAG_SEARCH_NONE) : player->m_bag.GetItemPointer(slot);

    if (item) {
        char buffer[260];
        item->GetInventoryArtPath(buffer, sizeof(buffer));
        SetPortraitTexture(texture, buffer);
    }

    return 0;
}

// VERIFY: 3325159b auto
// OFFSET: 0x005EAC90
static int32_t Script_RequestInspectHonorData(lua_State* L) {
    CGCharacterInfo::RequestInspectHonorData();
    return 0;
}

static FrameScript_Method s_ScriptFunctions[] = {
    { "GetInventorySlotInfo", &Script_GetInventorySlotInfo },
    { "GetInventoryItemsForSlot", &Script_GetInventoryItemsForSlot },
    { "GetInventoryItemTexture", &Script_GetInventoryItemTexture },
    { "GetInventoryItemBroken", &Script_GetInventoryItemBroken },
    { "GetInventoryItemCount", &Script_GetInventoryItemCount },
    { "GetInventoryItemQuality", &Script_GetInventoryItemQuality },
    { "GetInventoryItemCooldown", &Script_GetInventoryItemCooldown },
    { "GetInventoryItemDurability", &Script_GetInventoryItemDurability },
    { "GetInventoryItemLink", &Script_GetInventoryItemLink },
    { "GetInventoryItemID", &Script_GetInventoryItemID },
    { "GetInventoryItemGems", &Script_GetInventoryItemGems },
    { "KeyRingButtonIDToInvSlotID", &Script_KeyRingButtonIDToInvSlotID },
    { "PickupInventoryItem", &Script_PickupInventoryItem },
    { "UseInventoryItem", &Script_UseInventoryItem },
    { "SocketInventoryItem", &Script_SocketInventoryItem },
    { "IsInventoryItemLocked", &Script_IsInventoryItemLocked },
    { "PutItemInBag", &Script_PutItemInBag },
    { "PutItemInBackpack", &Script_PutItemInBackpack },
    { "PickupBagFromSlot", &Script_PickupBagFromSlot },
    { "CursorCanGoInSlot", &Script_CursorCanGoInSlot },
    { "ShowInventorySellCursor", &Script_ShowInventorySellCursor },
    { "SetInventoryPortraitTexture", &Script_SetInventoryPortraitTexture },
    { "GetGuildInfo", &Script_GetGuildInfo },
    { "GetInventoryAlertStatus", &Script_GetInventoryAlertStatus },
    { "UpdateInventoryAlertStatus", &Script_UpdateInventoryAlertStatus },
    { "OffhandHasWeapon", &Script_OffhandHasWeapon },
    { "HasInspectHonorData", &Script_HasInspectHonorData },
    { "RequestInspectHonorData", &Script_RequestInspectHonorData },
    { "GetInspectHonorData", &Script_GetInspectHonorData },
    { "GetInspectArenaTeamData", &Script_GetInspectArenaTeamData },
    { "ClearInspectPlayer", &Script_ClearInspectPlayer },
    { "GetWeaponEnchantInfo", &Script_GetWeaponEnchantInfo },
    { "HasWandEquipped", &Script_HasWandEquipped },
};

// VERIFY: ee30d944 auto
// OFFSET: 0x005E78F0
void CharacterInfoRegisterScriptFunctions() {
    for (uint32_t i = 0; i < sizeof(s_ScriptFunctions) / sizeof(s_ScriptFunctions[0]); i++) {
        FrameScript_RegisterFunction(s_ScriptFunctions[i].name, s_ScriptFunctions[i].method);
    }
}

// VERIFY: 0cab0d3c auto
// OFFSET: 0x005E7920
void CharacterInfoUnregisterScriptFunctions() {
    for (uint32_t i = 0; i < sizeof(s_ScriptFunctions) / sizeof(s_ScriptFunctions[0]); i++) {
        FrameScript_UnregisterFunction(s_ScriptFunctions[i].name);
    }
}
