#include "GuildBankFrame.h"
#include <cstring>
#include "WoW/Source/WowSvcs/WowSvcsClient/ClientServices.h"
#include "Engine/Source/FrameScript/FrameScript.h"
#include "WoW/Source/Ui/GameUI.h"
#include "WoW/Source/Ui/Types.h"
#include "Engine/Source/Base/CDataStore.h"
#include "WoW/Source/Game/ValidateName.h"
#include "WoW/Source/DB/DBClient/DBCacheInstances.h"
#include "WoW/Source/ObjectMgrClient/ObjectMgrClient.h"
#include "WoW/Source/Object/ObjectClient/Player_C.h"
#include <ctime>
#include "Engine/Source/Storm/H/storm.h"
#include "WoW/Source/Client.h"
#include "WoW/Source/Game/GameClient/NameCache.h"
#include "WoW/Source/Object/ItemStats.h"
#include "WoW/Source/Object/Item.h"
#include "WoW/Source/Object/Player.h"
#include "WoW/Source/Object/ObjectClient/Item_C.h"
#include "WoW/Source/Ui/GuildInfo.h"
#include <cstdint>
#include "Engine/Source/FrameScript/FrameScript_Object.h"
#include "Engine/Source/lua-5.1/src/lua.h"
#include "Engine/Source/lua-5.1/src/lauxlib.h"
#include "WoW/Source/Game/GameClient/CDrawBowString.h"
#include "WoW/Source/DB/DBClient/DBClient.h"
#include "WoW/Source/DB/Rec/ItemRec.h"
#include "WoW/Source/Object/Unit.h"
#include "WoW/Source/Magic/MagicClient/Spell_C.h"
#include "WoW/Source/Ui/UIMacros.h"
#include "WoW/Source/UIUtil/Tooltip.h"
#include "WoW/Common/ComponentCore/CharacterComponent.h"
#include "WoW/Source/Net/Types.h"
#include "Engine/Source/Os/TimeManager.h"

// STATIC: 0x00C1DC10
WOWGUID CGGuildBankInfo::m_banker;

// STATIC: 0x00C1DC18
WOWGUID CGGuildBankInfo::m_pendingBanker;

// STATIC: 0x00C11458
GuildBankTabInfo CGGuildBankInfo::m_guildBankTabInfo[MAX_GUILDBANK_TABS];

// STATIC: 0x00C1DC0C
uint8_t CGGuildBankInfo::m_numTabs;

// STATIC: 0x00C1DC0D
uint8_t CGGuildBankInfo::m_currentTab;

// STATIC: 0x00C1DC28
static uint32_t s_pendingItemQueries;

// STATIC: 0x00C1DC2C
static uint32_t s_pendingLogQueries;

// STATIC: 0x00C0F900
GuildBankLogEntry CGGuildBankInfo::m_guildBankLog[MAX_GUILDBANK_TABS + 1][MAX_GUILDBANK_LOG_ENTRIES];

// STATIC: 0x00C1DC30
uint32_t CGGuildBankInfo::m_withdrawMoneyRemaining;

// STATIC: 0x00C1DC34
int32_t CGGuildBankInfo::m_remainingWithdrawMoney;

// STATIC: 0x00C1DC20
uint64_t CGGuildBankInfo::m_money;

// STATIC: 0x00C1DBF0
int32_t CGGuildBankInfo::m_numLogEntries[MAX_GUILDBANK_TABS + 1];

// STATIC: 0x00ACF8C8
uint8_t CGGuildBankInfo::m_logTab = 0xFF;

// STATIC: 0x00C0F8E8
int32_t CGGuildBankInfo::m_tabContentsDirty[MAX_GUILDBANK_TABS];

// STATIC: 0x00C1DC38
TSGrowableArray<GuildBankItem> CGGuildBankInfo::m_tabSlots[MAX_GUILDBANK_TABS];

// VERIFY: a63db2b3 auto
// OFFSET: 0x005A77D0
void CGGuildBankInfo::InitializeGame() {
    ClientServices::SetMessageHandler(SMSG_GUILD_BANK_QUERY_RESULTS, Packet_SMSG_GUILD_BANK_LIST, nullptr);
    ClientServices::SetMessageHandler(MSG_GUILD_BANK_LOG_QUERY, Packet_MSG_GUILD_BANK_LOG_QUERY, nullptr);
    ClientServices::SetMessageHandler(MSG_GUILD_BANK_MONEY_WITHDRAWN, Packet_MSG_GUILD_BANK_MONEY_WITHDRAWN, nullptr);
    ClientServices::SetMessageHandler(MSG_QUERY_GUILD_BANK_TEXT, Packet_MSG_QUERY_GUILD_BANK_TEXT, nullptr);
    CGGuildBankInfo::m_numTabs = 0;
    memset(CGGuildBankInfo::m_guildBankTabInfo, 0, sizeof(CGGuildBankInfo::m_guildBankTabInfo));
}

// VERIFY: b01d82c8 auto
// OFFSET: 0x005A4220
void CGGuildBankInfo::UpdateTabInfo(uint8_t tab, const char* name, const char* icon) {
    ScrubString(name, CGGuildBankInfo::m_guildBankTabInfo[tab].m_name, 16, sizeof(CGGuildBankInfo::m_guildBankTabInfo[tab].m_name), SCRUB_FLAG_TRUNCATE_NEWLINES);
    SStrCopy(CGGuildBankInfo::m_guildBankTabInfo[tab].m_icon, icon, STORM_MAX_STR);
    FrameScript_SignalEvent(SCRIPT_EVENT_GUILDBANK_UPDATE_TABS, nullptr);
}

// VERIFY: a782ac08 auto
// OFFSET: 0x005A4270
void CGGuildBankInfo::SetGuildBanker(const WOWGUID& banker) {
    if (banker) {
        CGGameUI::SetInteractTarget(banker);
        CGGuildBankInfo::m_banker = banker;
        FrameScript_SignalEvent(SCRIPT_EVENT_GUILDBANKFRAME_OPENED, nullptr);
        return;
    }

    FrameScript_SignalEvent(SCRIPT_EVENT_GUILDBANKFRAME_CLOSED, nullptr);
    CGGameUI::ClearInteractTarget(CGGuildBankInfo::m_banker, 0);
    CGGuildBankInfo::m_banker = WOWGUID();
    CGGuildBankInfo::m_pendingBanker = WOWGUID();
}

// VERIFY: c27e7cb1 manual
// OFFSET: 0x005A5010
void CGGuildBankInfo::BuyGuildBankTab() {
    if (!CGGuildBankInfo::m_banker) {
        return;
    }

    uint8_t tab = CGGuildBankInfo::m_numTabs;
    CDataStore msg;
    msg.Put(static_cast<uint32_t>(CMSG_GUILD_BANK_BUY_TAB));
    msg.Put(CGGuildBankInfo::m_banker.m_guid);
    msg.Put(tab);
    msg.Finalize();
    ClientServices::Send2(&msg);
}

// VERIFY: 09ff696b manual
// OFFSET: 0x005A50C0
void CGGuildBankInfo::SwapItems(uint8_t tab, uint32_t slot, WOWGUID item, WOWGUID container, uint32_t containerSlot, int32_t split) {
    if (!CGGuildBankInfo::m_banker || !item) {
        return;
    }

    CGPlayer_C* player = ClntObjMgrGetActivePlayerObj();

    if (!player) {
        return;
    }

    CGItem_C* object = static_cast<CGItem_C*>(ClntObjMgrObjectPtr(item, TYPE_ITEM, __FILE__, __LINE__));

    if (!object) {
        return;
    }

    WOWGUID none = WOWGUID();
    ItemStats_C* stats = g_itemDBCache.GetRecord(object->m_obj->m_entryID, none, nullptr, nullptr, false);

    if (!stats) {
        return;
    }

    if (object->IsBound()) {
        if (stats->m_bonding == ITEM_BINDING::ITEM_BINDING_QUEST) {
            CGGameUI::DisplayError(ERR_GUILD_BANK_QUEST_ITEM);
        } else {
            CGGameUI::DisplayError(ERR_GUILD_BANK_BOUND_ITEM);
        }

        return;
    }

    if ((object->GetItemStaticFlags(0) & ITEM_STATIC_FLAGS::ITEM_FLAG_CONJURED) || ((object->GetItemStaticFlags(0) & ITEM_STATIC_FLAGS::ITEM_FLAG_REAL_DURATION) && static_cast<int32_t>(stats->m_duration) > 0) || object->m_item->m_itemFieldDuration || object->IsZoneBound() || object->IsInstanceBound()) {
        CGGameUI::DisplayError(ERR_GUILD_BANK_CONJURED_ITEM);
        return;
    }

    if (object->m_item->m_itemFieldFlags & ITEM_DYNAMIC_FLAGS::ITEM_DFLAG_WRAPPED) {
        CGGameUI::DisplayError(ERR_GUILD_BANK_WRAPPED_ITEM);
        return;
    }

    if (container == player->m_obj->m_guid && containerSlot < NUM_INVENTORY_SLOTS) {
        CGGameUI::DisplayError(ERR_GUILD_BANK_EQUIPPED_ITEM);
        return;
    }

    CDataStore msg;
    int32_t bankItemId = 0;
    GuildBankItem* bankItem = CGGuildBankInfo::GetGuildBankItem(tab, slot);

    if (bankItem) {
        bankItemId = bankItem->m_itemID;
    }

    msg.Put(static_cast<uint32_t>(CMSG_GUILD_BANK_SWAP_ITEMS));
    msg.Put(CGGuildBankInfo::m_banker.m_guid);
    msg.Put(static_cast<uint8_t>(0));
    msg.Put(tab);
    msg.Put(static_cast<uint8_t>(slot));
    msg.Put(static_cast<uint32_t>(bankItemId));

    if (!(CGGuildInfo::GetGuildBankTabPermissionsByRankID(tab, player->m_player->playerGuildrank) & GUILDBANK_TAB_RIGHT_DEPOSIT)) {
        CGGameUI::DisplayError(ERR_GUILD_PERMISSIONS);
        return;
    }

    uint8_t bag;
    uint8_t bagSlot;
    player->GetPackAndSlot(object, &bag, &bagSlot);
    msg.Put(static_cast<uint8_t>(0));
    msg.Put(bag);
    msg.Put(bagSlot);
    int32_t count = 0;

    if (object->GetStats() && object->GetStats()->m_stackable) {
        if (!bankItemId) {
            count = split;
        } else if (bankItemId == object->m_obj->m_entryID) {
            count = split;

            if (split) {
                if (split >= object->GetStats()->m_stackable - bankItem->m_count) {
                    count = object->GetStats()->m_stackable - bankItem->m_count;
                }
            } else if (object->m_item->m_itemFieldStackCount < object->GetStats()->m_stackable - bankItem->m_count) {
                count = object->m_item->m_itemFieldStackCount;
            } else {
                count = object->GetStats()->m_stackable - bankItem->m_count;
            }
        }
    }

    msg.Put(static_cast<uint8_t>(0));
    msg.Put(static_cast<uint32_t>(count));
    msg.Finalize();
    ClientServices::Send2(&msg);
    CGGameUI::ClearCursor(1, 1);
    FrameScript_SignalEvent(SCRIPT_EVENT_GUILDBANKBAGSLOTS_CHANGED, nullptr);
}

