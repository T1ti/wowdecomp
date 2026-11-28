#include "RealmList.h"
#include <cmath>
#include <cstdlib>
#include <new>
#include "Engine/Source/FrameScript/FrameScript.h"
#include "Engine/Source/Storm/H/storm.h"
#include "WoW/Source/DB/DBClient/DBClient.h"
#include "WoW/Source/Glue/Types.h"
#include "WoW/Source/WowServices/Types.h"
#include "WoW/Source/WowSvcs/WowSvcsClient/ClientServices.h"
#include <cstdint>
#include "Engine/Source/BlizzardCore/SFile2-Core.h"
#include "Engine/Source/FrameScript/FrameScript_Object.h"
#include "Engine/Source/FrameXML/LoadXML.h"
#include "Engine/Source/lua-5.1/src/lauxlib.h"
#include "Engine/Source/lua-5.1/src/lua.h"
#include "WoW/Source/Client.h"
#include "WoW/Source/Glue/CGlueMgr.h"
#include "WoW/Source/WowServices/Login.h"
#include "Engine/Source/Tempest/CMath.h"

// STATIC: 0x00AC4188
int32_t CRealmList::m_selectedCategory = -1;

// STATIC: 0x00AC418C
int32_t CRealmList::m_preferredCategory = -1;

// STATIC: 0x00B6B0BC
float CRealmList::m_avgLoad;

// STATIC: 0x00B6B0C0
float CRealmList::m_stdDevLoad;

// STATIC: 0x00B6B09C
RealmSortCriterion CRealmList::m_sortCriteria[NUM_REALM_SORT_CRITERIA];

// STATIC: 0x00B6B0C4
TSFixedArray<RealmCategory*> CRealmList::m_categories;

// VERIFY: 430ef903 auto
// OFFSET: 0x004DE5B0
float GetRealmPopulation(REALM_INFO* realm) {
    if (realm->flags & REALM_FLAG_FULL) {
        return 2.0f;
    }

    if (realm->flags & REALM_FLAG_RECOMMENDED) {
        return -3.0f;
    }

    if (realm->flags & REALM_FLAG_NEW_PLAYERS) {
        return -2.0f;
    }

    if (CRealmList::m_avgLoad - CRealmList::m_stdDevLoad > realm->population) {
        return -1.0f;
    }

    if (CRealmList::m_avgLoad + CRealmList::m_stdDevLoad < realm->population) {
        return 1.0f;
    }

    return 0.0f;
}

// VERIFY: 505d0861 manual
// OFFSET: 0x004DE630
int32_t QSortCategory(const void* a, const void* b) {
    REALM_INFO* realm1 = ClientServices::GetRealmInfoByIndex(*static_cast<const uint32_t*>(a));
    REALM_INFO* realm2 = ClientServices::GetRealmInfoByIndex(*static_cast<const uint32_t*>(b));

    if (!realm1 || !realm2) {
        return 0;
    }

    int32_t result = 0;

    for (uint32_t i = 0; i < NUM_REALM_SORT_CRITERIA; i++) {
        switch (CRealmList::m_sortCriteria[i].m_criterion) {
            case REALM_SORT_CHARACTERS: {
                if (!realm1->numCharacters && !realm2->numCharacters) {
                    continue;
                }

                if (realm1->numCharacters == realm2->numCharacters) {
                    SStrSortUTF8I(realm1->realmName, realm2->realmName, STORM_MAX_STR);
                }

                result = realm2->numCharacters < realm1->numCharacters ? -1 : 1;
                break;
            }

            case REALM_SORT_LOAD: {
                float population1 = GetRealmPopulation(realm1);
                float population2 = GetRealmPopulation(realm2);

                if (population1 > population2) {
                    result = 1;
                }

                if (population1 < population2) {
                    result = -1;
                }

                break;
            }

            case REALM_SORT_NAME: {
                result = SStrSortUTF8I(realm1->realmName, realm2->realmName, STORM_MAX_STR);
                break;
            }

            case REALM_SORT_MODE: {
                if (!g_cfg_ConfigsDB.GetNumRecords()) {
                    continue;
                }

                int32_t pvp1 = 0;
                int32_t roleplaying1 = 0;
                int32_t pvp2 = 0;
                int32_t roleplaying2 = 0;

                for (int32_t j = 0; j < g_cfg_ConfigsDB.GetNumRecords(); j++) {
                    Cfg_ConfigsRec* config = j < 0 || j >= g_cfg_ConfigsDB.GetNumRecords() ? nullptr : &g_cfg_ConfigsDB.m_records[j];

                    if (config->m_realmType == realm1->type) {
                        pvp1 = config->m_playerKillingAllowed != 0;
                        roleplaying1 = config->m_roleplaying != 0;
                    }

                    if (config->m_realmType == realm2->type) {
                        pvp2 = config->m_playerKillingAllowed != 0;
                        roleplaying2 = config->m_roleplaying != 0;
                    }
                }

                if (pvp1 == pvp2) {
                    if (roleplaying1 == roleplaying2) {
                        continue;
                    }

                    result = roleplaying1 ? 1 : -1;
                } else if (roleplaying1 == roleplaying2) {
                    result = pvp1 ? 1 : -1;
                } else {
                    result = roleplaying1 ? 1 : -1;
                }

                break;
            }

            default: {
                continue;
            }
        }

        if (!result) {
            continue;
        }

        return CRealmList::m_sortCriteria[i].m_reverse ? -result : result;
    }

    return 0;
}

