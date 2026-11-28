#include "LootFrame.h"
#include "Engine/Source/FrameScript/FrameScript.h"
#include "Engine/Source/Storm/H/storm.h"
#include "WoW/Source/DB/DBClient/DBCacheInstances.h"
#include "WoW/Source/DB/DBClient/DBClient.h"
#include "WoW/Source/Object/ItemStats.h"
#include "WoW/Source/Object/ObjectClient/Bag_C.h"
#include "WoW/Source/Object/ObjectClient/GameObject_C.h"
#include "WoW/Source/Object/ObjectClient/Item_C.h"
#include "WoW/Source/Object/ObjectClient/Player_C.h"
#include "WoW/Source/Object/ObjectClient/Unit_C.h"
#include "WoW/Source/ObjectMgrClient/ObjectMgrClient.h"
#include "WoW/Source/SoundInterface/SoundInterface2.h"
#include "WoW/Source/UIUtil/Tooltip.h"
#include "WoW/Source/Ui/GameUI.h"
#include "WoW/Source/Ui/Types.h"
#include "WoW/Source/WowSvcs/WowSvcsClient/ClientServices.h"
#include "Engine/Source/Base/CDataStore.h"
#include <cstring>
#include <cstdint>
#include "Engine/Source/FrameScript/FrameScript_Object.h"
#include "Engine/Source/lua-5.1/src/lauxlib.h"
#include "Engine/Source/lua-5.1/src/lua.h"
#include "Engine/Source/Os/Time.h"
#include "WoW/Source/Object/ObjectClient/LootRoll.h"
#include "WoW/Source/Game/GameClient/NameCache.h"
#include "Engine/Source/FrameXML/LoadXML.h"
#include "Engine/Source/Frame/CSimpleTexture.h"
#include "WoW/Source/UIUtil/PortraitButton.h"

// STATIC: 0x00BFA688
uint32_t CGLootInfo::m_itemsPending;

// STATIC: 0x00BFA68C
LOOT_ACQUIRE CGLootInfo::m_lootAcquire;

// STATIC: 0x00BFA690
LootSlot CGLootInfo::m_slots[NUM_LOOT_SLOTS];

// STATIC: 0x00BFA8D0
int32_t CGLootInfo::m_coins;

// STATIC: 0x00BFA8D8
WOWGUID CGLootInfo::m_lootObj;

// STATIC: 0x00BFA8E0
int32_t CGLootInfo::m_autolooted;

// STATIC: 0x00BFA8F0
static char s_lootSlotTexture[260];

// STATIC: 0x00ACEE24
static int32_t s_bindConfirmSlot = -1;

// STATIC: 0x00D38130
static const int32_t MAX_CURRENCY_TYPES = 3;

static uint32_t s_currencyMultiplier[MAX_CURRENCY_TYPES];

// STATIC: 0x00AF4914
static const char* s_currencyAmountTokens[3] = { "COPPER_AMOUNT", "SILVER_AMOUNT", "GOLD_AMOUNT" };

// STATIC: 0x00AF4920
static const char* s_currencyTextureTokens[3] = { "COPPER_AMOUNT_TEXTURE", "SILVER_AMOUNT_TEXTURE", "GOLD_AMOUNT_TEXTURE" };

// STATIC: 0x00AF492C
static const char* s_currencySymbolTokens[3] = { "COPPER_AMOUNT_SYMBOL", "SILVER_AMOUNT_SYMBOL", "GOLD_AMOUNT_SYMBOL" };

// STATIC: 0x00D3813C
static uint8_t s_lootInitialized;

// VERIFY: cde3bd49 auto
// OFFSET: 0x007E7E10
void GetCurrencyTextureString(int32_t amount, char* buffer, uint32_t size, int32_t height) {
    if (!amount) {
        SStrPrintf(buffer, size, FrameScript_GetText(s_currencyTextureTokens[0], -1, GENDER_NOT_APPLICABLE), 0, height, height);
        return;
    }

    int32_t parts[3];
    CurrencyBreakdown(amount, parts);
    *buffer = 0;

    for (int32_t i = 2; i >= 0; i--) {
        int32_t value = parts[i];

        if (!value) {
            continue;
        }

        if (*buffer) {
            SStrPack(buffer, " ", size);
        }

        char text[1024];
        SStrPrintf(text, sizeof(text), FrameScript_GetText(s_currencyTextureTokens[i], -1, GENDER_NOT_APPLICABLE), value, height, height);
        SStrPack(buffer, text, size);
    }
}

// VERIFY: 4a4538a7 auto
// OFFSET: 0x007E7FA0
void LootInitialize() {
    s_currencyMultiplier[0] = 1;
    s_currencyMultiplier[1] = 100;
    s_currencyMultiplier[2] = 10000;
    s_lootInitialized = 1;
}

// VERIFY: a4a2cb90 auto
// OFFSET: 0x00588170
void CGLootInfo::InitializeGame() {
    CGLootInfo::m_lootObj = WOWGUID();
}

// VERIFY: 58a0373b auto
// OFFSET: 0x007E7FD0
void LootDestroy() {
    s_lootInitialized = 0;
}

// VERIFY: c5565767 manual
// OFFSET: 0x007E7C70
void CurrencyBreakdown(int32_t amount, int32_t* coins) {
    STORM_ASSERT(s_lootInitialized);
    STORM_ASSERT(coins);

    for (int32_t denomination = 2; denomination; denomination--) {
        STORM_ASSERT(denomination >= 0 && denomination < MAX_CURRENCY_TYPES);
        int32_t multiplier = static_cast<int32_t>(s_currencyMultiplier[denomination]);

        if (amount < multiplier) {
            coins[denomination] = 0;
        } else {
            coins[denomination] = amount / multiplier;
            amount %= multiplier;
        }
    }

    coins[0] = amount;
}

