#include "ItemTextFrame.h"
#include "Engine/Source/FrameScript/FrameScript.h"
#include "Engine/Source/Storm/H/storm.h"
#include "WoW/Source/DB/DBClient/DBCacheInstances.h"
#include "WoW/Source/Object/Item.h"
#include "WoW/Source/Object/ItemStats.h"
#include "WoW/Source/Object/ItemTextCache.h"
#include "WoW/Source/Object/PageTextCache.h"
#include "WoW/Source/Object/ObjectClient/Bag_C.h"
#include "WoW/Source/Object/ObjectClient/GameObject_C.h"
#include "WoW/Source/Object/ObjectClient/Item_C.h"
#include "WoW/Source/Object/ObjectClient/Player_C.h"
#include "WoW/Source/ObjectMgrClient/ObjectMgrClient.h"
#include "WoW/Source/Ui/ChatFrame.h"
#include "WoW/Source/Ui/GameUI.h"
#include "WoW/Source/Ui/ScriptEvents.h"
#include <cstdint>
#include "Engine/Source/FrameScript/FrameScript_Object.h"
#include "Engine/Source/lua-5.1/src/lua.h"
#include "WoW/Source/Object/ObjectClient/Object_C.h"
#include "WoW/Source/DB/DBClient/DBClient.h"
#include "WoW/Source/DB/Rec/PageTextMaterialRec.h"
#include "WoW/Source/Game/GameClient/NameCache.h"

// STATIC: 0x00BFC948
WOWGUID CGItemText::m_itemGUID;

// STATIC: 0x00BFC940
uint32_t CGItemText::m_currentPage;

// STATIC: 0x00BFA9F8
uint8_t CGItemText::m_hasItemText;

// STATIC: 0x00BFAA00
char CGItemText::m_text[8000];

// STATIC: 0x00BFC958
TSGrowableArray<int32_t> CGItemText::m_pages;

// OFFSET: 0x005EEB70
// Empty in 3.3.5. 0.9.1 reference: CGItemText::EnterWorld (0x00343C40), empty there too.
void CGItemText::EnterWorld() {
}

// VERIFY: 6900c62a manual
// OFFSET: 0x00589DC0
void CGItemText::InitializeGame() {
    CGItemText::m_itemGUID.m_guid = 0;
    CGItemText::m_hasItemText = 0;
    CGItemText::m_currentPage = 0;
    CGItemText::m_pages.SetCount(2);
    CGItemText::m_pages[0] = 0;
    CGItemText::m_pages[1] = 0;
    CGItemText::m_text[0] = '\0';
}

// VERIFY: 954655b8 auto
// OFFSET: 0x00589E50
void CGItemText::ShutdownGame() {
    CGItemText::m_pages.Clear();
}