// VERIFY: da5b20b3 manual
// OFFSET: 0x004DE860
void CRealmList::SortRealms(int32_t criterion) {
    uint32_t i;

    for (i = 0; i < NUM_REALM_SORT_CRITERIA; i++) {
        if (CRealmList::m_sortCriteria[i].m_criterion == criterion) {
            break;
        }
    }

    if (i < NUM_REALM_SORT_CRITERIA) {
        int32_t reverse = CRealmList::m_sortCriteria[i].m_reverse;

        if (!i) {
            reverse = reverse == 0;
        }

        for (uint32_t j = i; j; j--) {
            CRealmList::m_sortCriteria[j] = CRealmList::m_sortCriteria[j - 1];
        }

        CRealmList::m_sortCriteria[0].m_criterion = criterion;
        CRealmList::m_sortCriteria[0].m_reverse = reverse;
    }

    for (uint32_t j = 0; j < CRealmList::m_categories.Count(); j++) {
        qsort(CRealmList::m_categories[j]->m_realms.m_data, CRealmList::m_categories[j]->m_numRealms, sizeof(uint32_t), QSortCategory);
    }

    FrameScript_SignalEvent(GLUE_EVENT_OPEN_REALM_LIST, nullptr);
}

// VERIFY: 173835e2 manual
// OFFSET: 0x004DE910
uint32_t GetCategoryIndex(int32_t visibleIndex) {
    int32_t visible = -1;

    for (int32_t i = 0; i < static_cast<int32_t>(CRealmList::m_categories.Count()); i++) {
        RealmCategory* category = CRealmList::m_categories[i];

        if (category && category->m_numRealms && ++visible == visibleIndex) {
            return i;
        }
    }

    return 0;
}

// VERIFY: 110c6d85 manual
// OFFSET: 0x004DE960
void CRealmList::SetPreferredInfo(int32_t index, int32_t pvp, int32_t roleplaying) {
    uint32_t count = CRealmList::m_categories.Count();

    if (!count) {
        return;
    }

    uint32_t categoryIndex = GetCategoryIndex(index);

    if (categoryIndex > count) {
        categoryIndex = 0;
    }

    CRealmList::m_selectedCategory = categoryIndex;
    CRealmList::m_preferredCategory = CRealmList::m_categories[categoryIndex]->m_category->m_id;

    int32_t fallback = -1;

    for (uint32_t i = 0; i < CRealmList::m_categories[categoryIndex]->m_numRealms; i++) {
        REALM_INFO* realm = ClientServices::GetRealmInfoByIndex(CRealmList::m_categories[categoryIndex]->m_realms[i]);

        if (!realm) {
            continue;
        }

        uint8_t flags = realm->flags;

        if (flags & (REALM_FLAG_INVALID | REALM_FLAG_OFFLINE)) {
            continue;
        }

        if (flags & REALM_FLAG_RECOMMENDED) {
            FrameScript_SignalEvent(GLUE_EVENT_SUGGEST_REALM, "%d%d", index, i + 1);
            return;
        }

        int32_t realmRoleplaying = 0;
        int32_t realmPvp = 0;

        for (int32_t j = 0; j < g_cfg_ConfigsDB.GetNumRecords(); j++) {
            Cfg_ConfigsRec* config = j < 0 || j >= g_cfg_ConfigsDB.GetNumRecords() ? nullptr : &g_cfg_ConfigsDB.m_records[j];

            if (config->m_realmType == realm->type) {
                realmPvp = config->m_playerKillingAllowed != 0;
                realmRoleplaying = config->m_roleplaying != 0;
                break;
            }
        }

        if (realmPvp == pvp && roleplaying == realmRoleplaying) {
            if (static_cast<int8_t>(flags) >= 0) {
                FrameScript_SignalEvent(GLUE_EVENT_SUGGEST_REALM, "%d%d", index, i + 1);
                return;
            }

            fallback = i;
        }
    }

    if (fallback == -1) {
        FrameScript_SignalEvent(GLUE_EVENT_OPEN_REALM_LIST, nullptr);
    } else {
        FrameScript_SignalEvent(GLUE_EVENT_SUGGEST_REALM, "%d%d", index, fallback + 1);
    }
}