// VERIFY: d258067e manual
// OFFSET: 0x005A5410
void CGGuildBankInfo::SwapBankItems(uint8_t tab, uint32_t slot, int32_t itemId, uint32_t virtualSlot, int32_t split) {
    if (!CGGuildBankInfo::m_banker) {
        return;
    }

    int32_t count = 0;

    if (!itemId) {
        return;
    }

    CGPlayer_C* player = ClntObjMgrGetActivePlayerObj();

    if (!player) {
        return;
    }

    if (!(CGGuildInfo::GetGuildBankTabPermissionsByRankID(tab, player->m_player->playerGuildrank) & GUILDBANK_TAB_RIGHT_DEPOSIT)) {
        CGGameUI::DisplayError(ERR_GUILD_PERMISSIONS);
        return;
    }

    CDataStore msg;
    int32_t bankItemId = 0;
    uint32_t sourceTab = tab;
    GuildBankItem* bankItem = CGGuildBankInfo::GetGuildBankItem(tab, slot);

    if (bankItem) {
        bankItemId = bankItem->m_itemID;
    }

    msg.Put(static_cast<uint32_t>(CMSG_GUILD_BANK_SWAP_ITEMS));
    msg.Put(CGGuildBankInfo::m_banker.m_guid);
    msg.Put(static_cast<uint8_t>(1));
    msg.Put(tab);
    msg.Put(static_cast<uint8_t>(slot));
    msg.Put(static_cast<uint32_t>(bankItemId));
    WOWGUID none = WOWGUID();
    ItemStats_C* stats = g_itemDBCache.GetRecord(itemId, none, nullptr, nullptr, false);
    int32_t stackable;

    if (!stats || !(stackable = stats->m_stackable)) {
        if (itemId == bankItemId) {
            CGGameUI::ClearCursor(1, 1);
            CGGameUI::UnlockVirtualItem(bankItemId, slot + MAX_GUILDBANK_SLOTS_PER_TAB * sourceTab, 0);
            return;
        }
    } else if (!bankItemId) {
        count = split;
    } else if (itemId == bankItemId) {
        count = split;

        if (split) {
            if (split >= stackable - bankItem->m_count) {
                count = stackable - bankItem->m_count;
            }
        } else {
            int32_t space = stackable - bankItem->m_count;

            if (CGGameUI::GetVirtualItemCount(itemId, virtualSlot, 0) >= space) {
                count = space;
            } else {
                count = CGGameUI::GetVirtualItemCount(itemId, virtualSlot, 0);
            }
        }
    }

    uint32_t otherTab = virtualSlot / MAX_GUILDBANK_SLOTS_PER_TAB;

    if (otherTab != sourceTab && ((bankItemId && !CGGuildInfo::GetNumGuildBankTabItemWithdrawalsByRankID(tab, player->m_player->playerGuildrank)) || !CGGuildInfo::GetNumGuildBankTabItemWithdrawalsByRankID(otherTab, player->m_player->playerGuildrank))) {
        CGGameUI::DisplayError(ERR_GUILD_PERMISSIONS);
        return;
    }

    msg.Put(static_cast<uint8_t>(otherTab));
    msg.Put(static_cast<uint8_t>(virtualSlot % MAX_GUILDBANK_SLOTS_PER_TAB));
    msg.Put(static_cast<uint32_t>(itemId));
    msg.Put(static_cast<uint8_t>(0));
    msg.Put(static_cast<uint32_t>(count));
    msg.Finalize();
    ClientServices::Send2(&msg);
    CGGameUI::ClearCursor(1, 1);
    FrameScript_SignalEvent(SCRIPT_EVENT_GUILDBANKBAGSLOTS_CHANGED, nullptr);
}

// VERIFY: ef743f95 auto
// OFFSET: 0x005A56B0
void CGGuildBankInfo::AutoStoreItem(WOWGUID item, WOWGUID container, uint32_t slot) {
    if (CGGuildBankInfo::m_banker) {
        CGGuildBankInfo::SwapItems(CGGuildBankInfo::m_currentTab, 0xFF, item, container, slot, 0);
    }
}

// VERIFY: 640c8ae9 manual
// OFFSET: 0x005A56F0
void CGGuildBankInfo::EnterWorld() {
    for (int32_t i = 0; i < MAX_GUILDBANK_TABS; i++) {
        CGGuildBankInfo::m_numLogEntries[i] = 0;
    }

    CGGuildBankInfo::m_numLogEntries[GUILDBANK_MONEY_LOG_TAB] = 0;
    CGGuildBankInfo::m_numTabs = 0;
    CGGuildBankInfo::m_banker = WOWGUID{ 0 };
    CGGuildBankInfo::m_pendingBanker = WOWGUID{ 0 };
    CGGuildBankInfo::m_logTab = 0xFF;

    for (int32_t tab = 0; tab < MAX_GUILDBANK_TABS; tab++) {
        for (uint32_t i = 0; i < CGGuildBankInfo::m_tabSlots[tab].m_count; i++) {
            CGGuildBankInfo::m_tabSlots[tab].m_data[i].m_itemID = 0;
        }

        CGGuildBankInfo::m_guildBankTabInfo[tab].m_needsFullUpdate = 1;
        CGGuildBankInfo::m_tabContentsDirty[tab] = 1;
    }

    CDataStore msg;
    msg.Put(static_cast<uint32_t>(MSG_GUILD_BANK_MONEY_WITHDRAWN));
    msg.Finalize();
    ClientServices::Send2(&msg);
}

// VERIFY: be4957f6 auto
// OFFSET: 0x005A42E0
void CGGuildBankInfo::GetTabAndSlotFromVirtual(uint32_t virtualSlot, uint32_t* tab, uint32_t* slot) {
    *tab = virtualSlot / MAX_GUILDBANK_SLOTS_PER_TAB;
    *slot = virtualSlot % MAX_GUILDBANK_SLOTS_PER_TAB;
}

// VERIFY: 0087723a manual
// OFFSET: 0x005A4C10
GuildBankItem* CGGuildBankInfo::GetGuildBankItem(uint32_t tab, uint32_t slot) {
    if (tab >= MAX_GUILDBANK_TABS || slot >= CGGuildBankInfo::m_tabSlots[tab].m_count) {
        return nullptr;
    }

    GuildBankItem* info = &CGGuildBankInfo::m_tabSlots[tab].m_data[slot];
    return info->m_itemID ? info : nullptr;
}

// VERIFY: 1ed0b08f auto
// OFFSET: 0x005A4C40
BOOL CGGuildBankInfo::IsLocked(int32_t itemId, uint32_t virtualSlot) {
    uint32_t tab = virtualSlot / MAX_GUILDBANK_SLOTS_PER_TAB;
    uint32_t slot = virtualSlot % MAX_GUILDBANK_SLOTS_PER_TAB;

    if (tab >= MAX_GUILDBANK_TABS || slot >= CGGuildBankInfo::m_tabSlots[tab].m_count) {
        return 0;
    }

    GuildBankItem* info = &CGGuildBankInfo::m_tabSlots[tab].m_data[slot];

    if (itemId != info->m_itemID || !info->m_locked) {
        return 0;
    }

    return info->m_locked;
}