// VERIFY: c412497c manual
// OFFSET: 0x00589E90
void CGItemText::DisplayText(const WOWGUID& guid, int32_t translate) {
    if (CGItemText::m_itemGUID != guid) {
        return;
    }

    CGObject_C* object = ClntObjMgrObjectPtr(guid, TYPE_OBJECT, __FILE__, __LINE__);

    if (!object) {
        return;
    }

    if (CGItemText::m_hasItemText) {
        WOWGUID objectGuid = object->m_obj->m_guid;
        ItemTextCache_C* text = g_itemTextDBCache.GetRecord(CGItemText::m_itemGUID.m_guid, objectGuid, CGItemText::ItemTextCallback, nullptr, false);

        if (text) {
            WOWGUID player = ClntObjMgrGetActivePlayer();
            QuestParserParseText(text->m_text, CGItemText::m_text, sizeof(CGItemText::m_text), player, nullptr, 0);
            ProfanityFilter(CGItemText::m_text, false, false);
            FrameScript_SignalEvent(SCRIPT_EVENT_ITEM_TEXT_READY, nullptr);
        }

        return;
    }

    WOWGUID objectGuid = object->m_obj->m_guid;
    PageTextCache_C* page = g_pageTextCache.GetRecord(CGItemText::m_pages.m_data[CGItemText::m_currentPage], objectGuid, CGItemText::ItemTextCallback, nullptr, false);

    if (!page) {
        return;
    }

    if (CGItemText::m_pages.m_count == CGItemText::m_currentPage + 2) {
        CGItemText::m_pages.SetCount(2 * CGItemText::m_pages.m_count);
    }

    CGItemText::m_pages.m_data[CGItemText::m_currentPage + 1] = page->m_nextPage;
    char buffer[4000];
    WOWGUID player = ClntObjMgrGetActivePlayer();
    QuestParserParseText(page->m_text, buffer, sizeof(buffer), player, nullptr, 0);

    if (object->IsA(TYPE_ITEM)) {
        if (static_cast<CGItem_C*>(object)->m_item->m_itemFieldFlags & ITEM_DYNAMIC_FLAGS::ITEM_DFLAG_TRANSLATED) {
            SStrCopy(CGItemText::m_text, buffer, sizeof(CGItemText::m_text));
        } else {
            WOWGUID none = WOWGUID();
            ItemStats_C* stats = g_itemDBCache.GetRecord(object->m_obj->m_entryID, none, nullptr, nullptr, false);
            STORM_ASSERT(stats);
            uint32_t skill = 0;

            if (translate) {
                CGPlayer_C* activePlayer = ClntObjMgrGetActivePlayerObj();

                if (activePlayer) {
                    activePlayer->GetLanguageSkill(stats->m_languageId, skill);
                }
            }

            CGChat::TranslateMessage(stats->m_languageId, skill, buffer, CGItemText::m_text, sizeof(CGItemText::m_text), 1, 1);
        }
    } else if (object->IsA(TYPE_GAMEOBJECT)) {
        int32_t language = static_cast<CGGameObject_C*>(object)->GetPageTextLanguage();
        uint32_t skill = 0;

        if (translate) {
            CGPlayer_C* activePlayer = ClntObjMgrGetActivePlayerObj();

            if (activePlayer) {
                activePlayer->GetLanguageSkill(language, skill);
            }
        }

        CGChat::TranslateMessage(language, skill, buffer, CGItemText::m_text, sizeof(CGItemText::m_text), 1, 1);
    }

    FrameScript_SignalEvent(SCRIPT_EVENT_ITEM_TEXT_READY, nullptr);
}

// VERIFY: 71021321 manual
// OFFSET: 0x0058A1A0
void CGItemText::SetItem(const WOWGUID& guid, BOOL refresh) {
    if (guid != CGItemText::m_itemGUID) {
        CGGameUI::ClearInteractTarget(CGItemText::m_itemGUID, 0);
        CGItemText::m_itemGUID = guid;
        CGItemText::m_hasItemText = 0;
        CGItemText::m_currentPage = 0;
        CGItemText::m_pages.m_data[0] = 0;
        CGItemText::m_pages.m_data[1] = 0;
        CGItemText::m_text[0] = '\0';

        if (!CGItemText::m_itemGUID) {
            FrameScript_SignalEvent(SCRIPT_EVENT_ITEM_TEXT_CLOSED, nullptr);
            return;
        }
    } else if (!refresh && guid) {
        CGGameUI::ClearInteractTarget(CGItemText::m_itemGUID, 0);
        FrameScript_SignalEvent(SCRIPT_EVENT_ITEM_TEXT_CLOSED, nullptr);
        return;
    }

    CGObject_C* object = ClntObjMgrObjectPtr(guid, TYPE_OBJECT, __FILE__, __LINE__);

    if (!object) {
        CGItemText::m_itemGUID = WOWGUID();
        return;
    }

    int32_t page = object->GetPageTextID(CGItemText::ItemTextCallback);
    bool hasText = object->IsA(TYPE_ITEM) && (static_cast<CGItem_C*>(object)->m_item->m_itemFieldFlags & ITEM_DYNAMIC_FLAGS::ITEM_DFLAG_HAS_ITEM_TEXT);
    CGItemText::m_hasItemText = hasText;

    if (!page && !hasText) {
        return;
    }

    CGItemText::m_pages.m_data[0] = page;
    WOWGUID objectGuid = object->m_obj->m_guid;
    void* record;

    if (page) {
        record = g_pageTextCache.GetRecord(CGItemText::m_pages.m_data[CGItemText::m_currentPage], objectGuid, CGItemText::ItemTextCallback, nullptr, false);
    } else {
        record = g_itemTextDBCache.GetRecord(CGItemText::m_itemGUID.m_guid, objectGuid, CGItemText::ItemTextCallback, nullptr, false);
    }

    if (!record) {
        return;
    }

    CGGameUI::SetInteractTarget(guid);
    FrameScript_SignalEvent(SCRIPT_EVENT_ITEM_TEXT_BEGIN, nullptr);

    if (!object->IsA(TYPE_ITEM) || CGItemText::m_hasItemText || (static_cast<CGItem_C*>(object)->m_item->m_itemFieldFlags & ITEM_DYNAMIC_FLAGS::ITEM_DFLAG_TRANSLATED)) {
        CGItemText::DisplayText(guid, 1);
        return;
    }

    CGPlayer_C* player = ClntObjMgrGetActivePlayerObj();

    if (!player) {
        return;
    }

    CGItem_C* container = static_cast<CGItem_C*>(ClntObjMgrObjectPtr(static_cast<CGItem_C*>(object)->m_item->m_itemFieldContained, TYPE_OBJECT, __FILE__, __LINE__));

    if (!container) {
        return;
    }

    int32_t slot = container->GetBag()->FindItemSlot(object->m_obj->m_guid);

    if (slot >= 0) {
        player->ReadItem(static_cast<CGItem_C*>(object)->m_item->m_itemFieldContained, slot);
    }
}