// VERIFY: 67ff9938 manual
// OFFSET: 0x004DF580
void CRealmList::Initialize() {
    uint32_t count = g_cfg_CategoriesDB.GetNumRecords();
    CRealmList::m_categories.SetCount(count);

    for (int32_t i = 0; i < static_cast<int32_t>(count); i++) {
        CRealmList::m_categories[i] = new (SMemAlloc(sizeof(RealmCategory), __FILE__, __LINE__, 0)) RealmCategory;
        CRealmList::m_categories[i]->m_category = i >= 0 && i < g_cfg_CategoriesDB.GetNumRecords() ? &g_cfg_CategoriesDB.m_records[i] : nullptr;
        CRealmList::m_categories[i]->m_numRealms = 0;
    }

    for (uint32_t i = 0; i < NUM_REALM_SORT_CRITERIA; i++) {
        CRealmList::m_sortCriteria[i].m_criterion = i;
        CRealmList::m_sortCriteria[i].m_reverse = 0;
    }
}

// VERIFY: 3b30e23a manual
// OFFSET: 0x004DF670
void CRealmList::Shutdown() {
    for (uint32_t i = 0; i < CRealmList::m_categories.Count(); i++) {
        CRealmList::m_categories[i]->m_realms.Clear();

        RealmCategory* category = CRealmList::m_categories[i];

        if (category) {
            category->~RealmCategory();
            SMemFree(category, "delete", SLOG_FUNCTION, 0);
        }
    }

    CRealmList::m_categories.Clear();
}

// VERIFY: 853f8f8d manual
// OFFSET: 0x004DF710
void CRealmList::UpdateList() {
    for (uint32_t i = 0; i < CRealmList::m_categories.Count(); i++) {
        CRealmList::m_categories[i]->m_numRealms = 0;
    }

    uint32_t realmCount = ClientServices::CreateLoginResponse()->m_realmList.Count();
    int32_t selectedCategory = -1;
    float stdDevLoad = 0.0f;

    CRealmList::m_avgLoad = 0.0f;

    for (uint32_t i = 0; i < realmCount; i++) {
        REALM_INFO* realm = ClientServices::GetRealmInfoByIndex(i);

        if (!realm) {
            continue;
        }

        if (!SStrCmpUTF8I(ClientServices::GetSelectedRealmName(), realm->realmName, STORM_MAX_STR)) {
            if (CRealmList::m_preferredCategory < 0) {
                CRealmList::m_preferredCategory = realm->category;
            }

            selectedCategory = realm->category;
        }

        CRealmList::m_avgLoad += realm->population;

        for (uint32_t j = 0; j < CRealmList::m_categories.Count(); j++) {
            RealmCategory* category = CRealmList::m_categories[j];

            if (realm->category == category->m_category->m_id) {
                if (category->m_realms.Count() == category->m_numRealms) {
                    category->m_realms.SetCount(category->m_numRealms + 1);
                }

                category->m_realms[category->m_numRealms] = i;
                category->m_numRealms++;
            }
        }
    }

    if (realmCount <= 1) {
        CRealmList::m_avgLoad = 1.0f;
    } else {
        CRealmList::m_avgLoad /= realmCount;

        float variance = 0.0f;

        for (uint32_t i = 0; i < realmCount; i++) {
            REALM_INFO* realm = ClientServices::GetRealmInfoByIndex(i);

            if (realm) {
                float delta = realm->population - CRealmList::m_avgLoad;
                variance += delta * delta;
            }
        }

        stdDevLoad = CMath::sqrt_(variance / (realmCount - 1)) * 0.6f;
    }

    CRealmList::m_stdDevLoad = stdDevLoad;

    for (uint32_t i = 0; i < CRealmList::m_categories.Count(); i++) {
        qsort(CRealmList::m_categories[i]->m_realms.m_data, CRealmList::m_categories[i]->m_numRealms, sizeof(uint32_t), QSortCategory);
    }

    for (uint32_t i = 0; i < CRealmList::m_categories.Count(); i++) {
        if (CRealmList::m_categories[i]->m_category->m_id == selectedCategory) {
            CRealmList::m_selectedCategory = i;
            break;
        }
    }

    if (ClientServices::Connection()->m_characterList.Count() || CRealmList::m_preferredCategory != -1) {
        FrameScript_SignalEvent(GLUE_EVENT_OPEN_REALM_LIST, nullptr);
    } else {
        int32_t count = 0;

        for (uint32_t i = 0; i < CRealmList::m_categories.Count(); i++) {
            RealmCategory* category = CRealmList::m_categories[i];

            if (category && category->m_numRealms) {
                count++;
            }
        }

        FrameScript_SignalEvent(GLUE_EVENT_GET_PREFERRED_REALM_INFO, "%d", count);
    }
}

