#include "QuestLog.h"
#include "Engine/Source/Base/CDataStore.h"
#include "WoW/Source/Net/Types.h"
#include "WoW/Source/Object/ObjectClient/Player_C.h"
#include "WoW/Source/ObjectMgrClient/ObjectMgrClient.h"
#include "WoW/Source/WowSvcs/WowSvcsClient/ClientServices.h"
#include <cfloat>
#include <cstring>
#include "Engine/Source/Gx/CGxTexFlags.h"
#include "Engine/Source/ConsoleBase/ConsoleVar.h"
#include "Engine/Source/ConsoleBase/ConsoleCommand.h"
#include "Engine/Source/ConsoleBase/IConsole.h"
#include "WoW/Source/DB/DBClient/DBCacheInstances.h"
#include "WoW/Source/Object/QuestCache.h"
#include "WoW/Source/Ui/GameUI.h"
#include "WoW/Source/Ui/MinimapFrame.h"
#include "WoW/Source/Ui/ReputationInfo.h"
#include "WoW/Source/Ui/ScriptEvents.h"
#include <ctime>
#include <cstdlib>
#include <malloc.h>
#include "Engine/Source/Storm/H/storm.h"
#include "WoW/Source/DB/DBClient/DBClient.h"
#include "WoW/Source/DB/Rec/AreaTableRec.h"
#include "WoW/Source/DB/Rec/QuestInfoRec.h"
#include "WoW/Source/DB/Rec/QuestSortRec.h"
#include "WoW/Source/Object/ObjectClient/Item_C.h"
#include "Engine/Source/FrameScript/FrameScript.h"
#include "WoW/Source/DB/Rec/FactionRec.h"
#include "WoW/Source/DB/Rec/QuestXPRec.h"
#include "WoW/Source/Object/CreatureStats.h"
#include "WoW/Source/Object/GameObjectStats.h"
#include "WoW/Source/Object/ItemStats.h"
#include "WoW/Source/Ui/ChatFrame.h"
#include "WoW/Source/Ui/QuestLogLeaderBoardParams.h"
#include "WoW/Source/Ui/WorldMap.h"
#include <cmath>
#include "WoW/Source/DB/Rec/DungeonMapRec.h"
#include "Engine/Source/Tempest/cmath.h"
#include "WoW/Source/DB/Rec/WorldMapAreaRec.h"
#include <cstdint>
#include "Engine/Source/FrameScript/FrameScript_Object.h"
#include "Engine/Source/lua-5.1/src/lauxlib.h"
#include "Engine/Source/lua-5.1/src/lua.h"
#include "WoW/Source/DB/Rec/SpellIconRec.h"
#include "WoW/Source/DB/Rec/SpellRec.h"
#include "WoW/Source/Object/Player.h"
#include "WoW/Source/Ui/QuestFrame.h"
#include "WoW/Source/UIUtil/Tooltip.h"
#include "WoW/Source/DB/Rec/CharTitlesRec.h"
#include "WoW/Source/Magic/MagicClient/SpellEnums.h"
#include "WoW/Source/Magic/MagicClient/Spell_C.h"
#include "WoW/Source/Ui/PartyFrame.h"
#include "WoW/Source/Ui/RaidInfo.h"
#include "Engine/Source/Tempest/C3Vector.h"
#include "Engine/Source/Os/TimeManager.h"

// STATIC: 0x00C23618
int32_t CGQuestLog::m_sortTypes[MAX_QUESTLOG_SORT_TYPES];

// STATIC: 0x00C23AD4
uint32_t CGQuestLog::m_numSortTypes;

// STATIC: 0x00C23AEC
int32_t CGQuestLog::m_questResetTime;

// STATIC: 0x00C23AF0
uint8_t CGQuestLog::m_trackedQuestsLoaded;

// STATIC: 0x00C23AD0
int32_t CGQuestLog::m_numQuest;

// STATIC: 0x00C23AF4
static uint32_t s_questCallbackCount;

// STATIC: 0x00AD1018
float CGQuestLog::m_questIconOverlapPushDist = 18.0f;

// STATIC: 0x00C23AD8
int32_t CGQuestLog::m_selectedQuest;

// STATIC: 0x00AD1014
float CGQuestLog::m_questIconOverlapDist = 12.0f;

// STATIC: 0x00A1C4A0
static const int32_t s_questGreenRange[20] = { 4, 4, 5, 5, 6, 6, 7, 7, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8 };

// STATIC: 0x00C23680
QuestWatch CGQuestLog::m_questWatches[MAX_WATCHABLE_QUESTS];

// STATIC: 0x00C237B0
QuestLogEntry CGQuestLog::m_quests[MAX_QUESTLOG_ENTRIES];

// STATIC: 0x00C23AE4
uint32_t CGQuestLog::m_numShownQuests;

// STATIC: 0x00C23ADC
int32_t CGQuestLog::m_abandonQuest;

// STATIC: 0x00C23AE0
uint32_t CGQuestLog::m_numQuestWatches;

// STATIC: 0x00C23AE8
int32_t CGQuestLog::m_timeOffset;

// STATIC: 0x00C23AF8
int32_t CGQuestLog::m_nextQuestUpdate;

// STATIC: 0x00C23AFC
static CVar* s_cvPOIShiftComplete;

// STATIC: 0x00C23B00
QuestPOIInfo CGQuestLog::m_questPOIs[MAX_QUESTLOG_QUESTS];

// VERIFY: 45bd143e manual
// OFFSET: 0x005E6FA0
void CGQuestLog::EnterWorld() {
    CDataStore msg;
    msg.Put(static_cast<uint32_t>(CMSG_QUERY_TIME));
    msg.Finalize();
    ClientServices::Send2(&msg);
    s_questCallbackCount = 0;
    CGQuestLog::Update(1);
}

// VERIFY: ff43712e manual
// OFFSET: 0x005E2860
int32_t CGQuestLog::GetQuestGreenRange() {
    CGPlayer_C* player = static_cast<CGPlayer_C*>(ClntObjMgrObjectPtr(ClntObjMgrGetActivePlayer(), TYPE_PLAYER, __FILE__, __LINE__));

    if (!player) {
        return 0;
    }

    uint32_t index = static_cast<int32_t>(player->m_unit->unitFieldLevel) / 5;

    if (index >= 20) {
        index = 19;
    }

    return s_questGreenRange[index];
}

// VERIFY: 673a158b manual
// OFFSET: 0x005DEC40
int32_t CGQuestLog::GetQuestAt(int32_t index) {
    if (index < 0 || index >= CGQuestLog::m_numQuest || CGQuestLog::m_quests[index].m_isHeader) {
        return 0;
    }

    return CGQuestLog::m_quests[index].m_questId;
}

// VERIFY: 8ecc7915 manual
// OFFSET: 0x005E71A0
void CGQuestLog::InitializeGame() {
    CGQuestLog::m_selectedQuest = 0;
    CGQuestLog::m_abandonQuest = 0;
    CGQuestLog::m_numQuest = 0;
    CGQuestLog::m_numShownQuests = 0;
    memset(CGQuestLog::m_quests, 0, sizeof(CGQuestLog::m_quests));
    CGQuestLog::m_numQuestWatches = 0;
    memset(CGQuestLog::m_questWatches, 0, sizeof(CGQuestLog::m_questWatches));
    CGQuestLog::m_timeOffset = 0;
    CGQuestLog::m_nextQuestUpdate = 0;

    for (uint32_t i = 0; i < MAX_QUESTLOG_QUESTS; i++) {
        QuestPOIInfo* poi = &CGQuestLog::m_questPOIs[i];
        poi->m_questId = 0;
        poi->m_iconMapId = 0;
        poi->m_iconObjectiveIndex = 0;
        poi->m_iconMapFloor = 0;
        poi->m_iconX = 0;
        poi->m_iconY = 0;
        poi->unused_0029 = 0;
        poi->m_visible = 0;
        poi->m_objectiveMask = 0;
    }

    CGxTexFlags flags(GxTex_Linear, 0, 0, 0, 0, 0, 1, 0, 0, 0);
    flags.m_forceMipTracking = 1;
    flags.m_renderTarget = 1;
    ClientServices::SetMessageHandler(SMSG_QUERY_TIME_RESPONSE, Packet_SMSG_QUERY_TIME_RESPONSE, nullptr);
    s_cvPOIShiftComplete = CVar::Register("POIShiftComplete", nullptr, CVAR_FLAGS::CVAR_NONE, "0.6", nullptr, 0, false, nullptr, false);
    ConsoleCommandRegister("UpdatePOI", UpdateQuestPOIHandler, CATEGORY_GAME, "Updates Quest POI from User Server");
}

// VERIFY: 988b76a4 auto
// OFFSET: 0x005DEBD0
int32_t CGQuestLog::GetSelectedLogEntry() {
    uint32_t index = 0;

    for (; index < static_cast<uint32_t>(CGQuestLog::m_numQuest); index++) {
        if (!CGQuestLog::m_quests[index].m_isHeader && CGQuestLog::m_quests[index].m_questId == CGQuestLog::m_selectedQuest) {
            break;
        }
    }

    if (index == static_cast<uint32_t>(CGQuestLog::m_numQuest)) {
        return -1;
    }

    return index;
}

// VERIFY: 17b653c2 auto
// OFFSET: 0x005DFF40
void CGQuestLog::SetServerTime(int32_t serverTime, int32_t resetTime) {
    int32_t now = static_cast<int32_t>(time(nullptr));
    CGQuestLog::m_timeOffset = now - serverTime;

    if (now == serverTime) {
        CGQuestLog::m_timeOffset = 1;
    }

    CGQuestLog::m_questResetTime = now + resetTime;
    CGQuestLog::m_nextQuestUpdate = now + TIME_SECONDS_PER_HOUR;

    if (now + TIME_SECONDS_PER_HOUR >= now + resetTime) {
        CGQuestLog::m_nextQuestUpdate = now + resetTime;
    }

    Script_SendUniqueSignal(SCRIPT_EVENT_QUEST_LOG_UPDATE);
}

// VERIFY: 98372535 manual
// OFFSET: 0x005DFFA0
void CGQuestLog::SetSelectedQuest(int32_t index) {
    if (CGQuestLog::m_selectedQuest) {
        DisplayQuestPoint(0.0f, 0.0f, 0, "");
    }

    if (index < 0 || index >= CGQuestLog::m_numQuest) {
        CGQuestLog::m_selectedQuest = 0;
    } else if (!CGQuestLog::m_quests[index].m_isHeader) {
        CGQuestLog::m_selectedQuest = CGQuestLog::m_quests[index].m_questId;
        AddQuestPointDisplay();
    }
}

// VERIFY: 4aaec04c manual
// OFFSET: 0x005E57E0
int32_t CGQuestLog::SetQuestExpired(uint32_t index) {
    if (index >= static_cast<uint32_t>(CGQuestLog::m_numQuest) || CGQuestLog::IsQuestCompleteEx(index, 1)) {
        return 0;
    }

    CGQuestLog::m_quests[index].m_expired = 1;

    if (ClntObjMgrObjectPtr(ClntObjMgrGetActivePlayer(), TYPE_PLAYER, __FILE__, __LINE__)) {
        CGPlayer_C::QueryQuestGiverStatusMultiple();
    }

    return 1;
}

// VERIFY: 5dcc8e24 auto
// OFFSET: 0x005DE980
void DisplayQuestFailed(int32_t id, const WOWGUID& guid, void* param, bool success) {
    if (!success) {
        ConsoleWrite("Invalid quest log entry", DEFAULT_COLOR);
        return;
    }

    QuestCache* quest = g_questDBCache.GetRecord(id, WOWGUID(), nullptr, nullptr, false);

    if (quest) {
        CGGameUI::DisplayError(ERR_QUEST_FAILED_S, quest->m_name);
    }
}

// VERIFY: 6e014a22 auto
// OFFSET: 0x005DE930
void QuestQueryCallback(int32_t id, const WOWGUID& guid, void* param, bool success) {
    if (success) {
        Script_SendUniqueSignal(SCRIPT_EVENT_QUEST_LOG_UPDATE);
    } else {
        ConsoleWrite("Invalid quest log entry", DEFAULT_COLOR);
    }
}

// VERIFY: 39afcd7d manual
// OFFSET: 0x005DED90
int32_t GetQuestItemRewards(const char* type, int32_t index) {
    if (!type || !*type || index < 0) {
        return 0;
    }

    WOWGUID none = WOWGUID();
    QuestCache* quest = g_questDBCache.GetRecord(CGQuestLog::m_selectedQuest, none, nullptr, nullptr, false);

    if (!quest) {
        return 0;
    }

    if (!SStrCmpI(type, "reward", STORM_MAX_STR)) {
        if (index < 4) {
            return quest->m_rewardItem[index];
        }

        return 0;
    }

    if (SStrCmpI(type, "choice", STORM_MAX_STR) || index >= 6) {
        return 0;
    }

    return quest->m_rewardChoiceItem[index];
}

// VERIFY: 88d84110 auto
// OFFSET: 0x005DEE30
BOOL CGQuestLog::IsQuestFailed(uint32_t index) {
    return index < static_cast<uint32_t>(CGQuestLog::m_numQuest) && !CGQuestLog::m_quests[index].m_isHeader && CGQuestLog::m_quests[index].m_expired;
}

// VERIFY: 1f30d3fb manual
// OFFSET: 0x005DEEB0
int32_t CGQuestLog::GetQuestIndex(int32_t questId) {
    for (int32_t i = 0; i < MAX_QUESTLOG_ENTRIES; i++) {
        if (!CGQuestLog::m_quests[i].m_isHeader && CGQuestLog::m_quests[i].m_questId == questId) {
            return i + 1;
        }
    }

    return 0;
}

// VERIFY: 728ea3e9 manual
// OFFSET: 0x005E0EA0
BOOL CGQuestLog::IsQuestCompleteEx(uint32_t index, BOOL requireObjectives) {
    if (index >= static_cast<uint32_t>(CGQuestLog::m_numQuest) || CGQuestLog::m_quests[index].m_isHeader) {
        return 0;
    }

    CGPlayer_C* player = static_cast<CGPlayer_C*>(ClntObjMgrObjectPtr(ClntObjMgrGetActivePlayer(), TYPE_PLAYER, __FILE__, __LINE__));

    if (!player) {
        return 0;
    }

    int32_t slot = CGQuestLog::m_quests[index].m_logSlot;
    PlayerQuestLogEntry* entry = slot >= 0 && slot <= MAX_QUESTLOG_QUESTS ? &player->m_player->playerQuestLog[slot] : nullptr;
    WOWGUID none = { 0 };
    QuestCache* quest = g_questDBCache.GetRecord(CGQuestLog::m_quests[index].m_questId, none, QuestQueryCallback, nullptr, false);

    if (!quest || !entry || (entry->m_state & QUEST_LOG_ENTRY_FAILED) || CGQuestLog::IsQuestFailed(index)) {
        return 0;
    }

    uint32_t special = quest->m_flags & QUEST_TEMPLATE_FLAGS::QUEST_FLAG_COMPLETION_STATE_MASK;

    if (!special && !quest->m_friendlyFactionId && !quest->m_hostileFactionId && !quest->m_rewardMoney) {
        BOOL hasObjectives = 0;

        for (uint32_t i = 0; i < QUEST_OBJECTIVES; i++) {
            if (quest->m_objectiveId[i]) {
                hasObjectives = 1;
                break;
            }
        }

        for (uint32_t i = 0; i < QUEST_COLLECT_ITEMS; i++) {
            if (quest->m_collectItemId[i]) {
                hasObjectives = 1;
                break;
            }
        }

        if (requireObjectives && !hasObjectives && !quest->m_requiredPlayersKilled) {
            return 0;
        }
    }

    if (special && !(entry->m_state & QUEST_LOG_ENTRY_COMPLETE)) {
        return 0;
    }

    if (quest->m_friendlyFactionId && GetRepListRepValue(quest->m_friendlyFactionId) < static_cast<int32_t>(quest->m_friendlyFactionAmount)) {
        return 0;
    }

    if (quest->m_hostileFactionId && GetRepListRepValue(quest->m_hostileFactionId) > static_cast<int32_t>(quest->m_hostileFactionAmount)) {
        return 0;
    }

    if (quest->m_rewardMoney < 0 && player->GetCoinage() < static_cast<uint32_t>(-quest->m_rewardMoney)) {
        return 0;
    }

    for (uint32_t i = 0; i < QUEST_OBJECTIVES; i++) {
        if (quest->m_objectiveId[i] && entry->GetCount(i) < quest->m_objectiveRequiredCount[i]) {
            return 0;
        }
    }

    for (uint32_t i = 0; i < QUEST_COLLECT_ITEMS; i++) {
        if (quest->m_collectItemId[i] && player->m_bag.GetItemTypeCount(quest->m_collectItemId[i], BAG_SEARCH_BANK) < static_cast<int32_t>(quest->m_collectItemCount[i])) {
            return 0;
        }
    }

    return static_cast<int32_t>(entry->GetCount(0)) >= static_cast<int32_t>(quest->m_requiredPlayersKilled);
}

// VERIFY: 7a39ad3c manual
// OFFSET: 0x005E10B0
bool CGQuestLog::HasNoObjectives(uint32_t index) {
    if (index >= static_cast<uint32_t>(CGQuestLog::m_numQuest) || CGQuestLog::m_quests[index].m_isHeader) {
        return false;
    }

    CGPlayer_C* player = static_cast<CGPlayer_C*>(ClntObjMgrObjectPtr(ClntObjMgrGetActivePlayer(), TYPE_PLAYER, __FILE__, __LINE__));

    if (!player) {
        return false;
    }

    int32_t slot = CGQuestLog::m_quests[index].m_logSlot;
    PlayerQuestLogEntry* entry = static_cast<uint32_t>(slot) <= MAX_QUESTLOG_QUESTS ? &player->m_player->playerQuestLog[slot] : nullptr;
    WOWGUID none = { 0 };
    QuestCache* quest = g_questDBCache.GetRecord(CGQuestLog::m_quests[index].m_questId, none, QuestQueryCallback, nullptr, false);

    if (!quest || !entry || (entry->m_state & QUEST_LOG_ENTRY_FAILED) || CGQuestLog::IsQuestFailed(index)) {
        return false;
    }

    for (uint32_t i = 0; i < QUEST_OBJECTIVES; i++) {
        if (quest->m_objectiveId[i]) {
            return false;
        }
    }

    for (uint32_t i = 0; i < QUEST_COLLECT_ITEMS; i++) {
        if (quest->m_collectItemId[i] && (quest->m_collectItemId[i] != quest->m_startingItemId || static_cast<int32_t>(quest->m_collectItemCount[i]) > 1)) {
            return false;
        }
    }

    return !quest->m_requiredPlayersKilled && !(quest->m_flags & QUEST_TEMPLATE_FLAGS::QUEST_FLAG_COMPLETION_STATE_MASK) && !quest->m_friendlyFactionId && !quest->m_hostileFactionId && quest->m_rewardMoney >= 0;
}

// VERIFY: e4a82c9a manual
// OFFSET: 0x005DED30
int32_t GetQuestSuggestedPlayers(int32_t index) {
    if (index < 0 || index >= CGQuestLog::m_numQuest || CGQuestLog::m_quests[index].m_isHeader) {
        return 0;
    }

    WOWGUID none = { 0 };
    QuestCache* quest = g_questDBCache.GetRecord(CGQuestLog::m_quests[index].m_questId, none, QuestQueryCallback, nullptr, false);

    if (!quest) {
        return 0;
    }

    return quest->m_suggestedPlayers;
}

// VERIFY: 00b5ee18 manual
// OFFSET: 0x005E0CC0
void CGQuestLog::AbandonSelectedQuest() {
    if (!CGQuestLog::m_abandonQuest || !ClntObjMgrObjectPtr(ClntObjMgrGetActivePlayer(), TYPE_PLAYER, __FILE__, __LINE__)) {
        return;
    }

    for (int32_t i = 0; i < MAX_QUESTLOG_ENTRIES; i++) {
        if (!CGQuestLog::m_quests[i].m_isHeader && CGQuestLog::m_quests[i].m_questId == CGQuestLog::m_abandonQuest) {
            CGPlayer_C::QuestLogRemoveQuest(static_cast<uint8_t>(CGQuestLog::m_quests[i].m_logSlot));
            return;
        }
    }
}

// VERIFY: 45625162 manual
// OFFSET: 0x005E1300
int32_t GetNumQuestLeaderBoards(int32_t questId, void (*callback)(int32_t id, const WOWGUID& guid, void* param, bool success), void* param) {
    int32_t count = 0;
    WOWGUID none = { 0 };
    QuestCache* quest = g_questDBCache.GetRecord(questId, none, callback, param, false);

    if (quest) {
        if (quest->m_endText[0]) {
            count = 1;
        }

        for (uint32_t i = 0; i < QUEST_OBJECTIVES; i++) {
            if (quest->m_objectiveId[i]) {
                count++;
            }
        }

        for (uint32_t i = 0; i < QUEST_COLLECT_ITEMS; i++) {
            if (static_cast<int32_t>(quest->m_collectItemId[i]) > 0 && (quest->m_collectItemId[i] != quest->m_startingItemId || static_cast<int32_t>(quest->m_collectItemCount[i]) > 1)) {
                count++;
            }
        }

        if (quest->m_friendlyFactionId) {
            count++;
        }

        if (quest->m_requiredPlayersKilled) {
            count++;
        }

        if (count) {
            return count;
        }
    }

    return CGQuestLog::IsQuestCompleteEx(CGQuestLog::GetQuestIndex(questId) - 1, 1) ? 1 : count;
}

// VERIFY: 390e816f manual
// OFFSET: 0x005E1FF0
int32_t CountQuestItemDropsNeeded(int32_t questId, void (*callback)(int32_t id, const WOWGUID& guid, void* param, bool success), void* param) {
    CGPlayer_C* player = static_cast<CGPlayer_C*>(ClntObjMgrObjectPtr(ClntObjMgrGetActivePlayer(), TYPE_PLAYER, __FILE__, __LINE__));

    if (!player) {
        return 0;
    }

    int32_t count = 0;
    WOWGUID none = { 0 };
    QuestCache* quest = g_questDBCache.GetRecord(questId, none, callback, param, false);

    if (quest) {
        for (uint32_t i = 0; i < QUEST_INTERMEDIATE_ITEMS; i++) {
            int32_t itemId = quest->m_intermediateItemId[i];

            if (itemId > 0 && (static_cast<uint32_t>(itemId) != quest->m_startingItemId || static_cast<int32_t>(quest->m_intermediateItemCount[i]) > 1) && !player->m_bag.GetItemTypeCount(itemId, BAG_SEARCH_BANK)) {
                count++;
            }
        }
    }

    return count;
}

