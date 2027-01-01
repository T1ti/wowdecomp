#include "TradeFrame.h"
#include <cstring>
#include "Engine/Source/FrameScript/FrameScript.h"
#include "WoW/Source/Ui/Types.h"
#include "WoW/Source/Object/ObjectClient/Trade_C.h"
#include "Engine/Source/Base/CDataStore.h"
#include "WoW/Source/Net/Types.h"
#include "WoW/Source/WowSvcs/WowSvcsClient/ClientServices.h"
#include "WoW/Source/Object/ObjectClient/Item_C.h"
#include "WoW/Source/ObjectMgrClient/ObjectMgrClient.h"
#include "WoW/Source/Console/ConsoleVar.h"
#include "WoW/Source/DB/DBClient/DBCacheInstances.h"
#include "WoW/Source/DB/DBClient/DBClient.h"
#include "WoW/Source/DB/Rec/ItemLimitCategoryRec.h"
#include "WoW/Source/Object/ItemStats.h"
#include "WoW/Source/Object/ObjectClient/Bag_C.h"
#include "WoW/Source/Object/ObjectClient/Player_C.h"
#include "WoW/Source/SoundInterface/SoundInterface2.h"
#include "WoW/Source/Ui/AuctionHouse.h"
#include "WoW/Source/Ui/GameUI.h"
#include "WoW/Source/WowSvcs/WowSvcsClient/FriendList.h"
#include <cstdint>
#include "Engine/Source/FrameScript/FrameScript_Object.h"
#include "Engine/Source/lua-5.1/src/lua.h"
#include "Engine/Source/lua-5.1/src/lauxlib.h"
#include "Engine/Source/Storm/H/storm.h"
#include "WoW/Source/DB/Rec/SpellRec.h"
#include "WoW/Source/Object/Item.h"
#include "WoW/Source/UIUtil/Tooltip.h"

// STATIC: 0x00BFA680
WOWGUID CGTradeInfo::m_enchantingItem;

// STATIC: 0x00BFA658
WOWGUID CGTradeInfo::m_tradingPlayer;

// STATIC: 0x00BFA400
int32_t CGTradeInfo::m_targetDurability[NUM_TRADE_SLOTS];

// STATIC: 0x00BFA41C
int32_t CGTradeInfo::m_targetMaxDurability[NUM_TRADE_SLOTS];

// STATIC: 0x00BFA438
int32_t CGTradeInfo::m_targetLockID[NUM_TRADE_SLOTS];

// STATIC: 0x00BFA454
int32_t CGTradeInfo::m_targetRandomPropertyID[NUM_TRADE_SLOTS];

// STATIC: 0x00BFA470
int32_t CGTradeInfo::m_targetSuffixFactor[NUM_TRADE_SLOTS];

// STATIC: 0x00BFA48C
int32_t CGTradeInfo::m_targetSpellCharges[NUM_TRADE_SLOTS];

// STATIC: 0x00BFA4A8
WOWGUID CGTradeInfo::m_targetGiftCreator[NUM_TRADE_SLOTS];

// STATIC: 0x00BFA4E0
int32_t CGTradeInfo::m_targetWrapped[NUM_TRADE_SLOTS];

// STATIC: 0x00BFA4FC
int32_t CGTradeInfo::m_targetEnchant[NUM_TRADE_SLOTS];

// STATIC: 0x00BFA518
WOWGUID CGTradeInfo::m_targetCreator[NUM_TRADE_SLOTS];

// STATIC: 0x00BFA550
int32_t CGTradeInfo::m_targetSocketEnchants[NUM_TRADE_SLOTS][3];

// STATIC: 0x00BFA5A4
int32_t CGTradeInfo::m_targetCount[NUM_TRADE_SLOTS];

// STATIC: 0x00BFA5C0
int32_t CGTradeInfo::m_targetItemID[NUM_TRADE_SLOTS];

// STATIC: 0x00BFA5DC
uint8_t CGTradeInfo::m_playerItemContainerSlot[NUM_TRADE_SLOTS];

// STATIC: 0x00BFA5E8
WOWGUID CGTradeInfo::m_playerItemContainer[NUM_TRADE_SLOTS];

// STATIC: 0x00BFA620
WOWGUID CGTradeInfo::m_playerItems[NUM_TRADE_SLOTS];

// STATIC: 0x00BFA660
int32_t CGTradeInfo::m_playerAccepted;

// STATIC: 0x00BFA664
int32_t CGTradeInfo::m_targetAccepted;

// STATIC: 0x00BFA668
int32_t CGTradeInfo::m_lastPlayerEnchantSpell;

// STATIC: 0x00BFA66C
int32_t CGTradeInfo::m_lastTargetEnchantSpell;

// STATIC: 0x00BFA670
int32_t CGTradeInfo::m_lastPlayerMoney;

// STATIC: 0x00BFA674
int32_t CGTradeInfo::m_lastTargetMoney;

// STATIC: 0x00BFA678
int32_t CGTradeInfo::m_supressMoneyEvent;

// STATIC: 0x00CA0B68
PlayerTradeState CGTradeInfo::m_playerTrade;

// VERIFY: 2df8b30b manual
// OFFSET: 0x0050F470
int32_t CGTradeInfo::GetTargetEnchant(uint32_t slot) {
    if (slot > TRADE_SLOT_NONTRADED) {
        return 0;
    }

    return CGTradeInfo::m_targetEnchant[slot];
}

// VERIFY: 185ffecc auto
// OFFSET: 0x00586010
void CGTradeInfo::GetPlayerItem(uint32_t slot, WOWGUID& item, WOWGUID& container, uint8_t& containerSlot) {
    item = slot > TRADE_SLOT_NONTRADED ? WOWGUID() : CGTradeInfo::m_playerItems[slot];

    if (!item) {
        container = WOWGUID();
        containerSlot = 0;
    } else {
        container = CGTradeInfo::m_playerItemContainer[slot];
        containerSlot = CGTradeInfo::m_playerItemContainerSlot[slot];
    }
}

// VERIFY: efb17c1b auto
// OFFSET: 0x00586080
void TradeItemStatsCallback(int32_t id, const WOWGUID& guid, void* param, bool success) {
    if (success) {
        FrameScript_SignalEvent(SCRIPT_EVENT_TRADE_UPDATE, nullptr);
    }
}

