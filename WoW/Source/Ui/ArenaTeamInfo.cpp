#include "ArenaTeamInfo.h"
#include "Engine/Source/Base/CDataStore.h"
#include "Engine/Source/FrameScript/FrameScript.h"
#include "WoW/Source/Ui/Types.h"
#include "WoW/Source/WowSvcs/WowSvcsClient/ClientServices.h"
#include "WoW/Source/Net/Types.h"
#include "WoW/Source/Object/ObjectClient/Player_C.h"
#include "WoW/Source/Object/Player.h"
#include "WoW/Source/ObjectMgrClient/ObjectMgrClient.h"
#include "WoW/Source/DB/DBClient/DBCacheInstances.h"
#include "Engine/Source/Os/TimeManager.h"
#include <cstdlib>
#include "Engine/Source/Storm/H/storm.h"
#include "WoW/Source/DB/DBClient/DBClient.h"
#include "WoW/Source/DB/Rec/ChrClassesRec.h"
#include "WoW/Source/Ui/ScriptEvents.h"
#include <cstdint>
#include "Engine/Source/FrameScript/FrameScript_Object.h"
#include "Engine/Source/FrameXML/LoadXML.h"
#include "Engine/Source/Tempest/cmath.h"
#include "Engine/Source/lua-5.1/src/lauxlib.h"
#include "Engine/Source/lua-5.1/src/lua.h"
#include "WoW/Source/Object/ArenaTeamCache.h"
#include "WoW/Source/Ui/CGWorldStateInfo.h"
#include "WoW/Source/Game/GameClient/NameCache.h"
#include "WoW/Source/Object/ObjectClient/Unit_C.h"

// STATIC: 0x00A15ABC
static const ARENA_TEAM_SIZE s_arenaBracketTypes[MAX_ARENA_TEAMS] = { ARENA_TEAM_SIZE::TWO_VS_TWO, ARENA_TEAM_SIZE::THREE_VS_THREE, ARENA_TEAM_SIZE::FIVE_VS_FIVE };

// STATIC: 0x00ACF834
int32_t CGArenaTeamInfo::m_showOffline = 1;
// STATIC: 0x00C0F840
ArenaTeam CGArenaTeamInfo::m_arenaTeams[MAX_ARENA_TEAMS];


// STATIC: 0x00C0F7F0
uint32_t CGArenaTeamInfo::m_nextAllowedQuery[MAX_ARENA_TEAMS];

// STATIC: 0x00C0F7FC
ArenaTeamSort CGArenaTeamInfo::m_sortOrder[CGArenaTeamInfo::SORT_COLUMN::NUM_COLUMNS];

// STATIC: 0x00C0F838
WOWGUID CGArenaTeamInfo::m_selectedMember;

// VERIFY: 3896de59 manual
// OFFSET: 0x005A1F00
ArenaTeam* CGArenaTeamInfo::GetArenaTeam(uint32_t index) {
    if (index >= MAX_ARENA_TEAMS) {
        return nullptr;
    }

    return &CGArenaTeamInfo::m_arenaTeams[index];
}

// VERIFY: 4c036d81 auto
// OFFSET: 0x005A28E0
void CGArenaTeamInfo::UpdateRoster(uint32_t index, int32_t reset) {
    if (index >= MAX_ARENA_TEAMS) {
        return;
    }

    if (reset) {
        CGArenaTeamInfo::m_nextAllowedQuery[index] = 0;
        FrameScript_SignalEvent(SCRIPT_EVENT_ARENA_TEAM_ROSTER_UPDATE, "%d", 1);
    } else {
        FrameScript_SignalEvent(SCRIPT_EVENT_ARENA_TEAM_ROSTER_UPDATE, nullptr);
    }
}

// VERIFY: 7c92b868 auto
// OFFSET: 0x005A2B80
ArenaTeamMemberInfo* CGArenaTeamInfo::SelectMember(uint32_t team, uint32_t index) {
    if (team >= MAX_ARENA_TEAMS || index >= CGArenaTeamInfo::m_arenaTeams[team].m_numMembers) {
        CGArenaTeamInfo::m_selectedMember = WOWGUID();
        return nullptr;
    }

    ArenaTeamMemberInfo* member = CGArenaTeamInfo::m_arenaTeams[team].m_members.m_data[index];
    CGArenaTeamInfo::m_selectedMember = member->m_guid;
    return member;
}