// VERIFY: 4b725563 auto
// OFFSET: 0x007E7D80
void GetCurrencyText(int32_t amount, char* buffer, uint32_t size, const char* separator) {
    int32_t parts[3];
    CurrencyBreakdown(amount, parts);
    *buffer = 0;

    for (int32_t i = 2; i >= 0; i--) {
        int32_t value = parts[i];

        if (!value) {
            continue;
        }

        if (*buffer) {
            SStrPack(buffer, separator, size);
        }

        char text[1024];
        SStrPrintf(text, sizeof(text), FrameScript_GetText(s_currencyAmountTokens[i], -1, GENDER_NOT_APPLICABLE), value);
        SStrPack(buffer, text, size);
    }
}

// VERIFY: b3b4c460 auto
// OFFSET: 0x007E7CC0
void GetCurrencyIcon(int32_t amount, char* buffer, uint32_t size) {
    const char* path = ClientDBStringLookup(SLOOKUP_INVENTORYICONPATH);
    SStrPrintf(buffer, size, "%s%s", path, *path ? "\\" : "");

    if (amount < 10) {
        SStrPack(buffer, "INV_Misc_Coin_05", size);
    } else if (amount < 100) {
        SStrPack(buffer, "INV_Misc_Coin_06", size);
    } else if (amount < 1000) {
        SStrPack(buffer, "INV_Misc_Coin_03", size);
    } else if (amount < 10000) {
        SStrPack(buffer, "INV_Misc_Coin_04", size);
    } else {
        SStrPack(buffer, amount >= 100000 ? "INV_Misc_Coin_02" : "INV_Misc_Coin_01", size);
    }
}

// VERIFY: 64cf72fb auto
// OFFSET: 0x00588180
void CGLootInfo::LeaveWorld() {
    CGGameUI::CloseLoot(true, false, false);
}

// VERIFY: c5c33408 auto
// OFFSET: 0x00588190
int32_t CGLootWindow::GetNumLootItems() {
    if (!CGLootInfo::m_lootObj) {
        return 0;
    }

    int32_t count = 0;

    for (uint32_t i = 0; i < NUM_LOOT_SLOTS; i++) {
        if (CGLootInfo::m_slots[i].m_itemID > 0) {
            count = i + 1;
        }
    }

    if (CGLootInfo::m_coins) {
        count++;
    }

    return count;
}

// VERIFY: c8b3d26f manual
// OFFSET: 0x00588210
int32_t CGLootInfo::GetLootItem(uint32_t slot) {
    if (!CGLootInfo::m_lootObj) {
        return 0;
    }

    if (CGLootInfo::m_coins) {
        if (!slot) {
            return 0;
        }

        slot--;
    }

    if (slot >= NUM_LOOT_SLOTS) {
        return 0;
    }

    return CGLootInfo::m_slots[slot].m_itemID;
}

// VERIFY: 7938a0f3 manual
// OFFSET: 0x00588250
int32_t CGLootInfo::GetLootItemCount(uint32_t slot) {
    if (!CGLootInfo::m_lootObj) {
        return 0;
    }

    if (CGLootInfo::m_coins) {
        if (!slot) {
            return 0;
        }

        slot--;
    }

    if (slot >= NUM_LOOT_SLOTS) {
        return 0;
    }

    return CGLootInfo::m_slots[slot].m_count;
}

// VERIFY: 71dd0d3a manual
// OFFSET: 0x00588290
int32_t CGLootInfo::GetLootItemRandomSuffix(uint32_t slot) {
    if (!CGLootInfo::m_lootObj) {
        return 0;
    }

    if (CGLootInfo::m_coins) {
        if (!slot) {
            return 0;
        }

        slot--;
    }

    if (slot >= NUM_LOOT_SLOTS) {
        return 0;
    }

    return CGLootInfo::m_slots[slot].m_randomSuffix;
}

// VERIFY: cddf7717 manual
// OFFSET: 0x005882D0
int32_t CGLootInfo::GetLootItemRandomPropertyId(uint32_t slot) {
    if (!CGLootInfo::m_lootObj) {
        return 0;
    }

    if (CGLootInfo::m_coins) {
        if (!slot) {
            return 0;
        }

        slot--;
    }

    if (slot >= NUM_LOOT_SLOTS) {
        return 0;
    }

    return CGLootInfo::m_slots[slot].m_randomPropertyId;
}

// VERIFY: 3e451cc5 auto
// OFFSET: 0x00588310
int32_t CGLootWindow::GetLootItemRarity(uint32_t slot) {
    if (!CGLootInfo::m_lootObj) {
        return 0;
    }

    if (CGLootInfo::m_coins) {
        if (!slot) {
            return 0;
        }

        slot--;
    }

    if (slot >= NUM_LOOT_SLOTS) {
        return 0;
    }

    WOWGUID none = WOWGUID();
    ItemStats_C* stats = g_itemDBCache.GetRecord(CGLootInfo::m_slots[slot].m_itemID, none, nullptr, nullptr, false);

    if (stats) {
        return stats->m_quality;
    }

    return -1;
}

// VERIFY: 7ef12198 manual
// OFFSET: 0x00588380
const char* CGLootInfo::GetLootSlotTexture(uint32_t slot) {
    if (!CGLootInfo::m_lootObj) {
        return nullptr;
    }

    if (CGLootInfo::m_coins) {
        if (!slot) {
            if (CGLootInfo::m_coins >= 0) {
                GetCurrencyIcon(CGLootInfo::m_coins, s_lootSlotTexture, sizeof(s_lootSlotTexture));
                return s_lootSlotTexture;
            }

            return nullptr;
        }

        slot--;
    }

    if (slot >= NUM_LOOT_SLOTS || !CGLootInfo::m_slots[slot].m_itemID) {
        return nullptr;
    }

    const char* path = ClientDBStringLookup(SLOOKUP_INVENTORYICONPATH);
    SStrPrintf(s_lootSlotTexture, sizeof(s_lootSlotTexture), "%s%s%s", path, *path ? "\\" : "", CGItem_C::GetInventoryArt(CGLootInfo::m_slots[slot].m_displayId));
    return s_lootSlotTexture;
}

