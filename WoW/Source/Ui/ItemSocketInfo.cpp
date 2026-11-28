#include "ItemSocketInfo.h"
#include "WoW/Source/DB/DBClient/DBClient.h"
#include "WoW/Source/DB/Rec/GemPropertiesRec.h"
#include "WoW/Source/Object/ItemStats.h"
#include <cstring>
#include "Engine/Source/Base/CDataStore.h"
#include "WoW/Source/Net/Types.h"
#include "WoW/Source/WowSvcs/WowSvcsClient/ClientServices.h"
#include "WoW/Source/Ui/GameUI.h"
#include "WoW/Source/Ui/Types.h"
#include "Engine/Source/FrameScript/FrameScript.h"
#include "WoW/Source/ObjectMgrClient/ObjectMgrClient.h"
#include "WoW/Source/Object/ObjectClient/Item_C.h"
#include "WoW/Source/DB/DBClient/DBCacheInstances.h"
#include "WoW/Source/Object/ObjectClient/Player_C.h"
#include <cstdint>
#include "Engine/Source/FrameScript/FrameScript_Object.h"
#include "Engine/Source/lua-5.1/src/lua.h"
#include "Engine/Source/lua-5.1/src/lauxlib.h"
#include "Engine/Source/Storm/H/storm.h"
#include "WoW/Source/DB/Rec/SpellItemEnchantmentRec.h"
#include "WoW/Source/UIUtil/Tooltip.h"

// STATIC: 0x00C20FA8
uint8_t CGItemSocketInfo::m_gemContainerSlot[MAX_NUM_SOCKETS];

// STATIC: 0x00C20FB0
WOWGUID CGItemSocketInfo::m_gemItemContainer[MAX_NUM_SOCKETS];

// STATIC: 0x00C20FC8
WOWGUID CGItemSocketInfo::m_gemItems[MAX_NUM_SOCKETS];

// STATIC: 0x00C20FE0
WOWGUID CGItemSocketInfo::m_socketItem;

// STATIC: 0x00C20FE8
ItemStats_C* CGItemSocketInfo::m_socketItemStats;

// VERIFY: ea6a2aaa manual
// OFFSET: 0x005C4680
void CGItemSocketInfo::SetItem(WOWGUID item) {
    CGGameUI::UnlockItem(CGItemSocketInfo::m_socketItem);

    for (uint32_t i = 0; i < MAX_NUM_SOCKETS; i++) {
        if (CGItemSocketInfo::m_gemItems[i]) {
            CGGameUI::UnlockItem(CGItemSocketInfo::m_gemItems[i]);
        }
    }

    CGItemSocketInfo::m_gemItems[0] = WOWGUID();
    CGItemSocketInfo::m_gemItems[1] = WOWGUID();
    CGItemSocketInfo::m_gemItems[2] = WOWGUID();
    CGItemSocketInfo::m_socketItemStats = nullptr;
    CGItemSocketInfo::m_socketItem = item;
    CGItem_C* object = static_cast<CGItem_C*>(ClntObjMgrObjectPtr(item, TYPE_ITEM, __FILE__, __LINE__));

    if (object) {
        WOWGUID none = WOWGUID();
        CGItemSocketInfo::m_socketItemStats = g_itemDBCache.GetRecord(object->m_obj->m_entryID, none, nullptr, nullptr, false);
    }

    if (CGItemSocketInfo::m_socketItemStats && item) {
        CGGameUI::LockItem(item);
        FrameScript_SignalEvent(SCRIPT_EVENT_SOCKET_INFO_UPDATE, nullptr);
    } else {
        FrameScript_SignalEvent(SCRIPT_EVENT_SOCKET_INFO_CLOSE, nullptr);
    }
}