// VERIFY: 89b5e6a8 manual
// OFFSET: 0x005E64D0
int32_t CGQuestLog::AddQuestWatch(int32_t questId, int32_t duration) {
    int32_t now = static_cast<int32_t>(time(nullptr));
    int32_t i;

    for (i = 0; i < MAX_QUESTLOG_ENTRIES; i++) {
        if (!CGQuestLog::m_quests[i].m_isHeader && CGQuestLog::m_quests[i].m_questId == questId) {
            break;
        }
    }

    if (i >= MAX_QUESTLOG_ENTRIES) {
        return now;
    }

    for (uint32_t j = 0; j < CGQuestLog::m_numQuestWatches; j++) {
        if (CGQuestLog::m_questWatches[j].m_questId == questId) {
            if (CGQuestLog::m_questWatches[j].m_expireTime > 0) {
                CGQuestLog::m_questWatches[j].m_expireTime = duration ? now + duration : 0;
            }

            return now;
        }
    }

    if (CGQuestLog::m_numQuestWatches < MAX_WATCHABLE_QUESTS) {
        uint32_t index = CGQuestLog::m_numQuestWatches;
        CGQuestLog::m_questWatches[index].m_questId = questId;
        CGQuestLog::m_questWatches[index].m_expireTime = duration ? duration + now : 0;
        CGQuestLog::m_numQuestWatches = index + 1;
        return CGQuestLog::SortQuestWatches();
    }

    return now;
}

// VERIFY: b5dd4e6f auto
// OFFSET: 0x005DE8F0
static void QuestQueryCounterCallback(int32_t id, const WOWGUID& guid, void* param, bool success) {
    if (!success) {
        ConsoleWrite("Invalid quest log entry", DEFAULT_COLOR);
        return;
    }

    if (s_questCallbackCount == 0 || --s_questCallbackCount == 0) {
        CGQuestLog::Update(1);
    }
}

// VERIFY: 51715ead manual
// OFFSET: 0x005DEA60
void CGQuestLog::RemoveQuestWatch(int32_t questId) {
    uint32_t count = CGQuestLog::m_numQuestWatches;
    uint32_t i;

    if (!count) {
        return;
    }

    for (i = 0; CGQuestLog::m_questWatches[i].m_questId != questId; i++) {
        if (i + 1 >= CGQuestLog::m_numQuestWatches) {
            return;
        }
    }

    for (; i < CGQuestLog::m_numQuestWatches - 1; i++) {
        CGQuestLog::m_questWatches[i].m_questId = CGQuestLog::m_questWatches[i + 1].m_questId;
        CGQuestLog::m_questWatches[i].m_expireTime = CGQuestLog::m_questWatches[i + 1].m_expireTime;
    }

    CGQuestLog::m_questWatches[count - 1].m_questId = 0;
    CGQuestLog::m_numQuestWatches = count - 1;
    CGQuestLog::m_questWatches[count - 1].m_expireTime = 0;
}

// VERIFY: cedecb8a auto
// OFFSET: 0x005DEAE0
int32_t GetQuestSortId(uint32_t index) {
    if (index >= static_cast<uint32_t>(CGQuestLog::m_numQuest)) {
        return -1;
    }

    int32_t sortType = CGQuestLog::m_quests[index].m_questId;

    if (!CGQuestLog::m_quests[index].m_isHeader) {
        WOWGUID none = { 0 };
        QuestCache* quest = g_questDBCache.GetRecord(sortType, none, nullptr, nullptr, false);

        if (!quest) {
            return -1;
        }

        sortType = quest->m_areaIdOrSortId;
    }

    for (uint32_t i = 0; i < CGQuestLog::m_numSortTypes; i++) {
        if (CGQuestLog::m_sortTypes[i] == sortType) {
            return i;
        }
    }

    return -1;
}

// VERIFY: d0925147 manual
// OFFSET: 0x005DEC70
const char* GetQuestTitleText(int32_t questId) {
    WOWGUID none = { 0 };
    QuestCache* quest = g_questDBCache.GetRecord(questId, none, QuestQueryCallback, nullptr, false);

    if (!quest) {
        return nullptr;
    }

    return quest->m_name;
}

// VERIFY: f8dc9db0 manual
// OFFSET: 0x005DECC0
uint32_t IsDailyQuest(int32_t index) {
    if (index < 0 || index >= CGQuestLog::m_numQuest || CGQuestLog::m_quests[index].m_isHeader) {
        return 0;
    }

    WOWGUID none = { 0 };
    QuestCache* quest = g_questDBCache.GetRecord(CGQuestLog::m_quests[index].m_questId, none, QuestQueryCallback, nullptr, false);

    if (!quest) {
        return 0;
    }

    return quest->m_flags & QUEST_TEMPLATE_FLAGS::QUEST_FLAG_DAILY;
}

// VERIFY: d701767c manual
// OFFSET: 0x005DEEE0
bool CGQuestLog::GetQuestPOIIcon(int32_t questId, bool* complete, int32_t* mapId, uint32_t* mapFloor, int32_t* x, int32_t* y, int32_t* objective) {
    for (uint32_t i = 0; i < MAX_QUESTLOG_QUESTS; i++) {
        QuestPOIInfo* poi = &CGQuestLog::m_questPOIs[i];

        if (poi->m_questId == questId) {
            *complete = poi->m_objectiveMask == 0xFFFFFFFF;
            *mapId = poi->m_iconMapId;
            *mapFloor = poi->m_iconMapFloor;
            *x = poi->m_iconX;
            *y = poi->m_iconY;
            *objective = poi->m_iconObjectiveIndex;
            return true;
        }
    }

    return false;
}

// VERIFY: e94a9f5a manual
// OFFSET: 0x005DEF60
void CGQuestLog::ShiftQuestWatches(uint32_t from, uint32_t to) {
    int32_t step;

    if (to > from && to < CGQuestLog::m_numQuestWatches) {
        step = 1;
    } else if (to < from && from < CGQuestLog::m_numQuestWatches) {
        step = -1;
    } else {
        return;
    }

    QuestWatch moved = CGQuestLog::m_questWatches[from];

    for (uint32_t i = from; i != to; i += step) {
        CGQuestLog::m_questWatches[i] = CGQuestLog::m_questWatches[i + step];
    }

    CGQuestLog::m_questWatches[to] = moved;
}

// VERIFY: db83baeb manual
// OFFSET: 0x005DFDC0
static int32_t QSortQuestSortTypes(const void* a, const void* b) {
    int32_t sortA = *static_cast<const int32_t*>(a);
    int32_t sortB = *static_cast<const int32_t*>(b);

    if (sortA == sortB) {
        return 0;
    }

    if (!sortA) {
        return -1;
    }

    if (!sortB) {
        return 1;
    }

    char nameA[256] = { 0 };
    char nameB[256] = { 0 };

    if (sortA >= 0) {
        AreaTableRec* area = g_areaTableDB.GetRecord(sortA);

        if (area) {
            SStrCopy(nameA, area->m_AreaName_lang, sizeof(nameA));
        }
    } else {
        QuestSortRec* sort = g_questSortDB.GetRecord(-sortA);

        if (sort) {
            SStrCopy(nameA, sort->m_SortName_lang, sizeof(nameA));
        }
    }

    if (sortB >= 0) {
        AreaTableRec* area = g_areaTableDB.GetRecord(sortB);

        if (area) {
            SStrCopy(nameB, area->m_AreaName_lang, sizeof(nameB));
        }
    } else {
        QuestSortRec* sort = g_questSortDB.GetRecord(-sortB);

        if (sort) {
            SStrCopy(nameB, sort->m_SortName_lang, sizeof(nameB));
        }
    }

    return SStrSortUTF8I(nameA, nameB, STORM_MAX_STR);
}

// VERIFY: 651d4dbc manual
// OFFSET: 0x005E0000
const char* GetQuestTitle(int32_t index) {
    if (index < 0 || index >= CGQuestLog::m_numQuest) {
        return nullptr;
    }

    int32_t id = CGQuestLog::m_quests[index].m_questId;

    if (!CGQuestLog::m_quests[index].m_isHeader) {
        return GetQuestTitleText(id);
    }

    if (id > 0) {
        AreaTableRec* area = g_areaTableDB.GetRecord(id);

        if (area) {
            return area->m_AreaName_lang;
        }
    } else if (id < 0) {
        QuestSortRec* sort = g_questSortDB.GetRecord(-id);

        if (sort) {
            return sort->m_SortName_lang;
        }
    } else {
        return "Missing header! (quest designers)";
    }

    return nullptr;
}

// VERIFY: 12e6b2ec manual
// OFFSET: 0x005E0070
const char* GetQuestTag(int32_t index) {
    if (index < 0 || index >= CGQuestLog::m_numQuest || CGQuestLog::m_quests[index].m_isHeader) {
        return nullptr;
    }

    WOWGUID none = { 0 };
    QuestCache* quest = g_questDBCache.GetRecord(CGQuestLog::m_quests[index].m_questId, none, QuestQueryCallback, nullptr, false);
    QuestInfoRec* info;

    if (!quest || !(info = g_questInfoDB.GetRecord(quest->m_infoId))) {
        return nullptr;
    }

    return info->m_InfoName_lang;
}

// VERIFY: 074af98c auto
// OFFSET: 0x005E00E0
BOOL CGQuestLog::IsSelectedQuestExpired() {
    uint32_t index = CGQuestLog::GetSelectedLogEntry();
    return index < static_cast<uint32_t>(CGQuestLog::m_numQuest) && !CGQuestLog::m_quests[index].m_isHeader && CGQuestLog::m_quests[index].m_expired;
}

// VERIFY: e7d44bdf auto
// OFFSET: 0x005E08A0
int32_t Packet_SMSG_QUERY_TIME_RESPONSE(void* param, NETMESSAGE msgId, uint32_t time, CDataStore* msg) {
    uint32_t serverTime = 0;
    uint32_t resetTime;
    msg->Get(serverTime);
    msg->Get(resetTime);
    CGQuestLog::SetServerTime(serverTime, resetTime);
    return 1;
}

// VERIFY: f903a683 manual
// OFFSET: 0x005E08F0
static int32_t QSortQuestLogEntries(const void* a, const void* b) {
    QuestLogEntry entryA = *static_cast<const QuestLogEntry*>(a);
    QuestLogEntry entryB = *static_cast<const QuestLogEntry*>(b);
    int32_t idA = entryA.m_questId;
    int32_t idB = entryB.m_questId;
    int32_t headerA = entryA.m_isHeader;
    int32_t headerB = entryB.m_isHeader;
    WOWGUID none = { 0 };
    QuestCache* questA = headerA ? nullptr : g_questDBCache.GetRecord(idA, none, nullptr, nullptr, false);
    QuestCache* questB = headerB ? nullptr : g_questDBCache.GetRecord(idB, none, nullptr, nullptr, false);
    uint32_t sortA = 0;
    uint32_t sortB;
    uint32_t i;

    if (headerA) {
        for (i = 0; i < MAX_QUESTLOG_SORT_TYPES && CGQuestLog::m_sortTypes[i] != idA; i++) {
        }
    } else {
        if (!questA) {
            return 0;
        }

        for (i = 0; i < MAX_QUESTLOG_SORT_TYPES && CGQuestLog::m_sortTypes[i] != static_cast<int32_t>(questA->m_areaIdOrSortId); i++) {
        }
    }

    if (i < MAX_QUESTLOG_SORT_TYPES) {
        sortA = i;
    }

    if (headerB) {
        for (i = 0; i < MAX_QUESTLOG_SORT_TYPES && CGQuestLog::m_sortTypes[i] != idB; i++) {
        }
    } else {
        if (!questB) {
            return 0;
        }

        for (i = 0; i < MAX_QUESTLOG_SORT_TYPES && CGQuestLog::m_sortTypes[i] != static_cast<int32_t>(questB->m_areaIdOrSortId); i++) {
        }
    }

    sortB = i < MAX_QUESTLOG_SORT_TYPES ? i : 0;
    int32_t hiddenA = !headerA && sortA < MAX_QUESTLOG_SORT_TYPES && !((1 << sortA) & s_cvQuestLogCollapseFilter->m_intValue);
    int32_t hiddenB = !headerB && sortB < MAX_QUESTLOG_SORT_TYPES && !((1 << sortB) & s_cvQuestLogCollapseFilter->m_intValue);

    if (hiddenA) {
        if (hiddenB) {
            return 0;
        }

        return 2 * hiddenA - 1;
    }

    if (hiddenB) {
        return 2 * hiddenA - 1;
    }

    if (sortA != sortB) {
        return sortA < sortB ? -1 : 1;
    }

    if (headerA) {
        return -1;
    }

    if (headerB) {
        return 1;
    }

    int32_t levelA = questA->m_level;
    int32_t levelB = questB->m_level;
    CGPlayer_C* player = static_cast<CGPlayer_C*>(ClntObjMgrObjectPtr(ClntObjMgrGetActivePlayer(), TYPE_PLAYER, __FILE__, __LINE__));

    if (player) {
        if (levelA == -1) {
            levelA = player->m_unit->unitFieldLevel;
        }

        if (levelB == -1) {
            levelB = player->m_unit->unitFieldLevel;
        }
    }

    if (levelA == levelB) {
        return SStrSortUTF8I(questA->m_name, questB->m_name, STORM_MAX_STR);
    }

    return levelA >= levelB ? 1 : -1;
}

// VERIFY: 01ac7701 auto
// OFFSET: 0x005E0B80
void CGQuestLog::FilterAndSortQuests() {
    qsort(CGQuestLog::m_quests, CGQuestLog::m_numQuest, sizeof(QuestLogEntry), QSortQuestLogEntries);
    CGQuestLog::m_numShownQuests = CGQuestLog::m_numQuest;

    for (uint32_t i = 0; i < static_cast<uint32_t>(CGQuestLog::m_numQuest); i++) {
        if (CGQuestLog::m_quests[i].m_isHeader) {
            continue;
        }

        uint32_t sortId = GetQuestSortId(i);

        if (sortId < MAX_QUESTLOG_SORT_TYPES && !((1 << sortId) & s_cvQuestLogCollapseFilter->m_intValue)) {
            CGQuestLog::m_numShownQuests--;
        }
    }
}

// VERIFY: 8af272a7 auto
// OFFSET: 0x005E0C00
void CGQuestLog::CollapseHeader(uint32_t index, int32_t collapse) {
    if (index < static_cast<uint32_t>(CGQuestLog::m_numQuest) && CGQuestLog::m_quests[index].m_isHeader) {
        uint32_t i;

        for (i = 0; i < CGQuestLog::m_numSortTypes; i++) {
            if (CGQuestLog::m_sortTypes[i] == CGQuestLog::m_quests[index].m_questId) {
                break;
            }
        }

        if (i == CGQuestLog::m_numSortTypes) {
            return;
        }

        int32_t filter = s_cvQuestLogCollapseFilter->m_intValue;
        int32_t bit = 1 << i;
        s_cvQuestLogCollapseFilter->Set(collapse ? filter & ~bit : filter | bit, true, false, false, true);
    } else {
        s_cvQuestLogCollapseFilter->Set((collapse != 0) - 1, true, false, false, true);
    }

    CGQuestLog::FilterAndSortQuests();
    Script_SendUniqueSignal(SCRIPT_EVENT_QUEST_LOG_UPDATE);
}

// VERIFY: 89bc5f8b manual
// OFFSET: 0x005E0D20
int32_t GetQuestLevel(int32_t questId) {
    WOWGUID none = { 0 };
    QuestCache* quest = g_questDBCache.GetRecord(questId, none, QuestQueryCallback, nullptr, false);

    if (!quest) {
        return 0;
    }

    CGPlayer_C* player = static_cast<CGPlayer_C*>(ClntObjMgrObjectPtr(ClntObjMgrGetActivePlayer(), TYPE_PLAYER, __FILE__, __LINE__));

    if (player && quest->m_level == 0xFFFFFFFF) {
        return player->m_unit->unitFieldLevel;
    }

    return quest->m_level;
}

// VERIFY: 92305a9d auto
// OFFSET: 0x005E0DA0
CGItem_C* CGQuestLog::GetQuestSpecialItem(uint32_t index) {
    if (index >= static_cast<uint32_t>(CGQuestLog::m_numQuest) || CGQuestLog::m_quests[index].m_isHeader) {
        return nullptr;
    }

    WOWGUID none = { 0 };
    QuestCache* quest = g_questDBCache.GetRecord(CGQuestLog::m_quests[index].m_questId, none, QuestQueryCallback, nullptr, false);

    if (!quest || (!quest->m_startingItemId && !(quest->m_flags & QUEST_TEMPLATE_FLAGS::QUEST_FLAG_DISPLAY_ITEM_IN_TRACKER))) {
        return nullptr;
    }

    CGPlayer_C* player = ClntObjMgrGetActivePlayerObj();

    if (!player) {
        return nullptr;
    }

    CGBag_C* bag = &player->m_bag;
    CGItem_C* item = bag->FindItemOfType(quest->m_startingItemId, BAG_SEARCH_NONE);

    if (item && item->CanBeUsed()) {
        return item;
    }

    if (!(quest->m_flags & QUEST_TEMPLATE_FLAGS::QUEST_FLAG_DISPLAY_ITEM_IN_TRACKER)) {
        return nullptr;
    }

    for (uint32_t i = 0; i < QUEST_INTERMEDIATE_ITEMS; i++) {
        if (!quest->m_intermediateItemId[i]) {
            continue;
        }

        item = bag->FindItemOfType(quest->m_intermediateItemId[i], BAG_SEARCH_NONE);

        if (item && item->CanBeUsed()) {
            return item;
        }
    }

    return nullptr;
}

// VERIFY: 716d0e51 manual
// OFFSET: 0x005E28B0
bool CGQuestLog::HasQuestPOI(int32_t questId) {
    if (!ClntObjMgrObjectPtr(ClntObjMgrGetActivePlayer(), TYPE_PLAYER, __FILE__, __LINE__) || questId <= 0) {
        return false;
    }

    for (uint32_t i = 0; i < MAX_QUESTLOG_QUESTS; i++) {
        if (CGQuestLog::m_questPOIs[i].m_questId == questId) {
            return true;
        }
    }

    return false;
}

// VERIFY: 86468e46 manual
// OFFSET: 0x005E6940
void CGQuestLog::Update(BOOL rebuild) {
    if (!rebuild) {
        Script_SendUniqueSignal(SCRIPT_EVENT_QUEST_LOG_UPDATE);
        return;
    }

    if (s_questCallbackCount) {
        return;
    }

    CGPlayer_C* player = static_cast<CGPlayer_C*>(ClntObjMgrObjectPtr(ClntObjMgrGetActivePlayer(), TYPE_PLAYER, __FILE__, __LINE__));

    if (!player) {
        return;
    }

    int32_t filter = s_cvQuestLogCollapseFilter->m_intValue;
    uint32_t numOldSortTypes = CGQuestLog::m_numSortTypes;
    int32_t* oldSortTypes = static_cast<int32_t*>(alloca(numOldSortTypes * sizeof(int32_t)));

    for (uint32_t i = 0; i < CGQuestLog::m_numSortTypes; i++) {
        oldSortTypes[i] = CGQuestLog::m_sortTypes[i];

        if ((1 << i) & filter) {
            oldSortTypes[i] = -oldSortTypes[i];
        }
    }

    memset(CGQuestLog::m_quests, 0, sizeof(CGQuestLog::m_quests));
    memset(CGQuestLog::m_sortTypes, 0, sizeof(CGQuestLog::m_sortTypes));
    CGQuestLog::m_numQuest = 0;
    CGQuestLog::m_numSortTypes = 0;
    s_questCallbackCount = 0;
    int32_t numUnknown = 0;
    int32_t unknown[MAX_QUESTLOG_QUESTS] = { 0 };
    int32_t timeOffset = CGQuestLog::m_timeOffset;

    for (uint32_t slot = 0; slot < MAX_QUESTLOG_QUESTS; slot++) {
        PlayerQuestLogEntry* entry = slot > MAX_QUESTLOG_QUESTS ? nullptr : &player->m_player->playerQuestLog[slot];
        int32_t questId = entry->m_questId;

        if (questId <= 0) {
            continue;
        }

        WOWGUID none = { 0 };
        QuestCache* quest = g_questDBCache.GetRecord(questId, none, QuestQueryCounterCallback, nullptr, false);

        if (!quest) {
            s_questCallbackCount++;
            continue;
        }

        if (!CGQuestLog::HasQuestPOI(questId)) {
            numUnknown++;
            unknown[slot] = questId;
        }

        CGQuestLog::m_quests[CGQuestLog::m_numQuest].m_questId = questId;
        CGQuestLog::m_quests[CGQuestLog::m_numQuest].m_logSlot = slot;
        CGQuestLog::m_numQuest++;

        if (entry->m_time && !(entry->m_state & QUEST_LOG_ENTRY_FAILED) && timeOffset + static_cast<int32_t>(entry->m_time) - static_cast<int32_t>(time(nullptr)) - 1 < 0) {
            CGQuestLog::SetQuestExpired(CGQuestLog::m_numQuest - 1);
        }

        uint32_t i;

        for (i = 0; i < CGQuestLog::m_numSortTypes; i++) {
            if (CGQuestLog::m_sortTypes[i] == static_cast<int32_t>(quest->m_areaIdOrSortId)) {
                break;
            }
        }

        if (i == CGQuestLog::m_numSortTypes) {
            STORM_ASSERT(i < ARRSIZE(CGQuestLog::m_sortTypes)); // 12213: "j < ARRSIZE(m_sortTypes)"
            CGQuestLog::m_sortTypes[i] = quest->m_areaIdOrSortId;
            CGQuestLog::m_numSortTypes++;
            CGQuestLog::m_quests[CGQuestLog::m_numQuest].m_questId = quest->m_areaIdOrSortId;
            CGQuestLog::m_quests[CGQuestLog::m_numQuest].m_isHeader = 1;
            CGQuestLog::m_numQuest++;
        }
    }

    qsort(CGQuestLog::m_sortTypes, CGQuestLog::m_numSortTypes, sizeof(int32_t), QSortQuestSortTypes);

    for (uint32_t i = 0; i < CGQuestLog::m_numSortTypes; i++) {
        uint32_t j;

        for (j = 0; j < numOldSortTypes; j++) {
            if (oldSortTypes[j] == CGQuestLog::m_sortTypes[i]) {
                filter &= ~(1 << i);
                break;
            }

            if (oldSortTypes[j] == -CGQuestLog::m_sortTypes[i]) {
                filter |= 1 << i;
                break;
            }
        }

        if (j >= numOldSortTypes) {
            filter |= 1 << i;
        }
    }

    s_cvQuestLogCollapseFilter->Set(filter, true, false, false, true);
    CGQuestLog::FilterAndSortQuests();

    if (!CGQuestLog::m_trackedQuestsLoaded && CGQuestLog::m_numQuest) {
        CGQuestLog::LoadTrackedQuests();
    }

    bool found = true;

    for (uint32_t i = 0; i < CGQuestLog::m_numQuestWatches; i++) {
        if (!found) {
            i--;
        }

        found = false;

        for (int32_t j = 0; j < CGQuestLog::m_numQuest; j++) {
            if (!CGQuestLog::m_quests[j].m_isHeader && CGQuestLog::m_quests[j].m_questId == CGQuestLog::m_questWatches[i].m_questId) {
                found = true;
                break;
            }
        }

        if (!found) {
            CGQuestLog::RemoveQuestWatch(CGQuestLog::m_questWatches[i].m_questId);
        }
    }

    Script_SendUniqueSignal(SCRIPT_EVENT_QUEST_LOG_UPDATE);

    if (numUnknown) {
        CDataStore msg;
        msg.Put(static_cast<uint32_t>(CMSG_QUEST_POI_QUERY));
        msg.Put(static_cast<uint32_t>(numUnknown));

        for (uint32_t i = 0; i < MAX_QUESTLOG_QUESTS; i++) {
            if (unknown[i]) {
                msg.Put(static_cast<uint32_t>(unknown[i]));
            }
        }

        msg.Finalize();
        ClientServices::Send2(&msg);
    }

    if (CGQuestLog::m_nextQuestUpdate && static_cast<int32_t>(time(nullptr)) >= CGQuestLog::m_nextQuestUpdate) {
        CDataStore msg;
        msg.Put(static_cast<uint32_t>(CMSG_QUERY_TIME));
        msg.Finalize();
        ClientServices::Send2(&msg);
        CGQuestLog::m_nextQuestUpdate = 0;
    }
}