// VERIFY: c23ec458 auto
// OFFSET: 0x00588430
void CGLootInfo::GetLootSlotText(char* buffer, uint32_t size, uint32_t slot) {
    *buffer = 0;

    if (!CGLootInfo::m_lootObj) {
        return;
    }

    if (CGLootInfo::m_coins) {
        if (!slot) {
            if (CGLootInfo::m_coins > 0) {
                GetCurrencyText(CGLootInfo::m_coins, buffer, size, "\n");
            }

            return;
        }

        slot--;
    }

    if (slot < NUM_LOOT_SLOTS && CGLootInfo::m_slots[slot].m_itemID) {
        CGItem_C::BuildItemName(buffer, size, CGLootInfo::m_slots[slot].m_itemID, CGLootInfo::m_slots[slot].m_randomPropertyId);
    }
}

// VERIFY: 8cf50ab0 auto
// OFFSET: 0x005884A0
char* CGLootInfo::GetLootSlotLink(uint32_t slot, char* buffer, uint32_t size) {
    if (!CGLootInfo::m_lootObj) {
        return nullptr;
    }

    if (CGLootInfo::m_coins) {
        if (!slot) {
            return nullptr;
        }

        slot--;
    }

    if (slot >= NUM_LOOT_SLOTS || !CGLootInfo::m_slots[slot].m_itemID) {
        return nullptr;
    }

    ItemStats_C* stats = g_itemDBCache.GetRecord(CGLootInfo::m_slots[slot].m_itemID, CGLootInfo::m_lootObj, nullptr, nullptr, false);

    if (!stats) {
        return nullptr;
    }

    SStrCopy(buffer, CGTooltip::GetItemHyperlinkString(CGLootInfo::m_slots[slot].m_itemID, stats->m_quality, 0, CGLootInfo::m_slots[slot].m_randomPropertyId, CGLootInfo::m_slots[slot].m_randomSuffix), size);
    return buffer;
}

// VERIFY: d8364d91 auto
// OFFSET: 0x00588530
LOOT_ACQUIRE CGLootDisplay::GetLootAcquireType() {
    return CGLootInfo::m_lootAcquire;
}

// VERIFY: 500b1dce manual
// OFFSET: 0x00588EB0
BOOL CGLootInfo::HasLoot() {
    if (!ClntObjMgrObjectPtr(CGLootInfo::m_lootObj, TYPE_OBJECT, __FILE__, __LINE__)) {
        return 0;
    }

    if (CGLootInfo::m_coins > 0) {
        return 1;
    }

    for (uint32_t i = 0; i < NUM_LOOT_SLOTS; i++) {
        if (CGLootInfo::m_slots[i].m_itemID) {
            return 1;
        }
    }

    return 0;
}

// VERIFY: 8a56cb16 manual
// OFFSET: 0x00588F90
void CGLootInfo::DoAutoLoot(BOOL closing) {
    if (CGLootInfo::m_itemsPending) {
        return;
    }

    CGPlayer_C* player = static_cast<CGPlayer_C*>(ClntObjMgrObjectPtr(ClntObjMgrGetActivePlayer(), TYPE_PLAYER, __FILE__, __LINE__));

    if (!player) {
        FrameScript_SignalEvent(SCRIPT_EVENT_LOOT_OPENED, "%d", 1);
        return;
    }

    if (CGLootInfo::m_coins) {
        player->LootMoney();
    }

    int32_t confirmShown = 0;

    for (uint32_t i = 0; i < NUM_LOOT_SLOTS; i++) {
        ::LootSlot& slot = CGLootInfo::m_slots[i];

        if (!slot.m_itemID) {
            continue;
        }

        int32_t slotType = CGPlayer_C::GetLootItemSlotType(slot.m_slot);

        if (slotType != LOOT_SLOT_TYPE_ALLOW_LOOT && slotType != LOOT_SLOT_TYPE_UNKNOWN_4) {
            continue;
        }

        ItemStats_C* stats = g_itemDBCache.GetRecord(slot.m_itemID, CGLootInfo::m_lootObj, nullptr, nullptr, false);

        if (stats->m_bonding != ITEM_BINDING::ITEM_BINDING_ON_PICKUP || stats->m_quality < ITEM_QUALITY::ITEM_QUALITY_UNCOMMON || (stats->m_flags[0] & ITEM_STATIC_FLAGS::ITEM_FLAG_MULTI_DROP) || slotType == LOOT_SLOT_TYPE_UNKNOWN_4) {
            SI2::PlayItemSound(ITEMSOUND_PICKUP, stats->m_displayId);
            CGPlayer_C::AutoStoreLootItem(slot.m_slot);
        } else if (!confirmShown) {
            FrameScript_SignalEvent(SCRIPT_EVENT_LOOT_BIND_CONFIRM, "%u", CGLootInfo::m_coins ? i + 2 : i + 1);
            s_bindConfirmSlot = i;
            confirmShown = 1;
        }
    }

    player->SetAutoLoot(0);
    CGLootInfo::m_autolooted = 1;

    if (!CGLootInfo::HasLoot()) {
        CGGameUI::CloseLoot(true, false, false);
        return;
    }

    if (!closing) {
        FrameScript_SignalEvent(SCRIPT_EVENT_LOOT_OPENED, "%d", 1);
    }
}

// VERIFY: 98fb4bdd auto
// OFFSET: 0x00589100
void CGPlayer_C::OnLootClearMoney() {
    if (CGLootInfo::m_coins > 0) {
        CGLootInfo::m_coins = -1;
        FrameScript_SignalEvent(SCRIPT_EVENT_LOOT_SLOT_CLEARED, "%d", 1);

        if (!CGLootInfo::HasLoot()) {
            CGGameUI::CloseLoot(true, false, false);
        }
    }
}