// VERIFY: 81ca5d00 auto
// OFFSET: 0x005860A0
void CGTradeInfo::EnterWorld() {
    CGTradeInfo::m_tradingPlayer = WOWGUID();
    CGTradeInfo::m_playerAccepted = 0;
    CGTradeInfo::m_targetAccepted = 0;
    CGTradeInfo::m_lastPlayerEnchantSpell = 0;
    CGTradeInfo::m_lastTargetEnchantSpell = 0;
    CGTradeInfo::m_lastPlayerMoney = 0;
    CGTradeInfo::m_lastTargetMoney = 0;

    for (uint32_t i = 0; i < NUM_TRADE_SLOTS; i++) {
        CGTradeInfo::m_targetDurability[i] = 0;
        CGTradeInfo::m_targetMaxDurability[i] = 0;
        CGTradeInfo::m_targetRandomPropertyID[i] = 0;
        CGTradeInfo::m_targetSuffixFactor[i] = 0;
        CGTradeInfo::m_targetSpellCharges[i] = 0;
        CGTradeInfo::m_targetLockID[i] = 0;
        CGTradeInfo::m_targetWrapped[i] = 0;
        CGTradeInfo::m_targetGiftCreator[i] = WOWGUID();
        CGTradeInfo::m_targetCreator[i] = WOWGUID();
    }

    memset(CGTradeInfo::m_targetSocketEnchants, 0, sizeof(CGTradeInfo::m_targetSocketEnchants));

    for (uint32_t i = 0; i < NUM_TRADE_SLOTS; i++) {
        CGTradeInfo::m_targetEnchant[i] = 0;
        CGTradeInfo::m_targetCount[i] = 0;
        CGTradeInfo::m_targetItemID[i] = 0;
        CGTradeInfo::m_playerItemContainerSlot[i] = 0;
        CGTradeInfo::m_playerItemContainer[i] = WOWGUID();
        CGTradeInfo::m_playerItems[i] = WOWGUID();
    }
}

// VERIFY: 67fa8d09 auto
// OFFSET: 0x005863C0
void CGTradeInfo::UpdatePlayerItem(WOWGUID guid) {
    if (!guid) {
        return;
    }

    for (int32_t i = 0; i < NUM_TRADE_SLOTS; i++) {
        if (CGTradeInfo::m_playerItems[i] == guid) {
            FrameScript_SignalEvent(SCRIPT_EVENT_TRADE_PLAYER_ITEM_CHANGED, "%d", i + 1);
            return;
        }
    }
}

// VERIFY: f90faa11 manual
// OFFSET: 0x005869A0
int32_t CGTradeInfo::SetPlayerItem(uint32_t slot, WOWGUID item, WOWGUID container, uint8_t containerSlot) {
    if (slot > TRADE_SLOT_NONTRADED) {
        return 0;
    }

    if (item) {
        if (!Trade_C_AddItem(item, container, containerSlot, static_cast<uint8_t>(slot))) {
            return 0;
        }

        if (slot == TRADE_SLOT_NONTRADED) {
            CGItem_C* object = static_cast<CGItem_C*>(ClntObjMgrObjectPtr(item, TYPE_ITEM, __FILE__, __LINE__));
            bool bound = object && object->IsBound() && !object->IsBoundForTrade();
            FrameScript_SignalEvent(SCRIPT_EVENT_TRADE_POTENTIAL_BIND_ENCHANT, "%b", bound);
        }
    } else {
        Trade_C_RemoveItem(static_cast<uint8_t>(slot));

        if (slot == TRADE_SLOT_NONTRADED) {
            FrameScript_SignalEvent(SCRIPT_EVENT_TRADE_POTENTIAL_BIND_ENCHANT, "%b", 0);
        }
    }

    CGTradeInfo::m_playerItems[slot] = item;
    CGTradeInfo::m_playerItemContainer[slot] = container;
    CGTradeInfo::m_playerItemContainerSlot[slot] = containerSlot;
    FrameScript_SignalEvent(SCRIPT_EVENT_TRADE_PLAYER_ITEM_CHANGED, "%d", slot + 1);
    return 1;
}

// VERIFY: 9d5cff16 auto
// OFFSET: 0x00703CB0
uint32_t CGTradeInfo::GetPlayerTradeMoney() {
    return CGTradeInfo::m_playerTrade.m_money[0];
}

// VERIFY: 37c94e9a auto
// OFFSET: 0x00703CC0
uint32_t CGTradeInfo::GetTargetTradeMoney() {
    return CGTradeInfo::m_playerTrade.m_money[1];
}

// VERIFY: b09af206 manual
// OFFSET: 0x005864D0
bool CGTradeInfo::IsItemBeingTraded(WOWGUID item) {
    if (!CGTradeInfo::m_tradingPlayer) {
        return false;
    }

    for (uint32_t i = 0; i < NUM_TRADE_SLOTS; i++) {
        if (CGTradeInfo::m_playerItems[i] == item) {
            return true;
        }
    }

    return false;
}

// VERIFY: 369a38df auto
// OFFSET: 0x00586390
static void SetTargetAccepted(int32_t accepted) {
    if (CGTradeInfo::m_targetAccepted != accepted) {
        CGTradeInfo::m_targetAccepted = accepted;
        FrameScript_SignalEvent(SCRIPT_EVENT_TRADE_ACCEPT_UPDATE, "%d%d", CGTradeInfo::m_playerAccepted, accepted);
    }
}

// VERIFY: e8e301ad auto
// OFFSET: 0x00586410
void CGTradeInfo::DenyPlayerItem(int32_t index) {
    if (index == 255) {
        CGTradeInfo::m_lastPlayerMoney = 0;
        FrameScript_SignalEvent(SCRIPT_EVENT_PLAYER_TRADE_MONEY, nullptr);
        FrameScript_SignalEvent(SCRIPT_EVENT_PLAYER_MONEY, nullptr);
        return;
    }

    STORM_ASSERT(index >= 0);
    STORM_ASSERT(index < NUM_TRADE_SLOTS); // 12213: "index < MAX_TRADE_ITEMS"

    CGGameUI::UnlockItem(CGTradeInfo::m_playerItems[index]);
    CGTradeInfo::m_playerItems[index] = WOWGUID();
    CGTradeInfo::m_playerItemContainer[index] = WOWGUID();
    CGTradeInfo::m_playerItemContainerSlot[index] = 0;
    FrameScript_SignalEvent(SCRIPT_EVENT_TRADE_PLAYER_ITEM_CHANGED, "%d", index + 1);
}