// VERIFY: b7033214 manual
// OFFSET: 0x005DE960
static void QuestSelectQueryCallback(int32_t id, const WOWGUID& guid, void* param, bool success) {
    if (success) {
        AddQuestPointDisplay();
    } else {
        ConsoleWrite("Invalid quest log entry", DEFAULT_COLOR);
    }
}

// VERIFY: 428ace85 auto
// OFFSET: 0x005DE9E0
void QuestCreatureQueryCallback(int32_t id, const WOWGUID& guid, void* param, bool success) {
    if (success) {
        Script_SendUniqueSignal(SCRIPT_EVENT_QUEST_LOG_UPDATE);
    } else {
        ConsoleWrite("Invalid creature in quest", DEFAULT_COLOR);
    }
}

// VERIFY: d89748b4 auto
// OFFSET: 0x005DEA10
void ObjectQueryCallback(int32_t id, const WOWGUID& guid, void* param, bool success) {
    if (success) {
        Script_SendUniqueSignal(SCRIPT_EVENT_QUEST_LOG_UPDATE);
    } else {
        ConsoleWrite("Invalid object in quest", DEFAULT_COLOR);
    }
}

// VERIFY: 3a839b20 auto
// OFFSET: 0x005DEA40
void ItemQueryCallback(int32_t id, const WOWGUID& guid, void* param, bool success) {
    if (success) {
        Script_SendUniqueSignal(SCRIPT_EVENT_QUEST_LOG_UPDATE);
    }
}

// VERIFY: 594f69d5 auto
// OFFSET: 0x005DEB60
void AddQuestPointDisplay() {
    WOWGUID none = { 0 };
    QuestCache* quest = g_questDBCache.GetRecord(CGQuestLog::m_selectedQuest, none, QuestSelectQueryCallback, nullptr, false);

    if (quest) {
        DisplayQuestPoint(quest->m_pointX, quest->m_pointY, quest->m_pointOptional, quest->m_name);
    }
}

// VERIFY: 7928c50e manual
// OFFSET: 0x005DE8C0
int32_t CGQuestLog::GetQuestLogSlot(int32_t index) {
    if (index < 0 || index >= CGQuestLog::m_numQuest || CGQuestLog::m_quests[index].m_isHeader) {
        return -1;
    }

    return CGQuestLog::m_quests[index].m_logSlot;
}

// VERIFY: f0f3c6ea manual
// OFFSET: 0x005E0420
int32_t CalculateExperience(int32_t questId, int32_t level) {
    WOWGUID none = { 0 };
    QuestCache* quest = g_questDBCache.GetRecord(questId, none, nullptr, nullptr, false);

    if (!quest) {
        return 0;
    }

    int32_t questLevel = quest->m_level;
    QuestXPRec* xp = g_questXPDB.GetRecord(questLevel != -1 ? questLevel : level);

    if (!xp) {
        return 0;
    }

    int32_t diff = 2 * ((questLevel != -1 ? questLevel : level) - level) + 20;
    int32_t factor;

    if (diff > 10) {
        factor = 10;
    } else if (diff >= 1) {
        factor = diff;
    } else {
        factor = 1;
    }

    int32_t value = factor * xp->m_difficulty[quest->m_xPId] / 10;

    if (value <= 100) {
        return 5 * ((value + 2) / 5);
    }

    if (value <= 500) {
        return 10 * ((value + 5) / 10);
    }

    if (value <= 1000) {
        return 25 * ((value + 12) / 25);
    }

    return 50 * ((value + 25) / 50);
}

// VERIFY: 0b7beaf9 manual
// OFFSET: 0x005E11D0
BOOL CGQuestLog::IsOnQuest(int32_t questId) {
    CGPlayer_C* player = static_cast<CGPlayer_C*>(ClntObjMgrObjectPtr(ClntObjMgrGetActivePlayer(), TYPE_PLAYER, __FILE__, __LINE__));

    if (!player || (player->m_modelFlags & OBJECT_MODEL_FLAGS::OBJECT_MODEL_FLAG_DISABLED)) {
        return 0;
    }

    for (uint32_t slot = 0; slot < MAX_QUESTLOG_QUESTS; slot++) {
        PlayerQuestLogEntry* entry = slot > MAX_QUESTLOG_QUESTS ? nullptr : &player->m_player->playerQuestLog[slot];

        if (entry && entry->m_questId && static_cast<int32_t>(entry->m_questId) == questId) {
            return 1;
        }
    }

    return 0;
}

// VERIFY: c20187b5 manual
// OFFSET: 0x005E1460
int32_t CGQuestLog::GetQuestLeaderBoardByID(int32_t questId, QuestLogLeaderBoardParams* params) {
    if (!params) {
        return 0;
    }

    char* text = params->m_text;
    params->m_text[0] = 0;
    char* type = params->m_type;
    params->m_type[0] = 0;
    params->m_complete = 0;
    int32_t showProgress = params->m_showProgress;
    CGPlayer_C* player = static_cast<CGPlayer_C*>(ClntObjMgrObjectPtr(ClntObjMgrGetActivePlayer(), TYPE_PLAYER, __FILE__, __LINE__));

    if (!player) {
        return 0;
    }

    if (!questId) {
        questId = CGQuestLog::m_selectedQuest;
    }

    int32_t requireLog = params->m_requireLogEntry;
    int32_t slot = -1;

    if (requireLog) {
        int32_t index = CGQuestLog::GetQuestIndex(questId) - 1;

        if (index < 0) {
            int32_t selected = CGQuestLog::GetSelectedLogEntry();
            slot = selected < 0 ? 0 : CGQuestLog::m_quests[selected].m_logSlot;
        } else {
            slot = CGQuestLog::GetQuestLogSlot(index);
        }
    }

    if (questId <= 0 || (requireLog && slot < 0)) {
        return 0;
    }

    WOWGUID none = { 0 };
    QuestCache* quest = g_questDBCache.GetRecord(questId, none, params->m_questCallback, params->m_param, false);
    PlayerQuestLogEntry* entry = static_cast<uint32_t>(slot) > MAX_QUESTLOG_QUESTS ? nullptr : &player->m_player->playerQuestLog[slot];

    if (!quest || (params->m_requireLogEntry && !entry)) {
        return 0;
    }

    int32_t found = -1;

    if (quest->m_endText[0]) {
        found = 0;

        if (!params->m_index) {
            SStrCopy(text, quest->m_endText, STORM_MAX_STR);
            SStrCopy(type, "event", STORM_MAX_STR);

            if (entry) {
                params->m_complete = entry->m_state & QUEST_LOG_ENTRY_COMPLETE;
            }

            return 1;
        }
    }

    char buffer[4096];

    for (uint32_t i = 0; found < params->m_index && i < QUEST_OBJECTIVES; i++) {
        if (!quest->m_objectiveId[i]) {
            if (params->m_countEmpty) {
                found++;
            }

            continue;
        }

        if (++found != params->m_index) {
            continue;
        }

        int32_t count = entry ? entry->GetCount(i) : 0;
        int32_t required = quest->m_objectiveRequiredCount[i];
        int32_t objective = quest->m_objectiveId[i];
        const char* objectiveText = quest->m_objectiveText[i];

        if (objectiveText[0]) {
            if (showProgress) {
                SStrPrintf(buffer, sizeof(buffer), FrameScript_GetText("QUEST_OBJECTS_FOUND", -1, GENDER_NOT_APPLICABLE), objectiveText, count, required);
                params->m_complete = count >= required;
            } else {
                SStrPrintf(buffer, sizeof(buffer), FrameScript_GetText("QUEST_OBJECTS_FOUND_NOPROGRESS", -1, GENDER_NOT_APPLICABLE), objectiveText, required);
            }
        } else if (objective >= 0) {
            CreatureStats_C* creature = g_creatureDBCache.GetRecord(objective, none, params->m_creatureCallback, params->m_param, false);
            uint32_t plural = FrameScript_GetPluralIndex(required);

            if (showProgress) {
                const char* format = FrameScript_GetText("QUEST_MONSTERS_KILLED", -1, GENDER_NOT_APPLICABLE);
                SStrPrintf(buffer, sizeof(buffer), format, creature ? creature->GetName(plural) : " ", count, required);
                params->m_complete = count >= required;
            } else {
                const char* format = FrameScript_GetText("QUEST_MONSTERS_KILLED_NOPROGRESS", -1, GENDER_NOT_APPLICABLE);
                SStrPrintf(buffer, sizeof(buffer), format, creature ? creature->GetName(plural) : " ", required);
            }
        } else {
            GameObjectStats_C* object = g_gameObjectDBCache.GetRecord(objective & QUEST_OBJECTIVE_ID_MASK, none, params->m_objectCallback, params->m_param, false);
            uint32_t plural = FrameScript_GetPluralIndex(required);

            if (showProgress) {
                const char* format = FrameScript_GetText("QUEST_OBJECTS_FOUND", -1, GENDER_NOT_APPLICABLE);
                SStrPrintf(buffer, sizeof(buffer), format, object ? object->GetName(plural) : " ", count, required);
                params->m_complete = count >= required;
            } else {
                const char* format = FrameScript_GetText("QUEST_OBJECTS_FOUND_NOPROGRESS", -1, GENDER_NOT_APPLICABLE);
                SStrPrintf(buffer, sizeof(buffer), format, object ? object->GetName(plural) : " ", required);
            }
        }

        SStrCopy(text, buffer, STORM_MAX_STR);
        SStrCopy(type, quest->m_objectiveId[i] >= 0 ? "monster" : "object", STORM_MAX_STR);
        return 1;
    }

    for (uint32_t i = 0; i < 6 && found < params->m_index; i++) {
        int32_t itemId = quest->m_collectItemId[i];

        if (itemId <= 0 || (static_cast<uint32_t>(itemId) == quest->m_startingItemId && static_cast<int32_t>(quest->m_collectItemCount[i]) <= 1)) {
            if (params->m_countEmpty) {
                found++;
            }

            continue;
        }

        if (++found != params->m_index) {
            continue;
        }

        ItemStats_C* item = g_itemDBCache.GetRecord(itemId, none, params->m_itemCallback, params->m_param, false);
        int32_t required = quest->m_collectItemCount[i];
        uint32_t plural = FrameScript_GetPluralIndex(required);

        if (showProgress) {
            int32_t have = required;

            if (player->m_bag.GetItemTypeCount(itemId, BAG_SEARCH_BANK) < required) {
                have = player->m_bag.GetItemTypeCount(itemId, BAG_SEARCH_BANK);
            }

            const char* format = FrameScript_GetText("QUEST_ITEMS_NEEDED", -1, GENDER_NOT_APPLICABLE);
            SStrPrintf(buffer, sizeof(buffer), format, item ? item->GetName(plural) : " ", have, required);
            params->m_complete = have >= required;
        } else {
            const char* format = FrameScript_GetText("QUEST_ITEMS_NEEDED_NOPROGRESS", -1, GENDER_NOT_APPLICABLE);
            SStrPrintf(buffer, sizeof(buffer), format, item ? item->GetName(plural) : " ", required);
        }

        SStrCopy(text, buffer, STORM_MAX_STR);
        SStrCopy(type, "item", STORM_MAX_STR);
        return 1;
    }

    if (!CGQuestLog::IsQuestCompleteEx(CGQuestLog::GetQuestIndex(questId) - 1, 1)) {
        for (uint32_t i = 0; found < params->m_index && i < QUEST_INTERMEDIATE_ITEMS; i++) {
            int32_t itemId = quest->m_intermediateItemId[i];

            if (itemId <= 0) {
                if (params->m_countEmpty) {
                    found++;
                }

                continue;
            }

            if (++found != params->m_index) {
                continue;
            }

            ItemStats_C* item = g_itemDBCache.GetRecord(itemId, none, params->m_itemCallback, params->m_param, false);
            uint32_t plural = FrameScript_GetPluralIndex(1);
            int32_t have = player->m_bag.GetItemTypeCount(itemId, BAG_SEARCH_BANK);
            const char* format = FrameScript_GetText("QUEST_INTERMEDIATE_ITEMS_NEEDED", -1, GENDER_NOT_APPLICABLE);
            const char* name;

            if (item) {
                name = item->m_name[plural];

                if (!name || !*name) {
                    name = item->m_name[0];
                }
            } else {
                name = " ";
            }

            SStrPrintf(buffer, sizeof(buffer), format, name, have);
            params->m_complete = have >= 1;
            SStrCopy(text, buffer, STORM_MAX_STR);
            SStrCopy(type, "item", STORM_MAX_STR);
            return 1;
        }
    }

    if (quest->m_requiredPlayersKilled) {
        int32_t count = entry ? entry->GetCount(0) : 0;

        if (showProgress) {
            SStrPrintf(buffer, sizeof(buffer), FrameScript_GetText("QUEST_PLAYERS_KILLED", -1, GENDER_NOT_APPLICABLE), count, quest->m_requiredPlayersKilled);
            params->m_complete = count >= static_cast<int32_t>(quest->m_requiredPlayersKilled);
        } else {
            SStrPrintf(buffer, sizeof(buffer), FrameScript_GetText("QUEST_PLAYERS_KILLED_NOPROGRESS", -1, GENDER_NOT_APPLICABLE), quest->m_requiredPlayersKilled);
        }

        SStrCopy(text, buffer, STORM_MAX_STR);
        SStrCopy(type, "player", STORM_MAX_STR);
        return 1;
    }

    FactionRec* faction;

    if (quest->m_friendlyFactionId && (faction = g_factionDB.GetRecord(quest->m_friendlyFactionId))) {
        int32_t amount = quest->m_friendlyFactionAmount;
        int32_t rank;

        if (amount >= 42000) {
            rank = 7;
        } else if (amount >= 21000) {
            rank = 6;
        } else if (amount >= 9000) {
            rank = 5;
        } else if (amount >= 3000) {
            rank = 4;
        } else if (amount >= 0) {
            rank = 3;
        } else if (amount >= -3000) {
            rank = 2;
        } else {
            rank = amount >= -6000;
        }

        char needed[64];
        char current[64];
        SStrPrintf(buffer, sizeof(buffer), "FACTION_STANDING_LABEL%d", rank + 1);
        SStrCopy(needed, player->GetFrameScriptText(buffer, -1), sizeof(needed));

        if (showProgress) {
            SStrPrintf(buffer, sizeof(buffer), "FACTION_STANDING_LABEL%d", CGReputationInfo::GetFactionStandingReaction(quest->m_friendlyFactionId) + 1);
            SStrCopy(current, player->GetFrameScriptText(buffer, -1), sizeof(current));
            SStrPrintf(buffer, sizeof(buffer), FrameScript_GetText("QUEST_FACTION_NEEDED", -1, GENDER_NOT_APPLICABLE), faction->m_name_lang, current, needed);
            params->m_complete = GetRepListRepValue(quest->m_friendlyFactionId) >= amount;
        } else {
            SStrPrintf(buffer, sizeof(buffer), FrameScript_GetText("QUEST_FACTION_NEEDED_NOPROGRESS", -1, GENDER_NOT_APPLICABLE), faction->m_name_lang, needed);
        }

        SStrCopy(text, buffer, STORM_MAX_STR);
        SStrCopy(type, "reputation", STORM_MAX_STR);
        return 1;
    }

    if (!CGQuestLog::IsQuestCompleteEx(CGQuestLog::GetQuestIndex(questId) - 1, 1)) {
        return 0;
    }

    params->m_complete = 1;
    char objectives[3000];
    WOWGUID playerGuid = ClntObjMgrGetActivePlayer();
    QuestParserParseText(quest->m_objText, objectives, sizeof(objectives), playerGuid, nullptr, 0);
    SStrCopy(text, objectives, STORM_MAX_STR);
    SStrCopy(type, "log", STORM_MAX_STR);
    return 1;
}

// VERIFY: 964f20dc manual
// OFFSET: 0x005E20A0
int32_t CGQuestLog::GetQuestLogItemDropByID(int32_t questId, QuestLogLeaderBoardParams* params) {
    if (!params) {
        return 0;
    }

    char* text = params->m_text;
    params->m_text[0] = 0;
    char* type = params->m_type;
    params->m_type[0] = 0;
    params->m_complete = 0;
    CGPlayer_C* player = ClntObjMgrGetActivePlayerObj();

    if (!player) {
        return 0;
    }

    if (!questId) {
        questId = CGQuestLog::m_selectedQuest;
    }

    int32_t requireLog = params->m_requireLogEntry;
    int32_t slot = -1;

    if (requireLog) {
        int32_t index = CGQuestLog::GetQuestIndex(questId) - 1;

        if (index < 0) {
            int32_t selected = CGQuestLog::GetSelectedLogEntry();
            slot = selected < 0 ? 0 : CGQuestLog::m_quests[selected].m_logSlot;
        } else {
            slot = CGQuestLog::GetQuestLogSlot(index);
        }
    }

    if (questId <= 0 || (requireLog && slot < 0)) {
        return 0;
    }

    WOWGUID none = { 0 };
    QuestCache* quest = g_questDBCache.GetRecord(questId, none, params->m_questCallback, params->m_param, false);
    PlayerQuestLogEntry* entry = static_cast<uint32_t>(slot) > MAX_QUESTLOG_QUESTS ? nullptr : &player->m_player->playerQuestLog[slot];

    if (!quest || (params->m_requireLogEntry && !entry)) {
        return 0;
    }

    int32_t found = -1;
    char buffer[4096];

    for (uint32_t i = 0; found < params->m_index && i < QUEST_INTERMEDIATE_ITEMS; i++) {
        if (static_cast<int32_t>(quest->m_intermediateItemId[i]) <= 0) {
            if (params->m_countEmpty) {
                found++;
            }

            continue;
        }

        if (++found != params->m_index) {
            continue;
        }

        WOWGUID itemGuid = { 0 };
        ItemStats_C* stats = g_itemDBCache.GetRecord(quest->m_intermediateItemId[i], itemGuid, params->m_itemCallback, params->m_param, false);
        uint32_t plural = FrameScript_GetPluralIndex(1);

        if (params->m_showProgress) {
            int32_t required = quest->m_intermediateItemCount[i];
            int32_t count = required;

            if (player->m_bag.GetItemTypeCount(quest->m_intermediateItemId[i], BAG_SEARCH_BANK) < required) {
                count = player->m_bag.GetItemTypeCount(quest->m_intermediateItemId[i], BAG_SEARCH_BANK);
            }

            const char* format = FrameScript_GetText("QUEST_ITEMS_NEEDED", -1, GENDER_NOT_APPLICABLE);
            SStrPrintf(buffer, sizeof(buffer), format, stats ? stats->GetName(plural) : " ", count, quest->m_intermediateItemCount[i]);
            params->m_complete = count >= static_cast<int32_t>(quest->m_intermediateItemCount[i]);
        } else {
            const char* format = FrameScript_GetText("QUEST_ITEMS_NEEDED_NOPROGRESS", -1, GENDER_NOT_APPLICABLE);
            SStrPrintf(buffer, sizeof(buffer), format, stats ? stats->GetName(plural) : " ", quest->m_intermediateItemCount[i]);
        }

        SStrCopy(text, buffer, STORM_MAX_STR);
        SStrCopy(type, "item", STORM_MAX_STR);
        return 1;
    }

    return 0;
}

// VERIFY: 12e81cb8 manual
// OFFSET: 0x005E2370
int32_t CGQuestLog::GetQuestLeaderBoardForObject(int32_t questId, int32_t objectId, QuestLogLeaderBoardParams* params) {
    if (!params) {
        return 0;
    }

    char* text = params->m_text;
    params->m_text[0] = 0;
    char* type = params->m_type;
    params->m_type[0] = 0;
    params->m_complete = 0;
    CGPlayer_C* player = static_cast<CGPlayer_C*>(ClntObjMgrObjectPtr(ClntObjMgrGetActivePlayer(), TYPE_PLAYER, __FILE__, __LINE__));

    if (!player) {
        return 0;
    }

    WOWGUID none = { 0 };
    QuestCache* quest = g_questDBCache.GetRecord(questId, none, params->m_questCallback, params->m_param, false);
    int32_t index = CGQuestLog::GetQuestIndex(questId) - 1;
    PlayerQuestLogEntry* entry = nullptr;

    if (index >= 0 && index < CGQuestLog::m_numQuest && !CGQuestLog::m_quests[index].m_isHeader) {
        uint32_t slot = CGQuestLog::m_quests[index].m_logSlot;

        if (slot <= MAX_QUESTLOG_QUESTS) {
            entry = &player->m_player->playerQuestLog[slot];
        }
    }

    if (!quest || !entry) {
        return 0;
    }

    uint32_t i;

    for (i = 0; static_cast<int32_t>(quest->m_objectiveId[i]) != objectId; i++) {
        if (i + 1 >= 4) {
            return 0;
        }
    }

    int32_t count = entry->GetCount(i);
    int32_t objective = quest->m_objectiveId[i];
    const char* format = quest->m_objectiveText[i];
    char buffer[4096];

    if (objective >= 0 && !*format) {
        CreatureStats_C* creature = g_creatureDBCache.GetRecord(objective, none, params->m_creatureCallback, params->m_param, false);
        uint32_t plural = FrameScript_GetPluralIndex(quest->m_objectiveRequiredCount[i]);
        format = FrameScript_GetText("QUEST_MONSTERS_KILLED", -1, GENDER_NOT_APPLICABLE);
        SStrPrintf(buffer, sizeof(buffer), format, creature ? creature->GetName(plural) : " ", count, quest->m_objectiveRequiredCount[i]);
    } else if (objective < 0 && !*format) {
        GameObjectStats_C* object = g_gameObjectDBCache.GetRecord(objective & QUEST_OBJECTIVE_ID_MASK, none, params->m_objectCallback, params->m_param, false);
        uint32_t plural = FrameScript_GetPluralIndex(quest->m_objectiveRequiredCount[i]);
        format = FrameScript_GetText("QUEST_OBJECTS_FOUND", -1, GENDER_NOT_APPLICABLE);
        SStrPrintf(buffer, sizeof(buffer), format, object ? object->GetName(plural) : " ", count, quest->m_objectiveRequiredCount[i]);
    } else {
        SStrPrintf(buffer, sizeof(buffer), FrameScript_GetText("QUEST_OBJECTS_FOUND", -1, GENDER_NOT_APPLICABLE), format, count, quest->m_objectiveRequiredCount[i]);
    }

    params->m_complete = count >= static_cast<int32_t>(quest->m_objectiveRequiredCount[i]);
    SStrCopy(text, buffer, STORM_MAX_STR);
    SStrCopy(type, quest->m_objectiveId[i] >= 0 ? "monster" : "object", STORM_MAX_STR);
    return 1;
}