// VERIFY: f74e5b75 auto
// OFFSET: 0x004DE430
static int32_t Script_RequestRealmList(lua_State* L) {
    CGlueMgr::GetRealmList(StringToBOOL(L, 1, 0));
    return 0;
}

// RealmListUpdateRate results: seconds GlueXML waits before requesting the realm list again.
static const double REALM_LIST_UPDATE_RATE_BATTLENET = 4.0;
static const double REALM_LIST_UPDATE_RATE_GRUNT = 5.0;

// VERIFY: 67f9da3d auto
// OFFSET: 0x004DE450
static int32_t Script_RealmListUpdateRate(lua_State* L) {
    if (ClientServices::LoginConnection() && ClientServices::LoginConnection()->GetLoginServerType() == LOGIN_SERVER_TYPE_BATTLENET) {
        lua_pushnumber(L, REALM_LIST_UPDATE_RATE_BATTLENET);
        return 1;
    }

    lua_pushnumber(L, REALM_LIST_UPDATE_RATE_GRUNT);
    return 1;
}

// VERIFY: 7b290d86 auto
// OFFSET: 0x004DE4B0
static int32_t Script_CancelRealmListQuery(lua_State* L) {
    CancelRealmListQuery();
    return 0;
}

// VERIFY: 323b9770 auto
// OFFSET: 0x004DE4C0
static int32_t Script_RealmListDialogCancelled(lua_State* L) {
    CGlueMgr::RealmListDialogCancelled();
    return 0;
}

// VERIFY: 10316d40 manual
// OFFSET: 0x004DEAF0
static int32_t Script_GetNumRealms(lua_State* L) {
    if (lua_isnumber(L, 1)) {
        uint32_t index = GetCategoryIndex(static_cast<int32_t>(lua_tonumber(L, 1)) - 1);
        RealmCategory* category = index < CRealmList::m_categories.Count() ? CRealmList::m_categories[index] : nullptr;
        lua_pushnumber(L, category ? category->m_numRealms : 0);
        return 1;
    }

    uint32_t count = 0;

    for (uint32_t i = 0; i < CRealmList::m_categories.Count(); i++) {
        RealmCategory* category = CRealmList::m_categories[i];

        if (category) {
            count += category->m_numRealms;
        }
    }

    lua_pushnumber(L, count);
    return 1;
}

