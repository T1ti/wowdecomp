#include "ContainerFrame.h"
#include "Engine/Source/FrameScript/FrameScript.h"
#include "Engine/Source/lua-5.1/src/lua.h"
#include "WoW/Source/Object/ObjectClient/Bag_C.h"
#include "WoW/Source/Object/ObjectClient/Container_C.h"
#include "WoW/Source/Object/ObjectClient/Player_C.h"
#include "WoW/Source/ObjectMgrClient/ObjectMgrClient.h"
#include "WoW/Source/Ui/CGBankInfo.h"
#include "WoW/Source/Ui/Types.h"
#include "WoW/Source/Ui/ActionBarFrame.h"
#include "WoW/Source/DB/DBClient/DBCacheInstances.h"
#include "WoW/Source/DB/DBClient/DBClient.h"
#include "WoW/Source/Object/ItemStats.h"
#include "WoW/Source/Object/ObjectClient/Item_C.h"
#include "WoW/Source/SoundInterface/SoundInterface2.h"
#include "WoW/Source/Ui/CurrencyTypes.h"
#include "WoW/Source/Ui/GameUI.h"
#include "WoW/Source/Ui/SpellBookFrame.h"
#include "WoW/Source/Ui/TradeSkillFrame.h"
#include "WoW/Source/Ui/Tutorial.h"
#include <cstddef>
#include <cstdint>
#include "Engine/Source/FrameScript/FrameScript_Object.h"
#include "WoW/Source/Object/Item.h"
#include "WoW/Source/UIUtil/Tooltip.h"
#include "WoW/Source/Magic/MagicClient/Spell_C.h"
#include "WoW/Source/UIUtil/Cursor.h"
#include "WoW/Source/Ui/AuctionHouse.h"
#include "WoW/Source/Ui/GuildBankFrame.h"
#include "WoW/Source/Ui/MailInfo.h"
#include "WoW/Source/Ui/MerchantFrame.h"
#include "WoW/Source/Ui/ScriptEvents.h"
#include "WoW/Source/Ui/TradeFrame.h"
#include "WoW/Source/WowSvcs/WowSvcsClient/ClientServices.h"
#include "Engine/Source/Base/CDataStore.h"
#include "Engine/Source/Frame/CSimpleTexture.h"
#include "WoW/Source/UIUtil/PortraitButton.h"
#include "WoW/Source/Ui/QuestLog.h"
#include "WoW/Source/Ui/LootFrame.h"
#include "WoW/Source/Ui/ItemSocketInfo.h"
#include "WoW/Source/DB/Rec/ItemRec.h"
#include "WoW/Source/DB/Rec/SpellItemEnchantmentRec.h"
#include "WoW/Source/WowServices/WDataStore.h"
#include "WoW/Source/Net/Types.h"

// STATIC: 0x00C23540
WOWGUID CGContainerInfo::m_containers[TOTAL_BAG_SLOTS];

// VERIFY: 2f485abd auto
// OFFSET: 0x005D9C20
void CGContainerInfo::EnterWorld() {
    for (uint32_t offset = 0x358; offset <= 0x370; offset += sizeof(WOWGUID)) {
        ClntObjMgrSetObjMirrorHandler(ClntObjMgrGetActivePlayer(), ID_PLAYER, offset, sizeof(WOWGUID), InvUpdateHandler, nullptr, HANDLER_PRIORITY_NORMAL, 0);
    }

    for (uint32_t offset = 0x378; offset <= 0x3F0; offset += sizeof(WOWGUID)) {
        ClntObjMgrSetObjMirrorHandler(ClntObjMgrGetActivePlayer(), ID_PLAYER, offset, sizeof(WOWGUID), UpdateInvContents, nullptr, HANDLER_PRIORITY_NORMAL, 1);
    }

    for (uint32_t offset = 0x4D8; offset <= 0x508; offset += sizeof(WOWGUID)) {
        ClntObjMgrSetObjMirrorHandler(ClntObjMgrGetActivePlayer(), ID_PLAYER, offset, sizeof(WOWGUID), InvUpdateHandler, nullptr, HANDLER_PRIORITY_NORMAL, 0);
    }

    for (uint32_t offset = 0x570; offset <= 0x668; offset += sizeof(WOWGUID)) {
        ClntObjMgrSetObjMirrorHandler(ClntObjMgrGetActivePlayer(), ID_PLAYER, offset, sizeof(WOWGUID), UpdateInvContents, nullptr, HANDLER_PRIORITY_NORMAL, 1);
    }

    for (uint32_t offset = 0x670; offset <= 0x768; offset += sizeof(WOWGUID)) {
        ClntObjMgrSetObjMirrorHandler(ClntObjMgrGetActivePlayer(), ID_PLAYER, offset, sizeof(WOWGUID), UpdateInvContents, nullptr, HANDLER_PRIORITY_NORMAL, 1);
    }

    for (uint32_t i = 0; i < sizeof(CGContainerInfo::m_containers) / sizeof(CGContainerInfo::m_containers[0]); i++) {
        CGContainerInfo::m_containers[i] = WOWGUID();
    }

    CGContainerInfo::UpdateContainers();
}

// VERIFY: 9a1d25a2 auto
// OFFSET: 0x005D7110
void CGContainerInfo::OpenContainer(WOWGUID guid) {
    if (guid == ClntObjMgrGetActivePlayer()) {
        FrameScript_SignalEvent(SCRIPT_EVENT_BAG_OPEN, "%d", 0);
        return;
    }

    for (uint32_t i = 0; i < TOTAL_BAG_SLOTS; i++) {
        if (CGContainerInfo::m_containers[i] == guid) {
            FrameScript_SignalEvent(SCRIPT_EVENT_BAG_OPEN, "%d", i + 1);
        }
    }
}

// VERIFY: bf060c1c manual
// OFFSET: 0x005D9D90
void CGContainerInfo::LeaveWorld() {
    for (uint32_t i = 0; i < TOTAL_BAG_SLOTS; i++) {
        if (!CGContainerInfo::m_containers[i]) {
            continue;
        }

        CGContainer_C* container = static_cast<CGContainer_C*>(ClntObjMgrObjectPtr(CGContainerInfo::m_containers[i], TYPE_CONTAINER, __FILE__, __LINE__));

        if (!container) {
            continue;
        }

        int32_t count = container->GetBag()->m_numSlots;

        for (int32_t j = 0; j < count; j++) {
            ClntObjMgrUnsetObjMirrorHandler(CGContainerInfo::m_containers[i], ID_CONTAINER, offsetof(CGContainerData, m_slots) + j * sizeof(WOWGUID), UpdateContainerContents, nullptr);
        }
    }

    for (uint32_t offset = 0x378; offset <= 0x3F0; offset += sizeof(WOWGUID)) {
        ClntObjMgrUnsetObjMirrorHandler(ClntObjMgrGetActivePlayer(), ID_PLAYER, offset, UpdateInvContents, nullptr);
    }

    for (uint32_t offset = 0x358; offset <= 0x370; offset += sizeof(WOWGUID)) {
        ClntObjMgrUnsetObjMirrorHandler(ClntObjMgrGetActivePlayer(), ID_PLAYER, offset, InvUpdateHandler, nullptr);
    }

    for (uint32_t offset = 0x4D8; offset <= 0x508; offset += sizeof(WOWGUID)) {
        ClntObjMgrUnsetObjMirrorHandler(ClntObjMgrGetActivePlayer(), ID_PLAYER, offset, InvUpdateHandler, nullptr);
    }

    for (uint32_t offset = 0x570; offset <= 0x668; offset += sizeof(WOWGUID)) {
        ClntObjMgrUnsetObjMirrorHandler(ClntObjMgrGetActivePlayer(), ID_PLAYER, offset, UpdateInvContents, nullptr);
    }

    for (uint32_t offset = 0x670; offset <= 0x768; offset += sizeof(WOWGUID)) {
        ClntObjMgrUnsetObjMirrorHandler(ClntObjMgrGetActivePlayer(), ID_PLAYER, offset, UpdateInvContents, nullptr);
    }
}

// VERIFY: bf489b49 auto
// OFFSET: 0x005D6F10
void CGContainerInfo::UpdateCooldowns() {
    FrameScript_SignalEvent(SCRIPT_EVENT_BAG_UPDATE_COOLDOWN, nullptr);
}