// VERIFY: 300c9002 auto
// OFFSET: 0x0058A450
void CGItemText::ItemTextCallback(int32_t id, const WOWGUID& guid, void* param, bool success) {
    if (success && CGItemText::m_itemGUID == guid) {
        CGItemText::SetItem(guid, 1);
    }
}

// VERIFY: d0e6f233 auto
// OFFSET: 0x0058A430
void CGItemText::LeaveWorld() {
    CGItemText::SetItem(WOWGUID{ 0 }, 0);
}

// VERIFY: d3517090 auto
// OFFSET: 0x00589B50
static int32_t Script_ItemTextGetPage(lua_State* L) {
    lua_pushnumber(L, CGItemText::m_currentPage + 1);
    return 1;
}

// VERIFY: ad27c4fc manual
// OFFSET: 0x00589C40
static int32_t Script_ItemTextGetItem(lua_State* L) {
    const char* name = nullptr;
    CGObject_C* object = ClntObjMgrObjectPtr(CGItemText::m_itemGUID, TYPE_OBJECT, __FILE__, __LINE__);

    if (object) {
        name = object->GetObjectName();
    }

    lua_pushstring(L, name);
    return 1;
}

// VERIFY: 4f9393fe auto
// OFFSET: 0x00589B90
static int32_t Script_ItemTextGetText(lua_State* L) {
    lua_pushstring(L, CGItemText::m_text);
    return 1;
}

// VERIFY: 8b69700f auto
// OFFSET: 0x00589D70
static int32_t Script_ItemTextHasNextPage(lua_State* L) {
    if (CGItemText::m_hasItemText || !CGItemText::m_pages.m_data[CGItemText::m_currentPage + 1]) {
        lua_pushnil(L);
        return 1;
    }

    lua_pushnumber(L, 1.0);
    return 1;
}

// VERIFY: debaf905 manual
// OFFSET: 0x0058A480
static int32_t Script_ItemTextGetCreator(lua_State* L) {
    CGItem_C* item = static_cast<CGItem_C*>(ClntObjMgrObjectPtr(CGItemText::m_itemGUID, TYPE_ITEM, __FILE__, __LINE__));
    NameCache* name;

    if (item && item->m_item->m_itemFieldCreator && (name = g_nameDBCache.GetRecord(item->m_item->m_itemFieldCreator.m_guid, item->m_obj->m_guid, CGItemText::ItemTextCallback, nullptr, false))) {
        lua_pushstring(L, name->m_name);
        return 1;
    }

    lua_pushnil(L);
    return 1;
}