// VERIFY: 82a1d9ef manual
// OFFSET: 0x005E65B0
void CGQuestLog::LoadTrackedQuests() {
    CVarIntListWrapper list(CVar::Lookup("trackedQuests"));

    for (uint32_t questId = list.GetNextValue(); questId; questId = list.GetNextValue()) {
        CGQuestLog::AddQuestWatch(questId, 0);
    }

    CGQuestLog::m_trackedQuestsLoaded = 1;

    list.Commit();
}

// VERIFY: 0b80614f manual
// OFFSET: 0x005E7020
int32_t CGQuestLog::FindOrFreePOISlot(int32_t questId) {
    if (!ClntObjMgrObjectPtr(ClntObjMgrGetActivePlayer(), TYPE_PLAYER, __FILE__, __LINE__) || questId <= 0) {
        return -1;
    }

    for (int32_t i = 0; i < MAX_QUESTLOG_QUESTS; i++) {
        QuestPOIInfo* poi = &CGQuestLog::m_questPOIs[i];

        if (poi->m_questId == questId) {
            return i;
        }

        if (!CGQuestLog::IsOnQuest(poi->m_questId)) {
            poi->m_questId = 0;
            poi->m_blobs.Clear();
            return i;
        }
    }

    return -1;
}

// VERIFY: 89be692d manual
// OFFSET: 0x005E7370
void CGQuestLog::HandlePOIQueryResponse(CDataStore* msg) {
    if (!msg) {
        return;
    }

    uint32_t count;
    msg->Get(count);

    for (int32_t i = 0; i < static_cast<int32_t>(count); i++) {
        int32_t questId;
        msg->Get(reinterpret_cast<uint32_t&>(questId));

        uint32_t numBlobs;
        msg->Get(numBlobs);

        bool known = CGQuestLog::HasQuestPOI(questId);
        uint32_t slot = CGQuestLog::FindOrFreePOISlot(questId);
        QuestPOIInfo* poi = nullptr;

        if (!known && slot < MAX_QUESTLOG_QUESTS) {
            poi = &CGQuestLog::m_questPOIs[slot];
            poi->m_questId = questId;
            poi->m_blobs.SetCount(numBlobs);
            poi->m_iconMapId = 0;
            poi->m_iconObjectiveIndex = 0;
            poi->m_iconMapFloor = 0;
            poi->m_iconX = 0;
            poi->m_iconY = 0;
            poi->unused_0029 = 0;
            poi->m_visible = 0;
            poi->m_objectiveMask = 0;
        }

        for (int32_t j = 0; j < static_cast<int32_t>(numBlobs); j++) {
            int32_t values[7];
            uint32_t numPoints;

            for (uint32_t k = 0; k < 7; k++) {
                msg->Get(reinterpret_cast<uint32_t&>(values[k]));
            }

            msg->Get(numPoints);
            CGQuestLog::QUESTPOIBLOB* blob = poi ? &poi->m_blobs.m_data[j] : nullptr;

            if (blob) {
                blob->m_points.SetCount(numPoints);
                blob->m_blobId = values[0];
                blob->m_objectiveIndex = values[1];
                blob->m_mapId = values[2];
                blob->m_worldMapAreaId = values[3];
                blob->m_floor = values[4];
                blob->m_flags = values[6];
                blob->m_priority = values[5];
                blob->m_centerX = 0;
                blob->m_centerY = 0;
            }

            for (int32_t k = 0; k < static_cast<int32_t>(numPoints); k++) {
                int32_t x;
                int32_t y;
                msg->Get(reinterpret_cast<uint32_t&>(x));
                msg->Get(reinterpret_cast<uint32_t&>(y));

                if (blob) {
                    blob->m_points.m_data[k].m_position.x = x;
                    blob->m_points.m_data[k].m_position.y = y;
                    blob->m_centerX += x;
                    blob->m_centerY += y;
                }
            }

            if (static_cast<int32_t>(numPoints) > 1 && blob) {
                blob->m_centerX /= static_cast<int32_t>(numPoints);
                blob->m_centerY /= static_cast<int32_t>(numPoints);
            }
        }
    }

    Script_SendUniqueSignal(SCRIPT_EVENT_QUEST_POI_UPDATE);
}

// VERIFY: 664d65d3 auto
// OFFSET: 0x005DEC10
void RemoveQuestPointDisplay(int32_t questId) {
    if (questId && questId == CGQuestLog::m_selectedQuest) {
        DisplayQuestPoint(0.0f, 0.0f, 0, "");
    }
}

// VERIFY: fca734d5 auto
// OFFSET: 0x005DEE60
BOOL CGQuestLog::IsQuestExpiredByID(int32_t questId) {
    for (int32_t i = 0; i < CGQuestLog::m_numQuest; i++) {
        if (CGQuestLog::m_quests[i].m_questId == questId) {
            return !CGQuestLog::m_quests[i].m_isHeader && CGQuestLog::m_quests[i].m_expired;
        }
    }

    return 0;
}

// VERIFY: f75725e2 auto
// OFFSET: 0x005DFEF0
void CGQuestLog::UpdateWatchTimers() {
    for (uint32_t i = 0; i < CGQuestLog::m_numQuestWatches; i++) {
        if (CGQuestLog::m_questWatches[i].m_expireTime > 0 && static_cast<int32_t>(time(nullptr)) >= CGQuestLog::m_questWatches[i].m_expireTime) {
            CGQuestLog::RemoveQuestWatch(CGQuestLog::m_questWatches[i].m_questId);
            Script_SendUniqueSignal(SCRIPT_EVENT_QUEST_LOG_UPDATE);
        }
    }
}

// VERIFY: 993444bb manual
// OFFSET: 0x005E1250
void CGQuestLog::UpdateQuestItem(int32_t itemId) {
    for (int32_t i = 0; i < CGQuestLog::m_numQuest; i++) {
        WOWGUID none = WOWGUID();
        QuestCache* quest = g_questDBCache.GetRecord(CGQuestLog::m_quests[i].m_questId, none, nullptr, nullptr, false);

        if (!quest) {
            continue;
        }

        for (uint32_t j = 0; j < QUEST_COLLECT_ITEMS; j++) {
            if (static_cast<int32_t>(quest->m_collectItemId[j]) == itemId) {
                Script_SendUniqueSignal(SCRIPT_EVENT_QUEST_LOG_UPDATE);

                if (ClntObjMgrObjectPtr(ClntObjMgrGetActivePlayer(), TYPE_PLAYER, __FILE__, __LINE__)) {
                    CGPlayer_C::QueryQuestGiverStatusMultiple();
                }

                return;
            }
        }
    }
}

// VERIFY: 4d319090 manual
// OFFSET: 0x005E5840
int32_t CGQuestLog::SetQuestExpiredByID(int32_t questId) {
    uint32_t index = 0;

    if (!CGQuestLog::m_numQuest) {
        return 0;
    }

    while (CGQuestLog::m_quests[index].m_questId != questId) {
        if (++index >= static_cast<uint32_t>(CGQuestLog::m_numQuest)) {
            return 0;
        }
    }

    if (index >= static_cast<uint32_t>(CGQuestLog::m_numQuest) || CGQuestLog::IsQuestCompleteEx(index, 1)) {
        return 0;
    }

    CGQuestLog::m_quests[index].m_expired = 1;

    if (ClntObjMgrObjectPtr(ClntObjMgrGetActivePlayer(), TYPE_PLAYER, __FILE__, __LINE__)) {
        CGPlayer_C::QueryQuestGiverStatusMultiple();
    }

    return 1;
}

// VERIFY: 6a79749a manual
// OFFSET: 0x005E58C0
int32_t CGQuestLog::GetQuestPOILeaderBoardByID(int32_t questId, QuestLogLeaderBoardParams* params) {
    if (!params) {
        return 0;
    }

    params->m_text[0] = 0;
    params->m_type[0] = 0;
    params->m_complete = 0;
    CGPlayer_C* player = ClntObjMgrGetActivePlayerObj();

    if (!player) {
        return 0;
    }

    if (!questId) {
        questId = CGQuestLog::m_selectedQuest;
    }

    if (questId <= 0) {
        return 0;
    }

    WOWGUID none = { 0 };
    QuestCache* quest = g_questDBCache.GetRecord(questId, none, params->m_questCallback, params->m_param, false);

    if (!quest) {
        return 0;
    }

    int32_t index = params->m_index;

    if (index >= 0 && index < 4) {
        return CGQuestLog::GetQuestLeaderBoardForObject(questId, quest->m_objectiveId[index], params);
    }

    if (index >= 0 && index < 10) {
        return CGQuestLog::GetQuestLeaderBoardForItem(questId, quest->m_collectItemId[index - 4], params);
    }

    if (index >= 0 && index < 16) {
        return CGQuestLog::GetQuestLeaderBoardForItem(questId, quest->m_intermediateItemId[index - 10], params);
    }

    if (index != 16 && index != 17) {
        return 0;
    }

    int32_t logIndex = CGQuestLog::GetQuestIndex(questId) - 1;

    if (logIndex < 0) {
        return 0;
    }

    int32_t slot = CGQuestLog::GetQuestLogSlot(logIndex);
    PlayerQuestLogEntry* entry = player->GetQuestLogEntry(slot);

    if (!entry || !quest->m_endText[0]) {
        return 0;
    }

    SStrCopy(params->m_text, quest->m_endText, STORM_MAX_STR);
    SStrCopy(params->m_type, "event", STORM_MAX_STR);
    params->m_complete = entry->m_state & QUEST_LOG_ENTRY_COMPLETE;
    return 1;
}

// VERIFY: 246aa072 manual
// OFFSET: 0x005E5A50
int32_t CGQuestLog::UpdateAllQuestPOI() {
    if (!g_questPOICVar->m_intValue) {
        return 0;
    }

    if (!ClntObjMgrObjectPtr(ClntObjMgrGetActivePlayer(), TYPE_PLAYER, __FILE__, __LINE__)) {
        return 0;
    }

    WorldMapAreaRec* area = nullptr;
    int32_t dungeonMapId = CGWorldMap::m_currentOrphanZone == -1 ? -1 : CGWorldMap::m_currentDungeonMap;
    DungeonMapRec* dungeonMap = g_dungeonMapDB.GetRecord(dungeonMapId);

    if (!dungeonMap) {
        area = g_worldMapAreaDB.GetRecord(CGWorldMap::GetCurrentAreaID());

        if (CGWorldMap::GetCurrentAreaID() == -1 || !area) {
            return 0;
        }
    }

    int32_t visible = 0;

    for (uint32_t i = 0; i < MAX_QUESTLOG_QUESTS; i++) {
        QuestPOIInfo& poi = CGQuestLog::m_questPOIs[i];
        poi.m_objectiveMask = CGQuestLog::ComputeBlobQuestObjectives(poi.m_questId);
        poi.m_visible = 0;

        for (int32_t j = 0; j < static_cast<int32_t>(poi.m_blobs.Count()); j++) {
            CGQuestLog::QUESTPOIBLOB& blob = poi.m_blobs.m_data[j];

            if (poi.m_objectiveMask == 0xFFFFFFFF) {
                if (blob.m_objectiveIndex != -1) {
                    continue;
                }
            } else if (blob.m_objectiveIndex == -1 || !((1 << blob.m_objectiveIndex) & poi.m_objectiveMask)) {
                continue;
            }

            bool onMap;

            if (dungeonMap) {
                onMap = CGQuestLog::IsPOIVisibleOnDungeonMap(&blob.m_centerX, blob.m_mapId, blob.m_floor, dungeonMap->m_id);
            } else {
                if (!area || ((blob.m_flags & CGQuestLog::QUESTPOIBLOB::F_WORLD_MAP_AREA_ONLY) && blob.m_worldMapAreaId != area->m_ID)) {
                    continue;
                }

                onMap = CGQuestLog::IsPOIOnCurrentMap(&blob.m_centerX, blob.m_mapId, area->m_mapID);
            }

            if (onMap) {
                visible++;
                poi.m_visible = 1;
                break;
            }
        }
    }

    return visible;
}

// VERIFY: a01f8ce6 manual
// OFFSET: 0x005E6F30
void CGQuestLog::ShutdownGame() {
    ClientServices::ClearMessageHandler(SMSG_QUERY_TIME_RESPONSE);

    for (uint32_t i = 0; i < MAX_QUESTLOG_QUESTS; i++) {
        QuestPOIInfo* poi = &CGQuestLog::m_questPOIs[i];
        poi->m_questId = 0;
        poi->m_blobs.Clear();
    }

    CGQuestLog::m_trackedQuestsLoaded = 0;
    ConsoleCommandUnregister("UpdatePOI");
}

// VERIFY: e4df824d manual
// OFFSET: 0x005E2950
uint32_t CGQuestLog::ComputeBlobQuestObjectives(int32_t questId) {
    uint32_t result = 0;
    int32_t index = CGQuestLog::GetQuestIndex(questId) - 1;

    if (index >= CGQuestLog::m_numQuest || CGQuestLog::m_quests[index].m_isHeader || index < 0) {
        return 0;
    }

    CGPlayer_C* player = static_cast<CGPlayer_C*>(ClntObjMgrObjectPtr(ClntObjMgrGetActivePlayer(), TYPE_PLAYER, __FILE__, __LINE__));

    if (!player) {
        return 0;
    }

    uint32_t slot = CGQuestLog::m_quests[index].m_logSlot;
    PlayerQuestLogEntry* entry = slot <= MAX_QUESTLOG_QUESTS ? &player->m_player->playerQuestLog[slot] : nullptr;
    WOWGUID none = { 0 };
    QuestCache* quest = g_questDBCache.GetRecord(CGQuestLog::m_quests[index].m_questId, none, nullptr, nullptr, false);

    if (!quest || !entry || (entry->m_state & QUEST_LOG_ENTRY_FAILED) || CGQuestLog::IsQuestFailed(index)) {
        return 0;
    }

    if (CGQuestLog::IsQuestCompleteEx(index, 0)) {
        return 0xFFFFFFFF;
    }

    for (uint32_t i = 0; i < QUEST_OBJECTIVES; i++) {
        if (quest->m_objectiveId[i] && entry->GetCount(i) < quest->m_objectiveRequiredCount[i]) {
            result |= 1 << i;
        }
    }

    for (uint32_t i = 0; i < QUEST_COLLECT_ITEMS; i++) {
        if (quest->m_collectItemId[i] && player->m_bag.GetItemTypeCount(quest->m_collectItemId[i], BAG_SEARCH_BANK) < static_cast<int32_t>(quest->m_collectItemCount[i])) {
            result |= 1 << (i + QUEST_OBJECTIVES);
        }
    }

    for (uint32_t i = 0; i < QUEST_INTERMEDIATE_ITEMS; i++) {
        uint32_t itemId = quest->m_intermediateItemId[i];

        if (itemId && itemId != quest->m_startingItemId && !player->m_bag.GetItemTypeCount(itemId, BAG_SEARCH_BANK)) {
            result |= 1 << (i + QUEST_OBJECTIVES + QUEST_COLLECT_ITEMS);
        }
    }

    if ((quest->m_flags & QUEST_TEMPLATE_FLAGS::QUEST_FLAG_COMPLETION_STATE_MASK) && !(entry->m_state & QUEST_LOG_ENTRY_COMPLETE)) {
        result |= 0x10000;
    }

    return result;
}

// VERIFY: 89e426ef auto
// OFFSET: 0x005E0110
bool CGQuestLog::IsPOIOnCurrentMap(const int32_t* point, int32_t mapId, int32_t currentMapId) {
    if (mapId != currentMapId) {
        return false;
    }

    C3Vector position(static_cast<float>(point[0]), static_cast<float>(point[1]), 0.0f);
    float x;
    float y;
    bool outland;

    if (!CGWorldMap::GetWorldPosition(position, currentMapId, &x, &y, &outland, false, 0)) {
        return false;
    }

    return !outland && fabs(fabs(x * y)) >= 0.001f;
}

// VERIFY: 6344359d auto
// OFFSET: 0x005E0180
bool CGQuestLog::IsPOIVisibleOnDungeonMap(const int32_t* point, int32_t mapId, int32_t floor, int32_t dungeonMapId) {
    DungeonMapRec* dungeonMap = g_dungeonMapDB.GetRecord(dungeonMapId);

    if (!dungeonMap || mapId != dungeonMap->m_mapID || floor != dungeonMap->m_floorIndex) {
        return false;
    }

    C3Vector position(static_cast<float>(point[0]), static_cast<float>(point[1]), 0.0f);
    float x;
    float y;
    bool outland;

    if (!CGWorldMap::GetWorldPosition(position, mapId, &x, &y, &outland, false, dungeonMapId) || outland) {
        return false;
    }

    return !fequalz(fabs(x * y), 0.0f, 0.001f);
}

// VERIFY: 2b97ec8b manual
// OFFSET: 0x005E0240
void CGQuestLog::SaveTrackedQuests() {
    CVarIntListWrapper list(CVar::Lookup("trackedQuests"));

    for (uint32_t i = 0; i < CGQuestLog::m_numQuestWatches; i++) {
        if (!CGQuestLog::m_questWatches[i].m_expireTime) {
            list.AddNextValue(CGQuestLog::m_questWatches[i].m_questId);
        }
    }

    list.Commit();
}

// STATIC: 0x00AD1264
static int32_t s_poiOverlapIterations = 20;