// VERIFY: 1e625228 manual
// OFFSET: 0x005D6F20
WOWGUID GetBagAtIndex(uint32_t index) {
    if (index <= TOTAL_BAG_SLOTS - 1 && (index < NUM_BAG_SLOTS || CGBankInfo::m_banker)) {
        return CGContainerInfo::m_containers[index];
    }

    return WOWGUID();
}

// VERIFY: 8542c504 manual
// OFFSET: 0x005D7380
bool CGContainerInfo::GetLuaBagAndSlot(lua_State* L, CGBag_C** bag, int32_t* slot, int32_t* bank) {
    CGPlayer_C* player = static_cast<CGPlayer_C*>(ClntObjMgrObjectPtr(ClntObjMgrGetActivePlayer(), TYPE_PLAYER, __FILE__, __LINE__));

    if (!player) {
        return false;
    }

    *bag = nullptr;
    *bank = 0;
    int32_t index = static_cast<int32_t>(lua_tonumber(L, 1)) - 1; // Lua container ID - 1
    *slot = static_cast<int32_t>(lua_tonumber(L, 2)) - 1;

    if (index >= 0) {
        if (index < TOTAL_BAG_SLOTS) {
            CGContainer_C* container = static_cast<CGContainer_C*>(ClntObjMgrObjectPtr(GetBagAtIndex(index), TYPE_CONTAINER, __FILE__, __LINE__));

            if (container) {
                *bag = container->GetBag();
            }

            if (index >= NUM_BAG_SLOTS) {
                *bank = 1;
            }
        }
    } else {
        *bag = &player->m_bag;

        switch (index) {
            case CONTAINER_CURRENCY_TOKEN - 1:
                return false;

            case KEYRING_CONTAINER - 1:
                *slot += KEYRING_FIRST;

                if (*slot > KEYRING_LAST) {
                    return false;
                }

                break;

            case BANK_CONTAINER - 1:
                *slot += BANKGENERIC_FIRST;

                if (*slot > BANKGENERIC_LAST) {
                    return false;
                }

                *bank = 1;
                break;

            case BACKPACK_CONTAINER - 1:
                *slot += BACKPACK_FIRST;

                if (*slot > BACKPACK_LAST) {
                    return false;
                }

                break;
        }
    }

    if (!*bag) {
        return false;
    }

    return *slot >= 0 && *slot < (*bag)->m_numSlots;
}

// VERIFY: 15a3090a manual
// OFFSET: 0x005D7070
void CGContainerInfo::UpdateContents(WOWGUID guid) {
    CGActionBar::UpdateUsable();

    if (guid == ClntObjMgrGetActivePlayer()) {
        FrameScript_SignalEvent(SCRIPT_EVENT_BAG_UPDATE, "%d", 0);
        FrameScript_SignalEvent(SCRIPT_EVENT_BAG_UPDATE, "%d", -2);
        FrameScript_SignalEvent(SCRIPT_EVENT_BAG_UPDATE, "%d", -4);
        return;
    }

    for (uint32_t i = 0; i < TOTAL_BAG_SLOTS; i++) {
        if (CGContainerInfo::m_containers[i] == guid) {
            FrameScript_SignalEvent(SCRIPT_EVENT_BAG_UPDATE, "%d", i + 1);
            return;
        }
    }
}

// VERIFY: 86768ce2 manual
// OFFSET: 0x005D7320
void CGContainerInfo::UpdateItem(WOWGUID guid) {
    CGItem_C* item = static_cast<CGItem_C*>(ClntObjMgrObjectPtr(guid, TYPE_ITEM, __FILE__, __LINE__));

    if (item && item->m_item->m_itemFieldOwner == ClntObjMgrGetActivePlayer()) {
        CGContainerInfo::UpdateContents(item->m_item->m_itemFieldContained);
    }
}

// VERIFY: dcc6ac8d manual
// OFFSET: 0x005D9540
static void TriggerMultiCastBarUpdate(const ItemStats_C* stats) {
    if (!stats) {
        return;
    }

    uint32_t mask = CGActionBar::GetMultiCastSlotMaskForTotemCategory(stats->m_totemCategory);

    if (!mask) {
        return;
    }

    if (CanTriggerTutorial(TUTORIAL::TUTORIAL_TOTEM_BAR)) {
        for (uint32_t i = 0; i < MAX_TOTEMS; i++) {
            if (((1 << i) & mask) && CGSpellBook::m_totemSpells[i].Count()) {
                CGTutorial::TriggerTutorial(TUTORIAL::TUTORIAL_TOTEM_BAR);
                break;
            }
        }
    }

    CGActionBar::UpdateMultiCastBar();
}

// VERIFY: d0cc9bd0 auto
// OFFSET: 0x005D95C0
static void MultiCastBarItemStatsCallback(int32_t id, const WOWGUID& guid, void* param, bool success) {
    if (success) {
        WOWGUID none = WOWGUID();
        TriggerMultiCastBarUpdate(g_itemDBCache.GetRecord(id, none, nullptr, nullptr, false));
    }
}

// VERIFY: 733aa4e0 auto
// OFFSET: 0x005D9600
int32_t UpdateContainerContents(WOWGUID guid, uint32_t fieldOffset, uint32_t fieldSize, const void* oldValue, void* param) {
    CGContainer_C* container = static_cast<CGContainer_C*>(ClntObjMgrObjectPtr(guid, TYPE_CONTAINER, __FILE__, __LINE__));

    if (!container) {
        return 1;
    }

    uint32_t slot = (fieldOffset - offsetof(CGContainerData, m_slots)) / sizeof(WOWGUID);
    CGBag_C* bag = container->GetBag();
    WOWGUID newGuid = WOWGUID{ bag->GetItemGuid(slot) };
    const WOWGUID& oldGuid = *static_cast<const WOWGUID*>(oldValue);
    CGItem_C* oldItem = static_cast<CGItem_C*>(ClntObjMgrObjectPtr(oldGuid, TYPE_ITEM, __FILE__, __LINE__));
    CGItem_C* newItem = static_cast<CGItem_C*>(ClntObjMgrObjectPtr(newGuid, TYPE_ITEM, __FILE__, __LINE__));

    if (oldGuid != newGuid) {
        if (oldItem) {
            CGActionBar::UpdateItem(oldItem->m_obj->m_entryID);
        }

        if (newItem) {
            CGActionBar::UpdateItem(newItem->m_obj->m_entryID);
        }

        CGTradeSkillInfo::RefreshList(0);
    }

    CGGameUI::UnlockItem(newGuid);

    if (CGGameUI::m_autoStoreItem == oldGuid || CGGameUI::m_autoStoreItem == newGuid || (!CGGameUI::m_autoStoreItem && CGGameUI::m_autoStoreItemID)) {
        ItemRec* item = g_itemDB.GetRecord(CGGameUI::m_autoStoreItemID);

        if (item) {
            SI2::PlayItemSound(ITEMSOUND_DROP, item->m_displayInfoID);
        }
    }

    CGGameUI::m_autoStoreItem = WOWGUID();
    CGGameUI::m_autoStoreItemID = 0;
    CGContainerInfo::UpdateContents(guid);

    if (newItem) {
        WOWGUID none = WOWGUID();
        ItemStats_C* stats = g_itemDBCache.GetRecord(newItem->m_obj->m_entryID, none, MultiCastBarItemStatsCallback, nullptr, false);

        if (stats) {
            TriggerMultiCastBarUpdate(stats);
        }
    }

    return 1;
}