// VERIFY: d62f58a4 manual
// OFFSET: 0x004DEBC0
static int32_t Script_GetRealmInfo(lua_State* L) {
    if (!lua_isnumber(L, 1)) {
        luaL_error(L, "Usage: GetRealmInfo(category, index)");
        return 0;
    }

    REALM_INFO* realm = nullptr;

    if (lua_isnumber(L, 2)) {
        uint32_t categoryIndex = GetCategoryIndex(static_cast<int32_t>(lua_tonumber(L, 1)) - 1);
        RealmCategory* category = categoryIndex < CRealmList::m_categories.Count() ? CRealmList::m_categories[categoryIndex] : nullptr;
        uint32_t index = static_cast<int32_t>(lua_tonumber(L, 2)) - 1;

        if (category && category->m_numRealms > index) {
            realm = ClientServices::GetRealmInfoByIndex(category->m_realms[index]);
        }
    } else {
        uint32_t index = static_cast<int32_t>(lua_tonumber(L, 1)) - 1;

        for (uint32_t i = 0; i < CRealmList::m_categories.Count(); i++) {
            RealmCategory* category = CRealmList::m_categories[i];

            if (category) {
                if (category->m_numRealms > index) {
                    realm = ClientServices::GetRealmInfoByIndex(category->m_realms[index]);
                } else {
                    index -= category->m_numRealms;
                }
            }
        }
    }

    if (!realm) {
        lua_pushnil(L);
        lua_pushnumber(L, 0.0);
        lua_pushnil(L);
        lua_pushnil(L);
        lua_pushnil(L);
        lua_pushnil(L);
        lua_pushnil(L);
        lua_pushnumber(L, 0.0);
        lua_pushnil(L);
        lua_pushnil(L);
        lua_pushnil(L);
        lua_pushnil(L);
        lua_pushnil(L);
        lua_pushnil(L);
        return 14;
    }

    lua_pushstring(L, realm->realmName);
    lua_pushnumber(L, realm->numCharacters);

    if (SFile::IsTrial() || !(realm->flags & REALM_FLAG_INVALID)) {
        lua_pushnil(L);
    } else {
        lua_pushnumber(L, 1.0);
    }

    if (realm->flags & REALM_FLAG_OFFLINE) {
        lua_pushnumber(L, 1.0);
    } else {
        lua_pushnil(L);
    }

    if (SStrCmpUTF8I(realm->realmName, ClientServices::GetSelectedRealmName(), STORM_MAX_STR)) {
        lua_pushnil(L);
    } else {
        lua_pushnumber(L, 1.0);
    }

    bool roleplaying = false;
    bool pvp = false;

    for (int32_t i = 0; i < g_cfg_ConfigsDB.GetNumRecords(); i++) {
        Cfg_ConfigsRec* config = i < 0 || i >= g_cfg_ConfigsDB.GetNumRecords() ? nullptr : &g_cfg_ConfigsDB.m_records[i];

        if (config->m_realmType == realm->type) {
            roleplaying = config->m_roleplaying != 0;
            pvp = config->m_playerKillingAllowed != 0;
            break;
        }
    }

    if (pvp) {
        lua_pushnumber(L, 1.0);
    } else {
        lua_pushnil(L);
    }

    if (roleplaying) {
        lua_pushnumber(L, 1.0);
    } else {
        lua_pushnil(L);
    }

    lua_pushnumber(L, GetRealmPopulation(realm));

    if (realm->otherFlags & REALM_OTHER_FLAG_LOCKED) {
        lua_pushnumber(L, 1.0);
    } else {
        lua_pushnil(L);
    }

    if (realm->flags & REALM_FLAG_SPECIFY_BUILD) {
        lua_pushnumber(L, realm->versionMajor);
        lua_pushnumber(L, realm->versionMinor);
        lua_pushnumber(L, realm->versionRevision);
        lua_pushnumber(L, realm->versionBuild);
        lua_pushnumber(L, realm->type);
    } else {
        lua_pushnil(L);
        lua_pushnil(L);
        lua_pushnil(L);
        lua_pushnil(L);
        lua_pushnil(L);
    }

    return 14;
}