// VERIFY: aaae39b8 manual
// OFFSET: 0x005864A0
void CGTradeInfo::UnlockTradeItems() {
    for (uint32_t i = 0; i < NUM_TRADE_SLOTS; i++) {
        if (CGTradeInfo::m_playerItems[i]) {
            CGGameUI::UnlockItem(CGTradeInfo::m_playerItems[i]);
        }
    }
}

// VERIFY: 001d35c0 auto
// OFFSET: 0x00586520
int32_t CGTradeInfo::GetGameError(int32_t error, int32_t target) {
    switch (error) {
        case BAG_FULL:
            return target ? ERR_TRADE_BAG_FULL : ERR_TRADE_TARGET_BAG_FULL;

        case BAG_ITEM_MAX_COUNT:
            return target ? ERR_TRADE_TARGET_MAX_COUNT_EXCEEDED : ERR_TRADE_MAX_COUNT_EXCEEDED;

        case BAG_SPELL_FAILED_REAGENTS_GENERIC:
            return target ? ERR_MAX_VALUE : ERR_SPELL_FAILED_REAGENTS_GENERIC;

        case BAG_ITEM_MAX_LIMIT_CATEGORY_COUNT_EXCEEDED_IS:
            return target ? ERR_TRADE_TARGET_MAX_LIMIT_CATEGORY_COUNT_EXCEEDED_IS : ERR_ITEM_MAX_LIMIT_CATEGORY_COUNT_EXCEEDED_IS;

        default:
            return GetDisplayErrorByInventoryError(error);
    }
}

// VERIFY: fa685c0b auto
// OFFSET: 0x00586930
void CGTradeInfo::PlayerAccept() {
    if (CGGameUI::CanPerformAction(UI_ACTION::UI_ACTION_TRADE_ACCEPT) && CGTradeInfo::m_playerAccepted) {
        CGTradeInfo::m_playerAccepted = 0;
        FrameScript_SignalEvent(SCRIPT_EVENT_TRADE_ACCEPT_UPDATE, "%d%d", 0, CGTradeInfo::m_targetAccepted);
        Trade_C_UnacceptTrade();
    }

    if (CGTradeInfo::m_targetAccepted) {
        CGTradeInfo::m_targetAccepted = 0;
        FrameScript_SignalEvent(SCRIPT_EVENT_TRADE_ACCEPT_UPDATE, "%d%d", CGTradeInfo::m_playerAccepted, 0);
    }
}

// VERIFY: 5320b972 manual
// OFFSET: 0x00586AA0
void CGTradeInfo::RemovePlayerItem(WOWGUID item) {
    if (!item) {
        return;
    }

    for (uint32_t i = 0; i < NUM_TRADE_SLOTS; i++) {
        if (CGTradeInfo::m_playerItems[i] == item) {
            CGTradeInfo::SetPlayerItem(i, WOWGUID(), WOWGUID(), 0);
            return;
        }
    }
}

// VERIFY: 617d1e5d auto
// OFFSET: 0x00586B50
void CGTradeInfo::AddCursorItem(int32_t bound) {
    WOWGUID item;
    WOWGUID container;
    uint32_t slot;
    CGGameUI::GetCursorItem(item, container, slot);

    if (!item) {
        return;
    }

    int32_t index = -1;

    if (bound) {
        if (CGTradeInfo::m_playerItems[TRADE_SLOT_NONTRADED]) {
            return;
        }

        index = TRADE_SLOT_NONTRADED;
    } else {
        for (int32_t i = 0; i < NUM_TRADED_ITEM_SLOTS; i++) {
            if (CGTradeInfo::m_playerItems[i] == item) {
                return;
            }

            if (index == -1 && !CGTradeInfo::m_playerItems[i]) {
                index = i;
            }
        }

        if (index == -1) {
            return;
        }
    }

    if (CGTradeInfo::SetPlayerItem(index, item, container, static_cast<uint8_t>(slot))) {
        CGGameUI::ClearCursor(0, 1);
    }
}

// VERIFY: 65a17914 auto
// OFFSET: 0x00586C00
void CGTradeInfo::SetEnchantingItem(CGItem_C* item) {
    if (CGTradeInfo::m_enchantingItem) {
        CGGameUI::UnlockItem(CGTradeInfo::m_enchantingItem);
        CGTradeInfo::m_enchantingItem = WOWGUID();
    }

    if (item) {
        STORM_ASSERT(m_tradingPlayer);

        WOWGUID none = WOWGUID();
        item->UseItem(&none, 0);
        CGGameUI::LockItem(item->m_obj->m_guid);
        CGTradeInfo::m_enchantingItem = item->m_obj->m_guid;
    }
}