// VERIFY: 21c9b3eb manual
// OFFSET: 0x005C4780
int32_t CGItemSocketInfo::SetGem(uint32_t slot, WOWGUID item, WOWGUID container, uint8_t containerSlot) {
    if (slot >= MAX_NUM_SOCKETS || !CGItemSocketInfo::m_socketItem || !CGItemSocketInfo::m_socketItemStats) {
        return 0;
    }

    if (!item) {
        CGItemSocketInfo::m_gemItems[slot] = WOWGUID();
        FrameScript_SignalEvent(SCRIPT_EVENT_SOCKET_INFO_UPDATE, nullptr);
        return 1;
    }

    CGItem_C* gem = static_cast<CGItem_C*>(ClntObjMgrObjectPtr(item, TYPE_ITEM, __FILE__, __LINE__));

    if (!gem) {
        return 0;
    }

    WOWGUID none = WOWGUID();
    ItemStats_C* stats = g_itemDBCache.GetRecord(gem->m_obj->m_entryID, none, nullptr, nullptr, false);

    if (!stats || !stats->m_gemProperties) {
        return 0;
    }

    ItemStats_C* socketStats = CGItemSocketInfo::m_socketItemStats;
    GemPropertiesRec* properties = g_gemPropertiesDB.GetRecord(stats->m_gemProperties);
    uint32_t meta;

    if (!properties || (meta = socketStats->m_socketColor[slot] & SOCKET_COLOR_META) == (properties->m_type & SOCKET_COLOR_META)) {
        CGItemSocketInfo::m_gemItems[slot] = item;
        CGItemSocketInfo::m_gemItemContainer[slot] = container;
        CGItemSocketInfo::m_gemContainerSlot[slot] = containerSlot;
        FrameScript_SignalEvent(SCRIPT_EVENT_SOCKET_INFO_UPDATE, nullptr);
        return 1;
    }

    if (meta) {
        CGGameUI::DisplayError(ERR_SOCKETING_REQUIRES_META_GEM);
        return 0;
    }

    CGGameUI::DisplayError(ERR_SOCKETING_META_GEM_ONLY_IN_METASLOT);
    return 0;
}

// VERIFY: c7291b92 manual
// OFFSET: 0x005C48D0
int32_t CGItemSocketInfo::GemMatchesSocket(const ItemStats_C* item, const ItemStats_C* gem, int32_t socket) {
    if (!item || !gem) {
        return 0;
    }

    uint32_t color = item->m_socketColor[socket];

    if (!color) {
        return 1;
    }

    GemPropertiesRec* properties = g_gemPropertiesDB.GetRecord(gem->m_gemProperties);

    if (!properties) {
        return 0;
    }

    int32_t type = properties->m_type;
    int32_t match = 0;

    if ((type & SOCKET_COLOR_META) && (color & SOCKET_COLOR_META)) {
        match = 1;
    }

    if ((type & SOCKET_COLOR_RED) && (color & SOCKET_COLOR_RED)) {
        match = 1;
    }

    if ((type & SOCKET_COLOR_YELLOW) && (color & SOCKET_COLOR_YELLOW)) {
        match = 1;
    }

    if ((type & SOCKET_COLOR_BLUE) && (color & SOCKET_COLOR_BLUE)) {
        return 1;
    }

    return match;
}

// VERIFY: d9030c33 auto
// OFFSET: 0x005C4470
void CGItemSocketInfo::GetGemItemForSlot(uint32_t slot, WOWGUID& item, WOWGUID& container, uint8_t& containerSlot) {
    if (slot >= MAX_NUM_SOCKETS) {
        item = WOWGUID();
        container = WOWGUID();
        containerSlot = 0;
    } else {
        item = CGItemSocketInfo::m_gemItems[slot];
        container = CGItemSocketInfo::m_gemItemContainer[slot];
        containerSlot = CGItemSocketInfo::m_gemContainerSlot[slot];
    }
}

// VERIFY: fddce4cd auto
// OFFSET: 0x005C44D0
void EnchantItemCacheCallback(int32_t id, const WOWGUID& guid, void* param, bool success) {
    if (success) {
        FrameScript_SignalEvent(SCRIPT_EVENT_SOCKET_INFO_UPDATE, nullptr);
    }
}