// VERIFY: 3ead1611 manual
// OFFSET: 0x005A2BD0
static int32_t QSortRoster(const void* a, const void* b) {
    STORM_ASSERT(a);
    STORM_ASSERT(b);

    const ArenaTeamMemberInfo* member1 = *static_cast<ArenaTeamMemberInfo* const*>(a);
    const ArenaTeamMemberInfo* member2 = *static_cast<ArenaTeamMemberInfo* const*>(b);

    if (!CGArenaTeamInfo::m_showOffline && (!member1->m_online || !member2->m_online) && member1->m_online != member2->m_online) {
        return member1->m_online ? -1 : 1;
    }

    for (uint32_t i = 0; i < CGArenaTeamInfo::SORT_COLUMN::NUM_COLUMNS; i++) {
        int32_t result;
        uint32_t value1;
        uint32_t value2;

        switch (CGArenaTeamInfo::m_sortOrder[i].m_column) {
            case CGArenaTeamInfo::SORT_COLUMN::COLUMN_NAME:
                result = SStrCmp(member1->m_name, member2->m_name, STORM_MAX_STR);
                break;
            case CGArenaTeamInfo::SORT_COLUMN::COLUMN_CLASS: {
                ChrClassesRec* class1 = g_chrClassesDB.GetRecord(member1->m_class);
                ChrClassesRec* class2 = g_chrClassesDB.GetRecord(member2->m_class);

                if (!class1 || !class2) {
                    continue;
                }

                result = SStrSortUTF8I(class1->m_name_lang, class2->m_name_lang, STORM_MAX_STR);
                break;
            }
            case CGArenaTeamInfo::SORT_COLUMN::COLUMN_WEEK_GAMES:
                value1 = member1->m_weekGames;
                value2 = member2->m_weekGames;

                if (value2 == value1) {
                    continue;
                }

                result = value2 < value1 ? -1 : 1;
                break;
            case CGArenaTeamInfo::SORT_COLUMN::COLUMN_WEEK_WINS:
                value1 = member1->m_weekWins;
                value2 = member2->m_weekWins;

                if (value2 == value1) {
                    continue;
                }

                result = value2 < value1 ? -1 : 1;
                break;
            case CGArenaTeamInfo::SORT_COLUMN::COLUMN_SEASON_GAMES:
                value1 = member1->m_seasonGames;
                value2 = member2->m_seasonGames;

                if (value2 == value1) {
                    continue;
                }

                result = value2 < value1 ? -1 : 1;
                break;
            case CGArenaTeamInfo::SORT_COLUMN::COLUMN_SEASON_WINS:
                value1 = member1->m_seasonWins;
                value2 = member2->m_seasonWins;

                if (value2 == value1) {
                    continue;
                }

                result = value2 < value1 ? -1 : 1;
                break;
            case CGArenaTeamInfo::SORT_COLUMN::COLUMN_PERSONAL_RATING:
                value1 = member1->m_personalRating;
                value2 = member2->m_personalRating;

                if (value2 == value1) {
                    continue;
                }

                result = value2 < value1 ? -1 : 1;
                break;
            default:
                continue;
        }

        if (!result) {
            continue;
        }

        if (CGArenaTeamInfo::m_sortOrder[i].m_reverse) {
            result = -result;
        }

        return result;
    }

    return 0;
}

// VERIFY: 6e5ba8e8 auto
// OFFSET: 0x005A2D50
int32_t Packet_SMSG_ARENA_TEAM_STATS(void* param, NETMESSAGE msgId, uint32_t time, CDataStore* msg) {
    uint32_t teamId;
    msg->Get(teamId);
    uint32_t index = 0;

    while (CGArenaTeamInfo::m_arenaTeams[index].m_teamId != teamId) {
        if (++index >= MAX_ARENA_TEAMS) {
            return 1;
        }
    }

    ArenaTeam& team = CGArenaTeamInfo::m_arenaTeams[index];
    msg->Get(team.m_rating);
    msg->Get(team.m_weekGames);
    msg->Get(team.m_weekWins);
    msg->Get(team.m_seasonGames);
    msg->Get(team.m_seasonWins);
    msg->Get(team.m_rank);
    FrameScript_SignalEvent(SCRIPT_EVENT_ARENA_TEAM_UPDATE, nullptr);
    return 1;
}

// VERIFY: a2576927 manual
// OFFSET: 0x005A3D60
void ArenaTeam::FreeMemberArray() {
    this->m_teamId = 0;

    for (uint32_t i = 0; i < this->m_members.m_count; i++) {
        delete this->m_members.m_data[i];
        this->m_members.m_data[i] = nullptr;
    }

    this->m_members.m_count = 0;
    this->m_type = 0;
    this->m_numMembers = 0;
    this->m_numOnline = 0;
    this->m_rating = 0;
    this->m_weekGames = 0;
    this->m_weekWins = 0;
    this->m_seasonGames = 0;
    this->m_seasonWins = 0;
    this->m_rank = 0;
}