// VERIFY: bc3e8cd2 manual
// OFFSET: 0x004DEFB0
static int32_t Script_ChangeRealm(lua_State* L) {
    if (!lua_isnumber(L, 1)) {
        luaL_error(L, "Usage: ChangeRealm(category, index)");
        return 0;
    }

    REALM_INFO* realm = nullptr;

    if (lua_isnumber(L, 2)) {
        uint32_t categoryIndex = GetCategoryIndex(static_cast<int32_t>(lua_tonumber(L, 1)) - 1);
        CRealmList::m_selectedCategory = categoryIndex;
        RealmCategory* category = categoryIndex < CRealmList::m_categories.Count() ? CRealmList::m_categories[categoryIndex] : nullptr;
        uint32_t index = static_cast<int32_t>(lua_tonumber(L, 2)) - 1;

        if (!category || category->m_numRealms <= index) {
            return 0;
        }

        realm = ClientServices::GetRealmInfoByIndex(category->m_realms[index]);
    } else {
        uint32_t index = static_cast<int32_t>(lua_tonumber(L, 1)) - 1;

        if (!CRealmList::m_categories.Count()) {
            return 0;
        }

        for (uint32_t i = 0; i < CRealmList::m_categories.Count(); i++) {
            RealmCategory* category = CRealmList::m_categories[i];

            if (category) {
                if (category->m_numRealms > index) {
                    realm = ClientServices::GetRealmInfoByIndex(category->m_realms[index]);
                } else {
                    index -= category->m_numRealms;
                }
            }
        }
    }

    if (realm) {
        if (CRealmList::m_preferredCategory == -1) {
            CRealmList::m_preferredCategory = 0;
        }

        CGlueMgr::ChangeRealm(realm);
    }

    return 0;
}

// VERIFY: 411f1156 auto
// OFFSET: 0x004DF110
static int32_t Script_GetRealmCategories(lua_State* L) {
    uint32_t count = CRealmList::m_categories.Count();
    lua_checkstack(L, count);

    int32_t pushed = 0;

    for (uint32_t i = 0; i < count; i++) {
        RealmCategory* category = i < CRealmList::m_categories.Count() ? CRealmList::m_categories[i] : nullptr;

        if (category && category->m_numRealms) {
            lua_pushstring(L, category->m_category ? category->m_category->m_name : "UNKNOWN");
            pushed++;
        }
    }

    if (pushed) {
        return pushed;
    }

    RealmCategory* category = CRealmList::m_categories.Count() ? CRealmList::m_categories[0] : nullptr;
    lua_pushstring(L, category->m_category ? category->m_category->m_name : "UNKNOWN");

    return 1;
}

// VERIFY: 204c9fe7 auto
// OFFSET: 0x004DF1C0
static int32_t Script_IsInvalidTournamentRealmCategory(lua_State* L) {
    if (!lua_isnumber(L, 1)) {
        luaL_error(L, "Usage: IsInvalidTournamentRealmCategory(category)");
        return 0;
    }

    uint32_t index = GetCategoryIndex(static_cast<int32_t>(lua_tonumber(L, 1)) - 1);

    if (index >= CRealmList::m_categories.Count()) {
        return 0;
    }

    RealmCategory* category = CRealmList::m_categories[index];

    if (!category || !category->m_category || !(category->m_category->m_flags & CFG_CATEGORY_FLAG_TOURNAMENT)) {
        return 0;
    }

    if (ClientServices::LoginConnection()->IsProPassAccount() || ClientServices::LoginConnection()->IsGMAccount()) {
        return 0;
    }

    lua_pushnumber(L, 1.0);
    return 1;
}

// VERIFY: 121aeea0 auto
// OFFSET: 0x004DF270
static int32_t Script_IsTournamentRealmCategory(lua_State* L) {
    if (!lua_isnumber(L, 1)) {
        luaL_error(L, "Usage: IsTournamentRealmCategory(category)");
        return 0;
    }

    uint32_t index = GetCategoryIndex(static_cast<int32_t>(lua_tonumber(L, 1)) - 1);

    if (index >= CRealmList::m_categories.Count()) {
        return 0;
    }

    RealmCategory* category = CRealmList::m_categories[index];

    if (!category || !category->m_category || !(category->m_category->m_flags & CFG_CATEGORY_FLAG_TOURNAMENT)) {
        return 0;
    }

    lua_pushnumber(L, 1.0);
    return 1;
}

// VERIFY: 0c7d9555 auto
// OFFSET: 0x004DF2F0
static int32_t Script_IsInvalidLocale(lua_State* L) {
    if (!lua_isnumber(L, 1)) {
        luaL_error(L, "Usage: Script_IsInvalidLocale(category)");
        return 0;
    }

    uint32_t index = GetCategoryIndex(static_cast<int32_t>(lua_tonumber(L, 1)) - 1);

    if (index >= CRealmList::m_categories.Count()) {
        return 0;
    }

    RealmCategory* category = CRealmList::m_categories[index];

    if (!category || !category->m_category || !category->m_category->m_localeMask) {
        return 0;
    }

    if ((1 << s_locale) & category->m_category->m_localeMask) {
        return 0;
    }

    if (ClientServices::LoginConnection()->IsGMAccount()) {
        return 0;
    }

    lua_pushnumber(L, 1.0);
    return 1;
}