// VERIFY: 801e1127 auto
// OFFSET: 0x005A4C90
void CGGuildBankInfo::Lock(int32_t itemId, uint32_t virtualSlot) {
    uint32_t tab = virtualSlot / MAX_GUILDBANK_SLOTS_PER_TAB;
    uint32_t slot = virtualSlot % MAX_GUILDBANK_SLOTS_PER_TAB;

    if (tab < MAX_GUILDBANK_TABS && slot < CGGuildBankInfo::m_tabSlots[tab].m_count) {
        GuildBankItem* info = &CGGuildBankInfo::m_tabSlots[tab].m_data[slot];

        if (itemId == info->m_itemID) {
            info->m_locked = 1;
        }
    }
}

// VERIFY: 95bfeaf2 auto
// OFFSET: 0x005A4CE0
void CGGuildBankInfo::Unlock(int32_t itemId, uint32_t virtualSlot) {
    uint32_t tab = virtualSlot / MAX_GUILDBANK_SLOTS_PER_TAB;
    uint32_t slot = virtualSlot % MAX_GUILDBANK_SLOTS_PER_TAB;

    if (tab < MAX_GUILDBANK_TABS && slot < CGGuildBankInfo::m_tabSlots[tab].m_count) {
        GuildBankItem* info = &CGGuildBankInfo::m_tabSlots[tab].m_data[slot];

        if (itemId == info->m_itemID) {
            info->m_locked = 0;
        }
    }
}

// VERIFY: 23aee2aa auto
// OFFSET: 0x005A7760
void CGGuildBankInfo::ClearAllTabs() {
    for (uint32_t i = 0; i < MAX_GUILDBANK_TABS; i++) {
        CGGuildBankInfo::m_tabSlots[i].Clear();
        CGGuildBankInfo::m_guildBankTabInfo[i].m_needsFullUpdate = 1;
        CGGuildBankInfo::m_tabContentsDirty[i] = 1;
    }

    CGGuildBankInfo::m_numTabs = 0;
    CGGuildBankInfo::m_currentTab = 0;
}

// VERIFY: 23cd4443 auto
// OFFSET: 0x005A7830
void CGGuildBankInfo::ShutdownGame() {
    ClientServices::ClearMessageHandler(SMSG_GUILD_BANK_QUERY_RESULTS);
    ClientServices::ClearMessageHandler(MSG_GUILD_BANK_LOG_QUERY);
    ClientServices::ClearMessageHandler(MSG_GUILD_BANK_MONEY_WITHDRAWN);
    ClientServices::ClearMessageHandler(MSG_QUERY_GUILD_BANK_TEXT);
    CGGuildBankInfo::ClearAllTabs();
}

// VERIFY: b8aeb44a auto
// OFFSET: 0x005A47D0
static void Signal_EVENT_GUILDBANKLOG_UPDATE(int32_t id, const WOWGUID& guid, void* param, bool success) {
    if (!s_pendingLogQueries || !--s_pendingLogQueries) {
        FrameScript_SignalEvent(SCRIPT_EVENT_GUILDBANKLOG_UPDATE, nullptr);
    }
}

// VERIFY: 6502db21 manual
// OFFSET: 0x005A4800
int32_t Packet_MSG_GUILD_BANK_LOG_QUERY(void* param, NETMESSAGE msgId, uint32_t time, CDataStore* msg) {
    uint32_t now = static_cast<uint32_t>(::time(nullptr));
    uint8_t tab;
    uint8_t count;
    msg->Get(tab);
    STORM_ASSERT(tab < sizeof(CGGuildBankInfo::m_guildBankLog) / sizeof(CGGuildBankInfo::m_guildBankLog[0])); // 12213: "tab < ARRSIZE(m_guildBankLog)"
    msg->Get(count);

    if (s_pendingLogQueries && CGGuildBankInfo::m_logTab < MAX_GUILDBANK_TABS + 1) {
        s_pendingLogQueries = 0;

        for (uint32_t i = 0; i < MAX_GUILDBANK_LOG_ENTRIES; i++) {
            GuildBankLogEntry* entry = &CGGuildBankInfo::m_guildBankLog[CGGuildBankInfo::m_logTab][i];
            g_nameDBCache.CancelCallback(entry->m_guid.m_guid, Signal_EVENT_GUILDBANKLOG_UPDATE, nullptr);

            if (entry->m_itemID) {
                g_itemDBCache.CancelCallback(entry->m_itemID, Signal_EVENT_GUILDBANKLOG_UPDATE, nullptr);
            }
        }
    }

    CGGuildBankInfo::m_logTab = tab;

    for (uint32_t i = 0; i < count; i++) {
        GuildBankLogEntry* entry = &CGGuildBankInfo::m_guildBankLog[tab][i];
        uint8_t type;
        msg->Get(type);
        entry->m_type = type;
        msg->Get(entry->m_guid.m_guid);
        entry->m_index = i;

        if (entry->m_type == GUILD_BANK_LOG_TYPE::GUILD_BANK_LOG_DEPOSIT_MONEY || entry->m_type == GUILD_BANK_LOG_TYPE::GUILD_BANK_LOG_WITHDRAW_MONEY || entry->m_type == GUILD_BANK_LOG_TYPE::GUILD_BANK_LOG_REPAIR_MONEY || entry->m_type == GUILD_BANK_LOG_TYPE::GUILD_BANK_LOG_WITHDRAW_MONEY_FOR_TAB || entry->m_type == GUILD_BANK_LOG_TYPE::GUILD_BANK_LOG_BUY_TAB) {
            msg->Get(entry->m_money);
        } else {
            msg->Get(*reinterpret_cast<uint32_t*>(&entry->m_itemID));
            msg->Get(entry->m_count);

            if (entry->m_type == GUILD_BANK_LOG_TYPE::GUILD_BANK_LOG_MOVE_ITEM || entry->m_type == GUILD_BANK_LOG_TYPE::GUILD_BANK_LOG_MOVE_ITEM_FROM_TAB) {
                uint8_t otherTab;
                msg->Get(otherTab);
                entry->m_otherTab = otherTab;
            }

            if (!g_itemDBCache.GetRecord(entry->m_itemID, entry->m_guid, Signal_EVENT_GUILDBANKLOG_UPDATE, nullptr, false)) {
                s_pendingLogQueries++;
            }
        }

        if (!g_nameDBCache.GetRecord(entry->m_guid.m_guid, entry->m_guid, Signal_EVENT_GUILDBANKLOG_UPDATE, nullptr, false)) {
            s_pendingLogQueries++;
        }

        uint32_t age;
        msg->Get(age);
        entry->m_time = now - age;
    }

    CGGuildBankInfo::m_numLogEntries[tab] = count;

    if (CGGuildBankInfo::m_banker && !s_pendingLogQueries) {
        FrameScript_SignalEvent(SCRIPT_EVENT_GUILDBANKLOG_UPDATE, nullptr);
    }

    return 1;
}

// VERIFY: fa9b79e8 auto
// OFFSET: 0x005A4AB0
int32_t Packet_MSG_GUILD_BANK_MONEY_WITHDRAWN(void* param, NETMESSAGE msgId, uint32_t time, CDataStore* msg) {
    msg->Get(reinterpret_cast<uint32_t&>(CGGuildBankInfo::m_remainingWithdrawMoney));
    FrameScript_SignalEvent(SCRIPT_EVENT_GUILDBANK_UPDATE_WITHDRAWMONEY, nullptr);

    return 1;
}

// VERIFY: fcedae56 auto
// OFFSET: 0x005A47A0
static void Signal_EVENT_GUILDBANKBAGSLOTS_CHANGED(int32_t id, const WOWGUID& guid, void* param, bool success) {
    if (!s_pendingItemQueries || !--s_pendingItemQueries) {
        FrameScript_SignalEvent(SCRIPT_EVENT_GUILDBANKBAGSLOTS_CHANGED, nullptr);
    }
}

// VERIFY: 259ab13d auto
// OFFSET: 0x005A4AE0
int32_t Packet_MSG_QUERY_GUILD_BANK_TEXT(void* param, NETMESSAGE msgId, uint32_t time, CDataStore* msg) {
    uint8_t tab = 0;
    char text[8192];
    msg->Get(tab);
    msg->GetString(text, sizeof(text));
    ScrubString(text, CGGuildBankInfo::m_guildBankTabInfo[tab].m_text, 2048, sizeof(CGGuildBankInfo::m_guildBankTabInfo[tab].m_text), SCRUB_FLAG_NONE);
    FrameScript_SignalEvent(SCRIPT_EVENT_GUILDBANK_UPDATE_TEXT, "%d", tab + 1);
    return 1;
}

// VERIFY: 03f83d73 manual
// OFFSET: 0x005A4B60
void CGGuildBankInfo::ClearGuildTabList(uint32_t tab) {
    if (tab >= MAX_GUILDBANK_TABS) {
        return;
    }

    for (uint32_t i = 0; i < CGGuildBankInfo::m_tabSlots[tab].m_count; i++) {
        GuildBankItem& slot = CGGuildBankInfo::m_tabSlots[tab].m_data[i];
        slot.m_itemID = 0;
        slot.m_randomPropertyID = 0;
        slot.m_suffixFactor = 0;
        slot.m_count = 0;
        slot.m_enchantId = 0;
        slot.m_spellCharges = 0;
        slot.m_enchants[0] = 0;
        slot.m_enchants[1] = 0;
        slot.m_enchants[2] = 0;
        slot.m_locked = 0;
        slot.m_flags = 0;
    }
}