// VERIFY: d73cd982 manual
// OFFSET: 0x005D9790
int32_t UpdateInvContents(WOWGUID guid, uint32_t fieldOffset, uint32_t fieldSize, const void* oldValue, void* param) {
    CGPlayer_C* player = static_cast<CGPlayer_C*>(ClntObjMgrObjectPtr(guid, TYPE_PLAYER, __FILE__, __LINE__));

    if (!player) {
        return 1;
    }

    uint32_t slot = (fieldOffset - offsetof(CGPlayerLocalData, m_playerFieldInvSlotHead)) / sizeof(WOWGUID);
    WOWGUID newGuid = WOWGUID{ player->m_bag.GetItemGuid(slot) };
    const WOWGUID& oldGuid = *static_cast<const WOWGUID*>(oldValue);
    CGItem_C* oldItem = static_cast<CGItem_C*>(ClntObjMgrObjectPtr(oldGuid, TYPE_ITEM, __FILE__, __LINE__));
    CGItem_C* newItem = static_cast<CGItem_C*>(ClntObjMgrObjectPtr(newGuid, TYPE_ITEM, __FILE__, __LINE__));

    if (oldGuid != newGuid) {
        if (oldItem) {
            CGActionBar::UpdateItem(oldItem->m_obj->m_entryID);
        }

        if (newItem) {
            CGActionBar::UpdateItem(newItem->m_obj->m_entryID);
        }

        CGTradeSkillInfo::RefreshList(0);
    }

    CGGameUI::UnlockItem(newGuid);

    if (CGGameUI::m_autoStoreItem == oldGuid || CGGameUI::m_autoStoreItem == newGuid || (!CGGameUI::m_autoStoreItem && CGGameUI::m_autoStoreItemID)) {
        ItemRec* item = g_itemDB.GetRecord(CGGameUI::m_autoStoreItemID);

        if (item) {
            SI2::PlayItemSound(ITEMSOUND_DROP, item->m_displayInfoID);
        }
    }

    CGGameUI::m_autoStoreItem = WOWGUID();
    CGGameUI::m_autoStoreItemID = 0;
    CGContainerInfo::UpdateContents(guid);

    if ((oldItem && oldItem->GetClassID() == ITEM_CLASS::ITEM_CLASS_MONEY) || (newItem && newItem->GetClassID() == ITEM_CLASS::ITEM_CLASS_MONEY) || slot - CURRENCYTOKEN_FIRST <= CURRENCYTOKEN_LAST - CURRENCYTOKEN_FIRST) {
        CGCurrencyTypes::EnterWorld();
    }

    if (newItem) {
        WOWGUID none = WOWGUID();
        ItemStats_C* stats = g_itemDBCache.GetRecord(newItem->m_obj->m_entryID, none, MultiCastBarItemStatsCallback, nullptr, false);

        if (stats) {
            TriggerMultiCastBarUpdate(stats);
        }
    }

    return 1;
}

// VERIFY: 6dd08087 manual
// OFFSET: 0x005D9960
void CGContainerInfo::UpdateContainers() {
    CGPlayer_C* player = static_cast<CGPlayer_C*>(ClntObjMgrObjectPtr(ClntObjMgrGetActivePlayer(), TYPE_PLAYER, __FILE__, __LINE__));

    if (!player) {
        return;
    }

    for (uint32_t i = 0; i < TOTAL_BAG_SLOTS; i++) {
        uint32_t slot = i < 4 ? i + 19 : i + 63;
        WOWGUID guid = WOWGUID{ player->m_bag.GetItemGuid(slot) };

        if (guid == CGContainerInfo::m_containers[i]) {
            continue;
        }

        if (CGContainerInfo::m_containers[i]) {
            CGContainer_C* old = static_cast<CGContainer_C*>(ClntObjMgrObjectPtr(CGContainerInfo::m_containers[i], TYPE_CONTAINER, __FILE__, __LINE__));

            if (old && old->GetBag()) {
                int32_t count = old->GetBag()->m_numSlots;

                for (int32_t j = 0; j < count; j++) {
                    ClntObjMgrUnsetObjMirrorHandler(CGContainerInfo::m_containers[i], ID_CONTAINER, offsetof(CGContainerData, m_slots) + j * sizeof(WOWGUID), UpdateContainerContents, nullptr);
                }
            }

            FrameScript_SignalEvent(SCRIPT_EVENT_BAG_CLOSED, "%d", i + 1);
        }

        CGContainerInfo::m_containers[i] = guid;

        if (guid) {
            CGContainer_C* container = static_cast<CGContainer_C*>(ClntObjMgrObjectPtr(guid, TYPE_CONTAINER, __FILE__, __LINE__));

            if (container && container->GetBag()) {
                int32_t count = container->GetBag()->m_numSlots;

                for (int32_t j = 0; j < count; j++) {
                    ClntObjMgrSetObjMirrorHandler(guid, ID_CONTAINER, offsetof(CGContainerData, m_slots) + j * sizeof(WOWGUID), sizeof(WOWGUID), UpdateContainerContents, nullptr, HANDLER_PRIORITY_NORMAL, 1);
                }
            }

            FrameScript_SignalEvent(SCRIPT_EVENT_BAG_UPDATE, "%d", i + 1);
        }
    }
}

// VERIFY: 4c8ee089 manual
// OFFSET: 0x005D9B40
int32_t InvUpdateHandler(WOWGUID guid, uint32_t fieldOffset, uint32_t fieldSize, const void* oldValue, void* param) {
    CGPlayer_C* player = static_cast<CGPlayer_C*>(ClntObjMgrObjectPtr(guid, TYPE_PLAYER, __FILE__, __LINE__));

    if (!player) {
        return 1;
    }

    uint32_t slot = (fieldOffset - offsetof(CGPlayerLocalData, m_playerFieldInvSlotHead)) / sizeof(WOWGUID);

    if (slot < static_cast<uint32_t>(player->m_bag.m_numSlots) && player->m_bag.m_slots[slot]) {
        CGItem_C* item = static_cast<CGItem_C*>(ClntObjMgrObjectPtr(player->m_bag.m_slots[slot], TYPE_ITEM, __FILE__, __LINE__));

        if (item && (item->m_obj->m_type & TYPE_CONTAINER)) {
            CGBag_C* bag = item->GetBag();

            if (bag) {
                for (uint32_t i = 0; i < static_cast<uint32_t>(bag->m_numSlots); i++) {
                    CGItem_C* contained = bag->GetItemPointer(i);

                    if (contained) {
                        CGActionBar::UpdateItem(contained->m_obj->m_entryID);
                    }
                }
            }
        }
    }

    CGContainerInfo::UpdateContents(guid);
    CGContainerInfo::UpdateContainers();
    CGTradeSkillInfo::RefreshList(0);
    return 1;
}

// VERIFY: ebcdce34 auto
// OFFSET: 0x005D6FF0
static int32_t Script_GetMaxArenaCurrency(lua_State* L) {
    lua_pushnumber(L, MAX_ARENA_CURRENCY);
    return 1;
}

// VERIFY: fb1b77a0 manual
// OFFSET: 0x005D6F60
static int32_t Script_ContainerIDToInventoryID(lua_State* L) {
    if (!lua_isnumber(L, 1)) {
        luaL_error(L, "Usage: ContainerIDToInventoryID(containerID)");
        return 0;
    }

    uint32_t id = static_cast<uint32_t>(lua_tonumber(L, 1)) - 1;

    if (id >= TOTAL_BAG_SLOTS) {
        luaL_error(L, "ContainerIDToInventoryID(): invalid container ID");
        return 0;
    }

    int32_t slot = static_cast<int32_t>(id) >= 4 ? id + 64 : id + 20;
    lua_pushnumber(L, slot);
    return 1;
}

// VERIFY: 8c76374f manual
// OFFSET: 0x005D7590
static int32_t Script_GetContainerNumFreeSlots(lua_State* L) {
    if (!lua_isnumber(L, 1)) {
        luaL_error(L, "Usage: GetContainerFreeSlots(index)");
        return 0;
    }

    CGPlayer_C* player = static_cast<CGPlayer_C*>(ClntObjMgrObjectPtr(ClntObjMgrGetActivePlayer(), TYPE_PLAYER, __FILE__, __LINE__));

    if (!player) {
        lua_pushnumber(L, 0.0);
        return 1;
    }

    double index = lua_tonumber(L, 1);

    if (index == BACKPACK_CONTAINER || (index == BANK_CONTAINER && CGBankInfo::m_banker)) {
        uint32_t first = index == BACKPACK_CONTAINER ? BACKPACK_FIRST : BANKGENERIC_FIRST;
        uint32_t last = index == BACKPACK_CONTAINER ? BACKPACK_LAST : BANKGENERIC_LAST;
        int32_t free = 0;

        for (uint32_t slot = first; slot <= last; slot++) {
            if (slot >= static_cast<uint32_t>(player->m_bag.m_numSlots) || !player->m_bag.m_slots[slot]) {
                free++;
            }
        }

        lua_pushnumber(L, free);
        lua_pushnumber(L, 0.0);
        return 2;
    }

    if (index != BANK_CONTAINER && static_cast<uint32_t>(static_cast<int32_t>(index) - 1) < TOTAL_BAG_SLOTS) {
        CGContainer_C* container = static_cast<CGContainer_C*>(ClntObjMgrObjectPtr(GetBagAtIndex(static_cast<int32_t>(index) - 1), TYPE_CONTAINER, __FILE__, __LINE__));

        if (container) {
            lua_pushnumber(L, container->GetFreeSlots());
            lua_pushnumber(L, container->GetBagFamily());
            return 2;
        }
    }

    lua_pushnumber(L, 0.0);
    return 1;
}