// VERIFY: 0569898a manual
// OFFSET: 0x00589140
void CGLootInfo::LootSlot(uint32_t slot) {
    CGPlayer_C* player = static_cast<CGPlayer_C*>(ClntObjMgrObjectPtr(ClntObjMgrGetActivePlayer(), TYPE_PLAYER, __FILE__, __LINE__));

    if (!player) {
        return;
    }

    if (CGLootInfo::m_coins) {
        if (!slot) {
            if (CGLootInfo::m_coins > 0) {
                player->LootMoney();
                CGLootInfo::m_coins = -1;
                FrameScript_SignalEvent(SCRIPT_EVENT_LOOT_SLOT_CLEARED, "%d", 1);

                if (!CGLootInfo::HasLoot()) {
                    CGGameUI::CloseLoot(true, false, false);
                }
            }

            return;
        }

        slot--;
    }

    if (slot >= NUM_LOOT_SLOTS || !CGLootInfo::m_slots[slot].m_itemID) {
        return;
    }

    ::LootSlot& entry = CGLootInfo::m_slots[slot];
    int32_t slotType = CGPlayer_C::GetLootItemSlotType(entry.m_slot);

    switch (slotType) {
    case LOOT_SLOT_TYPE_ROLL_PENDING:
        CGGameUI::DisplayError(ERR_LOOT_ROLL_PENDING);
        break;

    case LOOT_SLOT_TYPE_MASTER:
        FrameScript_SignalEvent(SCRIPT_EVENT_OPEN_MASTER_LOOT_LIST, nullptr);
        break;

    case LOOT_SLOT_TYPE_LOCKED:
        CGGameUI::DisplayError(ERR_LOOT_CANT_LOOT_THAT);
        break;

    default: {
        ItemStats_C* stats = g_itemDBCache.GetRecord(entry.m_itemID, CGLootInfo::m_lootObj, nullptr, nullptr, false);

        if (!stats) {
            // 12213 formats "itemID=>%d<" and reports the expression "\"item not found\"".
            STORM_ASSERT(!"item not found");
            break;
        }

        if (stats->m_bonding != ITEM_BINDING::ITEM_BINDING_ON_PICKUP || stats->m_quality < ITEM_QUALITY::ITEM_QUALITY_UNCOMMON || (stats->m_flags[0] & ITEM_STATIC_FLAGS::ITEM_FLAG_MULTI_DROP) || slotType == LOOT_SLOT_TYPE_UNKNOWN_4) {
            SI2::PlayItemSound(ITEMSOUND_PICKUP, stats->m_displayId);
            CGPlayer_C::AutoStoreLootItem(entry.m_slot);
        } else if (player->GetBag()->ItemCountValid(entry.m_itemID, stats, entry.m_count, true)) {
            FrameScript_SignalEvent(SCRIPT_EVENT_LOOT_BIND_CONFIRM, "%u", CGLootInfo::m_coins ? slot + 2 : slot + 1);
            s_bindConfirmSlot = slot;
        }

        break;
    }
    }
}

// VERIFY: f307de88 manual
// OFFSET: 0x00589300
void CGLootInfo::ConfirmLootSlot(uint32_t slot) {
    if (!ClntObjMgrObjectPtr(ClntObjMgrGetActivePlayer(), TYPE_PLAYER, __FILE__, __LINE__)) {
        return;
    }

    if (CGLootInfo::m_coins) {
        if (!slot) {
            return;
        }

        slot--;
    }

    if (static_cast<int32_t>(slot) != s_bindConfirmSlot || !CGLootInfo::m_slots[slot].m_itemID) {
        return;
    }

    ItemStats_C* stats = g_itemDBCache.GetRecord(CGLootInfo::m_slots[slot].m_itemID, CGLootInfo::m_lootObj, nullptr, nullptr, false);
    SI2::PlayItemSound(ITEMSOUND_PICKUP, stats->m_displayId);
    CGPlayer_C::AutoStoreLootItem(CGLootInfo::m_slots[slot].m_slot);
    s_bindConfirmSlot = -1;
}

// VERIFY: 51446391 auto
// OFFSET: 0x005893A0
void CGLootInfo::GiveMasterLoot(uint32_t slot, WOWGUID target) {
    if (!CGLootInfo::m_lootObj) {
        return;
    }

    if (CGLootInfo::m_coins) {
        slot--;
    }

    if (slot >= NUM_LOOT_SLOTS || !CGLootInfo::m_slots[slot].m_itemID || CGPlayer_C::GetLootItemSlotType(CGLootInfo::m_slots[slot].m_slot) != LOOT_SLOT_TYPE_MASTER) {
        return;
    }

    CDataStore msg;
    msg.Put(static_cast<uint32_t>(CMSG_LOOT_MASTER_GIVE));
    msg.Put(CGLootInfo::m_lootObj.m_guid);
    msg.Put(CGLootInfo::m_slots[slot].m_slot);
    msg.Put(target.m_guid);
    msg.Finalize();
    ClientServices::Send2(&msg);
}