// VERIFY: 0b11702f manual
// OFFSET: 0x005E2EB0
void CGQuestLog::UpdatePOIIcons() {
    if (!g_questPOICVar->m_intValue) {
        return;
    }

    CGPlayer_C* player = ClntObjMgrGetActivePlayerObj();

    if (!player) {
        return;
    }

    WorldMapAreaRec* area = nullptr;
    int32_t dungeonMapId = CGWorldMap::m_currentOrphanZone != -1 ? CGWorldMap::m_currentDungeonMap : -1;
    DungeonMapRec* dungeonMap = g_dungeonMapDB.GetRecord(dungeonMapId);

    if (!dungeonMap) {
        area = g_worldMapAreaDB.GetRecord(CGWorldMap::GetCurrentAreaID());

        if (CGWorldMap::GetCurrentAreaID() == -1 || !area) {
            return;
        }
    }

    C3Vector position = player->GetPosition();
    int32_t numActive = 0;
    int32_t numComplete = 0;
    int32_t chain[MAX_QUESTLOG_QUESTS];
    int32_t completeList[MAX_QUESTLOG_QUESTS];
    memset(chain, 0, sizeof(chain));
    uint8_t movable[MAX_QUESTLOG_QUESTS];
    memset(movable, 0, sizeof(movable));
    int32_t activeList[MAX_QUESTLOG_QUESTS];

    for (uint32_t i = 0; i < MAX_QUESTLOG_QUESTS; i++) {
        QuestPOIInfo* poi = &CGQuestLog::m_questPOIs[i];
        float bestDistance = FLT_MAX;
        int32_t best = -1;
        int32_t bestPriority = 10;

        for (int32_t j = 0; j < static_cast<int32_t>(poi->m_blobs.Count()); j++) {
            CGQuestLog::QUESTPOIBLOB* blob = &poi->m_blobs.m_data[j];
            int32_t floor = blob->m_objectiveIndex;

            if (!((floor == -1 && poi->m_objectiveMask == 0xFFFFFFFF) || (poi->m_objectiveMask != 0xFFFFFFFF && ((1 << floor) & poi->m_objectiveMask)))) {
                continue;
            }

            bool visible;

            if (dungeonMap) {
                visible = CGQuestLog::IsPOIVisibleOnDungeonMap(&blob->m_centerX, blob->m_mapId, blob->m_floor, dungeonMap->m_id);
            } else {
                if (!area || ((blob->m_flags & CGQuestLog::QUESTPOIBLOB::F_WORLD_MAP_AREA_ONLY) && blob->m_worldMapAreaId != area->m_ID)) {
                    continue;
                }

                visible = CGQuestLog::IsPOIOnCurrentMap(&blob->m_centerX, blob->m_mapId, area->m_mapID);
            }

            if (!visible) {
                continue;
            }

            int32_t priority = blob->m_priority;
            float dy = fabs(position.y - blob->m_centerY);
            float dx = fabs(position.x - blob->m_centerX);
            float distance = dx * dx + dy * dy;

            if (priority < bestPriority || (bestDistance > distance && priority == bestPriority)) {
                bestDistance = distance;
                best = j;
                bestPriority = priority;
            }
        }

        if (best == -1) {
            poi->m_iconMapId = 0;
            poi->m_iconObjectiveIndex = 0;
            poi->m_iconMapFloor = 0;
            poi->m_iconX = 999999;
            poi->m_iconY = 999999;
            continue;
        }

        CGQuestLog::QUESTPOIBLOB* blob = &poi->m_blobs.m_data[best];
        poi->m_iconMapId = blob->m_mapId;
        poi->m_iconObjectiveIndex = blob->m_objectiveIndex;
        poi->m_iconMapFloor = blob->m_floor;
        poi->m_iconX = blob->m_centerX;
        poi->m_iconY = blob->m_centerY;

        uint32_t logIndex = 0;

        for (uint32_t k = 0; k < MAX_QUESTLOG_ENTRIES; k++) {
            if (!CGQuestLog::m_quests[k].m_isHeader && CGQuestLog::m_quests[k].m_questId == poi->m_questId) {
                logIndex = k + 1;
                break;
            }
        }

        if (CGQuestLog::IsQuestCompleteEx(logIndex - 1, 1)) {
            completeList[numComplete++] = i;
        } else {
            movable[i] = blob->m_points.Count() != 1;
            activeList[numActive++] = i;
        }
    }

    if (!area) {
        return;
    }

    int32_t zoneId;

    if (CGWorldMap::m_currentContinent < 0) {
        zoneId = CGWorldMap::m_currentOrphanZone;
    } else {
        WorldMapContinentInfo* continent = &CGWorldMap::m_continents.m_data[CGWorldMap::m_currentContinent];
        zoneId = CGWorldMap::m_currentZone < 0 ? continent->areaID : continent->zones.m_data[CGWorldMap::m_currentZone];
    }

    if (zoneId == -1) {
        return;
    }

    int32_t nudges[3][2] = { { 0, 2 }, { 1, -2 }, { -2, 1 } };
    int32_t span = static_cast<int32_t>(fabs(area->m_locLeft - area->m_locRight));
    float radius = span * (CGQuestLog::m_questIconOverlapDist + CGQuestLog::m_questIconOverlapDist) * 0.0009765625f;
    uint32_t nudge = 0;
    float maxStep = 0.05f * radius;
    float radiusSq = radius * radius;

    for (int32_t k = 0; k < numActive; k++) {
        QuestPOIInfo* poi = &CGQuestLog::m_questPOIs[activeList[k]];
        poi->m_iconY = static_cast<int32_t>(poi->m_iconY * 0.75001878f);
    }

    for (int32_t iteration = 0; iteration < s_poiOverlapIterations; iteration++) {
        int32_t forces[MAX_QUESTLOG_QUESTS][2];
        memset(forces, 0, sizeof(forces));

        for (int32_t a = 0; a < numActive; a++) {
            int32_t indexA = activeList[a];
            int32_t ax = CGQuestLog::m_questPOIs[indexA].m_iconX;
            int32_t ay = CGQuestLog::m_questPOIs[indexA].m_iconY;

            for (int32_t b = a + 1; b < numActive; b++) {
                int32_t indexB = activeList[b];
                int32_t dx = ax - CGQuestLog::m_questPOIs[indexB].m_iconX;
                int32_t dy = ay - CGQuestLog::m_questPOIs[indexB].m_iconY;
                int32_t distanceSq = dx * dx + dy * dy;

                if (distanceSq >= radiusSq) {
                    continue;
                }

                if (!distanceSq) {
                    dx = nudges[nudge][0];
                    dy = nudges[nudge][1];
                    nudge = (nudge + 1) % 3;
                }

                double scale = radius / sqrt(static_cast<double>(dx) * dx + static_cast<double>(dy) * dy);
                int32_t fx = static_cast<int32_t>(dx * scale);
                int32_t fy = static_cast<int32_t>(scale * dy);

                if (movable[indexA]) {
                    forces[indexA][0] += fx;
                    forces[indexA][1] += fy;
                }

                if (distanceSq && movable[indexB]) {
                    forces[indexB][0] -= fx;
                    forces[indexB][1] -= fy;
                }
            }
        }

        float maxForce = -9999999.0f;

        for (int32_t k = 0; k < numActive; k++) {
            float fx = fabs(static_cast<float>(forces[activeList[k]][0]));
            float fy = fabs(static_cast<float>(forces[activeList[k]][1]));

            if (fx > maxForce) {
                maxForce = fx;
            }

            if (fy > maxForce) {
                maxForce = fy;
            }
        }

        if (0.0f == maxForce) {
            break;
        }

        if (maxStep < maxForce) {
            float scale = maxStep / maxForce;

            for (int32_t k = 0; k < numActive; k++) {
                int32_t index = activeList[k];
                forces[index][0] = static_cast<int32_t>(forces[index][0] * scale);
                forces[index][1] = static_cast<int32_t>(forces[index][1] * scale);
            }
        }

        for (int32_t k = 0; k < numActive; k++) {
            int32_t index = activeList[k];
            CGQuestLog::m_questPOIs[index].m_iconX += forces[index][0];
            CGQuestLog::m_questPOIs[index].m_iconY += forces[index][1];
        }
    }

    if (s_cvPOIShiftComplete && s_cvPOIShiftComplete->m_floatValue > 0.001f) {
        for (int32_t c = 0; c < numComplete - 1; c++) {
            int32_t indexC = completeList[c + 1];
            int32_t cx = CGQuestLog::m_questPOIs[indexC].m_iconX;
            int32_t cy = CGQuestLog::m_questPOIs[indexC].m_iconY;
            float threshold = s_cvPOIShiftComplete->m_floatValue * 100.0f;

            for (int32_t d = c; d >= 0; d--) {
                QuestPOIInfo* other = &CGQuestLog::m_questPOIs[completeList[d]];
                int32_t distanceSq = (cx - other->m_iconX) * (cx - other->m_iconX) + (cy - other->m_iconY) * (cy - other->m_iconY);

                if (distanceSq < threshold) {
                    chain[indexC] = chain[completeList[d]] + 1;
                    break;
                }
            }
        }

        int32_t offsets[4][2] = { { 50, 86 }, { -86, 50 }, { -50, 86 }, { -90, 10 } };
        int32_t offset = 0;

        for (int32_t k = 1; k < numComplete; k++) {
            int32_t index = completeList[k];

            if (chain[index]) {
                float shift = s_cvPOIShiftComplete->m_floatValue;
                int32_t ox = offsets[offset][0];
                int32_t oy = offsets[offset][1];
                offset = (offset + 1) & 3;
                CGQuestLog::m_questPOIs[index].m_iconX += static_cast<int32_t>(ox * shift);
                CGQuestLog::m_questPOIs[index].m_iconY += static_cast<int32_t>(shift * oy);
            }
        }
    }

    for (int32_t k = 0; k < numActive; k++) {
        QuestPOIInfo* poi = &CGQuestLog::m_questPOIs[activeList[k]];
        poi->m_iconY = static_cast<int32_t>(poi->m_iconY * 1.3333f);
    }
}

// VERIFY: 44e619f4 manual
// OFFSET: 0x005E2900
int32_t CGQuestLog::GetQuestPOIIndex(int32_t questId) {
    if (!ClntObjMgrGetActivePlayerObj() || questId <= 0) {
        return -1;
    }

    for (int32_t i = 0; i < MAX_QUESTLOG_QUESTS; i++) {
        if (CGQuestLog::m_questPOIs[i].m_questId == questId) {
            return i;
        }
    }

    return -1;
}

// VERIFY: a15a7449 manual
// OFFSET: 0x005E3AC0
QuestPOIInfo* CGQuestLog::GetQuestPOIInfo(int32_t questId) {
    uint32_t index = CGQuestLog::GetQuestPOIIndex(questId);

    if (index >= MAX_QUESTLOG_QUESTS) {
        return nullptr;
    }

    return &CGQuestLog::m_questPOIs[index];
}

// VERIFY: c90d8914 manual
// OFFSET: 0x005E3840
int32_t CGQuestLog::GetPOIQuestIDByVisibleIndex(int32_t index) {
    if (static_cast<uint32_t>(index) >= MAX_QUESTLOG_QUESTS) {
        return -1;
    }

    int32_t visible = 0;

    for (uint32_t i = 0; i < MAX_QUESTLOG_QUESTS; i++) {
        QuestPOIInfo* poi = &CGQuestLog::m_questPOIs[i];

        if (!poi->m_visible) {
            continue;
        }

        if (CGQuestLog::IsQuestCompleteEx(CGQuestLog::GetQuestIndex(poi->m_questId) - 1, 1) || CGQuestLog::HasNoObjectives(CGQuestLog::GetQuestIndex(poi->m_questId) - 1)) {
            if (index == visible++) {
                return CGQuestLog::m_questPOIs[i].m_questId;
            }
        }
    }

    for (int32_t i = 0; i < static_cast<int32_t>(CGQuestLog::m_numQuestWatches); i++) {
        int32_t questId = CGQuestLog::m_questWatches[i].m_questId;

        if (CGQuestLog::IsQuestCompleteEx(CGQuestLog::GetQuestIndex(questId) - 1, 1) || CGQuestLog::HasNoObjectives(CGQuestLog::GetQuestIndex(questId) - 1)) {
            continue;
        }

        int32_t poi = CGQuestLog::GetQuestPOIIndex(questId);

        if (poi >= 0 && CGQuestLog::m_questPOIs[poi].m_visible && index == visible++) {
            return CGQuestLog::m_questPOIs[poi].m_questId;
        }
    }

    for (uint32_t i = 0; i < MAX_QUESTLOG_QUESTS; i++) {
        QuestPOIInfo* poi = &CGQuestLog::m_questPOIs[i];

        if (!poi->m_visible) {
            continue;
        }

        if (CGQuestLog::IsQuestCompleteEx(CGQuestLog::GetQuestIndex(poi->m_questId) - 1, 1) || CGQuestLog::HasNoObjectives(CGQuestLog::GetQuestIndex(poi->m_questId) - 1)) {
            continue;
        }

        uint32_t watch = 0;

        while (watch < CGQuestLog::m_numQuestWatches && CGQuestLog::m_questWatches[watch].m_questId != poi->m_questId) {
            watch++;
        }

        if (watch >= CGQuestLog::m_numQuestWatches && index == visible++) {
            return CGQuestLog::m_questPOIs[i].m_questId;
        }
    }

    return -1;
}

// VERIFY: ad3a094a manual
// OFFSET: 0x005E2630
int32_t CGQuestLog::GetQuestLeaderBoardForItem(int32_t questId, int32_t itemId, QuestLogLeaderBoardParams* params) {
    if (!params) {
        return 0;
    }

    char* text = params->m_text;
    params->m_text[0] = 0;
    char* type = params->m_type;
    params->m_type[0] = 0;
    params->m_complete = 0;
    CGPlayer_C* player = static_cast<CGPlayer_C*>(ClntObjMgrObjectPtr(ClntObjMgrGetActivePlayer(), TYPE_PLAYER, __FILE__, __LINE__));

    if (!player) {
        return 0;
    }

    WOWGUID none = { 0 };
    QuestCache* quest = g_questDBCache.GetRecord(questId, none, params->m_questCallback, params->m_param, false);
    int32_t index = CGQuestLog::GetQuestIndex(questId) - 1;
    PlayerQuestLogEntry* entry = nullptr;

    if (index >= 0 && index < CGQuestLog::m_numQuest && !CGQuestLog::m_quests[index].m_isHeader) {
        uint32_t slot = CGQuestLog::m_quests[index].m_logSlot;

        if (slot <= MAX_QUESTLOG_QUESTS) {
            entry = &player->m_player->playerQuestLog[slot];
        }
    }

    if (!quest || !entry) {
        return 0;
    }

    uint32_t i;

    for (i = 0; static_cast<int32_t>(quest->m_collectItemId[i]) != itemId || (quest->m_collectItemId[i] == quest->m_startingItemId && static_cast<int32_t>(quest->m_collectItemCount[i]) <= 1); i++) {
        if (i + 1 >= 6) {
            return 0;
        }
    }

    ItemStats_C* item = g_itemDBCache.GetRecord(quest->m_collectItemId[i], none, params->m_itemCallback, params->m_param, false);
    uint32_t plural = FrameScript_GetPluralIndex(quest->m_collectItemCount[i]);
    int32_t required = quest->m_collectItemCount[i];
    int32_t have = required;

    if (player->m_bag.GetItemTypeCount(quest->m_collectItemId[i], BAG_SEARCH_BANK) < required) {
        have = player->m_bag.GetItemTypeCount(quest->m_collectItemId[i], BAG_SEARCH_BANK);
    }

    const char* format = FrameScript_GetText("QUEST_ITEMS_NEEDED", -1, GENDER_NOT_APPLICABLE);
    char buffer[4096];
    SStrPrintf(buffer, sizeof(buffer), format, item ? item->GetName(plural) : " ", have, quest->m_collectItemCount[i]);
    params->m_complete = have >= static_cast<int32_t>(quest->m_collectItemCount[i]);
    SStrCopy(text, buffer, STORM_MAX_STR);
    SStrCopy(type, "item", STORM_MAX_STR);
    return 1;
}

// VERIFY: d30d7e2c manual
// OFFSET: 0x005E2B60
int32_t CGQuestLog::GetQuestWorldMapAreaID(int32_t questId, int32_t* floor) {
    CGPlayer_C* player = ClntObjMgrGetActivePlayerObj();

    if (!player || questId <= 0) {
        return 0;
    }

    CGWorldMap::SetMapToCurrentZone(0);
    WorldMapAreaRec* current = g_worldMapAreaDB.GetRecord(CGWorldMap::GetCurrentAreaID());
    int32_t dungeonMapId = CGWorldMap::m_currentOrphanZone != -1 ? CGWorldMap::m_currentDungeonMap : -1;
    DungeonMapRec* dungeonMap = g_dungeonMapDB.GetRecord(dungeonMapId);
    int32_t currentFloor = dungeonMap ? dungeonMap->m_floorIndex : 0;

    if (current) {
        uint32_t index;

        for (index = 0; index < MAX_QUESTLOG_QUESTS && CGQuestLog::m_questPOIs[index].m_questId != questId; index++) {
        }

        if (index < MAX_QUESTLOG_QUESTS) {
            QuestPOIInfo* poi = &CGQuestLog::m_questPOIs[index];
            uint32_t objectives = CGQuestLog::ComputeBlobQuestObjectives(poi->m_questId);
            float bestDistance = FLT_MAX;
            poi->m_objectiveMask = objectives;
            int32_t bestArea = 0;
            int32_t bestFloor = 0;
            int32_t bestFloorDelta = 0x7FFFFFFF;

            for (int32_t i = 0; i < static_cast<int32_t>(poi->m_blobs.m_count); i++) {
                CGQuestLog::QUESTPOIBLOB* blob = &poi->m_blobs.m_data[i];

                if (objectives == 0xFFFFFFFF) {
                    if (blob->m_objectiveIndex != -1) {
                        continue;
                    }
                } else if (blob->m_objectiveIndex == -1 || !((1 << blob->m_objectiveIndex) & objectives)) {
                    continue;
                }

                if (current->m_ID == blob->m_worldMapAreaId && currentFloor == blob->m_floor) {
                    *floor = poi->m_blobs.m_data[i].m_floor;
                    return poi->m_blobs.m_data[i].m_worldMapAreaId;
                }

                WorldMapAreaRec* area = g_worldMapAreaDB.GetRecord(blob->m_worldMapAreaId);

                if (!area) {
                    continue;
                }

                if (area->m_mapID == current->m_mapID) {
                    C3Vector position = player->GetPosition();
                    float dx = position.x - blob->m_centerX;
                    float dy = position.y - blob->m_centerY;
                    int32_t floorDelta = abs(currentFloor - blob->m_floor);
                    float distance = dx * dx + dy * dy;

                    if (floorDelta < bestFloorDelta || (floorDelta == bestFloorDelta && bestDistance > distance)) {
                        bestDistance = distance;
                        bestFloorDelta = floorDelta;
                        bestArea = blob->m_worldMapAreaId;
                        bestFloor = blob->m_floor;
                    }
                } else if (!bestArea) {
                    bestArea = blob->m_worldMapAreaId;
                    bestFloor = blob->m_floor;
                }
            }

            if (bestArea) {
                *floor = bestFloor;
                return bestArea;
            }
        }
    }

    uint32_t header = 0;
    uint32_t i;

    for (i = 0; i < MAX_QUESTLOG_ENTRIES; i++) {
        if (CGQuestLog::m_quests[i].m_isHeader) {
            header = i;
        } else if (CGQuestLog::m_quests[i].m_questId == questId) {
            break;
        }
    }

    if (i >= MAX_QUESTLOG_ENTRIES) {
        return 0;
    }

    int32_t areaId = CGQuestLog::m_quests[header].m_questId;

    if (areaId <= 0) {
        return 0;
    }

    AreaTableRec* area;

    while (true) {
        area = g_areaTableDB.GetRecord(areaId);

        if (!area) {
            return 0;
        }

        if (!area->m_parentAreaID) {
            break;
        }

        areaId = area->m_parentAreaID;
    }

    if (!areaId) {
        return 0;
    }

    for (int32_t j = 0; j < g_worldMapAreaDB.GetNumRecords(); j++) {
        WorldMapAreaRec* map = g_worldMapAreaDB.GetRecordByIndex(j);

        if (map && map->m_areaID == areaId) {
            return map->m_ID;
        }
    }

    return 0;
}

// VERIFY: b4c14128 manual
// OFFSET: 0x005E3AF0
static int QSortQuestWatches(const void* a, const void* b) {
    const QuestWatch* watchA = static_cast<const QuestWatch*>(a);
    const QuestWatch* watchB = static_cast<const QuestWatch*>(b);
    int32_t questA = watchA->m_questId;
    int32_t questB = watchB->m_questId;
    CGQuestLog::TRACKER_SORT_MODE sort = static_cast<CGQuestLog::TRACKER_SORT_MODE>(g_trackerSortingCVar->m_intValue);

    if (sort == CGQuestLog::TRACKER_SORT_MODE::DISTANCE) {
        return watchB->m_distance >= watchA->m_distance ? -1 : 1;
    }

    if (sort <= CGQuestLog::TRACKER_SORT_MODE::DISTANCE || sort > CGQuestLog::TRACKER_SORT_MODE::LEVEL_ASCENDING) {
        return questA - questB;
    }

    int32_t levelA = GetQuestLevel(questA);
    int32_t levelB = GetQuestLevel(questB);

    if (levelA == levelB) {
        return questA - questB;
    }

    return sort == CGQuestLog::TRACKER_SORT_MODE::LEVEL_ASCENDING ? levelA - levelB : levelB - levelA;
}

// VERIFY: 3900de0c manual
// OFFSET: 0x005E3B90
static float GetQuestPOIDistance(int32_t questId) {
    CGPlayer_C* player = ClntObjMgrGetActivePlayerObj();

    if (!player) {
        return 0.0f;
    }

    int32_t index = CGQuestLog::GetQuestPOIIndex(questId);

    if (index < 0) {
        return FLT_MAX;
    }

    float bestDistance = FLT_MAX;
    int32_t bestFloorDelta = 0x7FFFFFFF;
    int32_t continent = CGPlayer_C::GetNewContinentID();
    int32_t dungeonMapId = CGWorldMap::m_currentOrphanZone != -1 ? CGWorldMap::m_currentDungeonMap : -1;
    DungeonMapRec* dungeonMap = g_dungeonMapDB.GetRecord(dungeonMapId);
    int32_t currentFloor = dungeonMap ? dungeonMap->m_floorIndex : 0;
    QuestPOIInfo* poi = &CGQuestLog::m_questPOIs[index];
    uint32_t objectives = CGQuestLog::ComputeBlobQuestObjectives(poi->m_questId);
    poi->m_objectiveMask = objectives;

    for (int32_t i = 0; i < static_cast<int32_t>(poi->m_blobs.m_count); i++) {
        CGQuestLog::QUESTPOIBLOB* blob = &poi->m_blobs.m_data[i];

        if (objectives == 0xFFFFFFFF) {
            if (blob->m_objectiveIndex != -1) {
                continue;
            }
        } else if (blob->m_objectiveIndex == -1 || !((1 << blob->m_objectiveIndex) & objectives)) {
            continue;
        }

        WorldMapAreaRec* area = g_worldMapAreaDB.GetRecord(blob->m_worldMapAreaId);

        if (!area || area->m_mapID != continent) {
            continue;
        }

        C3Vector position = player->GetPosition();
        float dx = position.x - blob->m_centerX;
        float dy = position.y - blob->m_centerY;
        int32_t floorDelta = abs(currentFloor - blob->m_floor);
        float distance = dx * dx + dy * dy;

        if (floorDelta < bestFloorDelta || (floorDelta == bestFloorDelta && bestDistance > distance)) {
            bestDistance = distance;
            bestFloorDelta = floorDelta;
        }
    }

    return bestDistance;
}

// VERIFY: b3c23830 manual
// OFFSET: 0x005E5C10
bool CGQuestLog::SortQuestWatches() {
    CGQuestLog::TRACKER_SORT_MODE sort = static_cast<CGQuestLog::TRACKER_SORT_MODE>(g_trackerSortingCVar->m_intValue);

    if (!sort || CGQuestLog::m_numQuestWatches <= 1) {
        return false;
    }

    if (sort == CGQuestLog::TRACKER_SORT_MODE::DISTANCE) {
        float last = 0.0f;
        bool sorted = true;

        for (uint32_t i = 0; i < CGQuestLog::m_numQuestWatches; i++) {
            float distance = GetQuestPOIDistance(CGQuestLog::m_questWatches[i].m_questId);
            CGQuestLog::m_questWatches[i].m_distance = distance;

            if (sorted) {
                if (last <= distance) {
                    last = distance;
                } else {
                    sorted = false;
                }
            }
        }

        if (sorted) {
            return false;
        }
    }

    qsort(CGQuestLog::m_questWatches, CGQuestLog::m_numQuestWatches, sizeof(QuestWatch), QSortQuestWatches);
    return true;
}

// VERIFY: f8c30a89 manual
// OFFSET: 0x005E70D0
void CGQuestLog::UpdateQuestPOIFromUserServer() {
    for (uint32_t i = 0; i < MAX_QUESTLOG_QUESTS; i++) {
        QuestPOIInfo* poi = &CGQuestLog::m_questPOIs[i];

        for (uint32_t j = 0; j < poi->m_blobs.m_count; j++) {
            poi->m_blobs.m_data[j].m_points.Clear();
        }

        poi->m_blobs.Clear();
        poi->m_questId = 0;
        poi->m_iconMapId = 0;
        poi->m_iconObjectiveIndex = 0;
        poi->m_iconMapFloor = 0;
        poi->m_iconX = 0;
        poi->m_iconY = 0;
        poi->unused_0029 = 0;
        poi->m_visible = 0;
        poi->m_objectiveMask = 0;
    }

    CGQuestLog::Update(1);
}

// VERIFY: 0cb67ed4 auto
// OFFSET: 0x005EEB70
void CGQuestLog::LeaveWorld() {
}

// VERIFY: ee052397 auto
// OFFSET: 0x005DF0D0
static int32_t Script_SetAbandonQuest(lua_State* L) {
    CGQuestLog::m_abandonQuest = CGQuestLog::m_selectedQuest;
    return 0;
}

// VERIFY: 4bbea619 auto
// OFFSET: 0x005DF910
static int32_t Script_GetNumQuestLogRewardFactions(lua_State* L) {
    lua_pushnumber(L, CGQuestInfo::m_numRewardFactions);
    return 1;
}

// VERIFY: 5504824c manual
// OFFSET: 0x005DF5D0
static int32_t Script_GetNumQuestWatches(lua_State* L) {
    lua_pushnumber(L, CGQuestLog::m_numQuestWatches);
    return 1;
}

// VERIFY: ac535154 auto
// OFFSET: 0x005DFB00
static int32_t Script_SetPOIIconOverlapDistance(lua_State* L) {
    if (!lua_isnumber(L, 1)) {
        luaL_error(L, "Usage: SetPOIIconOverlapDistance(index)");
        return 0;
    }

    CGQuestLog::m_questIconOverlapDist = static_cast<float>(lua_tonumber(L, 1));
    return 0;
}