// VERIFY: 8e8debc9 manual
// OFFSET: 0x005A3E10
int32_t Packet_SMSG_ARENA_TEAM_ROSTER(void* param, NETMESSAGE msgId, uint32_t time, CDataStore* msg) {
    uint32_t teamId;
    msg->Get(teamId);
    uint8_t hasRatings = 0;
    msg->Get(hasRatings);
    uint32_t index = 0;

    while (CGArenaTeamInfo::m_arenaTeams[index].m_teamId != teamId) {
        if (++index >= MAX_ARENA_TEAMS) {
            return 1;
        }
    }

    if (index >= MAX_ARENA_TEAMS) {
        return 1;
    }

    ArenaTeam* team = &CGArenaTeamInfo::m_arenaTeams[index];
    uint32_t oldCount = team->m_members.m_count;
    team->m_numOnline = 0;
    msg->Get(team->m_numMembers);
    msg->Get(team->m_type);

    if (team->m_numMembers > oldCount) {
        team->m_members.SetCount(team->m_numMembers);

        for (uint32_t i = oldCount; i < team->m_numMembers; i++) {
            team->m_members.m_data[i] = static_cast<ArenaTeamMemberInfo*>(SMemAlloc(sizeof(ArenaTeamMemberInfo), __FILE__, __LINE__, 0));
        }
    }

    for (uint32_t i = 0; i < team->m_numMembers; i++) {
        msg->Get(team->m_members.m_data[i]->m_guid.m_guid);
        uint8_t online;
        msg->Get(online);
        team->m_members.m_data[i]->m_online = online != 0;
        msg->GetString(team->m_members.m_data[i]->m_name, sizeof(team->m_members.m_data[i]->m_name));
        msg->Get(team->m_members.m_data[i]->m_rank);
        uint8_t level;
        uint8_t classId;
        msg->Get(level);
        msg->Get(classId);
        team->m_members.m_data[i]->m_level = level;
        team->m_members.m_data[i]->m_class = classId;
        msg->Get(team->m_members.m_data[i]->m_weekGames);
        msg->Get(team->m_members.m_data[i]->m_weekWins);
        msg->Get(team->m_members.m_data[i]->m_seasonGames);
        msg->Get(team->m_members.m_data[i]->m_seasonWins);
        msg->Get(team->m_members.m_data[i]->m_personalRating);

        if (hasRatings) {
            msg->Get(team->m_members.m_data[i]->m_matchmakerRatingBefore);
            msg->Get(team->m_members.m_data[i]->m_matchmakerRatingAfter);
        } else {
            team->m_members.m_data[i]->m_matchmakerRatingBefore = 0.0f;
            team->m_members.m_data[i]->m_matchmakerRatingAfter = 0.0f;
        }

        if (team->m_members.m_data[i]->m_online) {
            team->m_numOnline++;
        }
    }

    qsort(team->m_members.m_data, team->m_numMembers, sizeof(ArenaTeamMemberInfo*), QSortRoster);
    FrameScript_SignalEvent(SCRIPT_EVENT_ARENA_TEAM_ROSTER_UPDATE, nullptr);
    return 1;
}

// VERIFY: d32a70e0 auto
// OFFSET: 0x005A40E0
void CGArenaTeamInfo::InitializeGame() {
    ClientServices::SetMessageHandler(SMSG_ARENA_TEAM_ROSTER, Packet_SMSG_ARENA_TEAM_ROSTER, nullptr);
    ClientServices::SetMessageHandler(SMSG_ARENA_TEAM_STATS, Packet_SMSG_ARENA_TEAM_STATS, nullptr);

    for (uint32_t i = 0; i < MAX_ARENA_TEAMS; i++) {
        CGArenaTeamInfo::m_arenaTeams[i].FreeMemberArray();
    }

    CGArenaTeamInfo::m_selectedMember = WOWGUID();

    for (uint32_t i = 0; i < CGArenaTeamInfo::SORT_COLUMN::NUM_COLUMNS; i++) {
        CGArenaTeamInfo::m_sortOrder[i].m_reverse = 0;
    }

    CGArenaTeamInfo::m_showOffline = 1;

    for (uint32_t i = 0; i < MAX_ARENA_TEAMS; i++) {
        CGArenaTeamInfo::m_nextAllowedQuery[i] = 0;
    }

    for (int32_t i = 0; i < CGArenaTeamInfo::SORT_COLUMN::NUM_COLUMNS; i++) {
        CGArenaTeamInfo::m_sortOrder[i].m_column = i;
    }
}