// VERIFY: b172eb13 manual
// OFFSET: 0x00586DC0
void CGTradeInfo::OnTradeUpdated(const TRADE_ITEM* items) {
    CGTradeInfo::PlayerAccept();

    for (int32_t i = 0; i < NUM_TRADE_SLOTS; i++) {
        const TRADE_ITEM& item = items[i];
        int32_t socketsChanged = 0;

        for (uint32_t j = 0; j < MAX_NUM_SOCKETS; j++) {
            if (CGTradeInfo::m_targetSocketEnchants[i][j] != item.m_socketEnchants[j]) {
                socketsChanged = 1;
                break;
            }
        }

        if (CGTradeInfo::m_targetItemID[i] == item.m_itemID && CGTradeInfo::m_targetCount[i] == item.m_count && CGTradeInfo::m_targetEnchant[i] == item.m_enchant && !socketsChanged && CGTradeInfo::m_targetCreator[i] == item.m_creator && CGTradeInfo::m_targetWrapped[i] == item.m_wrapped && CGTradeInfo::m_targetGiftCreator[i] == item.m_giftCreator && CGTradeInfo::m_targetSpellCharges[i] == item.m_spellCharges && CGTradeInfo::m_targetSuffixFactor[i] == item.m_suffixFactor && CGTradeInfo::m_targetRandomPropertyID[i] == item.m_randomPropertyID && CGTradeInfo::m_targetLockID[i] == item.m_lockID && CGTradeInfo::m_targetMaxDurability[i] == item.m_maxDurability && CGTradeInfo::m_targetDurability[i] == item.m_durability) {
            continue;
        }

        CGTradeInfo::m_targetItemID[i] = item.m_itemID;
        CGTradeInfo::m_targetCount[i] = item.m_count;
        CGTradeInfo::m_targetEnchant[i] = item.m_enchant;
        CGTradeInfo::m_targetSocketEnchants[i][0] = item.m_socketEnchants[0];
        CGTradeInfo::m_targetSocketEnchants[i][1] = item.m_socketEnchants[1];
        CGTradeInfo::m_targetSocketEnchants[i][2] = item.m_socketEnchants[2];
        CGTradeInfo::m_targetCreator[i] = item.m_creator;
        CGTradeInfo::m_targetWrapped[i] = item.m_wrapped;
        CGTradeInfo::m_targetLockID[i] = item.m_lockID;
        CGTradeInfo::m_targetGiftCreator[i] = item.m_giftCreator;
        CGTradeInfo::m_targetSpellCharges[i] = item.m_spellCharges;
        CGTradeInfo::m_targetSuffixFactor[i] = item.m_suffixFactor;
        CGTradeInfo::m_targetRandomPropertyID[i] = item.m_randomPropertyID;
        CGTradeInfo::m_targetMaxDurability[i] = item.m_maxDurability;
        CGTradeInfo::m_targetDurability[i] = item.m_durability;
        FrameScript_SignalEvent(SCRIPT_EVENT_TRADE_TARGET_ITEM_CHANGED, "%d", i + 1);

        if (i == NUM_TRADED_ITEM_SLOTS && CGTradeInfo::m_enchantingItem) {
            CGGameUI::UnlockItem(CGTradeInfo::m_enchantingItem);
            CGTradeInfo::m_enchantingItem = WOWGUID();
        }
    }

    if (CGTradeInfo::m_lastPlayerEnchantSpell != Trade_C_GetEnchantSpell(0)) {
        CGTradeInfo::m_lastPlayerEnchantSpell = Trade_C_GetEnchantSpell(0);
        FrameScript_SignalEvent(SCRIPT_EVENT_TRADE_TARGET_ITEM_CHANGED, "%d", TRADE_SLOT_NONTRADED + 1);
    }

    if (CGTradeInfo::m_lastTargetEnchantSpell != Trade_C_GetEnchantSpell(1)) {
        CGTradeInfo::m_lastTargetEnchantSpell = Trade_C_GetEnchantSpell(1);
        FrameScript_SignalEvent(SCRIPT_EVENT_TRADE_PLAYER_ITEM_CHANGED, "%d", TRADE_SLOT_NONTRADED + 1);
    }

    if (CGTradeInfo::m_lastPlayerMoney != static_cast<int32_t>(CGTradeInfo::GetPlayerTradeMoney())) {
        CGTradeInfo::m_lastPlayerMoney = CGTradeInfo::GetPlayerTradeMoney();
        FrameScript_SignalEvent(SCRIPT_EVENT_PLAYER_TRADE_MONEY, nullptr);
        FrameScript_SignalEvent(SCRIPT_EVENT_PLAYER_MONEY, nullptr);
    }

    if (CGTradeInfo::m_lastTargetMoney != static_cast<int32_t>(CGTradeInfo::GetTargetTradeMoney())) {
        CGTradeInfo::m_lastTargetMoney = CGTradeInfo::GetTargetTradeMoney();
        FrameScript_SignalEvent(SCRIPT_EVENT_TRADE_MONEY_CHANGED, nullptr);
    }
}

// VERIFY: 6820d853 auto
// OFFSET: 0x005870A0
void CGTradeInfo::SetTradePartner(WOWGUID partner, int32_t suppressMoneyEvent) {
    if (!partner) {
        if (CGTradeInfo::m_tradingPlayer) {
            if (CGTradeInfo::m_enchantingItem) {
                CGGameUI::UnlockItem(CGTradeInfo::m_enchantingItem);
                CGTradeInfo::m_enchantingItem = WOWGUID();
            }

            CGTradeInfo::m_supressMoneyEvent = suppressMoneyEvent;
            CGGameUI::ClearInteractTarget(CGTradeInfo::m_tradingPlayer, 0);
            CGTradeInfo::m_tradingPlayer = WOWGUID();
            FrameScript_SignalEvent(SCRIPT_EVENT_TRADE_CLOSED, nullptr);
        }

        Trade_C_CancelTrade();
        return;
    }

    CGGameUI::SetInteractTarget(partner);
    CGTradeInfo::m_tradingPlayer = partner;
    CGTradeInfo::m_playerAccepted = 0;
    CGTradeInfo::m_targetAccepted = 0;
    CGTradeInfo::m_lastPlayerEnchantSpell = 0;
    CGTradeInfo::m_lastTargetEnchantSpell = 0;
    CGTradeInfo::m_lastPlayerMoney = 0;
    CGTradeInfo::m_lastTargetMoney = 0;
    CGTradeInfo::m_supressMoneyEvent = 0;

    for (uint32_t i = 0; i < NUM_TRADE_SLOTS; i++) {
        CGTradeInfo::m_targetEnchant[i] = 0;
        CGTradeInfo::m_targetCount[i] = 0;
        CGTradeInfo::m_targetItemID[i] = 0;
        CGTradeInfo::m_playerItemContainerSlot[i] = 0;
        CGTradeInfo::m_playerItemContainer[i] = WOWGUID();
        CGTradeInfo::m_playerItems[i] = WOWGUID();
    }

    if (Trade_C_UseCursorItem()) {
        if (CGGameUI::m_cursorMoney) {
            if (CGTradeInfo::AddMoney(CGGameUI::m_cursorMoney)) {
                CGGameUI::ClearCursor(1, 0);
                CGTradeInfo::m_lastPlayerMoney = CGTradeInfo::GetPlayerTradeMoney();
                FrameScript_SignalEvent(SCRIPT_EVENT_PLAYER_TRADE_MONEY, nullptr);
                FrameScript_SignalEvent(SCRIPT_EVENT_PLAYER_MONEY, nullptr);
                FrameScript_SignalEvent(SCRIPT_EVENT_TRADE_SHOW, nullptr);
                return;
            }
        } else {
            WOWGUID item;
            WOWGUID container;
            uint32_t slot;
            CGGameUI::GetCursorItem(item, container, slot);

            if (item && container) {
                uint32_t index = 0;
                CGItem_C* object = static_cast<CGItem_C*>(ClntObjMgrObjectPtr(item, TYPE_ITEM, __FILE__, __LINE__));

                if (object && object->IsBound()) {
                    index = TRADE_SLOT_NONTRADED;
                    FrameScript_SignalEvent(SCRIPT_EVENT_TRADE_POTENTIAL_BIND_ENCHANT, "%b", !object->IsBoundForTrade());
                }

                Trade_C_AddItem(item, container, static_cast<uint8_t>(slot), static_cast<uint8_t>(index));
                CGGameUI::ClearCursor(0, 1);
                CGTradeInfo::m_playerItems[index] = item;
                CGTradeInfo::m_playerItemContainer[index] = container;
                CGTradeInfo::m_playerItemContainerSlot[index] = static_cast<uint8_t>(slot);
            }
        }
    }

    FrameScript_SignalEvent(SCRIPT_EVENT_TRADE_SHOW, nullptr);
}