// VERIFY: 95e3db4e manual
// OFFSET: 0x00589460
void CGLootInfo::LootButtonItemStatsCallback(int32_t id, const WOWGUID& guid, void* param, bool success) {
    if (!success) {
        return;
    }

    for (uint32_t i = 0; i < NUM_LOOT_SLOTS; i++) {
        ::LootSlot& slot = CGLootInfo::m_slots[i];

        if (slot.m_pending && slot.m_itemID == id) {
            if (slot.m_pending == SCRIPT_EVENT_LOOT_SLOT_CHANGED) {
                FrameScript_SignalEvent(SCRIPT_EVENT_LOOT_SLOT_CHANGED, "%d", (CGLootInfo::m_coins != 0) + i + 1);
            }

            slot.m_pending = 0;
        }
    }

    if (--CGLootInfo::m_itemsPending) {
        return;
    }

    CGPlayer_C* player = static_cast<CGPlayer_C*>(ClntObjMgrObjectPtr(ClntObjMgrGetActivePlayer(), TYPE_PLAYER, __FILE__, __LINE__));

    if (player && player->m_autoLoot) {
        CGLootInfo::DoAutoLoot(0);
    } else {
        FrameScript_SignalEvent(SCRIPT_EVENT_LOOT_OPENED, "%d", 0);
    }
}

// VERIFY: 98edc3f9 manual
// OFFSET: 0x005896B0
void CGLootInfo::SetObject(CGObject_C* object, int32_t coins, LOOT_ACQUIRE lootAcquire) {
    if (CGLootInfo::m_lootObj) {
        CGObject_C* current = ClntObjMgrObjectPtr(CGLootInfo::m_lootObj, TYPE_OBJECT, __FILE__, __LINE__);

        if (current) {
            if (current->m_obj->m_type & TYPE_UNIT) {
                if (!CGLootInfo::HasLoot()) {
                    static_cast<CGUnit_C*>(current)->RemoveLootEffect();
                }
            } else if (current->m_obj->m_type & TYPE_GAMEOBJECT) {
                static_cast<CGGameObject_C*>(current)->SetDisplayState(GAMEOBJECT_DISPLAY_STATE_CLOSED);
            } else if (current->m_obj->m_type & TYPE_ITEM) {
                CGGameUI::UnlockItem(CGLootInfo::m_lootObj);
            }
        }

        for (uint32_t i = 0; i < NUM_LOOT_SLOTS; i++) {
            if (CGLootInfo::m_slots[i].m_pending) {
                g_itemDBCache.CancelCallback(CGLootInfo::m_slots[i].m_itemID, CGLootInfo::LootButtonItemStatsCallback, nullptr);
            }
        }

        WOWGUID guid = object ? object->m_obj->m_guid : WOWGUID();

        if (CGLootInfo::m_lootObj != guid) {
            CGLootInfo::m_autolooted = 0;
        }

        CGLootInfo::m_lootObj = WOWGUID();
        memset(CGLootInfo::m_slots, 0, sizeof(CGLootInfo::m_slots));
        FrameScript_SignalEvent(SCRIPT_EVENT_LOOT_CLOSED, nullptr);
    }

    if (!object) {
        return;
    }

    CGLootInfo::m_lootObj = object->m_obj->m_guid;
    CGLootInfo::m_coins = coins;
    CGLootInfo::m_itemsPending = 0;
    CGLootInfo::m_lootAcquire = lootAcquire;
    s_bindConfirmSlot = -1;
    uint32_t count = 0;
    memset(CGLootInfo::m_slots, 0, sizeof(CGLootInfo::m_slots));

    for (uint32_t i = 0; i < NUM_LOOT_SLOTS; i++) {
        int32_t itemId = CGPlayer_C::GetLootItem(i);

        if (!itemId) {
            continue;
        }

        ::LootSlot& slot = CGLootInfo::m_slots[count++];
        slot.m_itemID = itemId;
        slot.m_displayId = CGPlayer_C::GetLootItemDisplayId(i);
        slot.m_count = CGPlayer_C::GetLootItemCount(i);
        slot.m_randomSuffix = CGPlayer_C::GetLootItemRandomSuffix(i);
        slot.m_randomPropertyId = CGPlayer_C::GetLootItemRandomPropertyId(i);
        slot.m_slot = static_cast<uint8_t>(i);
        slot.m_slotType = CGPlayer_C::GetLootItemSlotType(i);
    }

    for (uint32_t i = 0; i < count; i++) {
        if (g_itemDBCache.GetRecord(CGLootInfo::m_slots[i].m_itemID, CGLootInfo::m_lootObj, CGLootInfo::LootButtonItemStatsCallback, nullptr, false)) {
            CGLootInfo::m_slots[i].m_pending = 0;
        } else {
            CGLootInfo::m_itemsPending++;
            CGLootInfo::m_slots[i].m_pending = 1;
        }
    }

    if (CGLootInfo::m_itemsPending) {
        return;
    }

    CGPlayer_C* player = static_cast<CGPlayer_C*>(ClntObjMgrObjectPtr(ClntObjMgrGetActivePlayer(), TYPE_PLAYER, __FILE__, __LINE__));

    if (player && player->m_autoLoot) {
        CGLootInfo::DoAutoLoot(0);
    } else {
        FrameScript_SignalEvent(SCRIPT_EVENT_LOOT_OPENED, "%d", 0);
    }
}

// VERIFY: 464fbb82 manual
// OFFSET: 0x00589920
void CGLootInfo::ClearSlot(uint8_t slot) {
    uint32_t index = 0;

    while (!CGLootInfo::m_slots[index].m_itemID || CGLootInfo::m_slots[index].m_slot != slot) {
        if (++index >= NUM_LOOT_SLOTS) {
            return;
        }
    }

    if (CGLootInfo::m_slots[index].m_pending) {
        g_itemDBCache.CancelCallback(CGLootInfo::m_slots[index].m_itemID, CGLootInfo::LootButtonItemStatsCallback, nullptr);
    }

    memset(&CGLootInfo::m_slots[index], 0, sizeof(CGLootInfo::m_slots[index]));

    if (CGLootInfo::m_coins) {
        index++;
    }

    FrameScript_SignalEvent(SCRIPT_EVENT_LOOT_SLOT_CLEARED, "%d", index + 1);

    if (!CGLootInfo::HasLoot()) {
        CGGameUI::CloseLoot(true, false, false);
    }
}