// VERIFY: 147f3731 auto
// OFFSET: 0x005C44F0
void CGItemSocketInfo::EnterWorld() {
    CGItemSocketInfo::m_socketItem = WOWGUID{ 0 };
    CGItemSocketInfo::m_socketItemStats = nullptr;
    CGItemSocketInfo::m_gemItems[0] = WOWGUID{ 0 };
    CGItemSocketInfo::m_gemItems[1] = WOWGUID{ 0 };
    CGItemSocketInfo::m_gemItems[2] = WOWGUID{ 0 };
    CGItemSocketInfo::m_gemItemContainer[0] = WOWGUID{ 0 };
    CGItemSocketInfo::m_gemItemContainer[1] = WOWGUID{ 0 };
    CGItemSocketInfo::m_gemItemContainer[2] = WOWGUID{ 0 };
    memset(CGItemSocketInfo::m_gemContainerSlot, 0, sizeof(CGItemSocketInfo::m_gemContainerSlot));
}

// VERIFY: a44ae1bf manual
// OFFSET: 0x005C4970
bool CGItemSocketInfo::IsSocketItemBoundTradeable() {
    CGItem_C* item = static_cast<CGItem_C*>(ClntObjMgrObjectPtr(CGItemSocketInfo::m_socketItem, TYPE_ITEM, __FILE__, __LINE__));

    if (!item) {
        return false;
    }

    return item->IsBound() && !item->IsBoundForTrade();
}

// VERIFY: 53eae933 manual
// OFFSET: 0x005C4FF0
void CGItemSocketInfo::Accept() {
    if (!CGItemSocketInfo::m_socketItem) {
        return;
    }

    int32_t count = 0;
    CDataStore msg;
    msg.Put(static_cast<uint32_t>(CMSG_SOCKET_GEMS));
    msg.Put(CGItemSocketInfo::m_socketItem.m_guid);

    for (uint32_t i = 0; i < MAX_NUM_SOCKETS; i++) {
        if (CGItemSocketInfo::m_gemItems[i]) {
            count++;
        }

        msg.Put(CGItemSocketInfo::m_gemItems[i].m_guid);
    }

    if (count) {
        msg.Finalize();
        ClientServices::Send2(&msg);
    }
}

// VERIFY: 5ccf6cd7 manual
// OFFSET: 0x005C50E0
bool CGItemSocketInfo::IsSocketItemRefundable() {
    CGItem_C* item = static_cast<CGItem_C*>(ClntObjMgrObjectPtr(CGItemSocketInfo::m_socketItem, TYPE_ITEM, __FILE__, __LINE__));

    if (!item) {
        return false;
    }

    CGItem_C::ItemPurchaseData* purchase = item->m_itemPurchaseData;

    if (!purchase || item->HasEnchantments()) {
        return false;
    }

    CGPlayer_C* player = ClntObjMgrGetActivePlayerObj();
    return static_cast<int32_t>(purchase->m_purchasePlayedTime + CGItem_C::ItemPurchaseData::REFUND_PERIOD_SECONDS - player->GetPlayedTime()) > 0;
}

// VERIFY: 47e2ebf9 auto
// OFFSET: 0x005C4EE0
void CGItemSocketInfo::LeaveWorld() {
    CGItemSocketInfo::SetItem(WOWGUID{ 0 });
}

// VERIFY: e9a41a83 auto
// OFFSET: 0x005C4EF0
void CGItemSocketInfo::UpdateItem(WOWGUID item) {
    CGPlayer_C* player = ClntObjMgrGetActivePlayerObj();

    if (player) {
        player->CountEquippedGems();
    }

    if (item == CGItemSocketInfo::m_socketItem) {
        FrameScript_SignalEvent(SCRIPT_EVENT_SOCKET_INFO_UPDATE, nullptr);
    }
}

// VERIFY: db24a767 manual
// OFFSET: 0x005C4F40
void CGItemSocketInfo::RemoveItem(WOWGUID item) {
    if (item == CGItemSocketInfo::m_socketItem) {
        CGItemSocketInfo::SetItem(WOWGUID{ 0 });
        return;
    }

    for (uint32_t i = 0; i < MAX_NUM_SOCKETS; i++) {
        if (item == CGItemSocketInfo::m_gemItems[i]) {
            if (CGItemSocketInfo::m_socketItem.m_guid && CGItemSocketInfo::m_socketItemStats) {
                CGItemSocketInfo::m_gemItems[i] = WOWGUID{ 0 };
                FrameScript_SignalEvent(SCRIPT_EVENT_SOCKET_INFO_UPDATE, nullptr);
            }

            break;
        }
    }

    CGPlayer_C* player = ClntObjMgrGetActivePlayerObj();

    if (player) {
        player->CountEquippedGems();
    }
}