// VERIFY: 04a71da4 manual
// OFFSET: 0x005A37B0
bool CGArenaTeamInfo::CheckPersonalAndTeamRating(uint32_t rating, int32_t bracket) {
    CGPlayer_C* player = static_cast<CGPlayer_C*>(ClntObjMgrObjectPtr(ClntObjMgrGetActivePlayer(), TYPE_PLAYER, __FILE__, __LINE__));

    if (!player) {
        return false;
    }

    for (uint32_t i = 0; i < MAX_ARENA_TEAMS; i++) {
        uint32_t* info = &player->m_player->m_playerFieldArenaTeamInfo11[i * NUM_ARENA_TEAM_INFO_FIELDS];

        if (!info) {
            continue;
        }

        int32_t type = info[ARENA_TEAM_INFO_TYPE];

        if (type < s_arenaBracketTypes[bracket] || info[ARENA_TEAM_INFO_PERSONAL_RATING] < rating) {
            continue;
        }

        for (uint32_t j = 0; j < MAX_ARENA_TEAMS; j++) {
            ArenaTeam* team = &CGArenaTeamInfo::m_arenaTeams[j];

            if (team && team->m_type == static_cast<uint32_t>(type) && team->m_rating >= rating) {
                return true;
            }
        }
    }

    return false;
}

// VERIFY: ce2b2810 manual
// OFFSET: 0x005A2E10
void CGArenaTeamInfo::SetRosterShowOffline(BOOL showOffline) {
    if (showOffline == CGArenaTeamInfo::m_showOffline) {
        return;
    }

    CGArenaTeamInfo::m_showOffline = showOffline;

    for (uint32_t i = 0; i < MAX_ARENA_TEAMS; i++) {
        if (CGArenaTeamInfo::m_arenaTeams[i].m_numMembers) {
            qsort(CGArenaTeamInfo::m_arenaTeams[i].m_members.m_data, CGArenaTeamInfo::m_arenaTeams[i].m_numMembers, sizeof(ArenaTeamMemberInfo*), QSortRoster);

            if (i < MAX_ARENA_TEAMS) {
                FrameScript_SignalEvent(SCRIPT_EVENT_ARENA_TEAM_ROSTER_UPDATE, nullptr);
            }
        }
    }
}

// VERIFY: 639eb906 manual
// OFFSET: 0x005A2E80
void CGArenaTeamInfo::SortRoster(int32_t column) {
    for (uint32_t i = 0; i < CGArenaTeamInfo::SORT_COLUMN::NUM_COLUMNS; i++) {
        if (CGArenaTeamInfo::m_sortOrder[i].m_column != column) {
            continue;
        }

        int32_t reverse = CGArenaTeamInfo::m_sortOrder[i].m_reverse;

        if (!i) {
            reverse = reverse == 0;
        }

        for (uint32_t j = i; j; j--) {
            CGArenaTeamInfo::m_sortOrder[j] = CGArenaTeamInfo::m_sortOrder[j - 1];
        }

        CGArenaTeamInfo::m_sortOrder[0].m_column = column;
        CGArenaTeamInfo::m_sortOrder[0].m_reverse = reverse;
        break;
    }

    for (uint32_t i = 0; i < MAX_ARENA_TEAMS; i++) {
        if (CGArenaTeamInfo::m_arenaTeams[i].m_numMembers) {
            qsort(CGArenaTeamInfo::m_arenaTeams[i].m_members.m_data, CGArenaTeamInfo::m_arenaTeams[i].m_numMembers, sizeof(ArenaTeamMemberInfo*), QSortRoster);

            if (i < MAX_ARENA_TEAMS) {
                FrameScript_SignalEvent(SCRIPT_EVENT_ARENA_TEAM_ROSTER_UPDATE, nullptr);
            }
        }
    }
}

// VERIFY: 38e6d51d manual
// OFFSET: 0x005A2F40
int32_t CGArenaTeamInfo::GetSelectedMemberIndex(uint32_t team) {
    if (team >= MAX_ARENA_TEAMS || !CGArenaTeamInfo::m_selectedMember) {
        return -1;
    }

    uint32_t count = CGArenaTeamInfo::m_arenaTeams[team].m_numMembers;
    int32_t index = 0;

    if (!count) {
        return -1;
    }

    for (ArenaTeamMemberInfo** member = CGArenaTeamInfo::m_arenaTeams[team].m_members.m_data; (*member)->m_guid != CGArenaTeamInfo::m_selectedMember; member++) {
        if (++index >= count) {
            return -1;
        }
    }

    return index;
}