// VERIFY: 48abddb9 auto
// OFFSET: 0x005DFB40
static int32_t Script_SetPOIIconOverlapPushDistance(lua_State* L) {
    if (!lua_isnumber(L, 1)) {
        luaL_error(L, "Usage: SetPOIIconOverlapPushDistance(index)");
        return 0;
    }

    float distance = static_cast<float>(lua_tonumber(L, 1));

    if (CGQuestLog::m_questIconOverlapDist <= distance) {
        CGQuestLog::m_questIconOverlapPushDist = distance;
    }

    return 0;
}

// VERIFY: 13e3138c auto
// OFFSET: 0x005E51A0
static int32_t Script_GetQuestGreenRange(lua_State* L) {
    lua_pushnumber(L, CGQuestLog::GetQuestGreenRange());
    return 1;
}

// VERIFY: 28d4ab3f manual
// OFFSET: 0x005DF010
static int32_t Script_GetNumQuestLogEntries(lua_State* L) {
    lua_pushnumber(L, CGQuestLog::m_numShownQuests);
    uint32_t quests = 0;

    for (uint32_t i = 0; i < static_cast<uint32_t>(CGQuestLog::m_numQuest); i++) {
        if (static_cast<int32_t>(i) < 0 || static_cast<int32_t>(i) >= CGQuestLog::m_numQuest || !CGQuestLog::m_quests[i].m_isHeader) {
            quests++;
        }
    }

    lua_pushnumber(L, quests);
    return 2;
}

// VERIFY: 8f4872a2 manual
// OFFSET: 0x005DFC40
static int32_t Script_GetQuestWatchIndex(lua_State* L) {
    if (!lua_isnumber(L, 1)) {
        luaL_error(L, "Usage: GetQuestWatchIndex(index)");
        return 0;
    }

    int32_t index = static_cast<int32_t>(lua_tonumber(L, 1)) - 1;

    if (index < 0 || index >= CGQuestLog::m_numQuest || CGQuestLog::m_quests[index].m_isHeader) {
        return 0;
    }

    int32_t questId = CGQuestLog::m_quests[index].m_questId;

    if (!questId) {
        return 0;
    }

    for (uint32_t i = 0; i < CGQuestLog::m_numQuestWatches; i++) {
        if ((i < MAX_WATCHABLE_QUESTS ? CGQuestLog::m_questWatches[i].m_questId : 0) == questId) {
            lua_pushnumber(L, i + 1);
            return 1;
        }
    }

    return 0;
}

// VERIFY: 2381a775 manual
// OFFSET: 0x005DF610
static int32_t Script_IsQuestWatched(lua_State* L) {
    if (!lua_isnumber(L, 1)) {
        luaL_error(L, "Usage: IsQuestWatched(index)");
        return 0;
    }

    int32_t watched = 0;
    int32_t index = static_cast<int32_t>(lua_tonumber(L, 1)) - 1;

    if (index >= 0 && index < CGQuestLog::m_numQuest && !CGQuestLog::m_quests[index].m_isHeader) {
        int32_t questId = CGQuestLog::m_quests[index].m_questId;

        if (questId && CGQuestLog::m_numQuestWatches) {
            for (uint32_t i = 0; i < CGQuestLog::m_numQuestWatches; i++) {
                if ((i < MAX_WATCHABLE_QUESTS ? CGQuestLog::m_questWatches[i].m_questId : 0) == questId) {
                    watched = 1;
                }
            }

            if (watched) {
                lua_pushnumber(L, 1.0);
                return 1;
            }
        }
    }

    lua_pushnil(L);
    return 1;
}

// VERIFY: c6e716e7 manual
// OFFSET: 0x005DF780
static int32_t Script_GetQuestIndexForWatch(lua_State* L) {
    if (!lua_isnumber(L, 1)) {
        luaL_error(L, "Usage: GetQuestIndexForWatch(index)");
        return 0;
    }

    uint32_t watch = static_cast<uint32_t>(lua_tonumber(L, 1)) - 1;
    int32_t questId;

    if (watch < MAX_WATCHABLE_QUESTS && (questId = CGQuestLog::m_questWatches[watch].m_questId) && CGQuestLog::m_numQuest) {
        for (uint32_t i = 0; i < static_cast<uint32_t>(CGQuestLog::m_numQuest); i++) {
            int32_t id = static_cast<int32_t>(i) < 0 || static_cast<int32_t>(i) >= CGQuestLog::m_numQuest || CGQuestLog::m_quests[i].m_isHeader ? 0 : CGQuestLog::m_quests[i].m_questId;

            if (id == questId) {
                lua_pushnumber(L, i + 1);
                return 1;
            }
        }
    }

    lua_pushnil(L);
    return 1;
}

// VERIFY: c32d8dd7 manual
// OFFSET: 0x005E02F0
static int32_t Script_SelectQuestLogEntry(lua_State* L) {
    if (!lua_isnumber(L, 1)) {
        luaL_error(L, "Usage: SelectQuestLogEntry(index)");
        return 0;
    }

    CGQuestLog::SetSelectedQuest(static_cast<int32_t>(lua_tonumber(L, 1)) - 1);
    return 0;
}

// VERIFY: a201ed70 auto
// OFFSET: 0x005DF0A0
static int32_t Script_GetQuestLogSelection(lua_State* L) {
    lua_pushnumber(L, CGQuestLog::GetSelectedLogEntry() + 1);
    return 1;
}

// VERIFY: 9be26835 auto
// OFFSET: 0x005DF0E0
static int32_t Script_GetAbandonQuestName(lua_State* L) {
    QuestCache* quest = g_questDBCache.GetRecord(CGQuestLog::m_abandonQuest, WOWGUID(), nullptr, nullptr, false);

    if (quest) {
        lua_pushstring(L, quest->m_name);
    } else {
        lua_pushnil(L);
    }

    return 1;
}

// VERIFY: 9852e1b1 manual
// OFFSET: 0x005DF520
static int32_t Script_GetQuestLogPushable(lua_State* L) {
    int32_t index = static_cast<int32_t>(lua_tonumber(L, 1));
    int32_t questId = index ? CGQuestLog::GetQuestAt(index - 1) : CGQuestLog::m_selectedQuest;
    QuestCache* quest = g_questDBCache.GetRecord(questId, WOWGUID(), nullptr, nullptr, false);

    if (!quest || !(quest->m_flags & QUEST_TEMPLATE_FLAGS::QUEST_FLAG_SHARABLE)) {
        return 0;
    }

    lua_pushnumber(L, 1.0);
    return 1;
}

// VERIFY: b5bc01a2 manual
// OFFSET: 0x005E6240
static int32_t Script_GetQuestTimers(lua_State* L) {
    int32_t count = 0;
    CGPlayer_C* player = static_cast<CGPlayer_C*>(ClntObjMgrObjectPtr(ClntObjMgrGetActivePlayer(), TYPE_PLAYER, __FILE__, __LINE__));

    if (!player) {
        return 0;
    }

    uint32_t numQuest = CGQuestLog::m_numQuest;
    int32_t timeOffset = CGQuestLog::m_timeOffset;
    int32_t failed = 0;

    if (!numQuest) {
        return 0;
    }

    for (int32_t i = 0; static_cast<uint32_t>(i) < numQuest; i++) {
        if (i < 0 || i >= CGQuestLog::m_numQuest || CGQuestLog::m_quests[i].m_isHeader) {
            continue;
        }

        int32_t slot = CGQuestLog::m_quests[i].m_logSlot;

        if (slot < 0 || slot > MAX_QUESTLOG_QUESTS) {
            continue;
        }

        PlayerQuestLogEntry* entry = &player->m_player->playerQuestLog[slot];

        if (!entry || !entry->m_time || (entry->m_state & QUEST_LOG_ENTRY_FAILED) || (i < CGQuestLog::m_numQuest && CGQuestLog::m_quests[i].m_expired)) {
            continue;
        }

        int32_t left = timeOffset + entry->m_time - static_cast<int32_t>(time(nullptr)) - 1;

        if (left < 0) {
            if (CGQuestLog::SetQuestExpired(i)) {
                QuestCache* quest = g_questDBCache.GetRecord(entry->m_questId, WOWGUID(), DisplayQuestFailed, nullptr, false);

                if (quest) {
                    CGGameUI::DisplayError(ERR_QUEST_FAILED_S, quest->m_name);
                }

                failed = 1;
            }
        } else {
            count++;
            lua_checkstack(L, 1);
            lua_pushnumber(L, left);
        }
    }

    if (failed) {
        Script_SendUniqueSignal(SCRIPT_EVENT_QUEST_LOG_UPDATE);
    }

    return count;
}

// VERIFY: 742e67e4 manual
// OFFSET: 0x005DF150
static int32_t Script_GetNumQuestLogRewards(lua_State* L) {
    uint32_t count = 0;
    WOWGUID none = { 0 };
    QuestCache* quest = g_questDBCache.GetRecord(CGQuestLog::m_selectedQuest, none, nullptr, nullptr, false);

    if (quest) {
        uint32_t i;

        for (i = 0; i < QUEST_REWARD_ITEMS; i++) {
            if (!quest->m_rewardItem[i]) {
                break;
            }
        }

        if (i < QUEST_REWARD_ITEMS) {
            count = i;
        }
    }

    lua_pushnumber(L, count);
    return 1;
}

// VERIFY: a8688e18 manual
// OFFSET: 0x005DF1D0
static int32_t Script_GetNumQuestLogChoices(lua_State* L) {
    uint32_t count = 0;
    WOWGUID none = { 0 };
    QuestCache* quest = g_questDBCache.GetRecord(CGQuestLog::m_selectedQuest, none, nullptr, nullptr, false);

    if (quest) {
        uint32_t i;

        for (i = 0; i < QUEST_REWARD_CHOICE_ITEMS; i++) {
            if (!quest->m_rewardChoiceItem[i]) {
                break;
            }
        }

        if (i <= QUEST_REWARD_CHOICE_ITEMS) {
            count = i;
        }
    }

    lua_pushnumber(L, count);
    return 1;
}

// VERIFY: ad68cc26 manual
// OFFSET: 0x005DF250
static int32_t Script_GetQuestLogItemLink(lua_State* L) {
    if (!lua_isstring(L, 1) || !lua_isnumber(L, 2)) {
        return luaL_error(L, "Usage: GetQuestLogItemLink(\"type\", index)");
    }

    const char* type = lua_tolstring(L, 1, nullptr);
    int32_t index = static_cast<int32_t>(lua_tonumber(L, 2)) - 1;
    WOWGUID none = { 0 };
    QuestCache* quest = g_questDBCache.GetRecord(CGQuestLog::m_selectedQuest, none, nullptr, nullptr, false);

    if (quest && type && *type && index >= 0) {
        int32_t itemId = 0;
        bool valid = true;

        if (!SStrCmpI(type, "choice", STORM_MAX_STR) && index < 6) {
            itemId = quest->m_rewardChoiceItem[index];
        } else if (!SStrCmpI(type, "reward", STORM_MAX_STR) && index < 4) {
            itemId = quest->m_rewardItem[index];
        } else {
            valid = false;
        }

        if (valid && itemId) {
            ItemStats_C* stats = g_itemDBCache.GetRecord(itemId, none, nullptr, nullptr, false);

            if (stats) {
                lua_pushstring(L, CGTooltip::GetItemHyperlinkString(itemId, stats->m_quality, 0, 0, 0));
                return 1;
            }
        }
    }

    lua_pushnil(L);
    return 1;
}

// VERIFY: 2e71d372 manual
// OFFSET: 0x005DF3A0
static int32_t Script_GetQuestLogRewardTalents(lua_State* L) {
    WOWGUID none = { 0 };
    QuestCache* quest = g_questDBCache.GetRecord(CGQuestLog::m_selectedQuest, none, nullptr, nullptr, false);
    int32_t talents = 0;

    if (quest && static_cast<int32_t>(quest->m_rewardTalentPoints) >= 0) {
        talents = quest->m_rewardTalentPoints;
    }

    lua_pushinteger(L, talents);
    return 1;
}

// VERIFY: d812b140 manual
// OFFSET: 0x005DF400
static int32_t Script_GetQuestLogRewardArenaPoints(lua_State* L) {
    WOWGUID none = { 0 };
    QuestCache* quest = g_questDBCache.GetRecord(CGQuestLog::m_selectedQuest, none, nullptr, nullptr, false);
    int32_t points = 0;

    if (quest && static_cast<int32_t>(quest->m_rewardArenaPoints) >= 0) {
        points = quest->m_rewardArenaPoints;
    }

    lua_pushinteger(L, points);
    return 1;
}

// VERIFY: 78d48f37 manual
// OFFSET: 0x005DF460
static int32_t Script_GetQuestLogRequiredMoney(lua_State* L) {
    int32_t questId;

    if (lua_isnumber(L, 1)) {
        int32_t index = static_cast<int32_t>(static_cast<int64_t>(lua_tonumber(L, 1)) - 1);
        questId = index < 0 || index >= CGQuestLog::m_numQuest || CGQuestLog::m_quests[index].m_isHeader ? 0 : CGQuestLog::m_quests[index].m_questId;
    } else {
        questId = CGQuestLog::m_selectedQuest;
    }

    WOWGUID none = { 0 };
    QuestCache* quest = g_questDBCache.GetRecord(questId, none, nullptr, nullptr, false);

    if (quest && quest->m_rewardMoney < 0) {
        lua_pushnumber(L, -quest->m_rewardMoney);
    } else {
        lua_pushnumber(L, 0.0);
    }

    return 1;
}

// VERIFY: 635b5e85 auto
// OFFSET: 0x005DF870
static int32_t Script_GetQuestLogGroupNum(lua_State* L) {
    lua_pushnumber(L, GetQuestSuggestedPlayers(CGQuestLog::GetSelectedLogEntry()));
    return 1;
}

// VERIFY: 5cf345e1 manual
// OFFSET: 0x005DF940
static int32_t Script_GetQuestLogRewardFactionInfo(lua_State* L) {
    if (!lua_isnumber(L, 1)) {
        return luaL_error(L, "Usage: Script_GetQuestLogRewardFactionInfo(index)");
    }

    uint32_t index = static_cast<uint32_t>(lua_tonumber(L, 1) - 1.0);
    lua_pushnumber(L, index >= MAX_QUEST_REWARD_FACTIONS ? 0 : CGQuestInfo::m_rewardFactionList[index]);
    lua_pushnumber(L, index >= MAX_QUEST_REWARD_FACTIONS ? 0 : CGQuestInfo::m_rewardFactionAmounts[index]);
    return 2;
}

// VERIFY: 08ede353 auto
// OFFSET: 0x005E0340
static int32_t Script_GetQuestLogQuestText(lua_State* L) {
    WOWGUID none = { 0 };
    QuestCache* quest = g_questDBCache.GetRecord(CGQuestLog::m_selectedQuest, none, QuestQueryCallback, nullptr, false);

    if (!quest) {
        lua_pushnil(L);
        lua_pushnil(L);
        return 2;
    }

    char objectives[3000];
    char description[3000];
    WOWGUID player = ClntObjMgrGetActivePlayer();
    QuestParserParseText(quest->m_description, description, sizeof(description), player, nullptr, 0);
    player = ClntObjMgrGetActivePlayer();
    QuestParserParseText(quest->m_objText, objectives, sizeof(objectives), player, nullptr, 0);
    lua_pushstring(L, description);
    lua_pushstring(L, objectives);
    return 2;
}

// VERIFY: c7dba3cb manual
// OFFSET: 0x005E06D0
static int32_t Script_GetQuestLogCompletionText(lua_State* L) {
    int32_t questId;

    if (lua_isnumber(L, 1)) {
        int32_t index = static_cast<int32_t>(static_cast<int64_t>(lua_tonumber(L, 1)) - 1);
        questId = index < 0 || index >= CGQuestLog::m_numQuest || CGQuestLog::m_quests[index].m_isHeader ? 0 : CGQuestLog::m_quests[index].m_questId;
    } else {
        questId = CGQuestLog::m_selectedQuest;
    }

    WOWGUID none = { 0 };
    QuestCache* quest = g_questDBCache.GetRecord(questId, none, nullptr, nullptr, false);

    if (!quest) {
        return 0;
    }

    char text[3000];

    if ((quest->m_flags & QUEST_TEMPLATE_FLAGS::QUEST_FLAG_USE_OBJECTIVE_TEXT) || !quest->m_completionText[0]) {
        WOWGUID player = ClntObjMgrGetActivePlayer();
        QuestParserParseText(quest->m_objText, text, sizeof(text), player, nullptr, 0);
    } else {
        WOWGUID player = ClntObjMgrGetActivePlayer();
        QuestParserParseText(quest->m_completionText, text, sizeof(text), player, nullptr, 0);
    }

    lua_pushstring(L, text);
    return 1;
}

// VERIFY: ea272adb manual
// OFFSET: 0x005E3D60
static int32_t Script_GetAbandonQuestItems(lua_State* L) {
    CGPlayer_C* player = static_cast<CGPlayer_C*>(ClntObjMgrObjectPtr(ClntObjMgrGetActivePlayer(), TYPE_PLAYER, __FILE__, __LINE__));
    uint32_t count = 0;

    if (!player) {
        return 0;
    }

    WOWGUID none = { 0 };
    QuestCache* abandon = g_questDBCache.GetRecord(CGQuestLog::m_abandonQuest, none, nullptr, nullptr, false);

    if (!abandon) {
        return 0;
    }

    int32_t items[11] = { 0 };

    for (uint32_t i = 0; i < QUEST_COLLECT_ITEMS; i++) {
        int32_t itemId = abandon->m_collectItemId[i];

        if (itemId > 0 && player->m_bag.GetItemTypeCount(itemId, BAG_SEARCH_BANK) > 0) {
            ItemStats_C* stats = g_itemDBCache.GetRecord(itemId, none, nullptr, nullptr, false);

            if (stats && stats->m_bonding == ITEM_BINDING::ITEM_BINDING_QUEST) {
                uint32_t j;

                for (j = 0; j < count && items[j] != itemId; j++) {
                }

                if (j >= count) {
                    items[count++] = itemId;
                }
            }
        }
    }

    int32_t startingItem = abandon->m_startingItemId;

    if (startingItem > 0 && player->m_bag.GetItemTypeCount(startingItem, BAG_SEARCH_BANK) > 0) {
        ItemStats_C* stats = g_itemDBCache.GetRecord(startingItem, none, nullptr, nullptr, false);

        if (stats && stats->m_bonding == ITEM_BINDING::ITEM_BINDING_QUEST) {
            uint32_t j;

            for (j = 0; j < count && items[j] != startingItem; j++) {
            }

            if (j >= count) {
                items[count++] = startingItem;
            }
        }
    }

    for (uint32_t i = 0; i < QUEST_INTERMEDIATE_ITEMS; i++) {
        int32_t itemId = abandon->m_intermediateItemId[i];

        if (itemId > 0 && player->m_bag.GetItemTypeCount(itemId, BAG_SEARCH_BANK) > 0) {
            uint32_t j;

            for (j = 0; j < count && items[j] != itemId; j++) {
            }

            if (j >= count) {
                items[count++] = itemId;
            }
        }
    }

    uint32_t total = count;

    for (int32_t i = 0; i < CGQuestLog::m_numQuest; i++) {
        if (!count) {
            return 0;
        }

        int32_t questId = i < 0 || i >= CGQuestLog::m_numQuest || CGQuestLog::m_quests[i].m_isHeader ? 0 : CGQuestLog::m_quests[i].m_questId;
        QuestCache* quest = g_questDBCache.GetRecord(questId, none, nullptr, nullptr, false);

        if (!quest || quest == abandon) {
            continue;
        }

        for (uint32_t j = 0; j < QUEST_COLLECT_ITEMS; j++) {
            int32_t itemId = quest->m_collectItemId[j];

            for (uint32_t k = 0; k < 11; k++) {
                if (itemId > 0 && itemId == items[k]) {
                    items[k] = 0;
                    count--;
                }
            }
        }

        int32_t startingId = quest->m_startingItemId;

        for (uint32_t k = 0; k < 11; k++) {
            if (startingId > 0 && startingId == items[k]) {
                items[k] = 0;
                count--;
            }
        }

        total = count;
    }

    if (!count) {
        return 0;
    }

    bool first = true;

    for (uint32_t k = 0; k < 11; k++) {
        if (!items[k]) {
            continue;
        }

        ItemStats_C* stats = g_itemDBCache.GetRecord(items[k], none, nullptr, nullptr, false);

        if (first) {
            first = false;
        } else {
            lua_pushstring(L, ", ");
        }

        lua_pushstring(L, stats->m_name[0]);
    }

    if (total > 1) {
        lua_concat(L, 2 * total - 1);
    }

    return 1;
}

// VERIFY: f2ea8d44 auto
// OFFSET: 0x005E4060
static int32_t Script_AbandonQuest(lua_State* L) {
    CGQuestLog::AbandonSelectedQuest();
    return 0;
}

// VERIFY: 84435f71 manual
// OFFSET: 0x005E41A0
static int32_t Script_GetNumQuestLeaderBoards(lua_State* L) {
    int32_t count = 0;

    if (ClntObjMgrObjectPtr(ClntObjMgrGetActivePlayer(), TYPE_PLAYER, __FILE__, __LINE__)) {
        int32_t questId;

        if (lua_isnumber(L, 1)) {
            int32_t index = static_cast<int32_t>(lua_tonumber(L, 1)) - 1;
            questId = index < 0 || index >= CGQuestLog::m_numQuest || CGQuestLog::m_quests[index].m_isHeader ? 0 : CGQuestLog::m_quests[index].m_questId;
        } else {
            questId = CGQuestLog::m_selectedQuest;
        }

        count = GetNumQuestLeaderBoards(questId, QuestQueryCallback, nullptr);
    }

    lua_pushnumber(L, count);
    return 1;
}

// VERIFY: a91ae0a7 manual
// OFFSET: 0x005E4260
static int32_t Script_GetNumQuestItemDrops(lua_State* L) {
    int32_t count = 0;

    if (ClntObjMgrObjectPtr(ClntObjMgrGetActivePlayer(), TYPE_PLAYER, __FILE__, __LINE__)) {
        int32_t questId;

        if (lua_isnumber(L, 1)) {
            int32_t index = static_cast<int32_t>(lua_tonumber(L, 1)) - 1;
            questId = index < 0 || index >= CGQuestLog::m_numQuest || CGQuestLog::m_quests[index].m_isHeader ? 0 : CGQuestLog::m_quests[index].m_questId;
        } else {
            questId = CGQuestLog::m_selectedQuest;
        }

        count = CountQuestItemDropsNeeded(questId, QuestQueryCallback, nullptr);
    }

    lua_pushnumber(L, count);
    return 1;
}