// VERIFY: 15291c4e auto
// OFFSET: 0x005873E0
void CGTradeInfo::HandleTradeMessage(TRADE_STATUS status, int32_t bagResult, int32_t target, int32_t itemId, uint8_t slot) {
    switch (status) {
        case TRADE_STATUS_PLAYER_BUSY:
        case TRADE_STATUS_ALREADY_TRADING:
            if (Trade_C_IsTradeRequested()) {
                CGUnit_C* unit = static_cast<CGUnit_C*>(ClntObjMgrObjectPtr(Trade_C_GetTradeTarget(), TYPE_PLAYER, __FILE__, __LINE__));

                if (unit) {
                    CGGameUI::DisplayError(ERR_PLAYER_BUSY_S, unit->GetUnitName(nullptr, 1));
                }
            }

            break;

        case TRADE_STATUS_PROPOSED:
            if (!Trade_C_IsTradeRequested()) {
                if (FriendList::s_friendList->IsIgnored(Trade_C_GetTradeTarget(), true)) {
                    Trade_C_PlayerIgnored();
                } else {
                    CGUnit_C* unit = static_cast<CGUnit_C*>(ClntObjMgrObjectPtr(Trade_C_GetTradeTarget(), TYPE_PLAYER, __FILE__, __LINE__));

                    if (unit) {
                        if (unit->IsDeadOrGhost() || CGGameUI::m_inCinematic || !CGGameUI::m_hasControl || CGAuctionHouse::m_auctioneer) {
                            Trade_C_PlayerBusy();
                        } else if (CVar::Lookup("BlockTrades")->m_intValue) {
                            Trade_C_PlayerBusy();
                            CGGameUI::DisplayError(ERR_TRADE_BLOCKED_S, unit->GetUnitName(nullptr, 1));
                        } else {
                            Trade_C_BeginTrade();
                        }
                    }
                }
            }

            break;

        case TRADE_STATUS_INITIATED:
            CGTradeInfo::SetTradePartner(Trade_C_GetTradeTarget(), 0);
            break;

        case TRADE_STATUS_CANCELLED:
            FrameScript_SignalEvent(SCRIPT_EVENT_TRADE_REQUEST_CANCEL, nullptr);
            CGTradeInfo::UnlockTradeItems();
            CGTradeInfo::SetTradePartner(WOWGUID(), 0);
            CGGameUI::DisplayError(ERR_TRADE_CANCELLED);
            break;

        case TRADE_STATUS_ACCEPTED:
            SetTargetAccepted(1);
            break;

        case TRADE_STATUS_PLAYER_NOT_FOUND:
            CGGameUI::DisplayError(ERR_GENERIC_NO_TARGET);
            break;

        case TRADE_STATUS_STATE_CHANGED:
            CGTradeInfo::PlayerAccept();
            break;

        case TRADE_STATUS_COMPLETE:
            CGTradeInfo::UnlockTradeItems();
            CGTradeInfo::SetTradePartner(WOWGUID(), 1);
            CGGameUI::DisplayError(ERR_TRADE_COMPLETE);
            break;

        case TRADE_STATUS_UNACCEPTED:
            SetTargetAccepted(0);
            break;

        case TRADE_STATUS_TOO_FAR_AWAY:
            CGGameUI::DisplayError(ERR_TRADE_TOO_FAR);
            break;

        case TRADE_STATUS_WRONG_FACTION:
            CGGameUI::DisplayError(ERR_PLAYER_WRONG_FACTION);
            break;

        case TRADE_STATUS_FAILED:
            CGTradeInfo::UnlockTradeItems();

            if (bagResult == BAG_ITEM_MAX_LIMIT_CATEGORY_COUNT_EXCEEDED_IS && itemId) {
                WOWGUID none = WOWGUID();
                ItemStats_C* stats = g_itemDBCache.GetRecord(itemId, none, nullptr, nullptr, false);

                if (stats) {
                    ItemLimitCategoryRec* category = g_itemLimitCategoryDB.GetRecord(stats->m_itemLimitCategory);

                    if (category) {
                        CGGameUI::DisplayError(static_cast<UIErrors>(CGTradeInfo::GetGameError(BAG_ITEM_MAX_LIMIT_CATEGORY_COUNT_EXCEEDED_IS, target)), category->m_quantity, category->m_name);
                    }
                }
            } else {
                CGGameUI::DisplayError(static_cast<UIErrors>(CGTradeInfo::GetGameError(bagResult, target)));
            }

            CGTradeInfo::SetTradePartner(WOWGUID(), 0);
            break;

        case TRADE_STATUS_PLAYER_IGNORED:
            if (Trade_C_IsTradeRequested()) {
                CGUnit_C* unit = static_cast<CGUnit_C*>(ClntObjMgrObjectPtr(Trade_C_GetTradeTarget(), TYPE_PLAYER, __FILE__, __LINE__));

                if (unit) {
                    CGGameUI::DisplayError(ERR_IGNORING_YOU_S, unit->GetUnitName(nullptr, 1));
                }
            }

            break;

        case TRADE_STATUS_PLAYER_STUNNED:
            CGGameUI::DisplayError(ERR_GENERIC_STUNNED);
            break;

        case TRADE_STATUS_TARGET_STUNNED:
            CGGameUI::DisplayError(ERR_TARGET_STUNNED);
            break;

        case TRADE_STATUS_DEAD:
            CGGameUI::DisplayError(ERR_PLAYER_DEAD);
            break;

        case TRADE_STATUS_TARGET_DEAD:
            CGGameUI::DisplayError(ERR_TRADE_TARGET_DEAD);
            break;

        case TRADE_STATUS_LOGGING_OUT:
            CGGameUI::DisplayError(ERR_LOGGING_OUT);
            break;

        case TRADE_STATUS_TARGET_LOGGING_OUT:
            CGGameUI::DisplayError(ERR_TARGET_LOGGING_OUT);
            break;

        case TRADE_STATUS_RESTRICTED_ACCOUNT:
            CGGameUI::DisplayError(ERR_RESTRICTED_ACCOUNT);
            break;

        case TRADE_STATUS_WRONG_REALM:
            CGGameUI::DisplayError(ERR_TRADE_WRONG_REALM);
            CGTradeInfo::DenyPlayerItem(slot);
            break;

        case TRADE_STATUS_NOT_ON_TAPLIST:
            CGGameUI::DisplayError(ERR_TRADE_NOT_ON_TAPLIST);
            CGTradeInfo::DenyPlayerItem(slot);
            break;
    }
}