// VERIFY: 3cf409c5 manual
// OFFSET: 0x005A3600
void CGArenaTeamInfo::QueryRoster(uint32_t index) {
    CGPlayer_C* player = static_cast<CGPlayer_C*>(ClntObjMgrObjectPtr(ClntObjMgrGetActivePlayer(), TYPE_PLAYER, __FILE__, __LINE__));

    if (!player || index >= MAX_ARENA_TEAMS) {
        return;
    }

    uint32_t* info = &player->m_player->m_playerFieldArenaTeamInfo11[index * NUM_ARENA_TEAM_INFO_FIELDS];

    if (!info || !*info) {
        return;
    }

    uint32_t now = OsGetAsyncTimeMs();

    if (CGArenaTeamInfo::m_nextAllowedQuery[index] && static_cast<int32_t>(now - CGArenaTeamInfo::m_nextAllowedQuery[index]) < 0) {
        return;
    }

    CDataStore msg;
    msg.Put(static_cast<uint32_t>(CMSG_ARENA_TEAM_ROSTER));
    msg.Put(*info);
    msg.Finalize();
    ClientServices::Send2(&msg);
    CGArenaTeamInfo::m_nextAllowedQuery[index] = now + 10000;
}

// VERIFY: 45de7426 manual
// OFFSET: 0x005A3700
void CGArenaTeamInfo::UpdateTeams(int32_t signal) {
    CGPlayer_C* player = static_cast<CGPlayer_C*>(ClntObjMgrObjectPtr(ClntObjMgrGetActivePlayer(), TYPE_PLAYER, __FILE__, __LINE__));

    if (!player) {
        return;
    }

    for (uint32_t i = 0; i < MAX_ARENA_TEAMS; i++) {
        uint32_t* info = i < MAX_ARENA_TEAMS ? &player->m_player->m_playerFieldArenaTeamInfo11[i * NUM_ARENA_TEAM_INFO_FIELDS] : nullptr;

        if (!info) {
            continue;
        }

        if (CGArenaTeamInfo::m_arenaTeams[i].m_teamId && !*info) {
            g_arenaTeamCache.Invalidate(CGArenaTeamInfo::m_arenaTeams[i].m_teamId);
        }

        CGArenaTeamInfo::m_arenaTeams[i].m_teamId = *info;

        if (*info) {
            CGArenaTeamInfo::QueryRoster(i);
        }
    }

    if (signal) {
        FrameScript_SignalEvent(SCRIPT_EVENT_ARENA_TEAM_UPDATE, nullptr);
    }
}

// VERIFY: de2c9b7d auto
// OFFSET: 0x005A3DC0
void CGArenaTeamInfo::EnterWorld() {
    CGArenaTeamInfo::UpdateTeams(0);
}

// VERIFY: 05e453ae auto
// OFFSET: 0x005A3DD0
void CGArenaTeamInfo::ShutdownGame() {
    ClientServices::ClearMessageHandler(SMSG_ARENA_TEAM_ROSTER);
    ClientServices::ClearMessageHandler(SMSG_ARENA_TEAM_STATS);

    for (uint32_t i = 0; i < MAX_ARENA_TEAMS; i++) {
        CGArenaTeamInfo::m_arenaTeams[i].FreeMemberArray();
    }
}

// VERIFY: 1f34a576 auto
// OFFSET: 0x005A2A00
static int32_t Script_GetArenaTeamRosterShowOffline(lua_State* L) {
    if (CGArenaTeamInfo::m_showOffline) {
        lua_pushnumber(L, 1.0);
    } else {
        lua_pushnil(L);
    }

    return 1;
}

// VERIFY: cb1155eb manual
// OFFSET: 0x005A2930
static int32_t Script_GetNumArenaTeamMembers(lua_State* L) {
    if (!lua_isnumber(L, 1)) {
        luaL_error(L, "Usage: GetNumArenaTeamMembers(team [,showOffline])");
        return 0;
    }

    uint32_t team = static_cast<uint32_t>(lua_tonumber(L, 1)) - 1;
    int32_t showOffline = StringToBOOL(L, 2, 0);
    uint32_t count;

    if (team >= MAX_ARENA_TEAMS) {
        count = 0;
    } else if (CGArenaTeamInfo::m_showOffline || showOffline) {
        count = CGArenaTeamInfo::m_arenaTeams[team].m_numMembers;
    } else {
        count = CGArenaTeamInfo::m_arenaTeams[team].m_numOnline;
    }

    lua_pushnumber(L, count);
    return 1;
}