// VERIFY: 4864864b manual
// OFFSET: 0x005A5800
void SendGuildBankQueryTabOpcode(uint8_t tab) {
    if (!CGGuildBankInfo::m_banker) {
        return;
    }

    CDataStore msg;
    msg.Put(static_cast<uint32_t>(CMSG_GUILD_BANK_QUERY_TAB));
    msg.Put(CGGuildBankInfo::m_banker.m_guid);
    msg.Put(tab);
    msg.Put(static_cast<uint8_t>(CGGuildBankInfo::m_guildBankTabInfo[tab].m_needsFullUpdate != 0));
    msg.Finalize();
    ClientServices::Send2(&msg);
}

// VERIFY: 1df8dfdf manual
// OFFSET: 0x005A58C0
void CGGuildBankInfo::QueryGuildBankLog(uint8_t tab) {
    if (!CGGuildBankInfo::m_banker) {
        return;
    }

    CDataStore msg;
    msg.Put(static_cast<uint32_t>(MSG_GUILD_BANK_LOG_QUERY));
    msg.Put(tab);
    msg.Finalize();
    ClientServices::Send2(&msg);
}

// VERIFY: fbc140ba manual
// OFFSET: 0x005A5940
void CGGuildBankInfo::QueryGuildBankText(uint8_t tab) {
    if (!CGGuildBankInfo::m_banker || !CGGuildBankInfo::m_tabContentsDirty[tab]) {
        FrameScript_SignalEvent(SCRIPT_EVENT_GUILDBANK_UPDATE_TEXT, "%d", tab + 1);
        return;
    }

    CDataStore msg;
    msg.Put(static_cast<uint32_t>(MSG_QUERY_GUILD_BANK_TEXT));
    msg.Put(tab);
    msg.Finalize();
    ClientServices::Send2(&msg);
    CGGuildBankInfo::m_tabContentsDirty[tab] = 0;
}

// VERIFY: 1d7a663f manual
// OFFSET: 0x005A5A00
void CGGuildBankInfo::SetTabInfo(uint8_t tab, const char* name, const char* icon) {
    char scrubbed[64];
    ScrubString(name, scrubbed, 16, sizeof(scrubbed), SCRUB_FLAG_TRUNCATE_NEWLINES);
    VALIDATE_NAME_RESULT error = ValidateGuildBankTabName(s_locale, scrubbed);

    if (error) {
        CGGameUI::DisplayNameError(error);
        return;
    }

    if (!CGGuildBankInfo::m_banker || tab >= CGGuildBankInfo::m_numTabs) {
        return;
    }

    CDataStore msg;
    msg.Put(static_cast<uint32_t>(CMSG_GUILD_BANK_UPDATE_TAB));
    msg.Put(CGGuildBankInfo::m_banker.m_guid);
    msg.Put(tab);
    msg.PutString(scrubbed);
    msg.PutString(icon);
    msg.Finalize();
    ClientServices::Send2(&msg);
}

// VERIFY: 8bfdc543 manual
// OFFSET: 0x005A5B00
void CGGuildBankInfo::DepositMoney(uint32_t amount) {
    if (!CGGuildBankInfo::m_banker) {
        return;
    }

    CDataStore msg;
    msg.Put(static_cast<uint32_t>(CMSG_GUILD_BANK_DEPOSIT_MONEY));
    msg.Put(CGGuildBankInfo::m_banker.m_guid);
    msg.Put(amount);
    msg.Finalize();
    ClientServices::Send2(&msg);
}

// VERIFY: db5237e3 manual
// OFFSET: 0x005A5BA0
void CGGuildBankInfo::WithdrawMoney(uint32_t amount) {
    if (!CGGuildBankInfo::m_banker) {
        return;
    }

    CDataStore msg;
    msg.Put(static_cast<uint32_t>(CMSG_GUILD_BANK_WITHDRAW_MONEY));
    msg.Put(CGGuildBankInfo::m_banker.m_guid);
    msg.Put(amount);
    msg.Finalize();
    ClientServices::Send2(&msg);
}

// VERIFY: 994e4ef0 manual
// OFFSET: 0x005A5C40
void CGGuildBankInfo::SetGuildBankText(uint8_t tab, const char* text) {
    if (!CGGuildBankInfo::m_banker || tab >= CGGuildBankInfo::m_numTabs) {
        return;
    }

    CDataStore msg;
    msg.Put(static_cast<uint32_t>(CMSG_GUILD_BANK_SET_TAB_TEXT));
    msg.Put(tab);
    msg.PutString(text);
    msg.Finalize();
    ClientServices::Send2(&msg);
}

// VERIFY: bfba15d4 manual
// OFFSET: 0x005A7250
int32_t Packet_SMSG_GUILD_BANK_LIST(void* param, NETMESSAGE msgId, uint32_t time, CDataStore* msg) {
    uint64_t money;
    uint8_t tab;
    uint8_t hasTabInfo;
    msg->Get(money);
    msg->Get(tab);
    msg->Get(CGGuildBankInfo::m_withdrawMoneyRemaining);
    msg->Get(hasTabInfo);

    if (s_pendingItemQueries) {
        s_pendingItemQueries = 0;

        for (uint32_t i = 0; i < CGGuildBankInfo::m_tabSlots[tab].m_count; i++) {
            g_nameDBCache.CancelCallback(*reinterpret_cast<uint64_t*>(&CGGuildBankInfo::m_tabSlots[tab].m_data[i]), Signal_EVENT_GUILDBANKBAGSLOTS_CHANGED, nullptr);
        }
    }

    if (money >= 0x7FFFFFFFFFFFFull) {
        money = 0x7FFFFFFFFFFFFull;
    }

    CGGuildBankInfo::m_money = money;

    if (!CGGuildBankInfo::m_tabSlots[tab].m_count) {
        CGGuildBankInfo::m_tabSlots[tab].SetCount(MAX_GUILDBANK_SLOTS_PER_TAB);
        CGGuildBankInfo::ClearGuildTabList(tab);
    }

    if (hasTabInfo && !tab) {
        msg->Get(CGGuildBankInfo::m_numTabs);

        for (uint32_t i = 0; i < CGGuildBankInfo::m_numTabs; i++) {
            char name[64];
            char icon[256];
            msg->GetString(name, sizeof(name));
            msg->GetString(icon, sizeof(icon));
            ScrubString(name, CGGuildBankInfo::m_guildBankTabInfo[i].m_name, 16, sizeof(name), SCRUB_FLAG_TRUNCATE_NEWLINES);
            SStrCopy(CGGuildBankInfo::m_guildBankTabInfo[i].m_icon, icon, STORM_MAX_STR);
            FrameScript_SignalEvent(SCRIPT_EVENT_GUILDBANK_UPDATE_TABS, nullptr);
        }

        CGGuildBankInfo::ClearGuildTabList(tab);
    }

    uint8_t numSlots;
    msg->Get(numSlots);
    int32_t cursorId = 0;
    int32_t cursorSlot = 0;

    if (CGGameUI::m_cursorItemType == UICURSOR_GUILDBANK_ITEM) {
        CGGameUI::GetCursorVirtualItem(cursorId, cursorSlot);
    }

    CGPlayer_C* player = static_cast<CGPlayer_C*>(ClntObjMgrObjectPtr(ClntObjMgrGetActivePlayer(), TYPE_PLAYER, __FILE__, __LINE__));

    if (!player) {
        return 0;
    }

    WOWGUID playerGuid = player->m_obj->m_guid;

    for (uint32_t i = 0; i < numSlots; i++) {
        uint8_t slotIndex;
        msg->Get(slotIndex);

        if (cursorId && tab == static_cast<uint32_t>(cursorSlot) / MAX_GUILDBANK_SLOTS_PER_TAB && slotIndex == static_cast<uint32_t>(cursorSlot) % MAX_GUILDBANK_SLOTS_PER_TAB) {
            CGGameUI::ClearCursor(1, 1);
            CGGameUI::UnlockVirtualItem(cursorId, cursorSlot, 0);
        }

        msg->Get(reinterpret_cast<uint32_t&>(CGGuildBankInfo::m_tabSlots[tab].m_data[slotIndex].m_itemID));
        GuildBankItem* slot = &CGGuildBankInfo::m_tabSlots[tab].m_data[slotIndex];

        if (!slot->m_itemID) {
            continue;
        }

        msg->Get(slot->m_flags);
        msg->Get(reinterpret_cast<uint32_t&>(CGGuildBankInfo::m_tabSlots[tab].m_data[slotIndex].m_randomPropertyID));
        slot = &CGGuildBankInfo::m_tabSlots[tab].m_data[slotIndex];

        if (slot->m_randomPropertyID) {
            msg->Get(slot->m_suffixFactor);
        } else {
            slot->m_suffixFactor = 0;
        }

        msg->Get(reinterpret_cast<uint32_t&>(CGGuildBankInfo::m_tabSlots[tab].m_data[slotIndex].m_count));
        msg->Get(CGGuildBankInfo::m_tabSlots[tab].m_data[slotIndex].m_enchantId);
        msg->Get(reinterpret_cast<uint8_t&>(CGGuildBankInfo::m_tabSlots[tab].m_data[slotIndex].m_spellCharges));
        uint8_t numEnchants;
        msg->Get(numEnchants);
        slot = &CGGuildBankInfo::m_tabSlots[tab].m_data[slotIndex];
        slot->m_enchants[0] = 0;
        slot->m_enchants[1] = 0;
        slot->m_enchants[2] = 0;

        for (uint32_t j = 0; j < numEnchants; j++) {
            uint8_t enchantSlot;
            msg->Get(enchantSlot);
            msg->Get(CGGuildBankInfo::m_tabSlots[tab].m_data[slotIndex].m_enchants[enchantSlot]);
        }

        CGGuildBankInfo::m_tabSlots[tab].m_data[slotIndex].m_locked = 0;

        if (!g_itemDBCache.GetRecord(CGGuildBankInfo::m_tabSlots[tab].m_data[slotIndex].m_itemID, playerGuid, Signal_EVENT_GUILDBANKBAGSLOTS_CHANGED, nullptr, false)) {
            s_pendingItemQueries++;
        }
    }

    CGGuildBankInfo::m_guildBankTabInfo[tab].m_needsFullUpdate = 0;

    if (CGGuildBankInfo::m_banker == WOWGUID()) {
        if (CGGuildBankInfo::m_pendingBanker == WOWGUID()) {
            FrameScript_SignalEvent(SCRIPT_EVENT_GUILDBANKFRAME_CLOSED, nullptr);
            CGGameUI::ClearInteractTarget(CGGuildBankInfo::m_banker, 0);
            CGGuildBankInfo::m_banker = WOWGUID();
            CGGuildBankInfo::m_pendingBanker = WOWGUID();
            return 1;
        }

        CGGameUI::SetInteractTarget(CGGuildBankInfo::m_pendingBanker);
        CGGuildBankInfo::m_banker = CGGuildBankInfo::m_pendingBanker;
        FrameScript_SignalEvent(SCRIPT_EVENT_GUILDBANKFRAME_OPENED, nullptr);
    } else if (!s_pendingItemQueries) {
        FrameScript_SignalEvent(SCRIPT_EVENT_GUILDBANKBAGSLOTS_CHANGED, nullptr);
    }

    return 1;
}