// VERIFY: bbebe902 manual
// OFFSET: 0x005877B0
bool CGTradeInfo::AddPlayerItem(WOWGUID item, WOWGUID container, uint8_t slot) {
    CGItem_C* object = static_cast<CGItem_C*>(ClntObjMgrObjectPtr(item, TYPE_ITEM, __FILE__, __LINE__));
    uint32_t index = 0;

    if (!object) {
        return false;
    }

    if (object->IsBound()) {
        ItemStats_C* stats = object->GetStats();

        if (stats && stats->m_bonding == ITEM_BINDING::ITEM_BINDING_QUEST) {
            CGGameUI::DisplayError(ERR_TRADE_QUEST_ITEM);
            return false;
        }

        if (CGTradeInfo::m_playerItems[TRADE_SLOT_NONTRADED]) {
            return false;
        }

        index = TRADE_SLOT_NONTRADED;
    } else {
        while (CGTradeInfo::m_playerItems[index]) {
            if (++index >= NUM_TRADED_ITEM_SLOTS) {
                return false;
            }
        }
    }

    if (object->IsA(TYPE_CONTAINER)) {
        const CGBag_C* bag = object->GetBag();

        if (bag) {
            if (bag->GetNumItems()) {
                CGGameUI::DisplayError(ERR_TRADE_BAG);
                return false;
            }

            CGPlayer_C* player = ClntObjMgrGetActivePlayerObj();

            int32_t bagSlot = player->GetBag()->FindItemSlot(object);

            if (bagSlot >= INVSLOT_BAG0 && bagSlot <= INVSLOT_BAG3) {
                CGGameUI::DisplayError(ERR_TRADE_EQUIPPED_BAG);
                return false;
            }
        }
    }

    CGTradeInfo::SetPlayerItem(index, item, container, slot);
    CGGameUI::LockItem(item);
    SndInterfacePlayItemSound(ITEMSOUND_DROP, object);
    return true;
}

// VERIFY: 20baf230 manual
// OFFSET: 0x005880C0
void CGTradeInfo::LeaveWorld() {
    CGTradeInfo::UnlockTradeItems();
    CGTradeInfo::SetTradePartner(WOWGUID(), 0);
    Trade_C_CancelTrade();
}

// VERIFY: 35618cea auto
// OFFSET: 0x00586730
static int32_t Script_CancelTradeAccept(lua_State* L) {
    if (CGGameUI::CanPerformAction(UI_ACTION::UI_ACTION_TRADE_ACCEPT) && CGTradeInfo::m_playerAccepted) {
        CGTradeInfo::m_playerAccepted = 0;
        FrameScript_SignalEvent(SCRIPT_EVENT_TRADE_ACCEPT_UPDATE, "%d%d", 0, CGTradeInfo::m_targetAccepted);
        Trade_C_UnacceptTrade();
    }

    return 0;
}

// VERIFY: 2d9f2b3c manual
// OFFSET: 0x00586780
static int32_t Script_GetPlayerTradeMoney(lua_State* L) {
    uint32_t money = CGTradeInfo::m_tradingPlayer ? CGTradeInfo::GetPlayerTradeMoney() : 0;
    lua_pushnumber(L, money);
    return 1;
}

// VERIFY: 89405660 manual
// OFFSET: 0x005867D0
static int32_t Script_GetTargetTradeMoney(lua_State* L) {
    lua_pushnumber(L, CGTradeInfo::GetTargetTradeMoney());
    return 1;
}

// VERIFY: 0ea1cc12 manual
// OFFSET: 0x005865F0
static int32_t Script_GetTradeTargetItemLink(lua_State* L) {
    if (!lua_isnumber(L, 1)) {
        luaL_error(L, "Usage: GetTradeTargetItemLink(index)");
        return 0;
    }

    uint32_t index = static_cast<int32_t>(lua_tonumber(L, 1)) - 1;

    if (index > TRADE_SLOT_NONTRADED) {
        return 0;
    }

    int32_t itemId = CGTradeInfo::m_targetItemID[index];

    if (!itemId) {
        return 0;
    }

    WOWGUID none = WOWGUID();
    ItemStats_C* stats = g_itemDBCache.GetRecord(itemId, none, nullptr, nullptr, false);

    if (!stats) {
        return 0;
    }

    int32_t gems[MAX_NUM_SOCKETS];

    for (uint32_t i = 0; i < MAX_NUM_SOCKETS; i++) {
        gems[i] = CGTradeInfo::m_targetSocketEnchants[index][i];
    }

    lua_pushstring(L, CGTooltip::CreateItemLink(itemId, stats->m_quality, CGTradeInfo::m_targetEnchant[index], gems, CGTradeInfo::m_targetRandomPropertyID[index], CGTradeInfo::m_targetSuffixFactor[index]));
    return 1;
}

// VERIFY: 54f3c718 auto
// OFFSET: 0x005866E0
static int32_t Script_AcceptTrade(lua_State* L) {
    if (CGGameUI::CanPerformAction(UI_ACTION::UI_ACTION_TRADE_ACCEPT) && CGTradeInfo::m_playerAccepted != 1) {
        CGTradeInfo::m_playerAccepted = 1;
        FrameScript_SignalEvent(SCRIPT_EVENT_TRADE_ACCEPT_UPDATE, "%d%d", 1, CGTradeInfo::m_targetAccepted);
        Trade_C_AcceptTrade();
    }

    return 0;
}

// VERIFY: 2f99e941 auto
// OFFSET: 0x00586810
static int32_t Script_PickupTradeMoney(lua_State* L) {
    if (!lua_isnumber(L, 1)) {
        luaL_error(L, "Usage: PickupTradeMoney(amount)");
        return 0;
    }

    int32_t amount = static_cast<int32_t>(lua_tonumber(L, 1));

    if (amount > 0 && static_cast<uint32_t>(amount) <= CGTradeInfo::GetPlayerTradeMoney()) {
        CGTradeInfo::RemoveMoney(amount);
        CGGameUI::SetCursorMoney(amount);
    }

    return 0;
}