// VERIFY: 59b9b306 manual
// OFFSET: 0x005D74A0
static int32_t Script_GetContainerNumSlots(lua_State* L) {
    if (!lua_isnumber(L, 1)) {
        luaL_error(L, "Usage: GetContainerNumSlots(index)");
        return 0;
    }

    double slots = 0.0;

    if (ClntObjMgrObjectPtr(ClntObjMgrGetActivePlayer(), TYPE_PLAYER, __FILE__, __LINE__)) {
        int32_t index = static_cast<int32_t>(lua_tonumber(L, 1)) - 1; // Lua container ID - 1

        if (index == BACKPACK_CONTAINER - 1) {
            slots = MIN_BACKPACK_SLOTS;
        } else if (index == BANK_CONTAINER - 1) {
            slots = BANK_NUM_GEMERIC_SLOTS;
        } else if (index == KEYRING_CONTAINER - 1 || index == CONTAINER_CURRENCY_TOKEN - 1) {
            slots = KEYRING_LAST - KEYRING_FIRST + 1;
        } else if (static_cast<uint32_t>(index) < TOTAL_BAG_SLOTS) {
            CGContainer_C* container = static_cast<CGContainer_C*>(ClntObjMgrObjectPtr(GetBagAtIndex(index), TYPE_CONTAINER, __FILE__, __LINE__));

            if (container) {
                slots = container->GetBag()->m_numSlots;
            }
        }
    }

    lua_pushnumber(L, slots);
    return 1;
}

// VERIFY: 5491be82 auto
// OFFSET: 0x005D8C70
static int32_t Script_GetBagName(lua_State* L) {
    if (!lua_isnumber(L, 1)) {
        luaL_error(L, "Usage: GetBagName(index)");
        return 0;
    }

    if (ClntObjMgrObjectPtr(ClntObjMgrGetActivePlayer(), TYPE_PLAYER, __FILE__, __LINE__)) {
        double index = lua_tonumber(L, 1);

        if (index == 0.0) {
            lua_pushstring(L, FrameScript_GetText("BACKPACK_TOOLTIP", -1, GENDER_NOT_APPLICABLE));
            return 1;
        }

        if (static_cast<uint32_t>(static_cast<int32_t>(index) - 1) < TOTAL_BAG_SLOTS) {
            CGContainer_C* container = static_cast<CGContainer_C*>(ClntObjMgrObjectPtr(GetBagAtIndex(static_cast<int32_t>(index) - 1), TYPE_CONTAINER, __FILE__, __LINE__));

            if (container) {
                ItemStats_C* stats = g_itemDBCache.GetRecord(container->m_obj->m_entryID, WOWGUID(), nullptr, nullptr, false);

                if (stats) {
                    lua_pushstring(L, stats->GetName(0));
                    return 1;
                }
            }
        }
    }

    lua_pushnil(L);
    return 1;
}

// VERIFY: 586c8464 manual
// OFFSET: 0x005D7A90
static int32_t Script_GetContainerItemInfo(lua_State* L) {
    if (!lua_isnumber(L, 1) || !lua_isnumber(L, 2)) {
        luaL_error(L, "Usage: GetContainerItemInfo(index, slot)");
        return 0;
    }

    CGBag_C* bag;
    int32_t slot;
    int32_t bank;

    if (!CGContainerInfo::GetLuaBagAndSlot(L, &bag, &slot, &bank)) {
        return 0;
    }

    CGItem_C* item = bag->GetItemPointer(slot);

    if (!item) {
        return 0;
    }

    char texture[260];
    item->GetInventoryArtPath(texture, sizeof(texture));
    lua_pushstring(L, texture);
    lua_pushnumber(L, item->m_item->m_itemFieldStackCount);

    if (item->m_itemFlags & CGItem_C::ITEM_CLIENT_FLAGS::ITEM_CLIENT_LOCKED) {
        lua_pushnumber(L, 1.0);
    } else {
        lua_pushnil(L);
    }

    ItemStats_C* stats = g_itemDBCache.GetRecord(item->m_obj->m_entryID, WOWGUID(), nullptr, nullptr, false);

    if (stats && stats->m_inventoryType) {
        lua_pushnumber(L, stats->m_quality);
    } else {
        lua_pushnumber(L, -1.0);
    }

    if (item->GetPageTextID(nullptr) || (item->m_item->m_itemFieldFlags & ITEM_DYNAMIC_FLAGS::ITEM_DFLAG_HAS_ITEM_TEXT)) {
        lua_pushnumber(L, 1.0);
    } else {
        lua_pushnil(L);
    }

    if (item->GetItemStaticFlags(0) & ITEM_STATIC_FLAGS::ITEM_FLAG_HAS_LOOT) {
        lua_pushnumber(L, 1.0);
    } else {
        lua_pushnil(L);
    }

    lua_pushstring(L, CGTooltip::GetItemHyperlinkString(item));
    return 7;
}