// VERIFY: 9c7c4a73 auto
// OFFSET: 0x005A4310
void CGGuildBankInfo::SetTextUpdate(uint8_t tab, int32_t update) {
    CGGuildBankInfo::m_tabContentsDirty[tab] = update;
}

// STATIC: 0x00A15EEC
static const uint32_t s_guildBankTabCosts[MAX_GUILDBANK_TABS] = { 1000000, 2500000, 5000000, 10000000, 25000000, 50000000 };

// VERIFY: 245690a9 auto
// OFFSET: 0x005A4410
static int32_t Script_GetCurrentGuildBankTab(lua_State* L) {
    lua_pushnumber(L, CGGuildBankInfo::m_currentTab + 1);
    return 1;
}

// VERIFY: d2e0f5e2 auto
// OFFSET: 0x005A44A0
static int32_t Script_GetGuildBankWithdrawMoney(lua_State* L) {
    lua_pushnumber(L, CGGuildBankInfo::m_remainingWithdrawMoney);
    return 1;
}

// VERIFY: 424f18ba auto
// OFFSET: 0x005A44D0
static int32_t Script_GetNumGuildBankTabs(lua_State* L) {
    lua_pushnumber(L, CGGuildBankInfo::m_numTabs);
    return 1;
}

// VERIFY: 166b513c auto
// OFFSET: 0x005A45B0
static int32_t Script_GetNumGuildBankMoneyTransactions(lua_State* L) {
    lua_pushnumber(L, CGGuildBankInfo::m_numLogEntries[GUILDBANK_MONEY_LOG_TAB]);
    return 1;
}

// VERIFY: 1c924350 auto
// OFFSET: 0x005A43C0
static int32_t Script_SetCurrentGuildBankTab(lua_State* L) {
    if (!lua_isnumber(L, 1)) {
        luaL_error(L, "Usage: SetCurrentTab(tab)");
        return 0;
    }

    uint32_t tab = static_cast<uint32_t>(lua_tonumber(L, 1)) - 1;

    if (tab < MAX_GUILDBANK_TABS) {
        CGGuildBankInfo::m_currentTab = tab;
    }

    return 0;
}

// VERIFY: 4de92797 auto
// OFFSET: 0x005A4440
static int32_t Script_GetGuildBankMoney(lua_State* L) {
    lua_pushnumber(L, static_cast<double>(CGGuildBankInfo::m_money));
    return 1;
}

// VERIFY: faf0c262 manual
// OFFSET: 0x005A6B20
static int32_t Script_GetGuildBankTabCost(lua_State* L) {
    CGPlayer_C* player = static_cast<CGPlayer_C*>(ClntObjMgrObjectPtr(ClntObjMgrGetActivePlayer(), TYPE_PLAYER, __FILE__, __LINE__));

    if (!player) {
        return 0;
    }

    uint32_t cost;

    if (CGGuildBankInfo::m_numTabs < MAX_GUILDBANK_TABS && (cost = s_guildBankTabCosts[CGGuildBankInfo::m_numTabs])) {
        lua_pushnumber(L, cost);
    } else {
        lua_pushnil(L);
    }

    return 1;
}

// VERIFY: be98e965 manual
// OFFSET: 0x005A5F60
static int32_t Script_CanWithdrawGuildBankMoney(lua_State* L) {
    CGPlayer_C* player = static_cast<CGPlayer_C*>(ClntObjMgrObjectPtr(ClntObjMgrGetActivePlayer(), TYPE_PLAYER, __FILE__, __LINE__));

    if (player && player->m_player->playerGuildid) {
        const GuildRankInfo& rank = CGGuildInfo::m_rankInfo[player->m_player->playerGuildrank];

        if (rank.m_bankMoneyPerDay && (rank.m_rights & GUILD_RIGHT_WITHDRAW_BANK_MONEY)) {
            lua_pushnumber(L, 1.0);
            return 1;
        }
    }

    lua_pushnil(L);
    return 1;
}

// VERIFY: d4895bf7 auto
// OFFSET: 0x005A4330
static int32_t Script_PickupGuildBankMoney(lua_State* L) {
    if (!lua_isnumber(L, 1)) {
        luaL_error(L, "Usage: PickupGuildBankMoney(amount)");
        return 0;
    }

    uint32_t amount = static_cast<uint32_t>(lua_tonumber(L, 1));

    if (amount && amount <= CGGuildBankInfo::m_money) {
        CGGameUI::SetCursorMoney(amount, UICURSOR_GUILDBANK_MONEY, SCRIPT_EVENT_GUILDBANK_UPDATE_MONEY);
    }

    return 0;
}

// VERIFY: 06a5c736 auto
// OFFSET: 0x005A4500
static int32_t Script_CloseGuildBankFrame(lua_State* L) {
    WOWGUID none = WOWGUID();
    CGGuildBankInfo::SetGuildBanker(none);
    return 0;
}

// VERIFY: e2247c26 auto
// OFFSET: 0x005A4520
static int32_t Script_GetNumGuildBankTransactions(lua_State* L) {
    if (!lua_isnumber(L, 1)) {
        luaL_error(L, "Usage: GetNumGuildBankTransactions(tab)");
        return 0;
    }

    uint8_t tab = static_cast<int32_t>(lua_tonumber(L, 1)) - 1;
    lua_pushnumber(L, tab >= MAX_GUILDBANK_TABS + 1 ? 0 : CGGuildBankInfo::m_numLogEntries[tab]);
    return 1;
}

// VERIFY: 1d5f98d7 manual
// OFFSET: 0x005A45E0
static int32_t Script_GetGuildBankText(lua_State* L) {
    if (!lua_isnumber(L, 1)) {
        luaL_error(L, "Usage: GetGuildBankText(tab)");
        return 0;
    }

    int32_t value = static_cast<int32_t>(lua_tonumber(L, 1));
    uint8_t tab = value - 1;

    if (static_cast<uint8_t>(value - 1) < MAX_GUILDBANK_TABS && tab < CGGuildBankInfo::m_numTabs) {
        char text[8192];
        SStrCopy(text, CGGuildBankInfo::m_guildBankTabInfo[tab].m_text, sizeof(text));
        lua_pushstring(L, text);
        return 1;
    }

    lua_pushnil(L);
    return 1;
}

// VERIFY: dfebfdff manual
// OFFSET: 0x005A4D30
static int32_t Script_GetGuildBankItemLink(lua_State* L) {
    if (!lua_isnumber(L, 1) || !lua_isnumber(L, 2)) {
        luaL_error(L, "Usage: GetGuildBankItemLink(tab, slot)");
        return 0;
    }

    uint8_t tab = static_cast<int32_t>(lua_tonumber(L, 1)) - 1;
    uint32_t slot = static_cast<uint32_t>(lua_tonumber(L, 2)) - 1;

    if (tab >= MAX_GUILDBANK_TABS || slot >= CGGuildBankInfo::m_tabSlots[tab].m_count) {
        return 0;
    }

    GuildBankItem* info = &CGGuildBankInfo::m_tabSlots[tab].m_data[slot];

    if (!info->m_itemID) {
        return 0;
    }

    WOWGUID none = WOWGUID();
    ItemStats_C* stats = g_itemDBCache.GetRecord(info->m_itemID, none, nullptr, nullptr, false);

    if (!stats) {
        return 0;
    }

    lua_pushstring(L, CGTooltip::CreateItemLink(info->m_itemID, stats->m_quality, info->m_enchantId, reinterpret_cast<const int32_t*>(info->m_enchants), info->m_randomPropertyID, info->m_suffixFactor));
    return 1;
}