// VERIFY: 1a1201d8 manual
// OFFSET: 0x005C4550
static int32_t Script_GetSocketTypes(lua_State* L) {
    if (!lua_isnumber(L, 1)) {
        luaL_error(L, "Usage: GetSocketType(index)");
        return 0;
    }

    lua_checkstack(L, 4);
    ItemStats_C* stats = CGItemSocketInfo::m_socketItemStats;
    int32_t count = 0;
    double index = lua_tonumber(L, 1);

    if (!stats) {
        return 0;
    }

    uint32_t color = stats->m_socketColor[static_cast<int32_t>(index - 1)];

    for (uint32_t i = 0; i < NUM_SOCKET_COLORS; i++) {
        if ((1 << i) & color) {
            lua_pushstring(L, s_socketColorNames[i]);
            count++;
        }
    }

    if (!count) {
        lua_pushstring(L, "Socket");
        return 1;
    }

    return count;
}

// VERIFY: 9f9025ab auto
// OFFSET: 0x005C49C0
static int32_t Script_CloseSocketInfo(lua_State* L) {
    CGItemSocketInfo::SetItem(WOWGUID());
    return 0;
}

// VERIFY: 8b10c08e manual
// OFFSET: 0x005C49D0
static int32_t Script_GetSocketItemInfo(lua_State* L) {
    CGItem_C* item = static_cast<CGItem_C*>(ClntObjMgrObjectPtr(CGItemSocketInfo::m_socketItem, TYPE_ITEM, __FILE__, __LINE__));
    ItemStats_C* stats = CGItemSocketInfo::m_socketItemStats;

    if (!item || !stats) {
        lua_pushnil(L);
        lua_pushnil(L);
        lua_pushnumber(L, 0.0);
        return 3;
    }

    char name[256];
    item->GetFullItemName(name, sizeof(name));
    lua_pushstring(L, name);
    char texture[260];
    CGItem_C::GetInventoryArtPath(texture, sizeof(texture), stats->m_displayId);
    lua_pushstring(L, texture);
    lua_pushnumber(L, stats->m_inventoryType ? static_cast<int32_t>(stats->m_quality) : -1);
    return 3;
}

// VERIFY: a804a8d5 manual
// OFFSET: 0x005C4AF0
static int32_t Script_GetNumSockets(lua_State* L) {
    int32_t count = 0;
    CGItem_C* item = static_cast<CGItem_C*>(ClntObjMgrObjectPtr(CGItemSocketInfo::m_socketItem, TYPE_ITEM, __FILE__, __LINE__));

    if (item) {
        count = item->GetNumSockets();
    }

    lua_pushnumber(L, count);
    return 1;
}

// VERIFY: 72d8ccd8 auto
// OFFSET: 0x005C4B60
static int32_t Script_GetNewSocketInfo(lua_State* L) {
    if (!lua_isnumber(L, 1)) {
        luaL_error(L, "Usage: GetNewSocketInfo(index)");
        return 0;
    }

    double number = lua_tonumber(L, 1);
    uint32_t index = static_cast<int32_t>(number) - 1;
    WOWGUID guid = index >= MAX_NUM_SOCKETS ? WOWGUID() : CGItemSocketInfo::m_gemItems[index];
    CGItem_C* gem = static_cast<CGItem_C*>(ClntObjMgrObjectPtr(guid, TYPE_ITEM, __FILE__, __LINE__));
    ItemStats_C* stats = nullptr;

    if (gem) {
        WOWGUID none = WOWGUID();
        stats = g_itemDBCache.GetRecord(gem->m_obj->m_entryID, none, nullptr, nullptr, false);
    }

    if (!stats) {
        lua_pushnil(L);
        lua_pushnil(L);
        lua_pushnil(L);
        return 3;
    }

    char name[256];
    CGItem_C::BuildItemName(name, sizeof(name), gem->m_obj->m_entryID, 0);
    lua_pushstring(L, name);
    char texture[260];
    CGItem_C::GetInventoryArtPath(texture, sizeof(texture), stats->m_displayId);
    lua_pushstring(L, texture);

    if (CGItemSocketInfo::GemMatchesSocket(CGItemSocketInfo::m_socketItemStats, stats, static_cast<int32_t>(number - 1))) {
        lua_pushnumber(L, 1.0);
    } else {
        lua_pushnil(L);
    }

    return 3;
}

