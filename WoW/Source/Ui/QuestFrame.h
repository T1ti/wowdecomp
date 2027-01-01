#ifndef WOW_SOURCE_UI_QUESTFRAME_H
#define WOW_SOURCE_UI_QUESTFRAME_H

#include <cstddef>
#include <cstdint>
#include <windows.h>
#include "WoW/Source/Game/GameClient/QuestCache.h"
#include "WoW/Source/Object/WGUID.h"

// Quest giver dialog list sizes (QuestFrame.cpp assertion and FrameXML MAX_REQUIRED_ITEMS).
// Each QuestItemSlot holds the reward, choice and required item at one index.
constexpr uint32_t QUESTGIVER_MAX_QUEST_COUNT = 32;
constexpr uint32_t MAX_REQUIRED_ITEMS = 6;

// Inferred name: reward factions listed for a quest, reputation spillover included.
constexpr uint32_t MAX_QUEST_REWARD_FACTIONS = 10;

// Per-quest type sent with quest giver and gossip quest lists (0.5.3 s_lastQuestListType).
// Inferred names from client handling: type 0 is offered as a direct turn-in, 3 and 4 are
// both listed as active quests, and every other type is listed as available.
enum QUEST_LIST_TYPE : uint32_t {
    QUEST_LIST_TYPE_TURN_IN = 0,
    QUEST_LIST_TYPE_UNKNOWN_1 = 1,
    QUEST_LIST_TYPE_UNKNOWN_2 = 2,
    QUEST_LIST_TYPE_ACTIVE_3 = 3,
    QUEST_LIST_TYPE_ACTIVE_4 = 4,
};

inline bool IsActiveQuestListType(uint32_t type) {
    return type == QUEST_LIST_TYPE_ACTIVE_3 || type == QUEST_LIST_TYPE_ACTIVE_4;
}

enum QUEST_STATE : int32_t {
    QUEST_GREETING = 0,
    QUEST_OFFER = 1,
    QUEST_ACCEPTED = 2,
    QUEST_REWARD = 3,
    QUEST_STATE_NUM_TYPES = 4,
};

class QuestItemInfo {
    public:
    /* 0000 */ int32_t itemID;
    /* 0004 */ int32_t displayID;
    /* 0008 */ int32_t count;
};

struct QuestItemSlot {
    /* 0000 */ QuestItemInfo m_reward;
    /* 000C */ QuestItemInfo m_choice;
    /* 0018 */ QuestItemInfo m_required;
};

struct QuestGiverQuest {
    /* 0000 */ int32_t m_questID;
    /* 0004 */ int32_t m_level;
    /* 0008 */ int32_t m_flags;
    /* 000C */ char m_title[512];
    /* 020C */ int32_t m_turnIn;
    /* 0210 */ int32_t m_repeatable;
};