// VERIFY: eee3d7b8 manual
// OFFSET: 0x005A4E50
static int32_t Script_GetGuildBankMoneyTransaction(lua_State* L) {
    if (!lua_isnumber(L, 1)) {
        luaL_error(L, "Usage: GetGuildBankMoneyTransaction(index)");
        return 0;
    }

    uint32_t index = static_cast<int32_t>(lua_tonumber(L, 1)) - 1;
    GuildBankLogEntry* entry = index >= MAX_GUILDBANK_LOG_ENTRIES ? nullptr : &CGGuildBankInfo::m_guildBankLog[GUILDBANK_MONEY_LOG_TAB][index];

    if (entry->m_type == GUILD_BANK_LOG_TYPE::GUILD_BANK_LOG_DEPOSIT_MONEY) {
        lua_pushstring(L, "deposit");
    } else if (entry->m_type == GUILD_BANK_LOG_TYPE::GUILD_BANK_LOG_WITHDRAW_MONEY) {
        lua_pushstring(L, "withdraw");
    } else if (entry->m_type == GUILD_BANK_LOG_TYPE::GUILD_BANK_LOG_WITHDRAW_MONEY_FOR_TAB) {
        lua_pushstring(L, "withdrawForTab");
    } else if (entry->m_type == GUILD_BANK_LOG_TYPE::GUILD_BANK_LOG_BUY_TAB) {
        lua_pushstring(L, "buyTab");
    } else {
        lua_pushstring(L, "repair");
    }

    WOWGUID none = WOWGUID();
    NameCache* name = g_nameDBCache.GetRecord(entry->m_guid.m_guid, none, nullptr, nullptr, false);

    if (name) {
        lua_pushstring(L, name->m_name);
    } else {
        lua_pushnil(L);
    }

    lua_pushnumber(L, entry->m_money);
    int32_t age = static_cast<int32_t>(static_cast<uint32_t>(::time(nullptr)) - entry->m_time);
    int32_t years = age / TIME_SECONDS_PER_HOUR / 8760;
    int32_t hours = age / TIME_SECONDS_PER_HOUR % 8760;
    int32_t months = hours / 720;
    hours %= 720;
    int32_t days = hours / 24;
    lua_pushnumber(L, years);
    lua_pushnumber(L, months);
    lua_pushnumber(L, days);
    lua_pushnumber(L, hours % 24);
    return 7;
}

// VERIFY: 2728bcf7 auto
// OFFSET: 0x005A5CE0
static int32_t Script_QueryGuildBankTab(lua_State* L) {
    if (!lua_isnumber(L, 1)) {
        luaL_error(L, "Usage: QueryGuildBankTab(tab)");
        return 0;
    }

    double tab = lua_tonumber(L, 1);

    if (static_cast<uint32_t>(tab - 1.0) < MAX_GUILDBANK_TABS) {
        SendGuildBankQueryTabOpcode(static_cast<uint8_t>(tab - 1.0));
    }

    return 0;
}

// VERIFY: a7050066 manual
// OFFSET: 0x005A5D30
static int32_t Script_BuyGuildBankTab(lua_State* L) {
    CGPlayer_C* player = ClntObjMgrGetActivePlayerObj();

    if (!player || !CGGameUI::m_hasControl || !CGGuildBankInfo::m_banker) {
        return 0;
    }

    uint8_t tab = CGGuildBankInfo::m_numTabs;
    uint64_t money = CGGuildBankInfo::m_money;

    if (s_guildBankTabCosts[tab] > player->GetCoinage() + money) {
        CGGameUI::DisplayError(ERR_BANKSLOT_INSUFFICIENT_FUNDS);
        return 0;
    }

    CGGuildBankInfo::BuyGuildBankTab();
    return 0;
}

// VERIFY: b6d15730 manual
// OFFSET: 0x005A5E20
static int32_t Script_DepositGuildBankMoney(lua_State* L) {
    if (!lua_isnumber(L, 1)) {
        luaL_error(L, "Usage: DepositGuildBankMoney(money)");
        return 0;
    }

    CGPlayer_C* player = static_cast<CGPlayer_C*>(ClntObjMgrObjectPtr(ClntObjMgrGetActivePlayer(), TYPE_PLAYER, __FILE__, __LINE__));
    uint32_t amount = static_cast<uint32_t>(lua_tonumber(L, 1));

    if (player->GetCoinage() >= amount) {
        CGGuildBankInfo::DepositMoney(amount);
    } else {
        CGGameUI::DisplayError(ERR_NOT_ENOUGH_MONEY);
    }

    return 0;
}

// VERIFY: bf1125f5 auto
// OFFSET: 0x005A5EF0
static int32_t Script_WithdrawGuildBankMoney(lua_State* L) {
    if (!lua_isnumber(L, 1)) {
        luaL_error(L, "Usage: WithdrawGuildBankMoney(money)");
        return 0;
    }

    CGGuildBankInfo::WithdrawMoney(static_cast<uint32_t>(lua_tonumber(L, 1)));
    return 0;
}

// VERIFY: f2361e39 manual
// OFFSET: 0x005A6000
static int32_t Script_GetGuildBankItemInfo(lua_State* L) {
    if (!lua_isnumber(L, 1) || !lua_isnumber(L, 2)) {
        luaL_error(L, "Usage: GetGuildBankItemInfo(tab, slot)");
        return 0;
    }

    int32_t value = static_cast<int32_t>(lua_tonumber(L, 1));
    uint8_t tabByte = value - 1;
    uint32_t tab = static_cast<uint8_t>(value - 1);
    uint32_t slot = static_cast<int32_t>(lua_tonumber(L, 2)) - 1;
    GuildBankItem* info;
    ItemRec* rec;

    if (tab < MAX_GUILDBANK_TABS && slot < CGGuildBankInfo::m_tabSlots[tabByte].m_count && (info = &CGGuildBankInfo::m_tabSlots[tab].m_data[slot])->m_itemID && info && ClntObjMgrGetActivePlayerObj() && (rec = g_itemDB.GetRecord(info->m_itemID))) {
        char texture[260];
        CGItem_C::GetInventoryArtPath(texture, sizeof(texture), rec->m_displayInfoID);
        lua_pushstring(L, texture);
        lua_pushnumber(L, info->m_count);

        if (CGGameUI::VirtualItemIsLocked(info->m_itemID, slot + MAX_GUILDBANK_SLOTS_PER_TAB * tab, 0)) {
            lua_pushnumber(L, 1.0);
        } else {
            lua_pushnil(L);
        }

        return 3;
    }

    lua_pushnil(L);
    lua_pushnumber(L, 0.0);
    lua_pushnil(L);
    return 3;
}

// VERIFY: 2d78d9a3 manual
// OFFSET: 0x005A6200
static int32_t Script_PickupGuildBankItem(lua_State* L) {
    if (!lua_isnumber(L, 1) || !lua_isnumber(L, 2)) {
        luaL_error(L, "Usage: PickupGuildBankItem(tab, slot)");
        return 0;
    }

    if (!ClntObjMgrGetActivePlayerObj()) {
        return 0;
    }

    uint8_t tab = static_cast<int32_t>(lua_tonumber(L, 1)) - 1;
    uint8_t slot = static_cast<int32_t>(lua_tonumber(L, 2)) - 1;

    if (tab >= MAX_GUILDBANK_TABS || slot >= MAX_GUILDBANK_SLOTS_PER_TAB) {
        return 0;
    }

    int32_t virtualId = 0;
    int32_t virtualSlot = 0;
    WOWGUID item;
    WOWGUID container;
    uint32_t containerSlot;
    CGGameUI::GetCursorItem(item, container, containerSlot);

    if (CGGameUI::m_cursorItemType == UICURSOR_GUILDBANK_ITEM) {
        CGGameUI::GetCursorVirtualItem(virtualId, virtualSlot);
    }

    if (item) {
        CGGuildBankInfo::SwapItems(tab, slot, item, container, containerSlot, CGGameUI::m_stackSplit);
        return 0;
    }

    if (virtualId) {
        CGGuildBankInfo::SwapBankItems(tab, slot, virtualId, virtualSlot, CGGameUI::m_stackSplit);
        return 0;
    }

    GuildBankItem* info = CGGuildBankInfo::GetGuildBankItem(tab, slot);

    if (!info) {
        return 0;
    }

    if (Spell_C_IsTargeting()) {
        Spell_C_StopTargeting();
    }

    ItemRec* rec = g_itemDB.GetRecord(info->m_itemID);

    if (rec) {
        uint32_t bankSlot = slot + MAX_GUILDBANK_SLOTS_PER_TAB * tab;

        if (!CGGameUI::VirtualItemIsLocked(info->m_itemID, bankSlot, 0)) {
            CGGameUI::SetCursorVirtualItem(info->m_itemID, rec->m_displayInfoID, bankSlot, UICURSOR_GUILDBANK_ITEM, 0);
            CGGameUI::LockVirtualItem(info->m_itemID, bankSlot, 0);
        }
    }

    return 0;
}