// VERIFY: 2cd3f9c3 manual
// OFFSET: 0x005D7D90
static int32_t Script_GetContainerItemCooldown(lua_State* L) {
    if (!lua_isnumber(L, 1) || !lua_isnumber(L, 2)) {
        luaL_error(L, "Usage: GetContainerItemCooldown(index, slot)");
        return 0;
    }

    CGBag_C* bag;
    int32_t slot;
    int32_t bank;
    CGItem_C* item;

    if (CGContainerInfo::GetLuaBagAndSlot(L, &bag, &slot, &bank) && (item = bag->GetItemPointer(slot)) && (!item->GetUsableSpellCharges() || item->GetCurrentSpellCharges() || (item->GetUsableSpellCharges() < 0 && !item->GetCurrentSpellCharges()))) {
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

// VERIFY: 0244abbb manual
// OFFSET: 0x005D8650
static int32_t Script_UseContainerItem(lua_State* L) {
    if (!lua_isnumber(L, 1) || !lua_isnumber(L, 2)) {
        luaL_error(L, "Usage: UseContainerItem(index, slot[, target])");
        return 0;
    }

    CGPlayer_C* player = static_cast<CGPlayer_C*>(ClntObjMgrObjectPtr(ClntObjMgrGetActivePlayer(), TYPE_PLAYER, __FILE__, __LINE__));

    if (!player) {
        return 0;
    }

    CGBag_C* bag;
    int32_t slot;
    int32_t bank;

    if (!CGContainerInfo::GetLuaBagAndSlot(L, &bag, &slot, &bank)) {
        return 0;
    }

    WOWGUID target;

    if (!Script_GetGUIDFromToken(lua_tolstring(L, 3, nullptr), target, true)) {
        return 0;
    }

    CGGameUI::ClearCursor(1, 1);
    CGItem_C* item = bag->GetItemPointer(slot);

    if (!item || (item->m_itemFlags & CGItem_C::ITEM_CLIENT_FLAGS::ITEM_CLIENT_LOCKED)) {
        return 0;
    }

    WOWGUID guid = item->m_obj->m_guid;
    int32_t itemId = item->m_obj->m_entryID;

    if (Spell_C_IsTargeting() && !Spell_C_CanTargetItems()) {
        Spell_C_StopTargeting();
    }

    if (Spell_C_IsTargeting()) {
        CGGameUI::CastItemSpell(guid, 0);
        return 0;
    }

    if (CursorGetResetMode() == REPAIR_CURSOR && CGMerchantInfo::CanRepair()) {
        uint32_t cost = CGMerchantInfo::GetRepairCost(item);

        if (cost <= player->GetCoinage()) {
            SI2::PlaySoundKit("ITEM_REPAIR", nullptr, nullptr, nullptr);
            CDataStore msg;
            msg.Put(static_cast<uint32_t>(CMSG_REPAIR_ITEM));
            msg.Put(CGMerchantInfo::m_merchant.m_guid);
            msg.Put(guid.m_guid);
            msg.Put(static_cast<uint8_t>(0));
            msg.Finalize();
            ClientServices::Send2(&msg);
        } else {
            CGGameUI::DisplayError(ERR_NOT_ENOUGH_MONEY);
        }

        return 0;
    }

    if (bank) {
        player->AutoStoreBankItem(bag->m_guid, slot);
        CGGameUI::SetPendingItemSound(guid, itemId);
        CGGameUI::LockItem(guid);
        return 0;
    }

    if (CGBankInfo::m_banker) {
        player->AutoBankItem(bag->m_guid, slot);
        CGGameUI::SetPendingItemSound(guid, itemId);
        CGGameUI::LockItem(guid);
        return 0;
    }

    if (CGMerchantInfo::m_merchant) {
        player->SellItem(CGMerchantInfo::m_merchant, guid, 0);
        CGGameUI::LockItem(guid);
        return 0;
    }

    if (CGMailInfo::m_sendMailShowing && CGMailInfo::m_object) {
        CGMailInfo::AddItemToOutgoingMail(-1, guid, bag->m_guid, slot);
        return 0;
    }

    if (CGAuctionHouse::m_auctionsTabShowing && CGAuctionHouse::m_auctioneer) {
        if (!CGAuctionHouse::IsSellItemValid(item, 1)) {
            return 0;
        }

        WOWGUID sellItem;
        WOWGUID sellContainer;
        uint8_t sellSlot;
        CGAuctionHouse::GetSellItem(&sellItem, &sellContainer, &sellSlot);

        if (sellItem) {
            CGGameUI::UnlockItem(sellItem);
        }

        CGGameUI::LockItem(guid);
        CGAuctionHouse::SetSellItem(guid, bag->m_guid, slot);
        FrameScript_SignalEvent(SCRIPT_EVENT_NEW_AUCTION_UPDATE, nullptr);
        return 0;
    }

    if (CGTradeInfo::m_tradingPlayer) {
        int32_t enchant = item->GetEnchantmentSpell(SPELL_EFFECT_ENCHANT_ITEM) || item->GetEnchantmentSpell(SPELL_EFFECT_ENCHANT_ITEM_TEMPORARY) || item->GetEnchantmentSpell(SPELL_EFFECT_ENCHANT_ITEM_PRISMATIC) || item->GetEnchantmentSpell(SPELL_EFFECT_OPEN_LOCK);

        if (CGTradeInfo::m_enchantingItem && enchant) {
            CGTradeInfo::SetEnchantingItem(item);
        } else {
            CGTradeInfo::AddPlayerItem(guid, bag->m_guid, slot);
        }

        return 0;
    }

    if (CGGuildBankInfo::m_banker) {
        CGGuildBankInfo::AutoStoreItem(guid, bag->m_guid, slot);
        CGGameUI::SetPendingItemSound(guid, itemId);
        return 0;
    }

    WOWGUID none = WOWGUID();
    ItemStats_C* stats = g_itemDBCache.GetRecord(item->m_obj->m_entryID, none, nullptr, nullptr, false);

    if (item->GetInventoryType() && (!stats || !stats->m_startQuest)) {
        if (CGGameUI::m_hasControl || (player->m_unit->unitFieldFlags & UNIT_FLAGS::UNIT_FLAG_ON_TAXI)) {
            player->AutoEquipItem(bag->m_guid, slot, 0);
        }

        return 0;
    }

    if (stats && stats->m_class == ITEM_CLASS::ITEM_CLASS_GLYPH) {
        FrameScript_SignalEvent(SCRIPT_EVENT_USE_GLYPH, nullptr);
    }

    item->UseItem(&target, 0);
    return 0;
}

// VERIFY: 256ccaab manual
// OFFSET: 0x005D7FF0
static int32_t Script_PickupContainerItem(lua_State* L) {
    if (!lua_isnumber(L, 1) || !lua_isnumber(L, 2)) {
        luaL_error(L, "Usage: PickupContainerItem(index, slot)");
        return 0;
    }

    CGPlayer_C* player = static_cast<CGPlayer_C*>(ClntObjMgrObjectPtr(ClntObjMgrGetActivePlayer(), TYPE_PLAYER, __FILE__, __LINE__));
    CGBag_C* bag;
    int32_t slot;
    int32_t bank;

    if (!player || (!CGGameUI::m_hasControl && !(player->m_unit->unitFieldFlags & UNIT_FLAGS::UNIT_FLAG_ON_TAXI)) || !CGContainerInfo::GetLuaBagAndSlot(L, &bag, &slot, &bank)) {
        return 0;
    }

    if (bag->m_hasBank && ((slot >= BANKGENERIC_FIRST && slot <= BANKGENERIC_LAST) || static_cast<uint32_t>(slot - BANKBAG_FIRST) <= BANKBAG_LAST - BANKBAG_FIRST) && !CGBankInfo::m_banker) {
        return 0;
    }

    WOWGUID cursorItem;
    WOWGUID cursorContainer;
    uint32_t cursorSlot;
    CGGameUI::GetCursorItem(cursorItem, cursorContainer, cursorSlot);
    int32_t virtualId;
    int32_t virtualSlot;
    CGGameUI::GetCursorVirtualItem(virtualId, virtualSlot);
    CGItem_C* item = bag->GetItemPointer(slot);
    WOWGUID itemGuid = item ? item->m_obj->m_guid : WOWGUID();

    if (cursorItem) {
        if (itemGuid == cursorItem) {
            CGGameUI::ClearCursor(1, 1);
            return 0;
        }

        if (CGGameUI::m_stackSplit) {
            player->SplitItem(cursorItem, cursorContainer, cursorSlot, bag->m_guid, slot, CGGameUI::m_stackSplit);
            CGGameUI::ClearCursor(0, 1);
        } else if ((!itemGuid || cursorContainer) && (!item || !(item->m_itemFlags & CGItem_C::ITEM_CLIENT_FLAGS::ITEM_CLIENT_LOCKED))) {
            CGGameUI::LockItem(itemGuid);
            player->SwapItems(cursorItem, cursorContainer, cursorSlot, bag->m_guid, slot, 0);
        }

        return 0;
    }

    if (virtualId) {
        switch (CGGameUI::m_cursorItemType) {
            case UICURSOR_LOOT:
                player->PutLootInSlot(bag->m_guid, slot, virtualSlot);
                CGGameUI::ClearCursor(1, 1);
                return 0;

            case UICURSOR_MERCHANT:
                if (CGMerchantInfo::m_merchant) {
                    CGPlayer_C::BuyItemInSlot(CGMerchantInfo::m_merchant, CGMerchantInfo::GetItem(virtualSlot), 1, bag->m_guid, slot);
                    CGGameUI::ClearCursor(1, 1);
                }

                return 0;

            case UICURSOR_GUILDBANK_ITEM: {
                if (!CGGuildBankInfo::m_banker) {
                    return 0;
                }

                int32_t bankItemId = 0;
                int32_t bankSlot = 0;
                CGGameUI::GetCursorVirtualItem(bankItemId, bankSlot);

                if (!virtualId) {
                    return 0;
                }

                uint8_t bagIndex = player->FindSlotIndex(bag->m_guid);
                uint32_t count = 0;
                WOWGUID none = WOWGUID();
                ItemStats_C* stats = g_itemDBCache.GetRecord(bankItemId, none, nullptr, nullptr, false);
                int32_t itemId = item ? item->m_obj->m_entryID : 0;

                if (stats && stats->m_stackable) {
                    int32_t maxStack = stats->m_stackable;

                    if (!itemId) {
                        count = CGGameUI::m_stackSplit;
                    } else if (bankItemId == itemId) {
                        int32_t room = maxStack - item->m_item->m_itemFieldStackCount;

                        if (CGGameUI::m_stackSplit) {
                            count = CGGameUI::m_stackSplit < room ? CGGameUI::m_stackSplit : room;
                        } else {
                            int32_t available = CGGameUI::GetVirtualItemCount(bankItemId, bankSlot, 0);
                            count = available < room ? available : room;
                        }
                    } else if (virtualId == itemId) {
                        CGGameUI::ClearCursor(1, 1);
                        CGGameUI::UnlockVirtualItem(bankItemId, bankSlot, 0);
                        return 0;
                    }
                } else if (virtualId == itemId) {
                    CGGameUI::ClearCursor(1, 1);
                    CGGameUI::UnlockVirtualItem(bankItemId, bankSlot, 0);
                    return 0;
                }

                player->SwapGuildBankItem(bankItemId, bankSlot, bagIndex, slot, count);
                break;
            }

            default:
                break;
        }

        CGGameUI::ClearCursor(1, 1);
        return 0;
    }

    if (!item) {
        return 0;
    }

    if (Spell_C_IsTargeting()) {
        Spell_C_StopTargeting();
    }

    if (CursorGetResetMode() == REPAIR_CURSOR && CGMerchantInfo::CanRepair()) {
        uint32_t cost = CGMerchantInfo::GetRepairCost(item);

        if (cost <= player->GetCoinage()) {
            SI2::PlaySoundKit("ITEM_REPAIR", nullptr, nullptr, nullptr);
            CDataStore msg;
            msg.Put(static_cast<uint32_t>(CMSG_REPAIR_ITEM));
            msg.Put(CGMerchantInfo::m_merchant.m_guid);
            msg.Put(itemGuid.m_guid);
            msg.Put(static_cast<uint8_t>(0));
            msg.Finalize();
            ClientServices::Send2(&msg);
        } else {
            CGGameUI::DisplayError(ERR_NOT_ENOUGH_MONEY);
        }

        return 0;
    }

    if (CGPlayer_C::IsGiftWrapping()) {
        CGPlayer_C* activePlayer = ClntObjMgrGetActivePlayerObj();

        if (activePlayer) {
            activePlayer->GiftWrap(item);
        }

        return 0;
    }

    if (!(item->m_itemFlags & CGItem_C::ITEM_CLIENT_FLAGS::ITEM_CLIENT_LOCKED)) {
        CGGameUI::SetCursorItem(itemGuid, bag->m_guid, slot, 1, 0, 1);
        CGGameUI::LockItem(itemGuid);
    }

    return 0;
}

// VERIFY: 6deefa52 auto
// OFFSET: 0x005D8BD0
static int32_t Script_ShowContainerSellCursor(lua_State* L) {
    if (Spell_C_IsTargeting() || CursorGetResetMode() != POINT_CURSOR) {
        return 0;
    }

    if (!lua_isnumber(L, 1) || !lua_isnumber(L, 2)) {
        luaL_error(L, "Usage: ShowContainerSellCursor(index, slot)");
        return 0;
    }

    CGBag_C* bag;
    int32_t slot;
    int32_t bank;

    if (!CGContainerInfo::GetLuaBagAndSlot(L, &bag, &slot, &bank)) {
        return 0;
    }

    CGItem_C* item = bag->GetItemPointer(slot);

    if (!item || (item->m_itemFlags & CGItem_C::ITEM_CLIENT_FLAGS::ITEM_CLIENT_LOCKED)) {
        return 0;
    }

    CursorSetMode(BUY_CURSOR);
    return 0;
}

// VERIFY: 13022947 manual
// OFFSET: 0x005D7180
static int32_t Script_SetBagPortraitTexture(lua_State* L) {
    CSimpleTexture* texture = static_cast<CSimpleTexture*>(FrameScript_GetObjectThis(L, CSimpleTexture::GetObjectType()));

    if (!lua_isnumber(L, 2)) {
        luaL_error(L, "Usage: SetBagPortraitTexture(texture, slot)");
        return 0;
    }

    int32_t slot = static_cast<int32_t>(lua_tonumber(L, 2)) - 1;

    if (slot < 0) {
        return 0;
    }

    if (slot >= TOTAL_BAG_SLOTS) {
        luaL_error(L, "Invalid slot in SetBagPortraitTexture");
        return 0;
    }

    texture->SetTexture(static_cast<CTexture*>(nullptr));
    CGItem_C* bag = static_cast<CGItem_C*>(ClntObjMgrObjectPtr(GetBagAtIndex(slot), TYPE_CONTAINER, __FILE__, __LINE__));

    if (!bag) {
        return 0;
    }

    char fileName[260];
    bag->GetInventoryArtPath(fileName, sizeof(fileName));
    SetPortraitTexture(texture, fileName);
    return 0;
}

// VERIFY: 97522acf manual
// OFFSET: 0x005D9400
static int32_t Script_GetContainerItemQuestInfo(lua_State* L) {
    if (!lua_isnumber(L, 1) || !lua_isnumber(L, 2)) {
        luaL_error(L, "Usage: GetContainerItemQuestInfo(index, slot)");
        return 0;
    }

    CGBag_C* bag;
    int32_t slot;
    int32_t bank;
    CGItem_C* item;
    ItemStats_C* stats;
    WOWGUID none = WOWGUID();

    if (!CGContainerInfo::GetLuaBagAndSlot(L, &bag, &slot, &bank) || !(item = bag->GetItemPointer(slot)) || !(stats = g_itemDBCache.GetRecord(item->m_obj->m_entryID, none, nullptr, nullptr, false))) {
        lua_pushnil(L);
        lua_pushnil(L);
        lua_pushnil(L);
        return 3;
    }

    if (stats->m_bonding == ITEM_BINDING::ITEM_BINDING_QUEST) {
        lua_pushboolean(L, 1);
    } else {
        lua_pushnil(L);
    }

    if (stats->m_startQuest) {
        lua_pushnumber(L, stats->m_startQuest);
        lua_pushboolean(L, CGQuestLog::IsOnQuest(stats->m_startQuest));
    } else {
        lua_pushnil(L);
        lua_pushnil(L);
    }

    return 3;
}

// VERIFY: d21762d0 manual
// OFFSET: 0x005D8D80
static int32_t Script_GetContainerItemPurchaseInfo(lua_State* L) {
    if (!lua_isnumber(L, 1) || !lua_isnumber(L, 2)) {
        luaL_error(L, "Usage: GetContainerItemPurchaseInfo(index, slot[, isEquipped])");
        return 0;
    }

    CGPlayer_C* player = static_cast<CGPlayer_C*>(ClntObjMgrObjectPtr(ClntObjMgrGetActivePlayer(), TYPE_PLAYER, __FILE__, __LINE__));

    if (!player) {
        return 0;
    }

    CGItem_C* item;

    if (lua_tonumber(L, 3)) {
        CGBag_C* bag = &ClntObjMgrGetActivePlayerObj()->m_bag;
        uint32_t slot = static_cast<uint32_t>(lua_tonumber(L, 2) - 1);

        if (!bag || slot > EQUIPPED_LAST) {
            return 0;
        }

        item = bag->GetItemPointer(slot);
    } else {
        CGBag_C* bag;
        int32_t slot;
        int32_t bank;

        if (!CGContainerInfo::GetLuaBagAndSlot(L, &bag, &slot, &bank)) {
            return 0;
        }

        item = bag->GetItemPointer(slot);
    }

    if (!item || CGLootInfo::m_lootObj == item->m_obj->m_guid) {
        return 0;
    }

    CGItem_C::ItemPurchaseData* data = item->m_itemPurchaseData;

    if (!data || item->HasEnchantments()) {
        return 0;
    }

    int32_t timeLeft = data->m_purchasePlayedTime - player->GetPlayedTime() + CGItem_C::ItemPurchaseData::REFUND_PERIOD_SECONDS;

    if (timeLeft <= 0) {
        return 0;
    }

    int32_t itemCount = 0;

    for (uint32_t i = 0; i < CGItem_C::ItemPurchaseData::NUM_REFUND_ITEMS; i++) {
        if (static_cast<int32_t>(data->m_itemCount[i]) > 0) {
            itemCount++;
        }
    }

    lua_pushnumber(L, data->m_money);
    lua_pushnumber(L, data->m_honorPoints);
    lua_pushnumber(L, data->m_arenaPoints);
    lua_pushnumber(L, itemCount);
    lua_pushnumber(L, timeLeft);
    return 5;
}

// VERIFY: 7da8b539 auto
// OFFSET: 0x005D7C80
static int32_t Script_GetContainerItemLink(lua_State* L) {
    if (!lua_isnumber(L, 1) || !lua_isnumber(L, 2)) {
        luaL_error(L, "Usage: GetContainerItemLink(index, slot)");
        return 0;
    }

    CGBag_C* bag;
    int32_t slot;
    int32_t bank;

    if (!CGContainerInfo::GetLuaBagAndSlot(L, &bag, &slot, &bank)) {
        return 0;
    }

    CGItem_C* item = bag->GetItemPointer(slot);

    if (!item) {
        return 0;
    }

    lua_pushstring(L, CGTooltip::GetItemHyperlinkString(item));
    return 1;
}

// VERIFY: c109decd manual
// OFFSET: 0x005D84F0
static int32_t Script_SplitContainerItem(lua_State* L) {
    if (!lua_isnumber(L, 1) || !lua_isnumber(L, 2) || !lua_isnumber(L, 3)) {
        luaL_error(L, "Usage: SplitContainerItem(index, slot, amount)");
        return 0;
    }

    CGPlayer_C* player = static_cast<CGPlayer_C*>(ClntObjMgrObjectPtr(ClntObjMgrGetActivePlayer(), TYPE_PLAYER, __FILE__, __LINE__));
    CGBag_C* bag;
    int32_t slot;
    int32_t bank;

    if (!player || (!CGGameUI::m_hasControl && !(player->m_unit->unitFieldFlags & UNIT_FLAGS::UNIT_FLAG_ON_TAXI)) || !CGContainerInfo::GetLuaBagAndSlot(L, &bag, &slot, &bank)) {
        return 0;
    }

    CGItem_C* item = bag->GetItemPointer(slot);
    WOWGUID itemGuid = item ? item->m_obj->m_guid : WOWGUID();

    if (!item || (item->m_itemFlags & CGItem_C::ITEM_CLIENT_FLAGS::ITEM_CLIENT_LOCKED)) {
        return 0;
    }

    int32_t amount = static_cast<int32_t>(lua_tonumber(L, 3));

    if (amount < 1 || amount > item->m_item->m_itemFieldStackCount) {
        return 0;
    }

    CGGameUI::ClearCursor(1, 1);
    Spell_C_StopTargeting();

    if (amount == item->m_item->m_itemFieldStackCount) {
        CGGameUI::SetCursorItem(itemGuid, bag->m_guid, slot, 1, 0, 1);
    } else {
        CGGameUI::SetCursorItem(itemGuid, bag->m_guid, slot, 1, amount, 1);
    }

    CGGameUI::LockItem(itemGuid);
    return 0;
}

// VERIFY: 38975cf9 auto
// OFFSET: 0x005D8B10
static int32_t Script_SocketContainerItem(lua_State* L) {
    if (!lua_isnumber(L, 1) || !lua_isnumber(L, 2)) {
        luaL_error(L, "Usage: SocketContainerItem(index, slot)");
        return 0;
    }

    if (!ClntObjMgrObjectPtr(ClntObjMgrGetActivePlayer(), TYPE_PLAYER, __FILE__, __LINE__)) {
        return 0;
    }

    CGBag_C* bag;
    int32_t slot;
    int32_t bank;

    if (!CGContainerInfo::GetLuaBagAndSlot(L, &bag, &slot, &bank)) {
        return 0;
    }

    CGItem_C* item = bag->GetItemPointer(slot);

    if (!item || (item->m_itemFlags & CGItem_C::ITEM_CLIENT_FLAGS::ITEM_CLIENT_LOCKED) || !item->GetNumSockets()) {
        return 0;
    }

    CGItemSocketInfo::SetItem(item->m_obj->m_guid);
    return 0;
}

// VERIFY: cc760869 manual
// OFFSET: 0x005D72A0
static bool BuildItemIconPath(int32_t itemId, char* buffer, uint32_t size) {
    if (!itemId) {
        return false;
    }

    ItemRec* rec = g_itemDB.GetRecord(itemId);

    if (!rec) {
        return false;
    }

    CGItem_C::GetInventoryArtPath(buffer, size, rec->m_displayInfoID);
    return true;
}

// VERIFY: 8bb31b86 manual
// OFFSET: 0x005D7820
static int32_t Script_GetContainerFreeSlots(lua_State* L) {
    if (!lua_isnumber(L, 1)) {
        luaL_error(L, "Usage: GetContainerFreeSlots(index [, returnTable])");
        return 0;
    }

    CGPlayer_C* player = ClntObjMgrGetActivePlayerObj();

    if (!player) {
        return 0;
    }

    if (lua_type(L, 2) != LUA_TTABLE) {
        lua_createtable(L, 0, 0);
    }

    uint32_t count = 1;
    double index = lua_tonumber(L, 1);

    if (index == 0.0) {
        for (int32_t i = BACKPACK_FIRST; i <= BACKPACK_LAST; i++) {
            if (static_cast<uint32_t>(i) >= static_cast<uint32_t>(player->m_bag.m_numSlots) || !player->m_bag.m_slots[i]) {
                lua_checkstack(L, 2);
                lua_pushnumber(L, count);
                lua_pushnumber(L, i - 22);
                lua_settable(L, -3);
                count++;
            }
        }

        return 1;
    }

    if (index == BANK_CONTAINER) {
        if (!CGBankInfo::m_banker) {
            return 0;
        }

        for (int32_t i = BANKGENERIC_FIRST; i <= BANKGENERIC_LAST; i++) {
            if (static_cast<uint32_t>(i) >= static_cast<uint32_t>(player->m_bag.m_numSlots) || !player->m_bag.m_slots[i]) {
                lua_checkstack(L, 2);
                lua_pushnumber(L, count);
                lua_pushnumber(L, i - BANKGENERIC_FIRST + 1);
                lua_settable(L, -3);
                count++;
            }
        }

        return 1;
    }

    if (static_cast<uint32_t>(index - 1.0) >= TOTAL_BAG_SLOTS) {
        return 0;
    }

    CGItem_C* container = static_cast<CGItem_C*>(ClntObjMgrObjectPtr(GetBagAtIndex(static_cast<uint32_t>(index - 1.0)), TYPE_CONTAINER, __FILE__, __LINE__));

    if (!container) {
        return 0;
    }

    CGBag_C* bag = container->GetBag();

    if (!bag) {
        return 0;
    }

    for (uint32_t slot = 0; slot < static_cast<uint32_t>(bag->m_numSlots); slot++) {
        if (!bag->GetItemGuid(slot)) {
            lua_checkstack(L, 2);
            lua_pushnumber(L, count);
            lua_pushnumber(L, slot + 1);
            lua_settable(L, -3);
            count++;
        }
    }

    return 1;
}

// VERIFY: 11b93c9c manual
// OFFSET: 0x005D7D00
static int32_t Script_GetContainerItemID(lua_State* L) {
    if (!lua_isnumber(L, 1) || !lua_isnumber(L, 2)) {
        luaL_error(L, "Usage: GetContainerItemID(index, slot)");
        return 0;
    }

    CGBag_C* bag;
    int32_t slot;
    int32_t bank;

    if (!CGContainerInfo::GetLuaBagAndSlot(L, &bag, &slot, &bank)) {
        return 0;
    }

    CGItem_C* item = bag->GetItemPointer(slot);

    if (!item) {
        return 0;
    }

    lua_pushnumber(L, item->m_obj->m_entryID);
    return 1;
}

// VERIFY: c4bf89e8 manual
// OFFSET: 0x005D7EF0
static int32_t Script_GetContainerItemDurability(lua_State* L) {
    if (!lua_isnumber(L, 1) || !lua_isnumber(L, 2)) {
        luaL_error(L, "Usage: GetContainerItemDurability(index, slot)");
        return 0;
    }

    CGBag_C* bag;
    int32_t slot;
    int32_t bank;

    if (!CGContainerInfo::GetLuaBagAndSlot(L, &bag, &slot, &bank)) {
        return 0;
    }

    CGItem_C* item = bag->GetItemPointer(slot);

    if (!item) {
        return 0;
    }

    uint32_t maxDurability = (item->m_item->m_itemFieldFlags & ITEM_DYNAMIC_FLAGS::ITEM_DFLAG_WRAPPED) ? 0 : item->m_item->m_itemFieldMaxdurability;
    uint32_t durability = (item->m_item->m_itemFieldFlags & ITEM_DYNAMIC_FLAGS::ITEM_DFLAG_WRAPPED) ? 0 : item->m_item->m_itemFieldDurability;

    if (!maxDurability) {
        return 0;
    }

    lua_pushnumber(L, durability);
    lua_pushnumber(L, maxDurability);
    return 2;
}

// VERIFY: bc1a0153 manual
// OFFSET: 0x005D8F70
static int32_t Script_GetContainerItemPurchaseItem(lua_State* L) {
    if (!lua_isnumber(L, 1) || !lua_isnumber(L, 2) || !lua_isnumber(L, 3)) {
        luaL_error(L, "Usage: ContainerItemPurchaseItem(bag, slot, itemIndex[, isEquipped])");
        return 0;
    }

    CGPlayer_C* player = ClntObjMgrGetActivePlayerObj();

    if (!player) {
        return 0;
    }

    CGItem_C* item;

    if (lua_tonumber(L, 4)) {
        CGBag_C* bag = &ClntObjMgrGetActivePlayerObj()->m_bag;
        uint32_t slot = static_cast<uint32_t>(lua_tonumber(L, 2) - 1);

        if (!bag || slot > EQUIPPED_LAST) {
            return 0;
        }

        item = bag->GetItemPointer(slot);
    } else {
        CGBag_C* bag;
        int32_t slot;
        int32_t bank;

        if (!CGContainerInfo::GetLuaBagAndSlot(L, &bag, &slot, &bank)) {
            return 0;
        }

        item = bag->GetItemPointer(slot);
    }

    if (!item || CGLootInfo::m_lootObj == item->m_obj->m_guid) {
        return 0;
    }

    CGItem_C::ItemPurchaseData* data = item->m_itemPurchaseData;

    if (!data || item->HasEnchantments() || static_cast<int32_t>(data->m_purchasePlayedTime + CGItem_C::ItemPurchaseData::REFUND_PERIOD_SECONDS - player->GetPlayedTime()) <= 0) {
        return 0;
    }

    int32_t wanted = static_cast<int32_t>(lua_tonumber(L, 3)) - 1;
    int32_t found = 0;
    uint32_t i;

    for (i = 0; i < CGItem_C::ItemPurchaseData::NUM_REFUND_ITEMS; i++) {
        if (static_cast<int32_t>(data->m_itemId[i]) <= 0) {
            continue;
        }

        if (found == wanted) {
            break;
        }

        found++;
    }

    if (i >= CGItem_C::ItemPurchaseData::NUM_REFUND_ITEMS) {
        return 0;
    }

    char texture[260];

    if (BuildItemIconPath(data->m_itemId[i], texture, sizeof(texture))) {
        lua_pushstring(L, texture);
    } else {
        lua_pushnil(L);
    }

    lua_pushnumber(L, data->m_itemCount[i]);
    WOWGUID none = WOWGUID();
    ItemStats_C* stats = g_itemDBCache.GetRecord(data->m_itemId[i], none, nullptr, nullptr, true);

    if (stats) {
        lua_pushstring(L, CGTooltip::GetItemHyperlinkString(data->m_itemId[i], stats->m_quality, 0, 0, 0));
    } else {
        lua_pushnil(L);
    }

    return 3;
}

// VERIFY: a90b94c4 manual
// OFFSET: 0x005D91B0
static int32_t Script_ContainerRefundItemPurchase(lua_State* L) {
    if (!lua_isnumber(L, 1) || !lua_isnumber(L, 2)) {
        luaL_error(L, "Usage: ContainerRefundItemPurchase(index, slot[, isEquipped])");
        return 0;
    }

    CGItem_C* item;

    if (static_cast<int32_t>(lua_tonumber(L, 3))) {
        CGBag_C* bag = &ClntObjMgrGetActivePlayerObj()->m_bag;
        uint32_t slot = static_cast<uint32_t>(lua_tonumber(L, 2) - 1);

        if (!bag || slot > EQUIPPED_LAST) {
            CGGameUI::DisplayError(ERR_INTERNAL_BAG_ERROR);
            return 0;
        }

        item = bag->GetItemPointer(slot);
    } else {
        CGBag_C* bag;
        int32_t slot;
        int32_t bank;

        if (!CGContainerInfo::GetLuaBagAndSlot(L, &bag, &slot, &bank)) {
            CGGameUI::DisplayError(ERR_INTERNAL_BAG_ERROR);
            return 0;
        }

        item = bag->GetItemPointer(slot);
    }

    if (item && item->m_itemPurchaseData && CGMerchantInfo::m_merchant) {
        WDataStore msg;
        msg.Put(static_cast<uint32_t>(CMSG_ITEM_PURCHASE_REFUND));
        msg.Put(item->m_obj->m_guid.m_guid);
        msg.Finalize();
        ClientServices::Send2(&msg);
        return 0;
    }

    CGGameUI::DisplayError(ERR_INTERNAL_BAG_ERROR);
    return 0;
}

// VERIFY: 2ff417f7 manual
// OFFSET: 0x005D9300
static int32_t Script_GetContainerItemGems(lua_State* L) {
    if (!lua_isnumber(L, 1) || !lua_isnumber(L, 2)) {
        luaL_error(L, "Usage: GetContainerItemGems(bag, slot)");
        return 0;
    }

    CGBag_C* bag;
    int32_t slot;
    int32_t bank;

    if (CGContainerInfo::GetLuaBagAndSlot(L, &bag, &slot, &bank)) {
        CGItem_C* item = bag->GetItemPointer(slot);

        if (item) {
            for (int32_t i = 0; i < 3; i++) {
                int32_t enchantId = item->IsPetition() ? 0 : item->m_item->m_itemFieldEnchantment[CGItemData::ENCHANTMENT_SLOT::SOCKET_1 + i].id;
                SpellItemEnchantmentRec* enchant = g_spellItemEnchantmentDB.GetRecord(enchantId);

                if (enchant && enchant->m_srcItemID) {
                    lua_pushnumber(L, enchant->m_srcItemID);
                } else {
                    lua_pushnil(L);
                }
            }
        }
    }

    return 3;
}

// STATIC: 0x00AD0D50
static FrameScript_Method s_ScriptFunctions[] = {
    { "ContainerIDToInventoryID", &Script_ContainerIDToInventoryID },
    { "GetContainerNumSlots", &Script_GetContainerNumSlots },
    { "GetContainerItemInfo", &Script_GetContainerItemInfo },
    { "GetContainerItemID", &Script_GetContainerItemID },
    { "GetContainerItemLink", &Script_GetContainerItemLink },
    { "GetContainerItemCooldown", &Script_GetContainerItemCooldown },
    { "PickupContainerItem", &Script_PickupContainerItem },
    { "SplitContainerItem", &Script_SplitContainerItem },
    { "UseContainerItem", &Script_UseContainerItem },
    { "SocketContainerItem", &Script_SocketContainerItem },
    { "ShowContainerSellCursor", &Script_ShowContainerSellCursor },
    { "SetBagPortraitTexture", &Script_SetBagPortraitTexture },
    { "GetBagName", &Script_GetBagName },
    { "GetContainerItemDurability", &Script_GetContainerItemDurability },
    { "GetContainerNumFreeSlots", &Script_GetContainerNumFreeSlots },
    { "GetContainerFreeSlots", &Script_GetContainerFreeSlots },
    { "GetContainerItemPurchaseInfo", &Script_GetContainerItemPurchaseInfo },
    { "GetContainerItemPurchaseItem", &Script_GetContainerItemPurchaseItem },
    { "ContainerRefundItemPurchase", &Script_ContainerRefundItemPurchase },
    { "GetMaxArenaCurrency", &Script_GetMaxArenaCurrency },
    { "GetContainerItemGems", &Script_GetContainerItemGems },
    { "GetContainerItemQuestInfo", &Script_GetContainerItemQuestInfo },
};

// VERIFY: 1248b250 auto
// OFFSET: 0x005D7020
void ContainerRegisterScriptFunctions() {
    for (uint32_t i = 0; i < sizeof(s_ScriptFunctions) / sizeof(s_ScriptFunctions[0]); i++) {
        FrameScript_RegisterFunction(s_ScriptFunctions[i].name, s_ScriptFunctions[i].method);
    }
}

// VERIFY: 372ff3b8 auto
// OFFSET: 0x005D7050
void ContainerUnregisterScriptFunctions() {
    for (uint32_t i = 0; i < sizeof(s_ScriptFunctions) / sizeof(s_ScriptFunctions[0]); i++) {
        FrameScript_UnregisterFunction(s_ScriptFunctions[i].name);
    }
}