// VERIFY: 653fe234 manual
// OFFSET: 0x00589A30
void CGLootInfo::OnLootSlotChanged(uint8_t slot) {
    uint32_t index = 0xFFFFFFFF;

    for (uint32_t i = 0; i < NUM_LOOT_SLOTS; i++) {
        if (CGLootInfo::m_slots[i].m_itemID && CGLootInfo::m_slots[i].m_slot == slot) {
            index = i;
            break;
        }
    }

    if (index == 0xFFFFFFFF) {
        for (uint32_t i = 0; i < NUM_LOOT_SLOTS; i++) {
            if (!CGLootInfo::m_slots[i].m_itemID) {
                index = i;
                break;
            }
        }

        if (index >= NUM_LOOT_SLOTS) {
            return;
        }
    }

    ::LootSlot& entry = CGLootInfo::m_slots[index];
    entry.m_itemID = CGPlayer_C::GetLootItem(slot);
    entry.m_displayId = CGPlayer_C::GetLootItemDisplayId(slot);
    entry.m_count = CGPlayer_C::GetLootItemCount(slot);
    entry.m_randomSuffix = CGPlayer_C::GetLootItemRandomSuffix(slot);
    entry.m_randomPropertyId = CGPlayer_C::GetLootItemRandomPropertyId(slot);
    entry.m_slot = slot;
    entry.m_slotType = CGPlayer_C::GetLootItemSlotType(slot);

    if (g_itemDBCache.GetRecord(entry.m_itemID, CGLootInfo::m_lootObj, CGLootInfo::LootButtonItemStatsCallback, nullptr, false)) {
        entry.m_pending = 0;
    } else {
        CGLootInfo::m_itemsPending++;
        entry.m_pending = SCRIPT_EVENT_LOOT_SLOT_CHANGED;
    }

    if (CGLootInfo::m_coins) {
        index++;
    }

    if (!CGLootInfo::m_itemsPending) {
        FrameScript_SignalEvent(SCRIPT_EVENT_LOOT_SLOT_CHANGED, "%d", index + 1);
    }
}

// VERIFY: 29eb8814 auto
// OFFSET: 0x005EEB70
void CGLootInfo::ShutdownGame() {
}

// VERIFY: 072a9880 auto
// OFFSET: 0x007E7EE0
void GetCurrencyShortText(int32_t amount, char* buffer, uint32_t size, const char* separator) {
    if (!amount) {
        SStrPrintf(buffer, size, "%d%s", 0, FrameScript_GetText(s_currencySymbolTokens[0], -1, GENDER_NOT_APPLICABLE));
        return;
    }

    int32_t parts[3];
    CurrencyBreakdown(amount, parts);
    *buffer = 0;

    for (int32_t i = 2; i >= 0; i--) {
        int32_t value = parts[i];

        if (!value) {
            continue;
        }

        if (*buffer) {
            SStrPack(buffer, separator, size);
        }

        char text[1024];
        SStrPrintf(text, sizeof(text), "%d%s", value, FrameScript_GetText(s_currencySymbolTokens[i], -1, GENDER_NOT_APPLICABLE));
        SStrPack(buffer, text, size);
    }
}

// VERIFY: 55f64cec manual
// OFFSET: 0x00588CC0
static int32_t Script_GetLootRollTimeLeft(lua_State* L) {
    if (!lua_isnumber(L, 1)) {
        luaL_error(L, "Usage: GetLootRollTimeLeft(id)");
        return 0;
    }

    PendingLootRoll* roll = FindRoll(static_cast<int32_t>(lua_tonumber(L, 1)));

    if (roll) {
        lua_pushnumber(L, static_cast<int32_t>(roll->m_expireTime - OsGetAsyncTimeMs()));
    } else {
        lua_pushnumber(L, 0.0);
    }

    return 1;
}

// VERIFY: 52798a77 manual
// OFFSET: 0x00588750
static int32_t Script_LootSlotIsItem(lua_State* L) {
    if (!lua_isnumber(L, 1)) {
        luaL_error(L, "Usage: LootSlotIsItem(slot)");
        return 0;
    }

    int32_t slot = static_cast<int32_t>(lua_tonumber(L, 1));
    uint32_t index = slot - 1;

    if (CGLootInfo::m_lootObj) {
        if (CGLootInfo::m_coins) {
            if (slot == 1) {
                lua_pushnil(L);
                return 1;
            }

            index = slot - 2;
        }

        if (index < NUM_LOOT_SLOTS && CGLootInfo::m_slots[index].m_itemID > 0) {
            lua_pushnumber(L, 1.0);
            return 1;
        }
    }

    lua_pushnil(L);
    return 1;
}

// VERIFY: 07974e21 auto
// OFFSET: 0x00588810
static int32_t Script_LootSlotIsCoin(lua_State* L) {
    if (!lua_isnumber(L, 1)) {
        luaL_error(L, "Usage: LootSlotIsCoin(slot)");
        return 0;
    }

    int32_t slot = static_cast<int32_t>(lua_tonumber(L, 1));

    if (CGLootInfo::m_lootObj && CGLootInfo::m_coins > 0 && slot == 1) {
        lua_pushnumber(L, 1.0);
        return 1;
    }

    lua_pushnil(L);
    return 1;
}

// VERIFY: 7c2b4fef auto
// OFFSET: 0x005888E0
static int32_t Script_IsFishingLoot(lua_State* L) {
    if (CGLootInfo::m_lootAcquire == LOOT_ACQUIRE_FISHING) {
        lua_pushnumber(L, 1.0);
    } else {
        lua_pushnil(L);
    }

    return 1;
}