// VERIFY: 79e3ee3a manual
// OFFSET: 0x005A3260
static int32_t Script_GetArenaTeamGdfInfo(lua_State* L) {
    if (!lua_isnumber(L, 1) || !lua_isnumber(L, 2)) {
        luaL_error(L, "Usage: GetArenaTeamGdfInfo(team, index)");
        return 0;
    }

    uint32_t team = static_cast<uint32_t>(lua_tonumber(L, 1)) - 1;
    uint32_t index = static_cast<uint32_t>(lua_tonumber(L, 2)) - 1;
    ArenaTeamMemberInfo* member;

    if (team < MAX_ARENA_TEAMS && index < CGArenaTeamInfo::m_arenaTeams[team].m_numMembers && (member = CGArenaTeamInfo::m_arenaTeams[team].m_members.m_data[index])) {
        lua_pushnumber(L, member->m_matchmakerRatingBefore);
        lua_pushnumber(L, member->m_matchmakerRatingAfter);
    } else {
        lua_pushnil(L);
        lua_pushnil(L);
    }

    return 2;
}

// VERIFY: 8b9583ab auto
// OFFSET: 0x005A28C0
static void ArenaTeamCacheCallback(int32_t id, const WOWGUID& guid, void* param, bool success) {
    if (success) {
        FrameScript_SignalEvent(SCRIPT_EVENT_ARENA_TEAM_UPDATE, nullptr);
    }
}

// VERIFY: fab9558e manual
// OFFSET: 0x005A3860
static int32_t Script_GetArenaTeam(lua_State* L) {
    if (!lua_isnumber(L, 1)) {
        luaL_error(L, "Usage: GetArenaTeam(team)");
        return 0;
    }

    lua_checkstack(L, 22);
    uint32_t index = static_cast<uint32_t>(static_cast<int64_t>(lua_tonumber(L, 1)) - 1);
    CGPlayer_C* player = static_cast<CGPlayer_C*>(ClntObjMgrObjectPtr(ClntObjMgrGetActivePlayer(), TYPE_PLAYER, __FILE__, __LINE__));
    uint32_t* info = player && index < MAX_ARENA_TEAMS ? &player->m_player->m_playerFieldArenaTeamInfo11[index * NUM_ARENA_TEAM_INFO_FIELDS] : nullptr;
    ArenaTeam* team = index < MAX_ARENA_TEAMS ? &CGArenaTeamInfo::m_arenaTeams[index] : nullptr;
    ArenaTeamCache* cache = nullptr;

    if (player && info && info[ARENA_TEAM_INFO_ID] && team) {
        cache = g_arenaTeamCache.GetRecord(info[ARENA_TEAM_INFO_ID], player->m_obj->m_guid, ArenaTeamCacheCallback, nullptr, false);
    }

    if (!cache) {
        lua_pushnil(L);

        for (int32_t i = 0; i < 21; i++) {
            lua_pushnumber(L, 0.0);
        }

        return 22;
    }

    lua_pushstring(L, cache->m_name);
    lua_pushnumber(L, static_cast<int32_t>(cache->m_type));
    lua_pushnumber(L, team->m_rating);
    lua_pushnumber(L, team->m_weekGames);
    lua_pushnumber(L, team->m_weekWins);
    lua_pushnumber(L, team->m_seasonGames);
    lua_pushnumber(L, team->m_seasonWins);
    lua_pushnumber(L, info[ARENA_TEAM_INFO_GAMES_WEEK]);
    lua_pushnumber(L, info[ARENA_TEAM_INFO_GAMES_SEASON]);
    lua_pushnumber(L, team->m_rank);
    lua_pushnumber(L, info[ARENA_TEAM_INFO_PERSONAL_RATING]);
    lua_pushnumber(L, static_cast<int32_t>((cache->m_backgroundColor >> 16) & 0xFF) * ONE_OVER_255);
    lua_pushnumber(L, static_cast<int32_t>((cache->m_backgroundColor >> 8) & 0xFF) * ONE_OVER_255);
    lua_pushnumber(L, static_cast<int32_t>(cache->m_backgroundColor & 0xFF) * ONE_OVER_255);
    lua_pushnumber(L, static_cast<int32_t>(cache->m_emblemStyle));
    lua_pushnumber(L, static_cast<int32_t>((cache->m_emblemColor >> 16) & 0xFF) * ONE_OVER_255);
    lua_pushnumber(L, static_cast<int32_t>((cache->m_emblemColor >> 8) & 0xFF) * ONE_OVER_255);
    lua_pushnumber(L, static_cast<int32_t>(cache->m_emblemColor & 0xFF) * ONE_OVER_255);
    lua_pushnumber(L, static_cast<int32_t>(cache->m_borderStyle));
    lua_pushnumber(L, static_cast<int32_t>((cache->m_borderColor >> 16) & 0xFF) * ONE_OVER_255);
    lua_pushnumber(L, static_cast<int32_t>((cache->m_borderColor >> 8) & 0xFF) * ONE_OVER_255);
    lua_pushnumber(L, static_cast<int32_t>(cache->m_borderColor & 0xFF) * ONE_OVER_255);
    return 22;
}