// VERIFY: e0a7f1d2 auto
// OFFSET: 0x005C4D10
static int32_t Script_GetNewSocketLink(lua_State* L) {
    if (!lua_isnumber(L, 1)) {
        luaL_error(L, "Usage: GetNewSocketLink(index)");
        return 0;
    }

    uint32_t index = static_cast<int32_t>(lua_tonumber(L, 1)) - 1;
    WOWGUID guid = index >= MAX_NUM_SOCKETS ? WOWGUID() : CGItemSocketInfo::m_gemItems[index];
    CGItem_C* gem = static_cast<CGItem_C*>(ClntObjMgrObjectPtr(guid, TYPE_ITEM, __FILE__, __LINE__));

    if (!gem) {
        return 0;
    }

    lua_pushstring(L, CGTooltip::GetItemHyperlinkString(gem));
    return 1;
}

// VERIFY: a71e7c4d auto
// OFFSET: 0x005C4DC0
static int32_t Script_ClickSocketButton(lua_State* L) {
    if (!lua_isnumber(L, 1)) {
        luaL_error(L, "Usage: ClickSocketButton(index)");
        return 0;
    }

    WOWGUID cursorItem;
    WOWGUID cursorContainer;
    uint32_t cursorSlot;
    CGGameUI::GetCursorItem(cursorItem, cursorContainer, cursorSlot);
    double number = lua_tonumber(L, 1);
    WOWGUID gem;
    WOWGUID container;
    uint8_t containerSlot;
    CGItemSocketInfo::GetGemItemForSlot(static_cast<int32_t>(number - 1), gem, container, containerSlot);

    if (CGItemSocketInfo::SetGem(static_cast<int32_t>(number - 1), cursorItem, cursorContainer, static_cast<uint8_t>(cursorSlot))) {
        CGGameUI::ClearCursor(0, 1);

        if (gem) {
            CGGameUI::SetCursorItem(gem, container, containerSlot, 1, 0, 1);
        }
    }

    return 0;
}

// VERIFY: f8fecfce auto
// OFFSET: 0x005C4EA0
static int32_t Script_GetSocketItemBoundTradeable(lua_State* L) {
    if (CGItemSocketInfo::IsSocketItemBoundTradeable()) {
        lua_pushnumber(L, 1.0);
    } else {
        lua_pushnil(L);
    }

    return 1;
}

// VERIFY: fe2649ac manual
// OFFSET: 0x005C5160
static int32_t Script_GetExistingSocketInfo(lua_State* L) {
    if (!lua_isnumber(L, 1)) {
        luaL_error(L, "Usage: GetExistingSocketInfo(index)");
        return 0;
    }

    uint32_t index = static_cast<int32_t>(lua_tonumber(L, 1)) - 1;
    CGItem_C* item = static_cast<CGItem_C*>(ClntObjMgrObjectPtr(CGItemSocketInfo::m_socketItem, TYPE_ITEM, __FILE__, __LINE__));
    SpellItemEnchantmentRec* enchant;
    ItemStats_C* stats;

    if (!item || index >= MAX_NUM_SOCKETS || !(enchant = g_spellItemEnchantmentDB.GetRecord(item->GetEnchantmentId(CGItemData::ENCHANTMENT_SLOT::SOCKET_1 + index))) || !enchant->m_srcItemID) {
        lua_pushnil(L);
        lua_pushnil(L);
        lua_pushnil(L);
        return 3;
    }

    WOWGUID none = WOWGUID();
    stats = g_itemDBCache.GetRecord(enchant->m_srcItemID, none, &EnchantItemCacheCallback, nullptr, false);

    if (!stats) {
        lua_pushnil(L);
        lua_pushnil(L);
        lua_pushnil(L);
        return 3;
    }

    char name[256];
    CGItem_C::BuildItemName(name, sizeof(name), enchant->m_srcItemID, 0);
    lua_pushstring(L, name);
    char texture[260];
    CGItem_C::GetInventoryArtPath(texture, sizeof(texture), stats->m_displayId);
    lua_pushstring(L, texture);

    if (CGItemSocketInfo::GemMatchesSocket(CGItemSocketInfo::m_socketItemStats, stats, index)) {
        lua_pushnumber(L, 1.0);
    } else {
        lua_pushnil(L);
    }

    return 3;
}

