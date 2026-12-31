#ifndef WOW_SOURCE_UI_QUESTLOG_H
#define WOW_SOURCE_UI_QUESTLOG_H

#include <cstddef>
#include <cstdint>
#include <windows.h>
#include "Engine/Source/Storm/H/stpl.h"
#include "Engine/Source/Tempest/C2iVector.h"
#include "WoW/Source/Object/WGUID.h"
#include "WoW/Source/Net/Types.h"
#include "WoW/Source/Object/Player.h"

// FrameXML WatchFrame.lua MAX_WATCHABLE_QUESTS.
constexpr uint32_t MAX_WATCHABLE_QUESTS = 25;

// Inferred names: quest sort headers (one collapse-filter bit each), and quest log rows
// (every log quest plus one header per sort type).
constexpr uint32_t MAX_QUESTLOG_SORT_TYPES = 25;
constexpr uint32_t MAX_QUESTLOG_ENTRIES = MAX_QUESTLOG_QUESTS + MAX_QUESTLOG_SORT_TYPES;

// Inferred name: the objective mask of a finished quest, whose point of interest is where it is turned in.
constexpr uint32_t QUEST_POI_OBJECTIVES_COMPLETE = 0xFFFFFFFF;

class CGItem_C;
class CDataStore;

struct lua_State;

class QuestLogLeaderBoardParams;
struct QuestPOIInfo;

struct QuestLogEntry {
    /* 0000 */ int32_t m_questId;
    /* 0004 */ int32_t m_logSlot;
    /* 0008 */ BOOL m_isHeader;
    /* 000C */ int32_t m_expired;
};

struct QuestWatch {
    /* 0000 */ int32_t m_questId;
    /* 0004 */ int32_t m_expireTime;
    /* 0008 */ float m_distance;
};

void QuestQueryCallback(int32_t id, const WOWGUID& guid, void* param, bool success);
void ItemQueryCallback(int32_t id, const WOWGUID& guid, void* param, bool success);
void ObjectQueryCallback(int32_t id, const WOWGUID& guid, void* param, bool success);
void QuestCreatureQueryCallback(int32_t id, const WOWGUID& guid, void* param, bool success);
int32_t GetQuestSuggestedPlayers(int32_t index);
int32_t GetQuestSortId(uint32_t index);
const char* GetQuestTitleText(int32_t questId);
const char* GetQuestTitle(int32_t index);
const char* GetQuestTag(int32_t index);
int32_t GetQuestLevel(int32_t questId);
uint32_t IsDailyQuest(int32_t index);
int32_t CalculateExperience(int32_t questId, int32_t level);
int32_t GetNumQuestLeaderBoards(int32_t questId, void (*callback)(int32_t id, const WOWGUID& guid, void* param, bool success), void* param);
int32_t CountQuestItemDropsNeeded(int32_t questId, void (*callback)(int32_t id, const WOWGUID& guid, void* param, bool success), void* param);

class CGQuestLog {
    public:
    // 3.3.5 typeid names: CGQuestLog::QUESTPOI and CGQuestLog::QUESTPOIBLOB.
    struct QUESTPOI {
        /* 0000 */ C2iVector m_position; // Signed POI XY used for map projection.
    };

    struct QUESTPOIBLOB {
        enum FLAGS : int32_t {
            F_WORLD_MAP_AREA_ONLY = 0x4, // Shown on the zone map only when it is m_worldMapAreaId.
        };

        /* 0000 */ TSGrowableArray<QUESTPOI> m_points;
        /* 0010 */ int32_t m_centerX;
        /* 0014 */ int32_t m_centerY;
        /* 0018 */ int32_t m_blobId;
        /* 001C */ int32_t m_objectiveIndex;
        /* 0020 */ int32_t m_mapId;
        /* 0024 */ int32_t m_worldMapAreaId;
        /* 0028 */ int32_t m_floor;
        /* 002C */ int32_t m_flags; // FLAGS, from the POI query response
        /* 0030 */ int32_t m_priority;
    };

    enum TRACKER_SORT_MODE : int32_t {
        DISABLED = 0,
        DISTANCE = 1,
        LEVEL_DESCENDING = 2,
        LEVEL_ASCENDING = 3,
    };