// VERIFY: 9361dbb0 auto
// OFFSET: 0x005A2A40
static int32_t Script_GetCurrentArenaSeason(lua_State* L) {
    lua_pushnumber(L, GetWorldState(WORLD_STATE_ARENA_SEASON));
    return 1;
}

// VERIFY: aaf2ec2e auto
// OFFSET: 0x005A2A70
static int32_t Script_GetPreviousArenaSeason(lua_State* L) {
    lua_pushnumber(L, GetWorldState(3901));
    return 1;
}

// VERIFY: e6e83a08 manual
// OFFSET: 0x005A2FC0
static int32_t Script_GetArenaTeamRosterInfo(lua_State* L) {
    if (!lua_isnumber(L, 1) || !lua_isnumber(L, 2)) {
        luaL_error(L, "Usage: GetArenaTeamRosterInfo(team, index)");
        return 0;
    }

    uint32_t team = static_cast<uint32_t>(lua_tonumber(L, 1)) - 1;
    uint32_t index = static_cast<uint32_t>(lua_tonumber(L, 2)) - 1;
    ArenaTeamMemberInfo* member;

    if (team >= MAX_ARENA_TEAMS || index >= CGArenaTeamInfo::m_arenaTeams[team].m_numMembers || !(member = CGArenaTeamInfo::m_arenaTeams[team].m_members.m_data[index])) {
        lua_pushnil(L);
        lua_pushnumber(L, 0.0);
        lua_pushnumber(L, 0.0);
        lua_pushnil(L);
        lua_pushnil(L);
        lua_pushnumber(L, 0.0);
        lua_pushnumber(L, 0.0);
        lua_pushnumber(L, 0.0);
        lua_pushnumber(L, 0.0);
        lua_pushnumber(L, 0.0);
        return 10;
    }

    lua_pushstring(L, member->m_name);
    lua_pushnumber(L, member->m_rank);
    lua_pushnumber(L, static_cast<int32_t>(member->m_level));
    ChrClassesRec* chrClass = g_chrClassesDB.GetRecord(member->m_class);

    if (chrClass) {
        WOWGUID none = WOWGUID();
        const char* className = CGUnit_C::GetDisplayClassName(nullptr, g_nameDBCache.GetRecord(member->m_guid.m_guid, none, nullptr, nullptr, false));

        if (className) {
            lua_pushstring(L, className);
        } else {
            lua_pushstring(L, chrClass->m_name_lang);
        }
    } else {
        lua_pushnil(L);
    }

    if (member->m_online) {
        lua_pushnumber(L, 1.0);
    } else {
        lua_pushnil(L);
    }

    lua_pushnumber(L, member->m_weekGames);
    lua_pushnumber(L, member->m_weekWins);
    lua_pushnumber(L, member->m_seasonGames);
    lua_pushnumber(L, member->m_seasonWins);
    lua_pushnumber(L, member->m_personalRating);
    return 10;
}

// VERIFY: 93646446 manual
// OFFSET: 0x005A3370
static int32_t Script_SetArenaTeamRosterSelection(lua_State* L) {
    if (!lua_isnumber(L, 1) || !lua_isnumber(L, 2)) {
        luaL_error(L, "Usage: SetArenaTeamRosterSelection(team, index)");
        return 0;
    }

    uint32_t team = static_cast<uint32_t>(lua_tonumber(L, 1)) - 1;
    uint32_t index = static_cast<uint32_t>(lua_tonumber(L, 2)) - 1;
    CGArenaTeamInfo::SelectMember(team, index);
    return 0;
}

// VERIFY: 35145502 auto
// OFFSET: 0x005A3410
static int32_t Script_GetArenaTeamRosterSelection(lua_State* L) {
    if (!lua_isnumber(L, 1)) {
        luaL_error(L, "Usage: GetArenaTeamRosterSelection(team)");
        return 0;
    }

    uint32_t team = static_cast<uint32_t>(lua_tonumber(L, 1)) - 1;
    lua_pushnumber(L, CGArenaTeamInfo::GetSelectedMemberIndex(team) + 1);
    return 1;
}