// VERIFY: 2560bf67 manual
// OFFSET: 0x004DF3A0
static int32_t Script_SetPreferredInfo(lua_State* L) {
    if (!lua_isnumber(L, 1)) {
        luaL_error(L, "Usage: SetPreferredInfo(index, pvp, rp)");
        return 0;
    }

    int32_t index = static_cast<int32_t>(lua_tonumber(L, 1));
    int32_t pvp = StringToBOOL(L, 2, 0);
    int32_t roleplaying = StringToBOOL(L, 3, 0);
    CRealmList::SetPreferredInfo(index, pvp, roleplaying);

    return 0;
}

// VERIFY: 7b5edb68 auto
// OFFSET: 0x004DF420
static int32_t Script_SortRealms(lua_State* L) {
    if (!lua_isstring(L, 1)) {
        luaL_error(L, "Usgae: SortRealms(\"type\")");
        return 0;
    }

    int32_t criterion = REALM_SORT_NAME;
    const char* type = lua_tolstring(L, 1, nullptr);

    if (SStrCmpI(type, "name", STORM_MAX_STR)) {
        if (!SStrCmpI(type, "load", STORM_MAX_STR)) {
            CRealmList::SortRealms(REALM_SORT_LOAD);
            return 0;
        }

        if (!SStrCmpI(type, "characters", STORM_MAX_STR)) {
            CRealmList::SortRealms(REALM_SORT_CHARACTERS);
            return 0;
        }

        if (!SStrCmpI(type, "mode", STORM_MAX_STR)) {
            criterion = REALM_SORT_MODE;
        }
    }

    CRealmList::SortRealms(criterion);

    return 0;
}

// VERIFY: e8cb2f4c manual
// OFFSET: 0x004DF4F0
static int32_t Script_GetSelectedCategory(lua_State* L) {
    int32_t visible = -1;

    for (uint32_t i = 0; i < CRealmList::m_categories.Count(); i++) {
        RealmCategory* category = CRealmList::m_categories[i];

        if (category && category->m_numRealms) {
            visible++;

            if (static_cast<int32_t>(i) >= CRealmList::m_selectedCategory) {
                lua_pushnumber(L, visible + 1);
                return 1;
            }
        }
    }

    lua_pushnumber(L, 1.0);
    return 1;
}

// STATIC: 0x00AC4190
static FrameScript_Method s_scriptFunctions[] = {
    { "RequestRealmList", &Script_RequestRealmList },
    { "RealmListUpdateRate", &Script_RealmListUpdateRate },
    { "CancelRealmListQuery", &Script_CancelRealmListQuery },
    { "GetNumRealms", &Script_GetNumRealms },
    { "GetRealmInfo", &Script_GetRealmInfo },
    { "ChangeRealm", &Script_ChangeRealm },
    { "GetRealmCategories", &Script_GetRealmCategories },
    { "SetPreferredInfo", &Script_SetPreferredInfo },
    { "SortRealms", &Script_SortRealms },
    { "GetSelectedCategory", &Script_GetSelectedCategory },
    { "RealmListDialogCancelled", &Script_RealmListDialogCancelled },
    { "IsInvalidTournamentRealmCategory", &Script_IsInvalidTournamentRealmCategory },
    { "IsTournamentRealmCategory", &Script_IsTournamentRealmCategory },
    { "IsInvalidLocale", &Script_IsInvalidLocale },
};

// VERIFY: 98b99f13 auto
// OFFSET: 0x004DE4D0
void RealmListRegisterScriptFunctions() {
    for (uint32_t i = 0; i < sizeof(s_scriptFunctions) / sizeof(s_scriptFunctions[0]); i++) {
        FrameScript_RegisterFunction(s_scriptFunctions[i].name, s_scriptFunctions[i].method);
    }
}

// VERIFY: 543654ca auto
// OFFSET: 0x004DE500
void RealmListUnregisterScriptFunctions() {
    for (uint32_t i = 0; i < sizeof(s_scriptFunctions) / sizeof(s_scriptFunctions[0]); i++) {
        FrameScript_UnregisterFunction(s_scriptFunctions[i].name);
    }
}