// VERIFY: ae5c6641 manual
// OFFSET: 0x005E4490
static int32_t Script_GetQuestLogRewardInfo(lua_State* L) {
    // STATIC: 0x00C23FB0
    static char s_texture[260];

    if (!lua_isnumber(L, 1)) {
        return luaL_error(L, "Usage: GetQuestLogRewardInfo(index)");
    }

    uint32_t index = static_cast<uint32_t>(lua_tonumber(L, 1)) - 1;
    WOWGUID none = { 0 };
    QuestCache* quest = g_questDBCache.GetRecord(CGQuestLog::m_selectedQuest, none, nullptr, nullptr, false);
    ItemStats_C* stats;

    if (!quest || index > 3 || !(stats = g_itemDBCache.GetRecord(quest->m_rewardItem[index], none, ItemQueryCallback, nullptr, false))) {
        lua_pushnil(L);
        lua_pushnil(L);
        lua_pushnumber(L, 1.0);
        lua_pushnumber(L, 0.0);
        lua_pushnil(L);
        return 5;
    }

    CGItem_C::GetInventoryArtPath(s_texture, sizeof(s_texture), stats->m_displayId);
    lua_pushstring(L, stats->GetName(0));
    lua_pushstring(L, s_texture);
    lua_pushnumber(L, quest->m_rewardItemCount[index]);
    lua_pushnumber(L, stats->m_inventoryType ? static_cast<int32_t>(stats->m_quality) : -1);

    CGPlayer_C* player = ClntObjMgrGetActivePlayerObj();
    int32_t error;

    if (!player || player->CanUseItem(stats, error)) {
        lua_pushnumber(L, 1.0);
    } else {
        lua_pushnil(L);
    }

    return 5;
}

// VERIFY: 7d5ae3b6 manual
// OFFSET: 0x005E4660
static int32_t Script_GetQuestLogChoiceInfo(lua_State* L) {
    // STATIC: 0x00C240B8
    static char s_texture[260];

    if (!lua_isnumber(L, 1)) {
        return luaL_error(L, "Usage: GetQuestLogRewardInfo(index)");
    }

    uint32_t index = static_cast<uint32_t>(lua_tonumber(L, 1)) - 1;
    WOWGUID none = { 0 };
    QuestCache* quest = g_questDBCache.GetRecord(CGQuestLog::m_selectedQuest, none, nullptr, nullptr, false);
    ItemStats_C* stats;

    if (!quest || index > 5 || !(stats = g_itemDBCache.GetRecord(quest->m_rewardChoiceItem[index], none, ItemQueryCallback, nullptr, false))) {
        lua_pushnil(L);
        lua_pushnil(L);
        lua_pushnumber(L, 1.0);
        lua_pushnumber(L, 0.0);
        lua_pushnil(L);
        return 5;
    }

    CGItem_C::GetInventoryArtPath(s_texture, sizeof(s_texture), stats->m_displayId);
    lua_pushstring(L, stats->GetName(0));
    lua_pushstring(L, s_texture);
    lua_pushnumber(L, quest->m_rewardChoiceItemCount[index]);
    lua_pushnumber(L, stats->m_inventoryType ? static_cast<int32_t>(stats->m_quality) : -1);

    CGPlayer_C* player = ClntObjMgrGetActivePlayerObj();
    int32_t error;

    if (!player || player->CanUseItem(stats, error)) {
        lua_pushnumber(L, 1.0);
    } else {
        lua_pushnil(L);
    }

    return 5;
}

// VERIFY: ead48f31 manual
// OFFSET: 0x005E48F0
static int32_t Script_GetQuestLogRewardMoney(lua_State* L) {
    CGPlayer_C* player = static_cast<CGPlayer_C*>(ClntObjMgrObjectPtr(ClntObjMgrGetActivePlayer(), TYPE_PLAYER, __FILE__, __LINE__));
    bool maxLevel = player && static_cast<int32_t>(player->m_unit->unitFieldLevel) >= static_cast<int32_t>(player->m_player->m_playerFieldMaxLevel);
    WOWGUID none = { 0 };
    QuestCache* quest = g_questDBCache.GetRecord(CGQuestLog::m_selectedQuest, none, nullptr, nullptr, false);
    int32_t money = 0;

    if (quest) {
        if (quest->m_rewardMoney > 0) {
            money = quest->m_rewardMoney;
        }

        if (maxLevel && money <= static_cast<int32_t>(quest->m_rewardMoneyInsteadOfXp)) {
            money = quest->m_rewardMoneyInsteadOfXp;
        }
    }

    lua_pushnumber(L, money);
    return 1;
}

// VERIFY: f994e29c manual
// OFFSET: 0x005E4B70
static int32_t Script_GetQuestLogRewardHonor(lua_State* L) {
    CGPlayer_C* player = static_cast<CGPlayer_C*>(ClntObjMgrObjectPtr(ClntObjMgrGetActivePlayer(), TYPE_PLAYER, __FILE__, __LINE__));
    int32_t honor = 0;

    if (player) {
        WOWGUID none = { 0 };
        QuestCache* quest = g_questDBCache.GetRecord(CGQuestLog::m_selectedQuest, none, nullptr, nullptr, false);

        if (quest && (static_cast<int32_t>(quest->m_rewardHonor) > 0 || quest->m_rewardHonorBonus > 0.0f)) {
            float bonus = player->CalcRewardHonor(quest->m_rewardHonorBonus) * 0.1f;
            honor = static_cast<int32_t>(bonus) + quest->m_rewardHonor;
        }
    }

    lua_pushinteger(L, honor);
    return 1;
}

// VERIFY: 08bf4d5d auto
// OFFSET: 0x005E4D10
static int32_t Script_GetQuestLogRewardSpell(lua_State* L) {
    WOWGUID none = { 0 };
    QuestCache* quest = g_questDBCache.GetRecord(CGQuestLog::m_selectedQuest, none, nullptr, nullptr, false);

    if (!quest || !quest->m_rewardSpellId) {
        lua_pushnil(L);
        lua_pushnil(L);
        lua_pushnil(L);
        lua_pushnil(L);
        return 4;
    }

    SpellRec spell;

    if (!g_spellDB.GetRecord(quest->m_rewardSpellId, &spell)) {
        lua_pushnil(L);
        lua_pushnil(L);
        lua_pushnil(L);
        lua_pushnil(L);
        return 4;
    }

    SpellIconRec* icon = g_spellIconDB.GetRecord(spell.m_spellIconID);

    if (icon) {
        lua_pushstring(L, icon->m_textureFilename);
    } else {
        lua_pushnil(L);
    }

    lua_pushstring(L, spell.m_name_lang);

    if (spell.m_attributes & SPELL_ATTR0::SPELL_ATTR0_IS_TRADESKILL) {
        lua_pushnumber(L, 1.0);
    } else {
        lua_pushnil(L);
    }

    int32_t learns = 0;

    if (quest->m_effectOnPlayer) {
        SpellRec effect;

        if (g_spellDB.GetRecord(quest->m_effectOnPlayer, &effect)) {
            for (uint32_t i = 0; i < NUM_SPELL_EFFECTS; i++) {
                if (effect.m_effect[i] == SPELL_EFFECT_LEARN_SPELL || effect.m_effect[i] == SPELL_EFFECT_LEARN_PET_SPELL) {
                    learns = 1;
                    break;
                }
            }
        }
    }

    if (learns) {
        lua_pushnumber(L, 1.0);
    } else {
        lua_pushnil(L);
    }

    return 4;
}

// VERIFY: 2418c7b5 manual
// OFFSET: 0x005E4FB0
static int32_t Script_GetQuestIndexForTimer(lua_State* L) {
    if (!lua_isnumber(L, 1)) {
        return luaL_error(L, "Usage: GetQuestIndexForTimer(index)");
    }

    int32_t index = static_cast<int32_t>(lua_tonumber(L, 1)) - 1;
    int32_t found = 0;
    CGPlayer_C* player = static_cast<CGPlayer_C*>(ClntObjMgrObjectPtr(ClntObjMgrGetActivePlayer(), TYPE_PLAYER, __FILE__, __LINE__));

    if (player) {
        uint32_t numQuest = CGQuestLog::m_numQuest;
        int32_t timeOffset = CGQuestLog::m_timeOffset;

        for (int32_t i = 0; static_cast<uint32_t>(i) < numQuest; i++) {
            if (i < 0 || i >= CGQuestLog::m_numQuest || CGQuestLog::m_quests[i].m_isHeader) {
                continue;
            }

            int32_t slot = CGQuestLog::m_quests[i].m_logSlot;

            if (slot < 0 || slot > MAX_QUESTLOG_QUESTS) {
                continue;
            }

            PlayerQuestLogEntry* entry = &player->m_player->playerQuestLog[slot];

            if (!entry || !entry->m_time || (entry->m_state & QUEST_LOG_ENTRY_FAILED) || timeOffset - static_cast<int32_t>(time(nullptr)) + static_cast<int32_t>(entry->m_time) - 1 < 0) {
                continue;
            }

            if (found == index) {
                lua_pushnumber(L, i + 1);
                return 1;
            }

            found++;
        }
    }

    lua_pushnil(L);
    return 1;
}

// VERIFY: ddfc0452 auto
// OFFSET: 0x005E5100
static int32_t Script_CollapseQuestHeader(lua_State* L) {
    if (!lua_isnumber(L, 1)) {
        return luaL_error(L, "Usage: CollapseQuestHeader(index)");
    }

    CGQuestLog::CollapseHeader(static_cast<int32_t>(lua_tonumber(L, 1)) - 1, 1);
    return 0;
}

// VERIFY: b84341f7 auto
// OFFSET: 0x005E5150
static int32_t Script_ExpandQuestHeader(lua_State* L) {
    if (!lua_isnumber(L, 1)) {
        return luaL_error(L, "Usage: ExpandQuestHeader(index)");
    }

    CGQuestLog::CollapseHeader(static_cast<int32_t>(lua_tonumber(L, 1)) - 1, 0);
    return 0;
}

// VERIFY: 4ae2b39c manual
// OFFSET: 0x005E51D0
static int32_t Script_GetQuestLink(lua_State* L) {
    if (!lua_isnumber(L, 1)) {
        return luaL_error(L, "Usage: GetQuestLink(questID)");
    }

    int32_t index = static_cast<int32_t>(lua_tonumber(L, 1)) - 1;
    int32_t questId;
    QuestCache* quest;
    WOWGUID none = { 0 };

    if (index < 0 || index >= CGQuestLog::m_numQuest || CGQuestLog::m_quests[index].m_isHeader || !(questId = CGQuestLog::m_quests[index].m_questId) || !(quest = g_questDBCache.GetRecord(questId, none, nullptr, nullptr, false))) {
        lua_pushnil(L);
        return 1;
    }

    CGPlayer_C* player = static_cast<CGPlayer_C*>(ClntObjMgrObjectPtr(ClntObjMgrGetActivePlayer(), TYPE_PLAYER, __FILE__, __LINE__));
    int32_t level = player && quest->m_level == 0xFFFFFFFF ? player->m_unit->unitFieldLevel : quest->m_level;
    lua_pushstring(L, CGTooltip::GetQuestLink(questId, level));
    return 1;
}

// VERIFY: 661e57e1 manual
// OFFSET: 0x005E67C0
static int32_t Script_AddQuestWatch(lua_State* L) {
    int32_t questId;

    if (lua_isnumber(L, 1)) {
        int32_t index = static_cast<int32_t>(lua_tonumber(L, 1)) - 1;
        questId = index < 0 || index >= CGQuestLog::m_numQuest || CGQuestLog::m_quests[index].m_isHeader ? 0 : CGQuestLog::m_quests[index].m_questId;
    } else {
        questId = CGQuestLog::m_selectedQuest;
    }

    if (questId) {
        int32_t duration = 0;

        if (lua_isnumber(L, 2)) {
            duration = static_cast<int32_t>(lua_tonumber(L, 2));
        }

        CGQuestLog::AddQuestWatch(questId, duration);
    }

    return 0;
}

// VERIFY: 615c22ea manual
// OFFSET: 0x005DF700
static int32_t Script_RemoveQuestWatch(lua_State* L) {
    int32_t questId;

    if (lua_isnumber(L, 1)) {
        int32_t index = static_cast<int32_t>(lua_tonumber(L, 1)) - 1;
        questId = index < 0 || index >= CGQuestLog::m_numQuest || CGQuestLog::m_quests[index].m_isHeader ? 0 : CGQuestLog::m_quests[index].m_questId;
    } else {
        questId = CGQuestLog::m_selectedQuest;
    }

    if (questId) {
        CGQuestLog::RemoveQuestWatch(questId);
    }

    return 0;
}

// VERIFY: d06a365e auto
// OFFSET: 0x005DF8A0
static int32_t Script_ProcessQuestLogRewardFactions(lua_State* L) {
    WOWGUID none = { 0 };
    QuestCache* quest = g_questDBCache.GetRecord(CGQuestLog::m_selectedQuest, none, nullptr, nullptr, false);

    if (quest) {
        for (int32_t i = 0; i < QUEST_REPUTATION_REWARDS; i++) {
            CGQuestInfo::InitRewRepFields(i, quest->m_rewardReputationFaction[i], quest->m_factionRewardId[i], quest->m_rewardReputationOverride[i]);
        }

        CGQuestInfo::InitRewRepShowMask(quest->m_rewardReputationMask);
        CGQuestInfo::ProcessQuestLogRewardFactions();
    }

    return 0;
}

// VERIFY: ffc6b635 auto
// OFFSET: 0x005DFA10
static int32_t Script_GetQuestSortIndex(lua_State* L) {
    if (!lua_isnumber(L, 1)) {
        return luaL_error(L, "Usage: GetQuestSortIndex(questIndex)");
    }

    lua_pushnumber(L, GetQuestSortId(static_cast<int32_t>(lua_tonumber(L, 1)) - 1) + 1);
    return 1;
}

// VERIFY: bf9ab07f manual
// OFFSET: 0x005DFA80
static int32_t Script_QuestPOIGetQuestIDByIndex(lua_State* L) {
    if (!lua_isnumber(L, 1)) {
        return luaL_error(L, "Usage: QuestPOIGetQuestIDByIndex(index)");
    }

    uint32_t index = static_cast<uint32_t>(lua_tonumber(L, 1)) - 1;

    if (index >= MAX_QUESTLOG_QUESTS) {
        return 0;
    }

    int32_t questId = CGQuestLog::m_questPOIs[index].m_questId;

    if (questId < 0) {
        return 0;
    }

    lua_pushnumber(L, questId);
    return 1;
}

// VERIFY: 3f76db08 manual
// OFFSET: 0x005DFBA0
static int32_t Script_ShiftQuestWatches(lua_State* L) {
    if (!lua_isnumber(L, 1) || !lua_isnumber(L, 2)) {
        return luaL_error(L, "Usage: ShiftQuestWatches(indexFrom, indexTo)");
    }

    uint32_t to = static_cast<uint32_t>(lua_tonumber(L, 2)) - 1;
    uint32_t from = static_cast<uint32_t>(static_cast<int64_t>(lua_tonumber(L, 1)) - 1);
    CGQuestLog::ShiftQuestWatches(from, to);
    return 0;
}

// VERIFY: 44c065ff manual
// OFFSET: 0x005E4320
static int32_t Script_GetQuestLogTimeLeft(lua_State* L) {
    CGPlayer_C* player = static_cast<CGPlayer_C*>(ClntObjMgrObjectPtr(ClntObjMgrGetActivePlayer(), TYPE_PLAYER, __FILE__, __LINE__));

    if (player) {
        int32_t index = CGQuestLog::GetSelectedLogEntry();
        uint32_t slot = index < 0 ? 0 : CGQuestLog::m_quests[index].m_logSlot;

        if (slot <= MAX_QUESTLOG_QUESTS) {
            PlayerQuestLogEntry* entry = &player->m_player->playerQuestLog[slot];
            int32_t timeOffset = CGQuestLog::m_timeOffset;

            if (entry && entry->m_time && !(entry->m_state & QUEST_LOG_ENTRY_FAILED) && timeOffset) {
                int32_t left = timeOffset + static_cast<int32_t>(entry->m_time) - static_cast<int32_t>(time(nullptr)) - 1;

                if (left < 0) {
                    left = 0;
                }

                lua_pushnumber(L, left);
                return 1;
            }
        }
    }

    lua_pushnil(L);
    return 1;
}

// VERIFY: b1296081 manual
// OFFSET: 0x005E43F0
static int32_t Script_IsCurrentQuestFailed(lua_State* L) {
    CGPlayer_C* player = static_cast<CGPlayer_C*>(ClntObjMgrObjectPtr(ClntObjMgrGetActivePlayer(), TYPE_PLAYER, __FILE__, __LINE__));

    if (player) {
        int32_t index = CGQuestLog::GetSelectedLogEntry();
        uint32_t slot = index < 0 ? 0 : CGQuestLog::m_quests[index].m_logSlot;

        if (slot <= MAX_QUESTLOG_QUESTS) {
            PlayerQuestLogEntry* entry = &player->m_player->playerQuestLog[slot];

            if (entry && ((entry->m_state & QUEST_LOG_ENTRY_FAILED) || CGQuestLog::IsSelectedQuestExpired())) {
                lua_pushnumber(L, 1.0);
                return 1;
            }
        }
    }

    lua_pushnil(L);
    return 1;
}

// VERIFY: 1b10b958 manual
// OFFSET: 0x005E4070
static int32_t Script_IsUnitOnQuest(lua_State* L) {
    if (!lua_isnumber(L, 1) || !lua_isstring(L, 2)) {
        return luaL_error(L, "Usage: IsUnitOnQuest(index, \"unit\")");
    }

    int32_t index = static_cast<int32_t>(lua_tonumber(L, 1)) - 1;
    int32_t questId;
    CGPlayer_C* member;
    WOWGUID guid;

    if (index >= 0
        && index < CGQuestLog::m_numQuest
        && !CGQuestLog::m_quests[index].m_isHeader
        && (questId = CGQuestLog::m_quests[index].m_questId)
        && (guid = GetGuidByKeyword(lua_tolstring(L, 2, nullptr)), CGPartyInfo::IsMember(guid))
        && (member = static_cast<CGPlayer_C*>(ClntObjMgrObjectPtr(guid, TYPE_PLAYER, __FILE__, __LINE__)))
        && !(member->m_modelFlags & OBJECT_MODEL_FLAGS::OBJECT_MODEL_FLAG_DISABLED)) {
        for (uint32_t slot = 0; slot < MAX_QUESTLOG_QUESTS; slot++) {
            PlayerQuestLogEntry* entry = member->GetQuestLogEntry(slot);

            if (entry && static_cast<int32_t>(entry->m_questId) == questId) {
                lua_pushnumber(L, 1.0);
                return 1;
            }
        }
    }

    lua_pushnil(L);
    return 1;
}

// VERIFY: 6fb51c50 auto
// OFFSET: 0x005E4840
static int32_t Script_GetQuestLogSpellLink(lua_State* L) {
    WOWGUID none = { 0 };
    QuestCache* quest = g_questDBCache.GetRecord(CGQuestLog::m_selectedQuest, none, nullptr, nullptr, false);

    if (quest && quest->m_rewardSpellId) {
        SpellRec spell;

        if (g_spellDB.GetRecord(quest->m_rewardSpellId, &spell)) {
            lua_pushstring(L, CGTooltip::GetSpellLink(quest->m_rewardSpellId));
            return 1;
        }
    }

    lua_pushnil(L);
    return 1;
}

// VERIFY: 8200413a manual
// OFFSET: 0x005E49B0
static int32_t Script_GetQuestLogRewardXP(lua_State* L) {
    CGPlayer_C* player = static_cast<CGPlayer_C*>(ClntObjMgrObjectPtr(ClntObjMgrGetActivePlayer(), TYPE_PLAYER, __FILE__, __LINE__));
    int32_t questId = CGQuestLog::m_selectedQuest;
    WOWGUID none = { 0 };
    QuestCache* quest = g_questDBCache.GetRecord(questId, none, nullptr, nullptr, false);
    int32_t xp = 0;

    if (player && quest) {
        int32_t level = player->m_unit->unitFieldLevel;

        if (level < static_cast<int32_t>(player->m_player->m_playerFieldMaxLevel)) {
            xp = CalculateExperience(questId, level);

            for (uint32_t i = 0; i < 5; i++) {
                WOWGUID guid = GetPartyMemberGUID(i);
                CGPlayer_C* member = static_cast<CGPlayer_C*>(ClntObjMgrObjectPtr(guid, TYPE_PLAYER, __FILE__, __LINE__));

                if (!member || !player->IsRAFPlayer(guid) || !(player->GetDistanceToPos(member->GetPosition()) < 10000.0f)) {
                    continue;
                }

                int32_t questLevel = quest->m_level;

                if (questLevel != -1) {
                    int32_t playerLevel = player->m_unit->unitFieldLevel;

                    if (playerLevel > questLevel + player->GetQuestGreenRange()) {
                        continue;
                    }

                    int32_t memberLevel = member->m_unit->unitFieldLevel;

                    if (memberLevel > questLevel + member->GetQuestGreenRange() || playerLevel < static_cast<int32_t>(quest->m_requiredLevel) || memberLevel < static_cast<int32_t>(quest->m_requiredLevel)) {
                        continue;
                    }
                }

                if (static_cast<int32_t>(player->m_unit->unitFieldLevel) < 60) {
                    xp *= 3;
                }
            }

            xp = static_cast<int32_t>(player->GetQuestXPMultiplier() * xp);
        }
    }

    lua_pushnumber(L, xp);
    return 1;
}

// VERIFY: ef8d1cce manual
// OFFSET: 0x005E4C10
static int32_t Script_GetQuestLogRewardTitle(lua_State* L) {
    WOWGUID none = { 0 };
    QuestCache* quest = g_questDBCache.GetRecord(CGQuestLog::m_selectedQuest, none, nullptr, nullptr, false);
    int32_t titleId = quest ? quest->m_rewardTitleId : 0;
    CGPlayer_C* player = static_cast<CGPlayer_C*>(ClntObjMgrObjectPtr(ClntObjMgrGetActivePlayer(), TYPE_PLAYER, __FILE__, __LINE__));
    CharTitlesRec* title = g_charTitlesDB.GetRecord(titleId);

    if (!title) {
        lua_pushnil(L);
        return 1;
    }

    int32_t gender;
    const char* name;

    if (player) {
        gender = player->m_player->sex;
        name = player->GetUnitName(nullptr, 1);
    } else {
        gender = UNITSEX_MALE;
        name = "";
    }

    const char* format = title->m_name1;

    if (!*format || (gender != UNITSEX_FEMALE && *title->m_name)) {
        format = title->m_name;
    }

    char buffer[256];
    SStrPrintf(buffer, sizeof(buffer), format, name);
    lua_pushstring(L, buffer);
    return 1;
}