class CGQuestInfo {
    public:
    // INLINED
    static const WOWGUID& GetQuestGiver() { return CGQuestInfo::m_npc; }
    static int32_t GetLastChosenItem() { return CGQuestInfo::m_lastChosenItem; }
    static void ClearLastChosenItem() { CGQuestInfo::m_lastChosenItem = 0; }
    static int32_t m_rewardFactionList[MAX_QUEST_REWARD_FACTIONS];
    static int32_t m_rewardFactionAmounts[MAX_QUEST_REWARD_FACTIONS];
    static BOOL IsLowLevel(int32_t level);
    static int32_t m_currentQuest;
    static int32_t m_lastChosenItem;
    static float m_rewardHonorMultiplier;
    static int32_t m_rewardSpell;
    static int32_t m_rewardSpellCast;
    static int32_t m_rewardTitle;
    static uint32_t m_rewardFactionMask;
    static int32_t m_rewardFactionIDs[QUEST_REPUTATION_REWARDS];
    static int32_t m_rewardFactionValues[QUEST_REPUTATION_REWARDS];
    static int32_t m_rewardFactionOverrides[QUEST_REPUTATION_REWARDS];
    static void ClearState();
    static void ProcessQuestLogRewardFactions();
    static void InitRewRepFields(uint32_t index, int32_t faction, int32_t value, int32_t override);
    static void InitRewRepShowMask(uint32_t mask);
    static int32_t m_numRewardFactions;
    static void SetState(WOWGUID npc, WOWGUID inform, QUEST_STATE state, const char* text, int32_t questId, int32_t startCheat);
    static void SetLogDescription(const char* text);
    static void AddReward(const char* title, const uint32_t* choiceItems, const uint32_t* choiceDisplays, const uint32_t* choiceCounts, int32_t numChoice, const uint32_t* rewardItems, const uint32_t* rewardDisplays, const uint32_t* rewardCounts, int32_t numReward, int32_t money, int32_t xp, uint32_t honor, float honorMultiplier, int32_t spell, int32_t spellCast, int32_t autoLaunched, int32_t suggestedGroupNum, int32_t rewardTitle, int32_t talents, int32_t arenaPoints, uint32_t factionMask, const uint32_t* factionIDs, const uint32_t* factionValues, const uint32_t* factionOverrides, uint32_t questFlags);
    static void QuestGiverFinished(BOOL keepOpen, uint32_t questId, BOOL notify);
    static void EnterWorld();
    static WOWGUID m_npc;
    static WOWGUID m_npcInform;
    static char m_greetingText[2048];
    static char m_questTitle[512];
    static char m_rewardText[3000];
    static char m_progressText[3000];
    static char m_questLogText[3000];
    static char m_questText[3000];
    static int32_t m_rewardMoney;
    static int32_t m_rewardXP;
    static int32_t m_rewardTalents;
    static QuestItemSlot m_questItems[MAX_REQUIRED_ITEMS];
    static uint32_t m_rewardHonor;
    static int32_t m_rewardArenaPoints;
    static int32_t m_requiredMoney;
    static int32_t m_suggestedGroupNum;
    static uint32_t m_questFlags;
    static uint32_t m_pendingQuest;

    static void ConfirmAcceptQuest(int32_t questId, const char* title, const WOWGUID* guid);
    static void LeaveWorld();
    static BOOL m_canComplete;
    static void AddQuest(int32_t questId, const char* title, int32_t level, int32_t flags, int32_t turnIn, int32_t repeatable);
    static void AddQuestInProgress(int32_t questId, const char* title, int32_t level, int32_t flags, int32_t repeatable);
    static void EndQuestList();
    static void AddItemRequest(const char* title, const uint32_t* itemIds, const uint32_t* itemCounts, const uint32_t* itemDisplays, int32_t numItems, int32_t requiredMoney, BOOL canComplete, int32_t autoLaunched, int32_t suggestedGroupNum, uint32_t questFlags);
    static int32_t GetNumQuestChoices();
    static int32_t GetQuestItemID(const char* type, uint32_t index);
    static bool IsQuestCompleteAt(uint32_t index);
    static BOOL IsCompletable();
    static void QueryQuest(uint32_t index);
    static void CompleteQuest(uint32_t index);
    static void AcceptQuest();
    static void DeclineQuest();
    static void GiveQuestItems();
    static int32_t QuestItemInfo(const char* type, uint32_t index, char* name, uint32_t nameSize, char* texture, uint32_t textureSize, int32_t* count, int32_t* quality, int32_t* usable);
    static int32_t GetReward(int32_t choice);
    static int32_t GetNumQuests() { return m_numQuests; } // (inferred)
    static int32_t GetNumQuestsInProgress() { return m_numInProgress; } // (inferred)
    static const QuestGiverQuest& GetAvailableQuest(uint32_t index) { return m_availableQuests[index]; } // (inferred)
    static const QuestGiverQuest& GetQuestInProgress(uint32_t index) { return m_inProgressQuests[index]; } // (inferred)

    private:
    static QuestGiverQuest m_availableQuests[QUESTGIVER_MAX_QUEST_COUNT];
    static QuestGiverQuest m_inProgressQuests[QUESTGIVER_MAX_QUEST_COUNT];
    static void ClearQuestItems();
    static int32_t m_responseSent;
    static int32_t m_startQuestCheat;

    protected:
    static QUEST_STATE m_state;
    static int32_t m_autoLaunched;
    static int32_t m_numQuests;
    static int32_t m_numInProgress;
};
struct lua_State;

void QuestInfoRegisterScriptFunctions();
void QuestInfoUnregisterScriptFunctions();
void ProcessQuestRewardFactions(int32_t factionId, int32_t amount, int32_t upperRank, int32_t lowerRank, int32_t source, int32_t noSpillover);

#endif