    static void LeaveWorld();
    static void SaveTrackedQuests();
    static int32_t UpdateAllQuestPOI();
    static uint32_t ComputeBlobQuestObjectives(int32_t questId);
    static bool IsPOIVisibleOnDungeonMap(const int32_t* point, int32_t mapId, int32_t floor, int32_t dungeonMapId);
    static bool IsPOIOnCurrentMap(const int32_t* point, int32_t mapId, int32_t currentMapId);
    static int32_t GetQuestLogSlot(int32_t index);
    static BOOL IsOnQuest(int32_t questId);
    static int32_t FindOrFreePOISlot(int32_t questId);
    static int32_t GetQuestLeaderBoardByID(int32_t questId, QuestLogLeaderBoardParams* params);
    static int32_t GetQuestLeaderBoardForObject(int32_t questId, int32_t objectId, QuestLogLeaderBoardParams* params);
    static int32_t m_sortTypes[MAX_QUESTLOG_SORT_TYPES];
    static uint32_t m_numSortTypes;
    static int32_t m_questResetTime;
    static uint8_t m_trackedQuestsLoaded;
    static void FilterAndSortQuests();
    static void LoadTrackedQuests();
    static bool HasQuestPOI(int32_t questId);
    static BOOL IsSelectedQuestExpired();
    static void RemoveQuestWatch(int32_t questId);
    static void ShiftQuestWatches(uint32_t from, uint32_t to);
    static CGItem_C* GetQuestSpecialItem(uint32_t index);
    static void UpdatePOIIcons();
    static int32_t GetQuestWorldMapAreaID(int32_t questId, int32_t* floor);
    static int32_t GetPOIQuestIDByVisibleIndex(int32_t index);
    static void AbandonSelectedQuest();
    static int32_t AddQuestWatch(int32_t questId, int32_t duration);
    static bool SortQuestWatches();
    static void CollapseHeader(uint32_t index, int32_t collapse);
    static int32_t GetQuestIndex(int32_t questId);
    static int32_t GetQuestPOIIndex(int32_t questId);
    static QuestPOIInfo* GetQuestPOIInfo(int32_t questId);
    static BOOL IsQuestFailed(uint32_t index);
    static bool HasNoObjectives(uint32_t index);
    static BOOL IsQuestExpiredByID(int32_t questId);
    static QuestLogEntry m_quests[MAX_QUESTLOG_ENTRIES];
    static QuestPOIInfo m_questPOIs[MAX_QUESTLOG_QUESTS];
    static int32_t m_abandonQuest;
    static uint32_t m_numQuestWatches;
    static int32_t m_timeOffset;
    static int32_t m_nextQuestUpdate;
    static int32_t GetSelectedLogEntry();
    static void SetSelectedQuest(int32_t index);
    static void SetServerTime(int32_t serverTime, int32_t resetTime);
    static int32_t SetQuestExpired(uint32_t index);
    static void UpdateQuestPOIFromUserServer();
    static QuestWatch m_questWatches[MAX_WATCHABLE_QUESTS];
    static uint32_t m_numShownQuests;
    static void Update(BOOL rebuild);
    static void EnterWorld();
    static int32_t m_numQuest;
    static int32_t m_selectedQuest;
    static float m_questIconOverlapDist;
    static float m_questIconOverlapPushDist;

    static int32_t GetQuestGreenRange();

    static void InitializeGame();
    static void ShutdownGame();
    static int32_t GetQuestAt(int32_t index);
    static int32_t GetQuestLeaderBoardForItem(int32_t questId, int32_t itemId, QuestLogLeaderBoardParams* params);
    static bool GetQuestPOIIcon(int32_t questId, bool* complete, int32_t* mapId, uint32_t* mapFloor, int32_t* x, int32_t* y, int32_t* objective);
    static int32_t GetQuestLogItemDropByID(int32_t questId, QuestLogLeaderBoardParams* params);
    static int32_t GetQuestPOILeaderBoardByID(int32_t questId, QuestLogLeaderBoardParams* params);
    static BOOL IsQuestCompleteEx(uint32_t index, BOOL requireObjectives);
    static int32_t SetQuestExpiredByID(int32_t questId);
    static void UpdateWatchTimers();
    static void UpdateQuestItem(int32_t itemId);
    static void HandlePOIQueryResponse(CDataStore* msg);
};

struct QuestPOIInfo {
    /* 0000 */ int32_t m_questId;
    /* 0004 */ TSGrowableArray<CGQuestLog::QUESTPOIBLOB> m_blobs;
    /* 0014 */ int32_t m_iconMapId;
    /* 0018 */ int32_t m_iconObjectiveIndex;
    /* 001C */ uint32_t m_iconMapFloor;
    /* 0020 */ int32_t m_iconX;
    /* 0024 */ int32_t m_iconY;
    /* 0028 */ uint8_t m_visible;
    /* 0029 */ uint8_t unused_0029;
    /* 002C */ uint32_t m_objectiveMask;
};

void QuestLogRegisterScriptFunctions();
void QuestLogUnregisterScriptFunctions();
void AddQuestPointDisplay();
void RemoveQuestPointDisplay(int32_t questId);
void DisplayQuestFailed(int32_t id, const WOWGUID& guid, void* param, bool success);
int32_t Packet_SMSG_QUERY_TIME_RESPONSE(void* param, NETMESSAGE msgId, uint32_t time, CDataStore* msg);
int32_t UpdateQuestPOIHandler(const char* command, const char* arguments);


int32_t GetQuestItemRewards(const char* type, int32_t index);

#endif