// VERIFY: eebcc62e manual
// OFFSET: 0x00589C90
static int32_t Script_ItemTextGetMaterial(lua_State* L) {
    CGObject_C* object = ClntObjMgrObjectPtr(CGItemText::m_itemGUID, TYPE_OBJECT, __FILE__, __LINE__);

    if (object) {
        int32_t material;

        if (object->IsA(TYPE_ITEM)) {
            WOWGUID none = WOWGUID();
            ItemStats_C* stats = g_itemDBCache.GetRecord(object->m_obj->m_entryID, none, nullptr, nullptr, false);

            if (!stats) {
                lua_pushnil(L);
                return 1;
            }

            material = stats->m_pageMaterial;
        } else if (object->IsA(TYPE_GAMEOBJECT)) {
            material = static_cast<CGGameObject_C*>(object)->GetPageTextMaterial();
        } else {
            lua_pushnil(L);
            return 1;
        }

        if (material > 0) {
            PageTextMaterialRec* rec = g_pageTextMaterialDB.GetRecord(material);

            if (rec) {
                lua_pushstring(L, rec->m_name);
                return 1;
            }
        }
    }

    lua_pushnil(L);
    return 1;
}

// VERIFY: 68986f5f manual
// OFFSET: 0x0058A110
static int32_t Script_ItemTextPrevPage(lua_State* L) {
    if (CGItemText::m_itemGUID && !CGItemText::m_hasItemText && CGItemText::m_currentPage) {
        CGItemText::m_currentPage--;
        CGItemText::DisplayText(CGItemText::m_itemGUID, 1);
    }

    return 0;
}

// VERIFY: 97ca59f6 auto
// OFFSET: 0x0058A150
static int32_t Script_ItemTextNextPage(lua_State* L) {
    if (CGItemText::m_itemGUID && !CGItemText::m_hasItemText && CGItemText::m_pages.m_data[CGItemText::m_currentPage + 1] > 0) {
        CGItemText::m_currentPage++;
        CGItemText::DisplayText(CGItemText::m_itemGUID, 1);
    }

    return 0;
}

// VERIFY: 0804cf2f auto
// OFFSET: 0x0058A400
static int32_t Script_CloseItemText(lua_State* L) {
    WOWGUID none = WOWGUID();
    CGItemText::SetItem(none, 0);
    return 0;
}

// STATIC: 0x00ACEEC0
static FrameScript_Method s_ScriptFunctions[] = {
    { "ItemTextGetItem", &Script_ItemTextGetItem },
    { "ItemTextGetCreator", &Script_ItemTextGetCreator },
    { "ItemTextGetMaterial", &Script_ItemTextGetMaterial },
    { "ItemTextGetPage", &Script_ItemTextGetPage },
    { "ItemTextGetText", &Script_ItemTextGetText },
    { "ItemTextHasNextPage", &Script_ItemTextHasNextPage },
    { "ItemTextPrevPage", &Script_ItemTextPrevPage },
    { "ItemTextNextPage", &Script_ItemTextNextPage },
    { "CloseItemText", &Script_CloseItemText },
};

// VERIFY: 65411387 auto
// OFFSET: 0x00589BB0
void ItemTextRegisterScriptFunctions() {
    for (uint32_t i = 0; i < sizeof(s_ScriptFunctions) / sizeof(s_ScriptFunctions[0]); i++) {
        FrameScript_RegisterFunction(s_ScriptFunctions[i].name, s_ScriptFunctions[i].method);
    }
}

// VERIFY: 7b892804 auto
// OFFSET: 0x00589BE0
void ItemTextUnregisterScriptFunctions() {
    for (uint32_t i = 0; i < sizeof(s_ScriptFunctions) / sizeof(s_ScriptFunctions[0]); i++) {
        FrameScript_UnregisterFunction(s_ScriptFunctions[i].name);
    }
}