// VERIFY: 2ae54b7c manual
// OFFSET: 0x005A3490
static int32_t Script_SortArenaTeamRoster(lua_State* L) {
    if (!lua_isstring(L, 1)) {
        luaL_error(L, "Usgae: SortArenaTeamRoster(\"type\")");
        return 0;
    }

    int32_t column = CGArenaTeamInfo::SORT_COLUMN::COLUMN_NAME;
    const char* type = lua_tolstring(L, 1, nullptr);

    if (!SStrCmpI(type, "name", STORM_MAX_STR)) {
        CGArenaTeamInfo::SortRoster(CGArenaTeamInfo::SORT_COLUMN::COLUMN_NAME);
        return 0;
    }

    if (!SStrCmpI(type, "class", STORM_MAX_STR)) {
        CGArenaTeamInfo::SortRoster(CGArenaTeamInfo::SORT_COLUMN::COLUMN_CLASS);
        return 0;
    }

    if (!SStrCmpI(type, "played", STORM_MAX_STR)) {
        CGArenaTeamInfo::SortRoster(CGArenaTeamInfo::SORT_COLUMN::COLUMN_WEEK_GAMES);
        return 0;
    }

    if (!SStrCmpI(type, "won", STORM_MAX_STR)) {
        CGArenaTeamInfo::SortRoster(CGArenaTeamInfo::SORT_COLUMN::COLUMN_WEEK_WINS);
        return 0;
    }

    if (!SStrCmpI(type, "seasonplayed", STORM_MAX_STR)) {
        CGArenaTeamInfo::SortRoster(CGArenaTeamInfo::SORT_COLUMN::COLUMN_SEASON_GAMES);
        return 0;
    }

    if (!SStrCmpI(type, "seasonwon", STORM_MAX_STR)) {
        CGArenaTeamInfo::SortRoster(CGArenaTeamInfo::SORT_COLUMN::COLUMN_SEASON_WINS);
        return 0;
    }

    if (!SStrCmpI(type, "rating", STORM_MAX_STR)) {
        column = CGArenaTeamInfo::SORT_COLUMN::COLUMN_PERSONAL_RATING;
    }

    CGArenaTeamInfo::SortRoster(column);
    return 0;
}

// VERIFY: c5ef8996 auto
// OFFSET: 0x005A35E0
static int32_t Script_SetArenaTeamRosterShowOffline(lua_State* L) {
    CGArenaTeamInfo::SetRosterShowOffline(StringToBOOL(L, 1, 1));
    return 0;
}

// VERIFY: 5053c75c auto
// OFFSET: 0x008E5250
static int32_t Script_CloseArenaTeamRoster(lua_State* L) {
    return 0;
}

// VERIFY: 1e8f2585 auto
// OFFSET: 0x005A3CF0
static int32_t Script_ArenaTeamRoster(lua_State* L) {
    if (!lua_isnumber(L, 1)) {
        luaL_error(L, "Usage: ArenaTeamRoster(team)");
        return 0;
    }

    uint32_t team = static_cast<uint32_t>(lua_tonumber(L, 1)) - 1;
    CGArenaTeamInfo::QueryRoster(team);
    return 0;
}

// STATIC: 0x00ACF838
static FrameScript_Method s_ScriptFunctions[] = {
    { "GetArenaTeam", &Script_GetArenaTeam },
    { "GetNumArenaTeamMembers", &Script_GetNumArenaTeamMembers },
    { "GetArenaTeamRosterInfo", &Script_GetArenaTeamRosterInfo },
    { "GetArenaTeamGdfInfo", &Script_GetArenaTeamGdfInfo },
    { "SetArenaTeamRosterSelection", &Script_SetArenaTeamRosterSelection },
    { "GetArenaTeamRosterSelection", &Script_GetArenaTeamRosterSelection },
    { "SortArenaTeamRoster", &Script_SortArenaTeamRoster },
    { "SetArenaTeamRosterShowOffline", &Script_SetArenaTeamRosterShowOffline },
    { "GetArenaTeamRosterShowOffline", &Script_GetArenaTeamRosterShowOffline },
    { "CloseArenaTeamRoster", &Script_CloseArenaTeamRoster },
    { "ArenaTeamRoster", &Script_ArenaTeamRoster },
    { "GetCurrentArenaSeason", &Script_GetCurrentArenaSeason },
    { "GetPreviousArenaSeason", &Script_GetPreviousArenaSeason },
};

// VERIFY: 2e34f30b auto
// OFFSET: 0x005A2AA0
void ArenaTeamInfoRegisterScriptFunctions() {
    for (uint32_t i = 0; i < sizeof(s_ScriptFunctions) / sizeof(s_ScriptFunctions[0]); i++) {
        FrameScript_RegisterFunction(s_ScriptFunctions[i].name, s_ScriptFunctions[i].method);
    }
}

// VERIFY: 066ee713 auto
// OFFSET: 0x005A2AD0
void ArenaTeamInfoUnregisterScriptFunctions() {
    for (uint32_t i = 0; i < sizeof(s_ScriptFunctions) / sizeof(s_ScriptFunctions[0]); i++) {
        FrameScript_UnregisterFunction(s_ScriptFunctions[i].name);
    }
}