// VERIFY: a7a1243d manual
// OFFSET: 0x005889D0
static int32_t Script_GetLootRollItemInfo(lua_State* L) {
    char buffer[256];

    if (!lua_isnumber(L, 1)) {
        luaL_error(L, "Usage: GetLootRollItemInfo(id)");
        return 0;
    }

    PendingLootRoll* roll = FindRoll(static_cast<int32_t>(lua_tonumber(L, 1)));

    if (!roll) {
        return 0;
    }

    WOWGUID none = WOWGUID();
    ItemStats_C* stats = g_itemDBCache.GetRecord(roll->m_itemId, none, nullptr, nullptr, false);

    if (!stats) {
        return 0;
    }

    CGItem_C::GetInventoryArtPath(buffer, sizeof(buffer), stats->m_displayId);
    lua_pushstring(L, buffer);
    CGItem_C::BuildItemName(buffer, sizeof(buffer), roll->m_itemId, roll->m_randomPropertyId);
    lua_pushstring(L, buffer);
    lua_pushnumber(L, roll->m_count);
    lua_pushnumber(L, static_cast<int32_t>(stats->m_quality));

    if (stats->m_bonding == ITEM_BINDING::ITEM_BINDING_ON_PICKUP) {
        lua_pushnumber(L, 1.0);
    } else {
        lua_pushnil(L);
    }

    if (roll->m_voteMask & (1 << LOOT_ROLL_TYPE::LOOT_ROLL_NEED)) {
        lua_pushnumber(L, 1.0);
    } else {
        lua_pushnil(L);
    }

    if (roll->m_voteMask & (1 << LOOT_ROLL_TYPE::LOOT_ROLL_GREED)) {
        lua_pushnumber(L, 1.0);
    } else {
        lua_pushnil(L);
    }

    if (roll->m_voteMask & (1 << LOOT_ROLL_TYPE::LOOT_ROLL_DISENCHANT)) {
        lua_pushnumber(L, 1.0);
    } else {
        lua_pushnil(L);
    }

    lua_pushnumber(L, roll->m_reasonNeed);
    lua_pushnumber(L, roll->m_reasonGreed);
    lua_pushnumber(L, roll->m_reasonDisenchant);
    lua_pushnumber(L, static_cast<int32_t>(stats->m_requiredDisenchantSkill));
    return 12;
}

// VERIFY: a8f76425 auto
// OFFSET: 0x00588150
static void MasterLootCandidateNameCallback(int32_t id, const WOWGUID& guid, void* param, bool success) {
    if (success) {
        FrameScript_SignalEvent(SCRIPT_EVENT_UPDATE_MASTER_LOOT_LIST, nullptr);
    }
}

// VERIFY: d0557dee auto
// OFFSET: 0x00588920
static int32_t Script_GetMasterLootCandidate(lua_State* L) {
    if (!lua_isnumber(L, 1)) {
        luaL_error(L, "Usage: GetMasterLootCandidate(index)");
        return 0;
    }

    WOWGUID guid = GetMasterLootCandidate(static_cast<uint32_t>(static_cast<int64_t>(lua_tonumber(L, 1)) - 1));
    NameCache* record = guid != WOWGUID() ? g_nameDBCache.GetRecord(guid.m_guid, guid, MasterLootCandidateNameCallback, nullptr, false) : nullptr;

    if (record) {
        lua_pushstring(L, record->m_name);
    } else {
        lua_pushnil(L);
    }

    return 1;
}

// VERIFY: c26f542e auto
// OFFSET: 0x00588540
static int32_t Script_GetNumLootItems(lua_State* L) {
    lua_pushnumber(L, CGLootWindow::GetNumLootItems());
    return 1;
}

// VERIFY: dcbdf15b manual
// OFFSET: 0x00588570
static int32_t Script_GetLootSlotInfo(lua_State* L) {
    if (!lua_isnumber(L, 1)) {
        luaL_error(L, "Usage: GetLootSlotInfo(slot)");
        return 0;
    }

    uint32_t slot = static_cast<int32_t>(lua_tonumber(L, 1)) - 1;
    lua_pushstring(L, CGLootInfo::GetLootSlotTexture(slot));
    char text[256];
    CGLootInfo::GetLootSlotText(text, sizeof(text), slot);
    lua_pushstring(L, text);
    lua_pushnumber(L, CGLootInfo::GetLootItemCount(slot));
    lua_pushnumber(L, CGLootWindow::GetLootItemRarity(slot));
    uint32_t index = slot;

    if (CGLootInfo::m_lootObj) {
        if (CGLootInfo::m_coins) {
            if (!slot) {
                lua_pushnil(L);
                return 5;
            }

            index = slot - 1;
        }

        if (index < NUM_LOOT_SLOTS && CGLootInfo::m_slots[index].m_slotType == LOOT_SLOT_TYPE_LOCKED) {
            lua_pushnumber(L, 1.0);
            return 5;
        }
    }

    lua_pushnil(L);
    return 5;
}

// VERIFY: fc45465a auto
// OFFSET: 0x005886D0
static int32_t Script_GetLootSlotLink(lua_State* L) {
    if (!lua_isnumber(L, 1)) {
        luaL_error(L, "Usage: GetLootSlotLink(slot)");
        return 0;
    }

    char link[1024];
    lua_pushstring(L, CGLootInfo::GetLootSlotLink(static_cast<int32_t>(lua_tonumber(L, 1)) - 1, link, sizeof(link)));
    return 1;
}

// VERIFY: a1b183d2 auto
// OFFSET: 0x005888B0
static int32_t Script_CloseLoot(lua_State* L) {
    CGGameUI::CloseLoot(true, false, StringToBOOL(L, 1, 0) != 0);
    return 0;
}