// VERIFY: a36436a8 manual
// OFFSET: 0x005E4ED0
static int32_t Script_QuestLogPushQuest(lua_State* L) {
    int64_t value = static_cast<int64_t>(lua_tonumber(L, 1));
    int32_t questId;

    if (value) {
        int32_t index = static_cast<int32_t>(value - 1);
        questId = index < 0 || index >= CGQuestLog::m_numQuest || CGQuestLog::m_quests[index].m_isHeader ? 0 : CGQuestLog::m_quests[index].m_questId;
    } else {
        questId = CGQuestLog::m_selectedQuest;
    }

    CGPlayer_C* player = static_cast<CGPlayer_C*>(ClntObjMgrObjectPtr(ClntObjMgrGetActivePlayer(), TYPE_PLAYER, __FILE__, __LINE__));
    WOWGUID none = { 0 };
    QuestCache* quest = g_questDBCache.GetRecord(questId, none, nullptr, nullptr, false);

    if (player && quest && (quest->m_flags & QUEST_TEMPLATE_FLAGS::QUEST_FLAG_SHARABLE) && (CGPartyInfo::m_members[0] || CGRaidInfo::m_numMembers)) {
        CGPlayer_C::PushQuestToParty(questId);
    }

    return 0;
}

// VERIFY: 7dbc9ebd manual
// OFFSET: 0x005E52D0
static int32_t Script_GetQuestLogSpecialItemInfo(lua_State* L) {
    if (!lua_isnumber(L, 1)) {
        return luaL_error(L, "Usage: GetQuestLogSpecialItemInfo(index)");
    }

    CGItem_C* item = CGQuestLog::GetQuestSpecialItem(static_cast<uint32_t>(static_cast<int64_t>(lua_tonumber(L, 1)) - 1));

    if (!item) {
        return 0;
    }

    lua_pushstring(L, CGTooltip::GetItemHyperlinkString(item));
    char texture[260];
    item->GetInventoryArtPath(texture, sizeof(texture));
    lua_pushstring(L, texture);
    lua_pushnumber(L, item->GetCurrentSpellCharges());
    return 3;
}

// VERIFY: 32fe8f32 manual
// OFFSET: 0x005E53D0
static int32_t Script_GetQuestLogSpecialItemCooldown(lua_State* L) {
    if (!lua_isnumber(L, 1)) {
        return luaL_error(L, "Usage: GetQuestLogSpecialItemCooldown(index)");
    }

    CGItem_C* item = CGQuestLog::GetQuestSpecialItem(static_cast<uint32_t>(static_cast<int64_t>(lua_tonumber(L, 1)) - 1));

    if (!item) {
        return 0;
    }

    uint32_t start = 0;
    uint32_t duration = 0;
    uint32_t enable = 0;
    Spell_C_GetItemCooldown(item, &duration, &start, &enable);
    lua_pushnumber(L, start * 0.001);
    lua_pushnumber(L, duration * 0.001);
    lua_pushnumber(L, enable);
    return 3;
}

// VERIFY: 19155561 manual
// OFFSET: 0x005E54C0
static int32_t Script_IsQuestLogSpecialItemInRange(lua_State* L) {
    if (!lua_isnumber(L, 1)) {
        return luaL_error(L, "Usage: IsQuestLogSpecialItemInRange(index [,target])");
    }

    CGItem_C* item = CGQuestLog::GetQuestSpecialItem(static_cast<uint32_t>(static_cast<int64_t>(lua_tonumber(L, 1))) - 1);
    int32_t spellId = item ? item->GetEnchantmentSpell(SPELL_EFFECT_NONE) : 0;
    SpellRec spell;
    CGPlayer_C* player;
    WOWGUID target;
    uint8_t inRange;

    if (g_spellDB.GetRecord(spellId, &spell) && (player = static_cast<CGPlayer_C*>(ClntObjMgrObjectPtr(ClntObjMgrGetActivePlayer(), TYPE_PLAYER, __FILE__, __LINE__))) && Script_GetGUIDFromToken(lua_tolstring(L, 2, nullptr), target, true) && Spell_C_RangeCheckSelected(player, &spell, target, &inRange, 0, 0)) {
        lua_pushnumber(L, inRange ? 1.0 : 0.0);
        return 1;
    }

    lua_pushnil(L);
    return 1;
}

// VERIFY: 803edb52 manual
// OFFSET: 0x005E5640
static int32_t Script_UseQuestLogSpecialItem(lua_State* L) {
    if (!lua_isnumber(L, 1)) {
        return luaL_error(L, "Usage: UseQuestLogSpecialItem(index)");
    }

    CGItem_C* item = CGQuestLog::GetQuestSpecialItem(static_cast<uint32_t>(static_cast<int64_t>(lua_tonumber(L, 1)) - 1));

    if (item) {
        WOWGUID target = { 0 };
        item->UseItem(&target, 0);
    }

    return 0;
}

// VERIFY: 07c6118c auto
// OFFSET: 0x005E56C0
static int32_t Script_GetQuestWorldMapAreaID(lua_State* L) {
    if (!lua_isnumber(L, 1)) {
        return luaL_error(L, "Usage: GetQuestWorldMapAreaID(questID)");
    }

    int32_t floor = 0;
    int32_t area = CGQuestLog::GetQuestWorldMapAreaID(static_cast<int32_t>(lua_tonumber(L, 1)), &floor);
    lua_pushnumber(L, area);
    lua_pushnumber(L, floor);
    return 2;
}

// VERIFY: d56d7966 auto
// OFFSET: 0x005E5740
static int32_t Script_QuestPOIUpdateIcons(lua_State* L) {
    CGQuestLog::UpdatePOIIcons();
    return 0;
}

// VERIFY: d4a34e6d manual
// OFFSET: 0x005E5750
static int32_t Script_QuestPOIGetQuestIDByVisibleIndex(lua_State* L) {
    if (!lua_isnumber(L, 1)) {
        return luaL_error(L, "Usage: Script_QuestPOIGetQuestIDByVisibleIndex(index)");
    }

    int32_t questId = CGQuestLog::GetPOIQuestIDByVisibleIndex(static_cast<int32_t>(lua_tonumber(L, 1)) - 1);

    if (questId < 0) {
        return 0;
    }

    lua_pushnumber(L, questId);
    lua_pushnumber(L, CGQuestLog::GetQuestIndex(questId));
    return 2;
}

// VERIFY: 75a8ac68 manual
// OFFSET: 0x005E5CC0
static int32_t Script_GetQuestLogTitle(lua_State* L) {
    if (!lua_isnumber(L, 1)) {
        return luaL_error(L, "Usage: GetQuestLogTitle(index)");
    }

    int32_t index = static_cast<int32_t>(lua_tonumber(L, 1)) - 1;
    lua_pushstring(L, GetQuestTitle(index));
    int32_t level = index < 0 || index >= CGQuestLog::m_numQuest || CGQuestLog::m_quests[index].m_isHeader ? 0 : GetQuestLevel(CGQuestLog::m_quests[index].m_questId);
    lua_pushnumber(L, level);
    lua_pushstring(L, GetQuestTag(index));
    lua_pushnumber(L, GetQuestSuggestedPlayers(index));

    if (index >= 0 && index < CGQuestLog::m_numQuest && CGQuestLog::m_quests[index].m_isHeader) {
        lua_pushnumber(L, 1.0);
        uint32_t sortId = GetQuestSortId(index);

        if (sortId >= MAX_QUESTLOG_SORT_TYPES || ((1 << sortId) & s_cvQuestLogCollapseFilter->m_intValue)) {
            lua_pushnil(L);
        } else {
            lua_pushnumber(L, 1.0);
        }
    } else {
        lua_pushnil(L);
        lua_pushnil(L);
    }

    CGPlayer_C* player = static_cast<CGPlayer_C*>(ClntObjMgrObjectPtr(ClntObjMgrGetActivePlayer(), TYPE_PLAYER, __FILE__, __LINE__));
    bool failed = false;

    if (player) {
        if (index >= 0 && index < CGQuestLog::m_numQuest && !CGQuestLog::m_quests[index].m_isHeader) {
            uint32_t slot = CGQuestLog::m_quests[index].m_logSlot;

            if (slot <= MAX_QUESTLOG_QUESTS) {
                PlayerQuestLogEntry* entry = &player->m_player->playerQuestLog[slot];

                if (entry && (entry->m_state & QUEST_LOG_ENTRY_FAILED)) {
                    failed = true;
                }
            }
        }

        if (!failed && index < CGQuestLog::m_numQuest && !CGQuestLog::m_quests[index].m_isHeader && CGQuestLog::m_quests[index].m_expired) {
            failed = true;
        }

        if (failed) {
            lua_pushnumber(L, -1.0);
        } else if (CGQuestLog::IsQuestCompleteEx(index, 1)) {
            lua_pushnumber(L, 1.0);
        } else {
            lua_pushnil(L);
        }
    } else {
        lua_pushnil(L);
    }

    if (IsDailyQuest(index)) {
        lua_pushnumber(L, 1.0);
    } else {
        lua_pushnil(L);
    }

    int32_t questId = index < 0 || index >= CGQuestLog::m_numQuest || CGQuestLog::m_quests[index].m_isHeader ? 0 : CGQuestLog::m_quests[index].m_questId;
    lua_pushnumber(L, questId);
    CVar* displayQuestId = CVar::Lookup("displayQuestID");

    if (!displayQuestId || !displayQuestId->m_intValue) {
        return 9;
    }

    lua_pushboolean(L, 1);
    return 10;
}

// VERIFY: d25e98b1 auto
// OFFSET: 0x005E64B0
static int32_t Script_SortQuestWatches(lua_State* L) {
    lua_pushboolean(L, CGQuestLog::SortQuestWatches());
    return 1;
}

// VERIFY: 513c8836 auto
// OFFSET: 0x005E6DE0
static int32_t Script_GetQuestResetTime(lua_State* L) {
    int32_t now = static_cast<int32_t>(time(nullptr));

    if (CGQuestLog::m_nextQuestUpdate && now >= CGQuestLog::m_nextQuestUpdate) {
        CGQuestLog::Update(1);
    }

    lua_pushnumber(L, CGQuestLog::m_questResetTime - now);
    return 1;
}

// VERIFY: 78e36809 manual
// OFFSET: 0x005E5F60
static int32_t Script_GetQuestLogLeaderBoard(lua_State* L) {
    if (!lua_isnumber(L, 1)) {
        return luaL_error(L, "Usage: GetQuestLogLeaderBoard(index)");
    }

    int32_t index = static_cast<int32_t>(lua_tonumber(L, 2)) - 1;
    QuestLogLeaderBoardParams params;
    params.m_index = static_cast<int32_t>(lua_tonumber(L, 1)) - 1;
    params.m_requireLogEntry = 1;
    int32_t questId = index < 0 || index >= CGQuestLog::m_numQuest || CGQuestLog::m_quests[index].m_isHeader ? 0 : CGQuestLog::m_quests[index].m_questId;

    if (!CGQuestLog::GetQuestLeaderBoardByID(questId, &params)) {
        lua_pushnil(L);
        lua_pushnil(L);
        lua_pushnil(L);
        return 3;
    }

    lua_pushstring(L, params.m_text);
    lua_pushstring(L, params.m_type);

    if (params.m_complete) {
        lua_pushnumber(L, 1.0);
    } else {
        lua_pushnil(L);
    }

    return 3;
}

// VERIFY: 6f8ab4c9 manual
// OFFSET: 0x005E63D0
static int32_t Script_QuestMapUpdateAllQuests(lua_State* L) {
    int32_t areaId;

    if (CGWorldMap::m_currentContinent < 0) {
        areaId = CGWorldMap::m_currentOrphanZone;
    } else if (CGWorldMap::m_currentZone < 0) {
        areaId = CGWorldMap::m_continents.m_data[CGWorldMap::m_currentContinent].areaID;
    } else {
        areaId = CGWorldMap::m_continents.m_data[CGWorldMap::m_currentContinent].zones.m_data[CGWorldMap::m_currentZone];
    }

    WorldMapAreaRec* area = g_worldMapAreaDB.GetRecord(areaId);
    int32_t dungeonMapId = CGWorldMap::m_currentOrphanZone == -1 ? -1 : CGWorldMap::m_currentDungeonMap;
    DungeonMapRec* dungeonMap = g_dungeonMapDB.GetRecord(dungeonMapId);
    int32_t updated = 0;

    if ((area && (CGWorldMap::m_currentZone != WORLDMAP_ZONE_NONE || CGWorldMap::m_currentContinent == WORLDMAP_CONTINENT_COSMIC)) || dungeonMap) {
        updated = CGQuestLog::UpdateAllQuestPOI();
    }

    lua_pushnumber(L, updated);
    return 1;
}

// VERIFY: 39212d82 auto
// OFFSET: 0x005E0590
static int32_t Script_QuestPOIGetIconInfo(lua_State* L) {
    if (!lua_isnumber(L, 1)) {
        luaL_error(L, "Usage: QuestPOIGetIconInfo(questID)");
        return 0;
    }

    bool complete;
    int32_t mapId;
    uint32_t mapFloor;
    int32_t iconX;
    int32_t iconY;
    int32_t objective;

    if (!CGQuestLog::GetQuestPOIIcon(static_cast<int32_t>(lua_tonumber(L, 1)), &complete, &mapId, &mapFloor, &iconX, &iconY, &objective)) {
        return 0;
    }

    C3Vector position;
    position.x = iconX;
    position.y = iconY;
    position.z = 0.0f;
    float x;
    float y;
    int32_t dungeonMapId = CGWorldMap::m_currentOrphanZone == -1 ? -1 : CGWorldMap::m_currentDungeonMap;
    DungeonMapRec* dungeonMap = g_dungeonMapDB.GetRecord(dungeonMapId);
    bool outland;

    if (!CGWorldMap::GetWorldPosition(position, mapId, &y, &x, &outland, false, dungeonMap ? dungeonMap->m_id : 0) || outland || fabs(fabs(y * x)) < 0.001) {
        return 0;
    }

    lua_pushboolean(L, complete);
    lua_pushnumber(L, y);
    lua_pushnumber(L, x);
    lua_pushinteger(L, objective);
    return 4;
}

// VERIFY: d6f69411 manual
// OFFSET: 0x005E60D0
static int32_t Script_GetQuestLogItemDrop(lua_State* L) {
    if (!lua_isnumber(L, 1)) {
        luaL_error(L, "Usage: GetQuestLogItemDrop(index)");
        return 0;
    }

    int32_t index = static_cast<int32_t>(lua_tonumber(L, 2)) - 1;
    QuestLogLeaderBoardParams params;
    params.m_index = static_cast<int32_t>(lua_tonumber(L, 1)) - 1;
    params.m_requireLogEntry = 1;
    int32_t questId = index < 0 || index >= CGQuestLog::m_numQuest || CGQuestLog::m_quests[index].m_isHeader ? 0 : CGQuestLog::m_quests[index].m_questId;

    if (!CGQuestLog::GetQuestLogItemDropByID(questId, &params)) {
        lua_pushnil(L);
        lua_pushnil(L);
        lua_pushnil(L);
        return 3;
    }

    lua_pushstring(L, params.m_text);
    lua_pushstring(L, params.m_type);

    if (params.m_complete) {
        lua_pushnumber(L, 1.0);
    } else {
        lua_pushnil(L);
    }

    return 3;
}

// VERIFY: ba2f887a manual
// OFFSET: 0x005E6650
static int32_t Script_GetQuestPOILeaderBoard(lua_State* L) {
    if (!lua_isnumber(L, 1)) {
        luaL_error(L, "Usage: GetQuestLogLeaderBoard(index)");
        return 0;
    }

    int32_t index = static_cast<int32_t>(lua_tonumber(L, 2)) - 1;
    QuestLogLeaderBoardParams params;
    params.m_index = static_cast<int32_t>(lua_tonumber(L, 1));
    params.m_requireLogEntry = 1;
    int32_t questId = index < 0 || index >= CGQuestLog::m_numQuest || CGQuestLog::m_quests[index].m_isHeader ? 0 : CGQuestLog::m_quests[index].m_questId;

    if (!CGQuestLog::GetQuestPOILeaderBoardByID(questId, &params)) {
        lua_pushnil(L);
        lua_pushnil(L);
        lua_pushnil(L);
        return 3;
    }

    lua_pushstring(L, params.m_text);
    lua_pushstring(L, params.m_type);

    if (params.m_complete) {
        lua_pushnumber(L, 1.0);
    } else {
        lua_pushnil(L);
    }

    return 3;
}

// VERIFY: e6195e77 auto
// OFFSET: 0x008E5250
static int32_t Script_QuestPOIUpdateTexture(lua_State* L) {
    return 0;
}

// STATIC: 0x00AD1020
static FrameScript_Method s_ScriptFunctions[] = {
    { "GetNumQuestLogEntries", &Script_GetNumQuestLogEntries },
    { "GetQuestLogTitle", &Script_GetQuestLogTitle },
    { "SelectQuestLogEntry", &Script_SelectQuestLogEntry },
    { "GetQuestLogSelection", &Script_GetQuestLogSelection },
    { "SetAbandonQuest", &Script_SetAbandonQuest },
    { "GetAbandonQuestName", &Script_GetAbandonQuestName },
    { "GetAbandonQuestItems", &Script_GetAbandonQuestItems },
    { "AbandonQuest", &Script_AbandonQuest },
    { "IsUnitOnQuest", &Script_IsUnitOnQuest },
    { "GetQuestLogQuestText", &Script_GetQuestLogQuestText },
    { "GetNumQuestLeaderBoards", &Script_GetNumQuestLeaderBoards },
    { "GetQuestLogLeaderBoard", &Script_GetQuestLogLeaderBoard },
    { "GetNumQuestItemDrops", &Script_GetNumQuestItemDrops },
    { "GetQuestLogItemDrop", &Script_GetQuestLogItemDrop },
    { "GetQuestPOILeaderBoard", &Script_GetQuestPOILeaderBoard },
    { "GetQuestLogTimeLeft", &Script_GetQuestLogTimeLeft },
    { "IsCurrentQuestFailed", &Script_IsCurrentQuestFailed },
    { "GetNumQuestLogRewards", &Script_GetNumQuestLogRewards },
    { "GetNumQuestLogChoices", &Script_GetNumQuestLogChoices },
    { "GetQuestLogRewardInfo", &Script_GetQuestLogRewardInfo },
    { "GetQuestLogChoiceInfo", &Script_GetQuestLogChoiceInfo },
    { "GetQuestLogItemLink", &Script_GetQuestLogItemLink },
    { "GetQuestLogSpellLink", &Script_GetQuestLogSpellLink },
    { "GetQuestLogRewardMoney", &Script_GetQuestLogRewardMoney },
    { "GetQuestLogRewardXP", &Script_GetQuestLogRewardXP },
    { "GetQuestLogRewardHonor", &Script_GetQuestLogRewardHonor },
    { "GetQuestLogRewardSpell", &Script_GetQuestLogRewardSpell },
    { "GetQuestLogRequiredMoney", &Script_GetQuestLogRequiredMoney },
    { "GetQuestLogPushable", &Script_GetQuestLogPushable },
    { "QuestLogPushQuest", &Script_QuestLogPushQuest },
    { "GetQuestTimers", &Script_GetQuestTimers },
    { "GetQuestIndexForTimer", &Script_GetQuestIndexForTimer },
    { "CollapseQuestHeader", &Script_CollapseQuestHeader },
    { "ExpandQuestHeader", &Script_ExpandQuestHeader },
    { "GetQuestGreenRange", &Script_GetQuestGreenRange },
    { "GetNumQuestWatches", &Script_GetNumQuestWatches },
    { "IsQuestWatched", &Script_IsQuestWatched },
    { "AddQuestWatch", &Script_AddQuestWatch },
    { "RemoveQuestWatch", &Script_RemoveQuestWatch },
    { "GetQuestIndexForWatch", &Script_GetQuestIndexForWatch },
    { "GetQuestLogGroupNum", &Script_GetQuestLogGroupNum },
    { "GetQuestResetTime", &Script_GetQuestResetTime },
    { "GetQuestLink", &Script_GetQuestLink },
    { "GetQuestLogRewardTitle", &Script_GetQuestLogRewardTitle },
    { "GetQuestLogRewardTalents", &Script_GetQuestLogRewardTalents },
    { "GetQuestLogRewardArenaPoints", &Script_GetQuestLogRewardArenaPoints },
    { "GetQuestLogSpecialItemInfo", &Script_GetQuestLogSpecialItemInfo },
    { "GetQuestLogSpecialItemCooldown", &Script_GetQuestLogSpecialItemCooldown },
    { "IsQuestLogSpecialItemInRange", &Script_IsQuestLogSpecialItemInRange },
    { "UseQuestLogSpecialItem", &Script_UseQuestLogSpecialItem },
    { "ProcessQuestLogRewardFactions", &Script_ProcessQuestLogRewardFactions },
    { "GetNumQuestLogRewardFactions", &Script_GetNumQuestLogRewardFactions },
    { "GetQuestLogRewardFactionInfo", &Script_GetQuestLogRewardFactionInfo },
    { "SortQuestWatches", &Script_SortQuestWatches },
    { "ShiftQuestWatches", &Script_ShiftQuestWatches },
    { "GetQuestWatchIndex", &Script_GetQuestWatchIndex },
    { "QuestMapUpdateAllQuests", &Script_QuestMapUpdateAllQuests },
    { "GetQuestSortIndex", &Script_GetQuestSortIndex },
    { "GetQuestWorldMapAreaID", &Script_GetQuestWorldMapAreaID },
    { "QuestPOIUpdateTexture", &Script_QuestPOIUpdateTexture },
    { "QuestPOIUpdateIcons", &Script_QuestPOIUpdateIcons },
    { "QuestPOIGetIconInfo", &Script_QuestPOIGetIconInfo },
    { "QuestPOIGetQuestIDByIndex", &Script_QuestPOIGetQuestIDByIndex },
    { "QuestPOIGetQuestIDByVisibleIndex", &Script_QuestPOIGetQuestIDByVisibleIndex },
    { "GetQuestLogCompletionText", &Script_GetQuestLogCompletionText },
    { "SetPOIIconOverlapDistance", &Script_SetPOIIconOverlapDistance },
    { "SetPOIIconOverlapPushDistance", &Script_SetPOIIconOverlapPushDistance },
};

// VERIFY: 3feca0f3 auto
// OFFSET: 0x005DFD20
void QuestLogRegisterScriptFunctions() {
    for (uint32_t i = 0; i < sizeof(s_ScriptFunctions) / sizeof(s_ScriptFunctions[0]); i++) {
        FrameScript_RegisterFunction(s_ScriptFunctions[i].name, s_ScriptFunctions[i].method);
    }
}

// VERIFY: 8c72da83 auto
// OFFSET: 0x005DFD50
void QuestLogUnregisterScriptFunctions() {
    for (uint32_t i = 0; i < sizeof(s_ScriptFunctions) / sizeof(s_ScriptFunctions[0]); i++) {
        FrameScript_UnregisterFunction(s_ScriptFunctions[i].name);
    }
}

// VERIFY: 573f4f5d manual
// OFFSET: 0x005E7170
int32_t UpdateQuestPOIHandler(const char* command, const char* arguments) {
    if (ClntObjMgrGetActivePlayerObj()) {
        CGQuestLog::UpdateQuestPOIFromUserServer();
    }

    return 1;
}