// VERIFY: ac0f520f auto
// OFFSET: 0x00586870
static int32_t Script_SetTradeMoney(lua_State* L) {
    if (!lua_isnumber(L, 1)) {
        luaL_error(L, "Usage: SetTradeMoney(amount)");
        return 0;
    }

    CGTradeInfo::SetMoney(static_cast<uint32_t>(static_cast<int64_t>(lua_tonumber(L, 1))));
    return 0;
}

// VERIFY: 28feac8a manual
// OFFSET: 0x00586C80
static int32_t Script_ClickTargetTradeButton(lua_State* L) {
    if (!lua_isnumber(L, 1)) {
        luaL_error(L, "Usage: ClickTargetTradeButton(index)");
        return 0;
    }

    if (CGGameUI::m_cursorMoney) {
        if (CGTradeInfo::AddMoney(CGGameUI::m_cursorMoney)) {
            CGGameUI::ClearCursor(1, 0);
        }
    } else if (static_cast<int32_t>(lua_tonumber(L, 1)) - 1 == TRADE_SLOT_NONTRADED) {
        CGGameUI::TargetTradeItem();
    }

    return 0;
}

// VERIFY: aa5fb0e2 auto
// OFFSET: 0x00586D00
static int32_t Script_GetTradePlayerItemLink(lua_State* L) {
    if (!lua_isnumber(L, 1)) {
        luaL_error(L, "Usage: GetTradePlayerItemLink(index)");
        return 0;
    }

    uint32_t index = static_cast<int32_t>(lua_tonumber(L, 1)) - 1;
    WOWGUID guid = index > TRADE_SLOT_NONTRADED ? WOWGUID() : CGTradeInfo::m_playerItems[index];
    CGItem_C* item = static_cast<CGItem_C*>(ClntObjMgrObjectPtr(guid, TYPE_ITEM, __FILE__, __LINE__));

    if (!item) {
        return 0;
    }

    lua_pushstring(L, CGTooltip::GetItemHyperlinkString(item));
    return 1;
}

// VERIFY: e1fe08df auto
// OFFSET: 0x00586D90
static int32_t Script_AddTradeMoney(lua_State* L) {
    if (CGGameUI::m_cursorMoney && CGTradeInfo::AddMoney(CGGameUI::m_cursorMoney)) {
        CGGameUI::ClearCursor(1, 0);
    }

    return 0;
}

// VERIFY: 73f06b5f auto
// OFFSET: 0x00587940
static int32_t Script_CloseTrade(lua_State* L) {
    if (!CGTradeInfo::m_supressMoneyEvent) {
        FrameScript_SignalEvent(SCRIPT_EVENT_PLAYER_TRADE_MONEY, nullptr);
    }

    if (CGTradeInfo::m_tradingPlayer) {
        if (CGTradeInfo::m_enchantingItem) {
            CGGameUI::UnlockItem(CGTradeInfo::m_enchantingItem);
            CGTradeInfo::m_enchantingItem = WOWGUID();
        }

        CGTradeInfo::m_supressMoneyEvent = 0;
        CGGameUI::ClearInteractTarget(CGTradeInfo::m_tradingPlayer, 0);
        CGTradeInfo::m_tradingPlayer = WOWGUID();
        FrameScript_SignalEvent(SCRIPT_EVENT_TRADE_CLOSED, nullptr);
    }

    Trade_C_CancelTrade();
    return 0;
}

// VERIFY: 161558e0 manual
// OFFSET: 0x005879D0
static int32_t Script_ClickTradeButton(lua_State* L) {
    if (!lua_isnumber(L, 1)) {
        luaL_error(L, "Usage: ClickTradeButton(index)");
        return 0;
    }

    int32_t slot = static_cast<int32_t>(lua_tonumber(L, 1)) - 1;

    if (lua_toboolean(L, 2)) {
        WOWGUID item;
        WOWGUID container;
        uint8_t containerSlot;
        CGTradeInfo::GetPlayerItem(slot, item, container, containerSlot);

        if (item) {
            CGTradeInfo::SetPlayerItem(slot, WOWGUID(), WOWGUID(), 0);
            CGGameUI::UnlockItem(item);
            CGItem_C* object = static_cast<CGItem_C*>(ClntObjMgrObjectPtr(item, TYPE_ITEM, __FILE__, __LINE__));

            if (object) {
                SndInterfacePlayItemSound(ITEMSOUND_DROP, object);
            }
        }

        return 0;
    }

    if (CGGameUI::m_cursorMoney) {
        if (CGTradeInfo::AddMoney(CGGameUI::m_cursorMoney)) {
            CGGameUI::ClearCursor(1, 0);
        }

        return 0;
    }

    WOWGUID cursorItem;
    WOWGUID cursorContainer;
    uint32_t cursorSlot;
    CGGameUI::GetCursorItem(cursorItem, cursorContainer, cursorSlot);
    CGItem_C* item = static_cast<CGItem_C*>(ClntObjMgrObjectPtr(cursorItem, TYPE_ITEM, __FILE__, __LINE__));

    if (slot < NUM_TRADED_ITEM_SLOTS && item) {
        if (item->IsPermanentlyBoundForTrade()) {
            ItemStats_C* stats = item->GetStats();

            if (stats && stats->m_bonding == ITEM_BINDING::ITEM_BINDING_QUEST) {
                CGGameUI::DisplayError(ERR_TRADE_QUEST_ITEM);
            } else {
                CGGameUI::DisplayError(ERR_TRADE_BOUND_ITEM);
            }

            return 0;
        }

        if (item->HasSoulboundEnchant()) {
            CGGameUI::DisplayError(ERR_TRADE_TEMP_ENCHANT_BOUND);
            return 0;
        }

        if (item->IsA(TYPE_CONTAINER)) {
            CGBag_C* bag = item->GetBag();

            if (bag) {
                if (bag->GetNumItems()) {
                    CGGameUI::DisplayError(ERR_TRADE_BAG);
                    return 0;
                }

                CGPlayer_C* player = ClntObjMgrGetActivePlayerObj();

                int32_t bagSlot = player->GetBag()->FindItemSlot(item);

                if (bagSlot >= INVSLOT_BAG0 && bagSlot <= INVSLOT_BAG3) {
                    CGGameUI::DisplayError(ERR_TRADE_EQUIPPED_BAG);
                    return 0;
                }
            }
        }
    }

    WOWGUID current;
    WOWGUID container;
    uint8_t containerSlot;
    CGTradeInfo::GetPlayerItem(slot, current, container, containerSlot);

    if (cursorItem == current) {
        CGGameUI::ClearCursor(1, 1);
        return 0;
    }

    int32_t set = CGTradeInfo::SetPlayerItem(slot, cursorItem, cursorContainer, static_cast<uint8_t>(cursorSlot));
    CGGameUI::SetCursorItem(current, container, containerSlot, set == 0, 0, 1);
    return 0;
}