// VERIFY: 1d2c15e0 manual
// OFFSET: 0x005A63F0
static int32_t Script_AutoStoreGuildBankItem(lua_State* L) {
    if (!lua_isnumber(L, 1) || !lua_isnumber(L, 2)) {
        luaL_error(L, "Usage: AutoStoreGuildBankItem(tab, slot)");
        return 0;
    }

    CGPlayer_C* player = ClntObjMgrGetActivePlayerObj();

    if (!player) {
        return 0;
    }

    WOWGUID banker = CGGuildBankInfo::m_banker;

    if (!banker) {
        return 0;
    }

    uint8_t tab = static_cast<int32_t>(lua_tonumber(L, 1)) - 1;
    int32_t value = static_cast<int32_t>(lua_tonumber(L, 2));
    uint8_t slot = value - 1;

    if (tab >= MAX_GUILDBANK_TABS || static_cast<uint8_t>(value - 1) >= MAX_GUILDBANK_SLOTS_PER_TAB) {
        return 0;
    }

    CGGameUI::ClearCursor(1, 1);
    GuildBankItem* info = CGGuildBankInfo::GetGuildBankItem(tab, slot);

    if (!info) {
        return 0;
    }

    if (Spell_C_IsTargeting()) {
        Spell_C_StopTargeting();
    }

    if (!CGGuildInfo::GetNumGuildBankTabItemWithdrawalsByRankID(tab, player->m_player->playerGuildrank)) {
        CGGameUI::DisplayError(ERR_GUILD_PERMISSIONS);
        return 0;
    }

    CGGameUI::m_autoStoreItem = WOWGUID();
    CGGameUI::m_autoStoreItemID = info->m_itemID;
    CDataStore msg;
    msg.Put(static_cast<uint32_t>(CMSG_GUILD_BANK_SWAP_ITEMS));
    msg.Put(banker.m_guid);
    msg.Put(static_cast<uint8_t>(0));
    msg.Put(tab);
    msg.Put(slot);
    msg.Put(static_cast<uint32_t>(info->m_itemID));
    msg.Put(static_cast<uint8_t>(1));
    msg.Put(static_cast<uint32_t>(info->m_count));
    msg.Put(static_cast<uint8_t>(1));
    msg.Put(static_cast<uint32_t>(0));
    msg.Finalize();
    ClientServices::Send2(&msg);
    FrameScript_SignalEvent(SCRIPT_EVENT_GUILDBANKBAGSLOTS_CHANGED, nullptr);
    return 0;
}

// VERIFY: f0f42da3 manual
// OFFSET: 0x005A6600
static int32_t Script_SplitGuildBankItem(lua_State* L) {
    if (!lua_isnumber(L, 1) || !lua_isnumber(L, 2) || !lua_isnumber(L, 3)) {
        luaL_error(L, "Usage: SplitGuildBankItem(tab, slot, amount)");
        return 0;
    }

    CGPlayer_C* player = ClntObjMgrGetActivePlayerObj();

    if (!player || (!CGGameUI::m_hasControl && !(player->GetUnitFlags() & UNIT_FLAGS::UNIT_FLAG_ON_TAXI))) {
        return 0;
    }

    uint8_t tab = static_cast<int32_t>(lua_tonumber(L, 1)) - 1;
    uint8_t slot = static_cast<int32_t>(lua_tonumber(L, 2)) - 1;

    if (tab >= MAX_GUILDBANK_TABS || slot >= MAX_GUILDBANK_SLOTS_PER_TAB) {
        return 0;
    }

    int32_t virtualId = 0;
    int32_t virtualSlot = 0;
    uint32_t bankSlot = slot + MAX_GUILDBANK_SLOTS_PER_TAB * tab;

    if (CGGameUI::m_cursorItemType == UICURSOR_GUILDBANK_ITEM) {
        CGGameUI::GetCursorVirtualItem(virtualId, virtualSlot);
    }

    GuildBankItem* info = CGGuildBankInfo::GetGuildBankItem(tab, slot);

    if (!info || info->m_locked) {
        return 0;
    }

    WOWGUID none = WOWGUID();
    ItemStats_C* stats = g_itemDBCache.GetRecord(info->m_itemID, none, nullptr, nullptr, false);

    if (!stats) {
        return 0;
    }

    int32_t amount = static_cast<int32_t>(lua_tonumber(L, 3));

    if (amount < 1 || amount > stats->m_stackable) {
        return 0;
    }

    CGGameUI::ClearCursor(1, 1);
    Spell_C_StopTargeting();

    if (amount == stats->m_stackable) {
        CGGameUI::SetCursorVirtualItem(info->m_itemID, stats->m_displayId, bankSlot, UICURSOR_GUILDBANK_ITEM, 0);
        CGGameUI::LockVirtualItem(info->m_itemID, bankSlot, 0);
    }

    CGGameUI::SetCursorVirtualItem(info->m_itemID, stats->m_displayId, bankSlot, UICURSOR_GUILDBANK_ITEM, amount);
    CGGameUI::LockVirtualItem(info->m_itemID, bankSlot, 0);
    return 0;
}

// VERIFY: 227f7152 manual
// OFFSET: 0x005A67F0
static int32_t Script_GetGuildBankTabInfo(lua_State* L) {
    CGPlayer_C* player = ClntObjMgrGetActivePlayerObj();

    if (!player) {
        return 0;
    }

    if (!lua_isnumber(L, 1)) {
        luaL_error(L, "Usage: GetGuildBankTabInfo(tab)");
        return 0;
    }

    int32_t value = static_cast<int32_t>(lua_tonumber(L, 1));
    uint8_t tab = value - 1;

    if (static_cast<uint8_t>(value - 1) >= MAX_GUILDBANK_TABS || tab >= CGGuildBankInfo::m_numTabs) {
        lua_pushnil(L);
        lua_pushnil(L);
        lua_pushnil(L);
        lua_pushnil(L);
        lua_pushnumber(L, 0.0);
        lua_pushnumber(L, 0.0);
        return 6;
    }

    GuildBankTabInfo* info = &CGGuildBankInfo::m_guildBankTabInfo[tab];

    if (info->m_name[0]) {
        lua_pushstring(L, info->m_name);
    } else {
        char name[64];
        SStrPrintf(name, sizeof(name), FrameScript_GetText("GUILDBANK_TAB_NUMBER", -1, GENDER_NOT_APPLICABLE), tab + 1);
        lua_pushstring(L, name);
    }

    char* icon = info->m_icon;

    if (!SStrLen(icon)) {
        SStrCopy(icon, "INV_Misc_QuestionMark", STORM_MAX_STR);
    }

    const char* path = ClientDBStringLookup(SLOOKUP_INVENTORYICONPATH);
    char texture[260];
    SStrPrintf(texture, sizeof(texture), "%s%s%s", path, *path ? "\\" : "", icon);
    lua_pushstring(L, texture);
    uint32_t rank = player->m_player->playerGuildrank;
    uint8_t rights = CGGuildInfo::GetGuildBankTabPermissionsByRankID(tab, rank);

    if (rights & GUILDBANK_TAB_RIGHT_VIEW) {
        lua_pushnumber(L, 1.0);
    } else {
        lua_pushnil(L);
    }

    if (rights & GUILDBANK_TAB_RIGHT_DEPOSIT) {
        lua_pushnumber(L, 1.0);
    } else {
        lua_pushnil(L);
    }

    lua_pushnumber(L, CGGuildInfo::GetNumGuildBankTabItemWithdrawalsByRankID(tab, rank));
    lua_pushnumber(L, CGGuildBankInfo::m_withdrawMoneyRemaining);
    return 6;
}

// VERIFY: 2abc9d81 auto
// OFFSET: 0x005A6A00
static int32_t Script_SetGuildBankTabInfo(lua_State* L) {
    if (!ClntObjMgrGetActivePlayerObj()) {
        return 0;
    }

    if (!lua_isnumber(L, 1) || !lua_isstring(L, 2) || !lua_isnumber(L, 3)) {
        luaL_error(L, "Usage: SetGuildBankTabInfo(tab, name, iconIndex)");
        return 0;
    }

    uint8_t tab = static_cast<int32_t>(lua_tonumber(L, 1)) - 1;
    const char* name = lua_tolstring(L, 2, nullptr);
    double index = lua_tonumber(L, 3);

    if (!s_macroItemIcons.m_count) {
        CGUIMacros::LoadIcons();
    }

    if (static_cast<uint32_t>(index - 1.0) < s_macroItemIcons.m_count) {
        const char* icon = GetMacroItemIcon(static_cast<uint32_t>(index - 1.0));

        if (icon) {
            CGGuildBankInfo::SetTabInfo(tab, name, icon);
        }
    }

    return 0;
}

// VERIFY: 6e29aa6c manual
// OFFSET: 0x005A6BA0
static int32_t Script_GetGuildTabardFileNames(lua_State* L) {
    CGPlayer_C* player = ClntObjMgrGetActivePlayerObj();

    if (!player) {
        return 0;
    }

    int32_t emblemStyle;
    int32_t emblemColor;
    int32_t borderStyle;
    int32_t borderColor;
    int32_t background;
    GuildGetGuildTabard(player->m_obj->m_guid, player->m_player->playerGuildid, nullptr, nullptr, emblemStyle, emblemColor, borderStyle, borderColor, background);

    if (emblemStyle == -1 || borderStyle == -1 || background == -1) {
        lua_pushnil(L);
        lua_pushnil(L);
        lua_pushnil(L);
        lua_pushnil(L);
        lua_pushnil(L);
        lua_pushnil(L);
        return 6;
    }

    char file[260];
    CCharacterComponent::GetTabardBackgroundFileName(SECTION_TORSO_UPPER, background, file, sizeof(file));
    lua_pushstring(L, file);
    CCharacterComponent::GetTabardBackgroundFileName(SECTION_TORSO_LOWER, background, file, sizeof(file));
    lua_pushstring(L, file);
    CCharacterComponent::GetTabardEmblemFileName(SECTION_TORSO_UPPER, emblemStyle, emblemColor, file, sizeof(file));
    lua_pushstring(L, file);
    CCharacterComponent::GetTabardEmblemFileName(SECTION_TORSO_LOWER, emblemStyle, emblemColor, file, sizeof(file));
    lua_pushstring(L, file);
    CCharacterComponent::GetTabardBorderFileName(SECTION_TORSO_UPPER, borderStyle, borderColor, file, sizeof(file));
    lua_pushstring(L, file);
    CCharacterComponent::GetTabardBorderFileName(SECTION_TORSO_LOWER, borderStyle, borderColor, file, sizeof(file));
    lua_pushstring(L, file);
    return 6;
}