// VERIFY: 661226f7 auto
// OFFSET: 0x00588C00
static int32_t Script_GetLootRollItemLink(lua_State* L) {
    if (!lua_isnumber(L, 1)) {
        luaL_error(L, "Usage: GetLootRollItemLink(id)");
        return 0;
    }

    PendingLootRoll* roll = FindRoll(static_cast<int32_t>(lua_tonumber(L, 1)));

    if (!roll) {
        return 0;
    }

    WOWGUID none = WOWGUID();
    ItemStats_C* stats = g_itemDBCache.GetRecord(roll->m_itemId, none, nullptr, nullptr, false);

    if (!stats) {
        return 0;
    }

    lua_pushstring(L, CGTooltip::GetItemHyperlinkString(roll->m_itemId, stats->m_quality, 0, roll->m_randomPropertyId, roll->m_randomSuffix));
    return 1;
}

// VERIFY: 7c8b39af auto
// OFFSET: 0x00588D60
static int32_t Script_RollOnLoot(lua_State* L) {
    if (!lua_isnumber(L, 1) || !lua_isnumber(L, 2)) {
        luaL_error(L, "Usage: RollOnLoot(id, rollType)");
        return 0;
    }

    int32_t id = static_cast<int32_t>(lua_tonumber(L, 1));
    LootRoll(id, static_cast<int32_t>(lua_tonumber(L, 2)), false);
    return 0;
}

// VERIFY: 88e937ae auto
// OFFSET: 0x00588DD0
static int32_t Script_ConfirmLootRoll(lua_State* L) {
    if (!lua_isnumber(L, 1) || !lua_isnumber(L, 2)) {
        luaL_error(L, "Usage: ConfirmLootRoll(id, rollType)");
        return 0;
    }

    int32_t id = static_cast<int32_t>(lua_tonumber(L, 1));
    LootRoll(id, static_cast<int32_t>(lua_tonumber(L, 2)), true);
    return 0;
}

// VERIFY: 2f666037 auto
// OFFSET: 0x00589520
static int32_t Script_LootSlot(lua_State* L) {
    if (!lua_isnumber(L, 1)) {
        luaL_error(L, "Usage: LootSlot(slot)");
        return 0;
    }

    CGLootInfo::LootSlot(static_cast<int32_t>(lua_tonumber(L, 1)) - 1);
    return 0;
}

// VERIFY: 085a0c07 auto
// OFFSET: 0x00589590
static int32_t Script_ConfirmLootSlot(lua_State* L) {
    if (!lua_isnumber(L, 1)) {
        luaL_error(L, "Usage: LootSlot(slot)");
        return 0;
    }

    CGLootInfo::ConfirmLootSlot(static_cast<int32_t>(lua_tonumber(L, 1)) - 1);
    return 0;
}

// VERIFY: c63300ff manual
// OFFSET: 0x00589600
static int32_t Script_GiveMasterLoot(lua_State* L) {
    if (!lua_isnumber(L, 1) || !lua_isnumber(L, 2)) {
        luaL_error(L, "Usage: GiveMasterLoot(slot, index)");
        return 0;
    }

    uint32_t slot = static_cast<int32_t>(lua_tonumber(L, 1)) - 1;
    WOWGUID target = GetMasterLootCandidate(static_cast<int32_t>(lua_tonumber(L, 2)) - 1);

    if (target) {
        CGLootInfo::GiveMasterLoot(slot, target);
    }

    return 0;
}

// VERIFY: 9813f818 manual
// OFFSET: 0x00588F00
static int32_t Script_SetLootPortrait(lua_State* L) {
    CSimpleTexture* texture = static_cast<CSimpleTexture*>(FrameScript_GetObjectThis(L, CSimpleTexture::GetObjectType()));
    CGUnit_C* unit = static_cast<CGUnit_C*>(ClntObjMgrObjectPtr(CGLootInfo::m_lootObj, TYPE_UNIT, __FILE__, __LINE__));

    if (unit) {
        RenderPortraitTexture(texture, unit);
        lua_pushnumber(L, 1.0);
    } else {
        texture->SetTexture(nullptr);
        lua_pushnil(L);
    }

    return 1;
}

// STATIC: 0x00ACEE28
static FrameScript_Method s_ScriptFunctions[] = {
    { "SetLootPortrait", &Script_SetLootPortrait },
    { "GetNumLootItems", &Script_GetNumLootItems },
    { "GetLootSlotInfo", &Script_GetLootSlotInfo },
    { "GetLootSlotLink", &Script_GetLootSlotLink },
    { "LootSlotIsItem", &Script_LootSlotIsItem },
    { "LootSlotIsCoin", &Script_LootSlotIsCoin },
    { "LootSlot", &Script_LootSlot },
    { "ConfirmLootSlot", &Script_ConfirmLootSlot },
    { "CloseLoot", &Script_CloseLoot },
    { "IsFishingLoot", &Script_IsFishingLoot },
    { "GetMasterLootCandidate", &Script_GetMasterLootCandidate },
    { "GiveMasterLoot", &Script_GiveMasterLoot },
    { "GetLootRollItemInfo", &Script_GetLootRollItemInfo },
    { "GetLootRollItemLink", &Script_GetLootRollItemLink },
    { "GetLootRollTimeLeft", &Script_GetLootRollTimeLeft },
    { "RollOnLoot", &Script_RollOnLoot },
    { "ConfirmLootRoll", &Script_ConfirmLootRoll },
};

// VERIFY: 25122094 auto
// OFFSET: 0x00588E60
void LootInfoRegisterScriptFunctions() {
    for (uint32_t i = 0; i < sizeof(s_ScriptFunctions) / sizeof(s_ScriptFunctions[0]); i++) {
        FrameScript_RegisterFunction(s_ScriptFunctions[i].name, s_ScriptFunctions[i].method);
    }
}

// VERIFY: 2186206f auto
// OFFSET: 0x00588E90
void LootInfoUnregisterScriptFunctions() {
    for (uint32_t i = 0; i < sizeof(s_ScriptFunctions) / sizeof(s_ScriptFunctions[0]); i++) {
        FrameScript_UnregisterFunction(s_ScriptFunctions[i].name);
    }
}