// VERIFY: 9ac18b99 manual
// OFFSET: 0x005C5340
static int32_t Script_GetExistingSocketLink(lua_State* L) {
    if (!lua_isnumber(L, 1)) {
        luaL_error(L, "Usage: GetExistingSocketLink(index)");
        return 0;
    }

    uint32_t index = static_cast<int32_t>(lua_tonumber(L, 1)) - 1;
    CGItem_C* item = static_cast<CGItem_C*>(ClntObjMgrObjectPtr(CGItemSocketInfo::m_socketItem, TYPE_ITEM, __FILE__, __LINE__));

    if (!item || index >= MAX_NUM_SOCKETS) {
        return 0;
    }

    SpellItemEnchantmentRec* enchant = g_spellItemEnchantmentDB.GetRecord(item->GetEnchantmentId(CGItemData::ENCHANTMENT_SLOT::SOCKET_1 + index));

    if (!enchant || !enchant->m_srcItemID) {
        return 0;
    }

    WOWGUID none = WOWGUID();
    ItemStats_C* stats = g_itemDBCache.GetRecord(enchant->m_srcItemID, none, &EnchantItemCacheCallback, nullptr, false);

    if (!stats) {
        return 0;
    }

    lua_pushstring(L, CGTooltip::GetItemHyperlinkString(enchant->m_srcItemID, stats->m_quality, 0, 0, 0));
    return 1;
}

// VERIFY: 7682de23 auto
// OFFSET: 0x005C5460
static int32_t Script_AcceptSockets(lua_State* L) {
    CGItemSocketInfo::Accept();
    return 0;
}

// VERIFY: d70d72a5 auto
// OFFSET: 0x005C5470
static int32_t Script_GetSocketItemRefundable(lua_State* L) {
    if (CGItemSocketInfo::IsSocketItemRefundable()) {
        lua_pushnumber(L, 1.0);
    } else {
        lua_pushnil(L);
    }

    return 1;
}

// STATIC: 0x00AD0568
static FrameScript_Method s_ScriptFunctions[] = {
    { "CloseSocketInfo", &Script_CloseSocketInfo },
    { "GetSocketItemInfo", &Script_GetSocketItemInfo },
    { "GetNumSockets", &Script_GetNumSockets },
    { "GetExistingSocketInfo", &Script_GetExistingSocketInfo },
    { "GetExistingSocketLink", &Script_GetExistingSocketLink },
    { "GetNewSocketInfo", &Script_GetNewSocketInfo },
    { "GetNewSocketLink", &Script_GetNewSocketLink },
    { "ClickSocketButton", &Script_ClickSocketButton },
    { "AcceptSockets", &Script_AcceptSockets },
    { "GetSocketTypes", &Script_GetSocketTypes },
    { "GetSocketItemRefundable", &Script_GetSocketItemRefundable },
    { "GetSocketItemBoundTradeable", &Script_GetSocketItemBoundTradeable },
};

// VERIFY: 16788a4d auto
// OFFSET: 0x005C4630
void ItemSocketInfoRegisterScriptFunctions() {
    for (uint32_t i = 0; i < sizeof(s_ScriptFunctions) / sizeof(s_ScriptFunctions[0]); i++) {
        FrameScript_RegisterFunction(s_ScriptFunctions[i].name, s_ScriptFunctions[i].method);
    }
}

// VERIFY: 36e53fbb auto
// OFFSET: 0x005C4660
void ItemSocketInfoUnregisterScriptFunctions() {
    for (uint32_t i = 0; i < sizeof(s_ScriptFunctions) / sizeof(s_ScriptFunctions[0]); i++) {
        FrameScript_UnregisterFunction(s_ScriptFunctions[i].name);
    }
}