// VERIFY: 8c588e45 auto
// OFFSET: 0x00587C60
static int32_t Script_GetTradeTargetItemInfo(lua_State* L) {
    if (!lua_isnumber(L, 1)) {
        luaL_error(L, "Usage: GetTradeTargetItemInfo(index)");
        return 0;
    }

    uint32_t index = static_cast<int32_t>(lua_tonumber(L, 1)) - 1;
    int32_t itemId = 0;
    ItemStats_C* stats = nullptr;

    if (index <= TRADE_SLOT_NONTRADED) {
        itemId = CGTradeInfo::m_targetItemID[index];
    }

    if (itemId) {
        stats = g_itemDBCache.GetRecord(itemId, CGTradeInfo::m_tradingPlayer, &TradeItemStatsCallback, nullptr, false);
    }

    if (!stats) {
        lua_pushnil(L);
        lua_pushnil(L);
        lua_pushnumber(L, 0.0);
        lua_pushnumber(L, 0.0);
        lua_pushnil(L);
        lua_pushnil(L);
        return 6;
    }

    char name[256];
    CGItem_C::BuildItemName(name, sizeof(name), itemId, CGTradeInfo::m_targetRandomPropertyID[index]);
    lua_pushstring(L, name);
    char texture[260];
    CGItem_C::GetInventoryArtPath(texture, sizeof(texture), stats->m_displayId);
    lua_pushstring(L, texture);
    lua_pushnumber(L, CGTradeInfo::m_targetCount[index]);
    lua_pushnumber(L, stats->m_inventoryType ? static_cast<int32_t>(stats->m_quality) : -1);
    CGPlayer_C* player = ClntObjMgrGetActivePlayerObj();
    int32_t error;

    if (!player || player->CanUseItem(stats, error)) {
        lua_pushnumber(L, 1.0);
    } else {
        lua_pushnil(L);
    }

    if (index == TRADE_SLOT_NONTRADED) {
        int32_t spellId = Trade_C_GetEnchantSpell(0);

        if (spellId) {
            SpellRec spell;

            if (g_spellDB.GetRecord(spellId, &spell)) {
                lua_pushstring(L, spell.m_name_lang);
                return 6;
            }
        }
    }

    lua_pushnil(L);
    return 6;
}

// VERIFY: 3df471df auto
// OFFSET: 0x00587EB0
static int32_t Script_GetTradePlayerItemInfo(lua_State* L) {
    if (!lua_isnumber(L, 1)) {
        luaL_error(L, "Usage: GetTradePlayerItemInfo(index)");
        return 0;
    }

    uint32_t index = static_cast<int32_t>(lua_tonumber(L, 1)) - 1;
    WOWGUID guid = index > TRADE_SLOT_NONTRADED ? WOWGUID() : CGTradeInfo::m_playerItems[index];
    CGItem_C* item = static_cast<CGItem_C*>(ClntObjMgrObjectPtr(guid, TYPE_ITEM, __FILE__, __LINE__));

    if (!item) {
        lua_pushnil(L);
        lua_pushnil(L);
        lua_pushnumber(L, 0.0);
        lua_pushnumber(L, 0.0);
        lua_pushnil(L);
        return 5;
    }

    char name[256];
    item->GetFullItemName(name, sizeof(name));
    lua_pushstring(L, name);
    char texture[260];
    item->GetInventoryArtPath(texture, sizeof(texture));
    lua_pushstring(L, texture);
    lua_pushnumber(L, item->m_item->m_itemFieldStackCount);
    WOWGUID requester = ClntObjMgrGetActivePlayer();
    ItemStats_C* stats = g_itemDBCache.GetRecord(item->m_obj->m_entryID, requester, &TradeItemStatsCallback, nullptr, false);
    lua_pushnumber(L, stats && stats->m_inventoryType ? static_cast<int32_t>(stats->m_quality) : -1);

    if (index == TRADE_SLOT_NONTRADED) {
        int32_t spellId = Trade_C_GetEnchantSpell(1);

        if (spellId) {
            SpellRec spell;

            if (g_spellDB.GetRecord(spellId, &spell)) {
                lua_pushstring(L, spell.m_name_lang);
                return 5;
            }
        }
    }

    lua_pushnil(L);
    return 5;
}

// STATIC: 0x00ACEDB0
static FrameScript_Method s_ScriptFunctions[] = {
    { "CloseTrade", &Script_CloseTrade },
    { "ClickTradeButton", &Script_ClickTradeButton },
    { "ClickTargetTradeButton", &Script_ClickTargetTradeButton },
    { "GetTradeTargetItemInfo", &Script_GetTradeTargetItemInfo },
    { "GetTradeTargetItemLink", &Script_GetTradeTargetItemLink },
    { "GetTradePlayerItemInfo", &Script_GetTradePlayerItemInfo },
    { "GetTradePlayerItemLink", &Script_GetTradePlayerItemLink },
    { "AcceptTrade", &Script_AcceptTrade },
    { "CancelTradeAccept", &Script_CancelTradeAccept },
    { "GetPlayerTradeMoney", &Script_GetPlayerTradeMoney },
    { "GetTargetTradeMoney", &Script_GetTargetTradeMoney },
    { "PickupTradeMoney", &Script_PickupTradeMoney },
    { "AddTradeMoney", &Script_AddTradeMoney },
    { "SetTradeMoney", &Script_SetTradeMoney },
};

// VERIFY: d36bca96 auto
// OFFSET: 0x005868E0
void TradeInfoRegisterScriptFunctions() {
    for (uint32_t i = 0; i < sizeof(s_ScriptFunctions) / sizeof(s_ScriptFunctions[0]); i++) {
        FrameScript_RegisterFunction(s_ScriptFunctions[i].name, s_ScriptFunctions[i].method);
    }
}

// VERIFY: 936871e9 auto
// OFFSET: 0x00586910
void TradeInfoUnregisterScriptFunctions() {
    for (uint32_t i = 0; i < sizeof(s_ScriptFunctions) / sizeof(s_ScriptFunctions[0]); i++) {
        FrameScript_UnregisterFunction(s_ScriptFunctions[i].name);
    }
}