// VERIFY: 9a345d1e auto
// OFFSET: 0x005A6D50
static int32_t Script_QueryGuildBankLog(lua_State* L) {
    if (!lua_isnumber(L, 1)) {
        luaL_error(L, "Usage: QueryGuildBankLog(tab)");
        return 0;
    }

    CGGuildBankInfo::QueryGuildBankLog(static_cast<int32_t>(lua_tonumber(L, 1)) - 1);
    return 0;
}

// VERIFY: 4c64bf1d manual
// OFFSET: 0x005A6DC0
static int32_t Script_GetGuildBankTransaction(lua_State* L) {
    if (!lua_isnumber(L, 1) || !lua_isnumber(L, 2)) {
        luaL_error(L, "Usage: GetGuildBankTransaction(tab, index)");
        return 0;
    }

    uint8_t tab = static_cast<int32_t>(lua_tonumber(L, 1)) - 1;
    uint8_t index = static_cast<int32_t>(lua_tonumber(L, 2)) - 1;
    GuildBankLogEntry* entry = tab >= MAX_GUILDBANK_TABS + 1 || index >= MAX_GUILDBANK_LOG_ENTRIES ? nullptr : &CGGuildBankInfo::m_guildBankLog[tab][index];

    if (!ClntObjMgrGetActivePlayerObj()) {
        return 0;
    }

    char type[16];

    switch (entry->m_type) {
        case GUILD_BANK_LOG_TYPE::GUILD_BANK_LOG_DEPOSIT_ITEM:
            SStrCopy(type, "deposit", STORM_MAX_STR);
            break;
        case GUILD_BANK_LOG_TYPE::GUILD_BANK_LOG_WITHDRAW_ITEM:
            SStrCopy(type, "withdraw", STORM_MAX_STR);
            break;
        case GUILD_BANK_LOG_TYPE::GUILD_BANK_LOG_MOVE_ITEM:
        case GUILD_BANK_LOG_TYPE::GUILD_BANK_LOG_MOVE_ITEM_FROM_TAB:
            SStrCopy(type, "move", STORM_MAX_STR);
            break;
        default:
            SStrCopy(type, "unknown", STORM_MAX_STR);
            break;
    }

    WOWGUID none = WOWGUID();
    NameCache* name = g_nameDBCache.GetRecord(entry->m_guid.m_guid, none, nullptr, nullptr, false);
    WOWGUID itemGuid = WOWGUID();
    ItemStats_C* stats = g_itemDBCache.GetRecord(entry->m_itemID, itemGuid, nullptr, nullptr, false);
    lua_pushstring(L, type);

    if (name) {
        lua_pushstring(L, name->m_name);
    } else {
        lua_pushnil(L);
    }

    if (stats) {
        lua_pushstring(L, CGTooltip::GetItemHyperlinkString(entry->m_itemID, stats->m_quality, 0, 0, 0));
    } else {
        lua_pushstring(L, "");
    }

    lua_pushnumber(L, entry->m_count);

    if (entry->m_type == GUILD_BANK_LOG_TYPE::GUILD_BANK_LOG_MOVE_ITEM) {
        lua_pushnumber(L, tab + 1);
        lua_pushnumber(L, entry->m_otherTab + 1);
    } else if (entry->m_type == GUILD_BANK_LOG_TYPE::GUILD_BANK_LOG_MOVE_ITEM_FROM_TAB) {
        lua_pushnumber(L, entry->m_otherTab + 1);
        lua_pushnumber(L, tab + 1);
    } else {
        lua_pushnil(L);
        lua_pushnil(L);
    }

    int32_t age = static_cast<int32_t>(static_cast<uint32_t>(::time(nullptr)) - entry->m_time);
    int32_t years = age / TIME_SECONDS_PER_HOUR / 8760;
    int32_t hours = age / TIME_SECONDS_PER_HOUR % 8760;
    int32_t months = hours / 720;
    hours %= 720;
    int32_t days = hours / 24;
    lua_pushnumber(L, years);
    lua_pushnumber(L, months);
    lua_pushnumber(L, days);
    lua_pushnumber(L, hours % 24);
    return 10;
}

// VERIFY: 5b511218 auto
// OFFSET: 0x005A7110
static int32_t Script_QueryGuildBankText(lua_State* L) {
    if (!lua_isnumber(L, 1)) {
        luaL_error(L, "Usage: QueryGuildBankLog(tab)");
        return 0;
    }

    CGGuildBankInfo::QueryGuildBankText(static_cast<int32_t>(lua_tonumber(L, 1)) - 1);
    return 0;
}

// VERIFY: 96d4bc1a auto
// OFFSET: 0x005A7180
static int32_t Script_SetGuildBankText(lua_State* L) {
    if (!lua_isnumber(L, 1) || !lua_isstring(L, 2)) {
        luaL_error(L, "Usage: SetGuildBankText(tab, text)");
        return 0;
    }

    uint8_t tab = static_cast<int32_t>(lua_tonumber(L, 1)) - 1;
    const char* text = lua_tolstring(L, 2, nullptr);
    char scrubbed[8194];
    scrubbed[0] = '\0';

    if (text && *text) {
        ScrubString(text, scrubbed, 2048, 8192, SCRUB_FLAG_NONE);
    }

    CGGuildBankInfo::SetGuildBankText(tab, scrubbed);
    return 0;
}

// STATIC: 0x00ACF8D0
static FrameScript_Method s_ScriptFunctions[] = {
    { "QueryGuildBankTab", &Script_QueryGuildBankTab },
    { "SetCurrentGuildBankTab", &Script_SetCurrentGuildBankTab },
    { "GetCurrentGuildBankTab", &Script_GetCurrentGuildBankTab },
    { "GetGuildBankItemInfo", &Script_GetGuildBankItemInfo },
    { "SetGuildBankTabInfo", &Script_SetGuildBankTabInfo },
    { "GetGuildBankItemLink", &Script_GetGuildBankItemLink },
    { "PickupGuildBankItem", &Script_PickupGuildBankItem },
    { "AutoStoreGuildBankItem", &Script_AutoStoreGuildBankItem },
    { "SplitGuildBankItem", &Script_SplitGuildBankItem },
    { "GetNumGuildBankTabs", &Script_GetNumGuildBankTabs },
    { "GetGuildBankTabInfo", &Script_GetGuildBankTabInfo },
    { "GetGuildBankTabCost", &Script_GetGuildBankTabCost },
    { "BuyGuildBankTab", &Script_BuyGuildBankTab },
    { "DepositGuildBankMoney", &Script_DepositGuildBankMoney },
    { "WithdrawGuildBankMoney", &Script_WithdrawGuildBankMoney },
    { "CanWithdrawGuildBankMoney", &Script_CanWithdrawGuildBankMoney },
    { "PickupGuildBankMoney", &Script_PickupGuildBankMoney },
    { "GetGuildBankMoney", &Script_GetGuildBankMoney },
    { "GetGuildBankWithdrawMoney", &Script_GetGuildBankWithdrawMoney },
    { "CloseGuildBankFrame", &Script_CloseGuildBankFrame },
    { "GetGuildTabardFileNames", &Script_GetGuildTabardFileNames },
    { "QueryGuildBankLog", &Script_QueryGuildBankLog },
    { "GetNumGuildBankTransactions", &Script_GetNumGuildBankTransactions },
    { "GetGuildBankTransaction", &Script_GetGuildBankTransaction },
    { "GetNumGuildBankMoneyTransactions", &Script_GetNumGuildBankMoneyTransactions },
    { "GetGuildBankMoneyTransaction", &Script_GetGuildBankMoneyTransaction },
    { "QueryGuildBankText", &Script_QueryGuildBankText },
    { "GetGuildBankText", &Script_GetGuildBankText },
    { "SetGuildBankText", &Script_SetGuildBankText },
};

// VERIFY: 91a3bc69 auto
// OFFSET: 0x005A46A0
void GuildBankRegisterScriptFunctions() {
    for (uint32_t i = 0; i < sizeof(s_ScriptFunctions) / sizeof(s_ScriptFunctions[0]); i++) {
        FrameScript_RegisterFunction(s_ScriptFunctions[i].name, s_ScriptFunctions[i].method);
    }
}

// VERIFY: 4bbe0f1b auto
// OFFSET: 0x005A46D0
void GuildBankUnregisterScriptFunctions() {
    for (uint32_t i = 0; i < sizeof(s_ScriptFunctions) / sizeof(s_ScriptFunctions[0]); i++) {
        FrameScript_UnregisterFunction(s_ScriptFunctions[i].name);
    }
}
