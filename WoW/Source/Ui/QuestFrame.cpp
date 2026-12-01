#include "QuestFrame.h"
#include "WoW/Source/Object/QuestCache.h"
#include "Engine/Source/Base/CDataStore.h"
#include "Engine/Source/FrameScript/FrameScript.h"
#include "WoW/Source/ObjectMgrClient/ObjectMgrClient.h"
#include "WoW/Source/Ui/GameUI.h"
#include "WoW/Source/Ui/GossipInfo.h"
#include "WoW/Source/Ui/Types.h"
#include "WoW/Source/WowSvcs/WowSvcsClient/ClientServices.h"
#include <cstring>
#include "Engine/Source/Storm/H/storm.h"
#include "WoW/Source/Object/ObjectClient/Player_C.h"
#include "WoW/Source/Ui/ChatFrame.h"
#include <cstdlib>
#include "WoW/Source/DB/DBClient/DBClient.h"
#include "WoW/Source/DB/Rec/FactionRec.h"
#include "WoW/Source/DB/Rec/QuestFactionRewardRec.h"
#include "WoW/Source/Ui/ReputationInfo.h"
#include "WoW/Source/DB/DBClient/DBCacheInstances.h"
#include "WoW/Source/Game/GameClient/NameCache.h"
#include "WoW/Source/Object/ItemStats.h"
#include "WoW/Source/Object/ObjectClient/Item_C.h"
#include "WoW/Source/Object/ObjectClient/Unit_C.h"
#include "WoW/Source/Object/Player.h"
#include "WoW/Source/Object/Unit.h"
#include "WoW/Source/Ui/QuestLog.h"
#include "WoW/Source/Ui/ScriptEvents.h"
#include "WoW/Source/Ui/Tutorial.h"
#include <cstdint>
#include "Engine/Source/FrameScript/FrameScript_Object.h"
#include "Engine/Source/lua-5.1/src/lua.h"
#include "WoW/Source/Client.h"
#include "WoW/Source/Net/Types.h"
#include "Engine/Source/lua-5.1/src/lauxlib.h"
#include "WoW/Source/DB/Rec/CharTitlesRec.h"
#include "WoW/Source/DB/Rec/PageTextMaterialRec.h"
#include "WoW/Source/DB/Rec/SpellIconRec.h"
#include "WoW/Source/DB/Rec/SpellRec.h"
#include "WoW/Source/Magic/MagicClient/SpellEnums.h"
#include "WoW/Source/Object/Object.h"
#include "WoW/Source/Object/ObjectClient/GameObject_C.h"
#include "WoW/Source/UIUtil/Tooltip.h"

// STATIC: 0x00C0173C
int32_t CGQuestInfo::m_numRewardFactions;

// STATIC: 0x00ACF160
static const uint32_t s_rewardFactionMaskBits[QUEST_REPUTATION_REWARDS] = { 0x1, 0x2, 0x4, 0x8, 0x10 };

// STATIC: 0x00C01840
int32_t CGQuestInfo::m_rewardFactionList[MAX_QUEST_REWARD_FACTIONS];

// STATIC: 0x00C01818
int32_t CGQuestInfo::m_rewardFactionAmounts[MAX_QUEST_REWARD_FACTIONS];

// STATIC: 0x00C0D658
QUEST_STATE CGQuestInfo::m_state;

// STATIC: 0x00C0D65C
int32_t CGQuestInfo::m_currentQuest;

// STATIC: 0x00C0D660
int32_t CGQuestInfo::m_canComplete;

// STATIC: 0x00C0D6C0
static char s_questItemTexture[260];

// STATIC: 0x00C0D664
int32_t CGQuestInfo::m_autoLaunched;

// STATIC: 0x00C0D668
int32_t CGQuestInfo::m_startQuestCheat;

// STATIC: 0x00C0D66C
int32_t CGQuestInfo::m_lastChosenItem;

// STATIC: 0x00C0D6AC
int32_t CGQuestInfo::m_responseSent;

// STATIC: 0x00C0D67C
float CGQuestInfo::m_rewardHonorMultiplier;

// STATIC: 0x00C0D680
int32_t CGQuestInfo::m_rewardSpell;

// STATIC: 0x00C0D684
int32_t CGQuestInfo::m_rewardSpellCast;

// STATIC: 0x00C0D688
int32_t CGQuestInfo::m_rewardTitle;

// STATIC: 0x00C0D698
uint32_t CGQuestInfo::m_rewardFactionMask;

// STATIC: 0x00C01728
int32_t CGQuestInfo::m_rewardFactionIDs[QUEST_REPUTATION_REWARDS];

// STATIC: 0x00C01714
int32_t CGQuestInfo::m_rewardFactionValues[QUEST_REPUTATION_REWARDS];

// STATIC: 0x00C01700
int32_t CGQuestInfo::m_rewardFactionOverrides[QUEST_REPUTATION_REWARDS];

// STATIC: 0x00C0D648
WOWGUID CGQuestInfo::m_npc;

// STATIC: 0x00C0D650
WOWGUID CGQuestInfo::m_npcInform;

// STATIC: 0x00C0CC48
char CGQuestInfo::m_greetingText[2048];

// STATIC: 0x00C0D448
char CGQuestInfo::m_questTitle[512];

// STATIC: 0x00C09D68
char CGQuestInfo::m_rewardText[3000];

// STATIC: 0x00C0A920
char CGQuestInfo::m_progressText[3000];

// STATIC: 0x00C0B4D8
char CGQuestInfo::m_questLogText[3000];

// STATIC: 0x00C0C090
char CGQuestInfo::m_questText[3000];

// STATIC: 0x00C0D670
int32_t CGQuestInfo::m_rewardMoney;

// STATIC: 0x00C0D674
int32_t CGQuestInfo::m_rewardXP;

// STATIC: 0x00C0D690
int32_t CGQuestInfo::m_rewardTalents;

// STATIC: 0x00C0D69C
int32_t CGQuestInfo::m_numQuests;

// STATIC: 0x00C0D6A0
int32_t CGQuestInfo::m_numInProgress;

// STATIC: 0x00C0D678
uint32_t CGQuestInfo::m_rewardHonor;

// STATIC: 0x00C0D694
int32_t CGQuestInfo::m_rewardArenaPoints;

// STATIC: 0x00C0D6A4
int32_t CGQuestInfo::m_requiredMoney;

// STATIC: 0x00C0D6B0
int32_t CGQuestInfo::m_suggestedGroupNum;

// STATIC: 0x00C0D6B4
uint32_t CGQuestInfo::m_questFlags;

// STATIC: 0x00C0D6A8
uint32_t CGQuestInfo::m_pendingQuest;

// STATIC: 0x00C01740
QuestItemSlot CGQuestInfo::m_questItems[MAX_REQUIRED_ITEMS];

// STATIC: 0x00C01868
QuestGiverQuest CGQuestInfo::m_inProgressQuests[QUESTGIVER_MAX_QUEST_COUNT];

// STATIC: 0x00C05AE8
QuestGiverQuest CGQuestInfo::m_availableQuests[QUESTGIVER_MAX_QUEST_COUNT];

// VERIFY: 63c859fb manual
// OFFSET: 0x0058CA70
void CGQuestInfo::QuestGiverFinished(BOOL keepOpen, uint32_t questId, BOOL notify) {
    if (!CGQuestInfo::m_npc) {
        return;
    }

    if (notify && ClntObjMgrObjectPtr(CGQuestInfo::m_npc, TYPE_PLAYER, __FILE__, __LINE__)) {
        CDataStore msg;
        msg.Put(static_cast<uint32_t>(MSG_QUEST_PUSH_RESULT));
        msg.Put(CGQuestInfo::m_npcInform ? CGQuestInfo::m_npcInform.m_guid : CGQuestInfo::m_npc.m_guid);
        msg.Put(questId);
        msg.Put(static_cast<uint8_t>(CGPlayer_C::QUEST_PUSH_RESULT::QP_RESULT_UI_DECLINED));
        msg.Finalize();
        ClientServices::Send2(&msg);
    }

    if (keepOpen) {
        return;
    }

    WOWGUID npc = CGQuestInfo::m_npc;
    CGQuestInfo::m_npc = WOWGUID();
    CGQuestInfo::m_npcInform = WOWGUID();

    if (!CGGossipInfo::s_gossip) {
        CGGameUI::ClearInteractTarget(npc, 0);
    }

    FrameScript_SignalEvent(SCRIPT_EVENT_QUEST_FINISHED, nullptr);
}

// VERIFY: fa332c43 manual
// OFFSET: 0x0058B720
void CGQuestInfo::ClearState() {
    for (int32_t i = 0; i < QUESTGIVER_MAX_QUEST_COUNT; i++) {
        CGQuestInfo::m_availableQuests[i].m_questID = 0;
        CGQuestInfo::m_availableQuests[i].m_level = 0;
        CGQuestInfo::m_availableQuests[i].m_flags = QUEST_TEMPLATE_FLAGS::QUEST_FLAG_NONE;
        CGQuestInfo::m_availableQuests[i].m_title[0] = 0;
        CGQuestInfo::m_availableQuests[i].m_turnIn = 0;
        CGQuestInfo::m_availableQuests[i].m_repeatable = 0;
        CGQuestInfo::m_inProgressQuests[i].m_questID = 0;
        CGQuestInfo::m_inProgressQuests[i].m_level = 0;
        CGQuestInfo::m_inProgressQuests[i].m_flags = QUEST_TEMPLATE_FLAGS::QUEST_FLAG_NONE;
        CGQuestInfo::m_inProgressQuests[i].m_title[0] = 0;
        CGQuestInfo::m_inProgressQuests[i].m_turnIn = 0;
        CGQuestInfo::m_inProgressQuests[i].m_repeatable = 0;
    }

    CGQuestInfo::m_numQuests = 0;
    CGQuestInfo::m_numInProgress = 0;
    CGQuestInfo::m_greetingText[0] = 0;
    CGQuestInfo::m_questTitle[0] = 0;
    CGQuestInfo::m_questText[0] = 0;
    CGQuestInfo::m_questLogText[0] = 0;
    CGQuestInfo::m_progressText[0] = 0;
    CGQuestInfo::m_rewardText[0] = 0;
    CGQuestInfo::m_suggestedGroupNum = 0;
    CGQuestInfo::m_autoLaunched = 0;
    CGQuestInfo::m_questFlags = QUEST_TEMPLATE_FLAGS::QUEST_FLAG_NONE;
}

// VERIFY: d07a48c9 auto
// OFFSET: 0x0058B7D0
void CGQuestInfo::ClearQuestItems() {
    for (int32_t i = 0; i < MAX_REQUIRED_ITEMS; i++) {
        CGQuestInfo::m_questItems[i].m_reward.itemID = 0;
        CGQuestInfo::m_questItems[i].m_reward.displayID = 0;
        CGQuestInfo::m_questItems[i].m_reward.count = 0;
        CGQuestInfo::m_questItems[i].m_choice.itemID = 0;
        CGQuestInfo::m_questItems[i].m_choice.displayID = 0;
        CGQuestInfo::m_questItems[i].m_choice.count = 0;
        CGQuestInfo::m_questItems[i].m_required.itemID = 0;
        CGQuestInfo::m_questItems[i].m_required.displayID = 0;
        CGQuestInfo::m_questItems[i].m_required.count = 0;
    }
}

// VERIFY: 2ce3fb4d manual
// OFFSET: 0x0058C5A0
void CGQuestInfo::SetState(WOWGUID npc, WOWGUID inform, QUEST_STATE state, const char* text, int32_t questId, int32_t startCheat) {
    STORM_ASSERT(state < QUEST_STATE_NUM_TYPES);

    CGObject_C* object = ClntObjMgrObjectPtr(npc, TYPE_OBJECT, __FILE__, __LINE__);

    if (!object || !(object->m_obj->m_type & (TYPE_ITEM | TYPE_UNIT | TYPE_GAMEOBJECT))) {
        return;
    }

    if (!state) {
        CGQuestInfo::ClearState();
    }

    char buffer[3000];
    WOWGUID player = ClntObjMgrGetActivePlayer();
    QuestParserParseText(text, buffer, sizeof(buffer), player, nullptr, 0);

    if (!buffer[0]) {
        SStrCopy(buffer, " ", sizeof(buffer));
    }

    switch (state) {
        case QUEST_GREETING:
            SStrCopy(CGQuestInfo::m_greetingText, buffer, sizeof(CGQuestInfo::m_greetingText));
            break;

        case QUEST_OFFER:
            SStrCopy(CGQuestInfo::m_questText, buffer, sizeof(CGQuestInfo::m_questText));
            break;

        case QUEST_ACCEPTED:
            SStrCopy(CGQuestInfo::m_progressText, buffer, sizeof(CGQuestInfo::m_progressText));
            break;

        case QUEST_REWARD:
            SStrCopy(CGQuestInfo::m_rewardText, buffer, sizeof(CGQuestInfo::m_rewardText));
            break;

        default:
            break;
    }

    CGQuestInfo::m_state = state;
    CGQuestInfo::m_currentQuest = questId;
    CGQuestInfo::m_startQuestCheat = startCheat;

    if (!(object->m_obj->m_type & TYPE_GAMEOBJECT) || npc != CGGameUI::m_interactTarget) {
        CGGameUI::SetInteractTarget(npc);
    }

    CGQuestInfo::m_npc = npc;
    CGQuestInfo::m_npcInform = inform;
    CGQuestInfo::m_lastChosenItem = 0;
    CGQuestInfo::m_responseSent = 0;
}

// VERIFY: 2ebdd245 auto
// OFFSET: 0x0058C720
void CGQuestInfo::SetLogDescription(const char* text) {
    if (!text || !*text) {
        CGQuestInfo::m_questLogText[0] = 0;
        return;
    }

    char buffer[3000];
    WOWGUID player = ClntObjMgrGetActivePlayer();
    QuestParserParseText(text, buffer, sizeof(buffer), player, nullptr, 0);
    SStrCopy(CGQuestInfo::m_questLogText, buffer, sizeof(CGQuestInfo::m_questLogText));
}

// VERIFY: 99119eef manual
// OFFSET: 0x0058DD50
void CGQuestInfo::AddReward(const char* title, const uint32_t* choiceItems, const uint32_t* choiceDisplays, const uint32_t* choiceCounts, int32_t numChoice, const uint32_t* rewardItems, const uint32_t* rewardDisplays, const uint32_t* rewardCounts, int32_t numReward, int32_t money, int32_t xp, uint32_t honor, float honorMultiplier, int32_t spell, int32_t spellCast, int32_t autoLaunched, int32_t suggestedGroupNum, int32_t rewardTitle, int32_t talents, int32_t arenaPoints, uint32_t factionMask, const uint32_t* factionIDs, const uint32_t* factionValues, const uint32_t* factionOverrides, uint32_t questFlags) {
    STORM_ASSERT(numChoice <= 6);
    STORM_ASSERT(numReward <= 6);

    CGQuestInfo::ClearQuestItems();
    int32_t i = 0;

    for (; i < numChoice; i++) {
        CGQuestInfo::m_questItems[i].m_choice.itemID = choiceItems[i];
        CGQuestInfo::m_questItems[i].m_choice.displayID = choiceDisplays[i];
        CGQuestInfo::m_questItems[i].m_choice.count = choiceCounts[i];
    }

    for (; i < MAX_REQUIRED_ITEMS; i++) {
        CGQuestInfo::m_questItems[i].m_choice.itemID = 0;
        CGQuestInfo::m_questItems[i].m_choice.displayID = 0;
        CGQuestInfo::m_questItems[i].m_choice.count = 1;
    }

    i = 0;

    for (; i < numReward; i++) {
        CGQuestInfo::m_questItems[i].m_reward.itemID = rewardItems[i];
        CGQuestInfo::m_questItems[i].m_reward.displayID = rewardDisplays[i];
        CGQuestInfo::m_questItems[i].m_reward.count = rewardCounts[i];
    }

    for (; i < MAX_REQUIRED_ITEMS; i++) {
        CGQuestInfo::m_questItems[i].m_reward.itemID = 0;
        CGQuestInfo::m_questItems[i].m_reward.displayID = 0;
        CGQuestInfo::m_questItems[i].m_reward.count = 1;
    }

    if (title) {
        SStrCopy(CGQuestInfo::m_questTitle, *title ? title : " ", sizeof(CGQuestInfo::m_questTitle));
    }

    CGQuestInfo::m_autoLaunched = autoLaunched;

    if (money < 0) {
        CGQuestInfo::m_rewardMoney = 0;
        CGQuestInfo::m_requiredMoney = -money;
    } else {
        CGQuestInfo::m_rewardMoney = money;
        CGQuestInfo::m_requiredMoney = 0;
    }

    CGPlayer_C* player = static_cast<CGPlayer_C*>(ClntObjMgrObjectPtr(ClntObjMgrGetActivePlayer(), TYPE_PLAYER, __FILE__, __LINE__));

    if (player && static_cast<int32_t>(player->m_unit->unitFieldLevel) < static_cast<int32_t>(player->m_player->m_playerFieldMaxLevel)) {
        CGQuestInfo::m_rewardXP = xp;
    } else {
        CGQuestInfo::m_rewardXP = 0;
    }

    CGQuestInfo::m_rewardHonorMultiplier = honorMultiplier;
    CGQuestInfo::m_rewardSpell = spell;
    CGQuestInfo::m_rewardHonor = honor;
    CGQuestInfo::m_rewardTalents = talents;
    CGQuestInfo::m_rewardSpellCast = spellCast;
    CGQuestInfo::m_rewardTitle = rewardTitle;
    CGQuestInfo::m_rewardArenaPoints = arenaPoints;
    CGQuestInfo::m_rewardFactionMask = factionMask;

    for (uint32_t j = 0; j < QUEST_REPUTATION_REWARDS; j++) {
        CGQuestInfo::m_rewardFactionIDs[j] = factionIDs[j];
    }

    for (uint32_t j = 0; j < QUEST_REPUTATION_REWARDS; j++) {
        CGQuestInfo::m_rewardFactionValues[j] = factionValues[j];
    }

    for (uint32_t j = 0; j < QUEST_REPUTATION_REWARDS; j++) {
        CGQuestInfo::m_rewardFactionOverrides[j] = factionOverrides[j];
    }

    CGQuestInfo::ProcessQuestLogRewardFactions();
    CGQuestInfo::m_suggestedGroupNum = suggestedGroupNum;
    CGQuestInfo::m_questFlags = questFlags;

    if (CGQuestInfo::m_state == QUEST_OFFER) {
        FrameScript_SignalEvent(SCRIPT_EVENT_QUEST_DETAIL, nullptr);
    } else {
        FrameScript_SignalEvent(SCRIPT_EVENT_QUEST_COMPLETE, nullptr);
    }
}

// VERIFY: c5b8f724 auto
// OFFSET: 0x0058BB60
void CGQuestInfo::InitRewRepFields(uint32_t index, int32_t faction, int32_t value, int32_t override) {
    if (index < QUEST_REPUTATION_REWARDS) {
        CGQuestInfo::m_rewardFactionIDs[index] = faction;
        CGQuestInfo::m_rewardFactionValues[index] = value;
        CGQuestInfo::m_rewardFactionOverrides[index] = override;
    }
}

// VERIFY: 12701ac3 auto
// OFFSET: 0x0058BB90
void CGQuestInfo::InitRewRepShowMask(uint32_t mask) {
    CGQuestInfo::m_rewardFactionMask = mask;
}

// VERIFY: 9b223ab0 manual
// OFFSET: 0x0058C790
void ProcessQuestRewardFactions(int32_t factionId, int32_t amount, int32_t upperRank, int32_t lowerRank, int32_t source, int32_t noSpillover) {
    FactionRec* faction = g_factionDB.GetRecord(factionId);

    if (!faction) {
        return;
    }

    int32_t current = GetRepListRepValue(factionId);
    int32_t result = current + amount;

    if (amount <= 0) {
        if (lowerRank >= 0) {
            int32_t limit = 100 * CGReputationInfo::m_reactionThresholds[lowerRank];
            int32_t floor = current >= limit ? limit : current;

            if (result <= floor) {
                if (current < limit) {
                    return;
                }

                result = limit;
            }
        }
    } else if (upperRank >= 0) {
        int32_t limit = 100 * CGReputationInfo::m_reactionThresholds[upperRank + 1] - 100;
        int32_t ceiling = current <= limit ? limit : current;

        if (result >= ceiling) {
            if (current > limit) {
                return;
            }

            result = limit;
        }
    }

    if (result == current || static_cast<uint32_t>(CGQuestInfo::m_numRewardFactions) >= MAX_QUEST_REWARD_FACTIONS) {
        return;
    }

    CGQuestInfo::m_rewardFactionAmounts[CGQuestInfo::m_numRewardFactions] = amount;
    CGQuestInfo::m_rewardFactionList[CGQuestInfo::m_numRewardFactions] = factionId;
    CGQuestInfo::m_numRewardFactions++;

    if (noSpillover) {
        return;
    }

    int32_t parent = faction->m_parentFactionID;

    if (parent && parent != source) {
        float spill = amount * faction->m_parentFactionMod[1];

        if (spill != 0.0f) {
            ProcessQuestRewardFactions(parent, static_cast<int32_t>(spill), faction->m_parentFactionCap[1], -1, faction->m_ID, 0);
        }
    }

    TSGrowableArray<const FactionRec*>* children = CGReputationInfo::GetFactionChildren(faction->m_ID);

    if (!children) {
        return;
    }

    for (uint32_t i = children->m_count; i; i--) {
        const FactionRec* child = children->m_data[i - 1];

        if (child->m_ID == source) {
            continue;
        }

        float spill = amount * child->m_parentFactionMod[0];

        if (spill != 0.0f) {
            ProcessQuestRewardFactions(child->m_ID, static_cast<int32_t>(spill), child->m_parentFactionCap[0], -1, faction->m_ID, 0);
        }
    }
}

// VERIFY: e311adfb manual
// OFFSET: 0x0058D050
void CGQuestInfo::ProcessQuestLogRewardFactions() {
    CGQuestInfo::m_numRewardFactions = 0;

    for (uint32_t i = 0; i < MAX_QUEST_REWARD_FACTIONS; i++) {
        CGQuestInfo::m_rewardFactionList[i] = 0;
    }

    for (uint32_t i = 0; i < MAX_QUEST_REWARD_FACTIONS; i++) {
        CGQuestInfo::m_rewardFactionAmounts[i] = 0;
    }

    for (uint32_t i = 0; i < QUEST_REPUTATION_REWARDS; i++) {
        FactionRec* faction = g_factionDB.GetRecord(CGQuestInfo::m_rewardFactionIDs[i]);

        if (!faction) {
            continue;
        }

        int32_t value = CGQuestInfo::m_rewardFactionValues[i];
        QuestFactionRewardRec* reward = g_questFactionRewardDB.GetRecord((value < 0) + 1);
        uint32_t index = abs(value);

        if (!reward || index >= NUM_QUEST_FACTION_REWARD_DIFFICULTIES || !reward->m_difficulty[index]) {
            continue;
        }

        int32_t amount = CGQuestInfo::m_rewardFactionOverrides[i];

        if (!amount) {
            amount = 100 * reward->m_difficulty[index];
        }

        ProcessQuestRewardFactions(faction->m_ID, amount, -1, -1, 0, (CGQuestInfo::m_rewardFactionMask & s_rewardFactionMaskBits[i]) != 0);
    }
}

// VERIFY: a3658565 auto
// OFFSET: 0x0058B8F0
static void QuestItemStatsCallback(int32_t id, const WOWGUID& guid, void* param, bool success) {
    if (!success) {
        return;
    }

    WOWGUID none = { 0 };

    if (g_itemDBCache.GetRecord(id, none, nullptr, nullptr, false)) {
        FrameScript_SignalEvent(SCRIPT_EVENT_QUEST_ITEM_UPDATE, nullptr);
    }
}

// VERIFY: 0e16cb6e auto
// OFFSET: 0x0058B990
void CGQuestInfo::AddQuest(int32_t questId, const char* title, int32_t level, int32_t flags, int32_t turnIn, int32_t repeatable) {
    STORM_ASSERT(m_state == QUEST_GREETING);
    STORM_ASSERT((m_numQuests + m_numInProgress) < (QUESTGIVER_MAX_QUEST_COUNT));

    CGQuestInfo::m_availableQuests[CGQuestInfo::m_numQuests].m_questID = questId;
    CGQuestInfo::m_availableQuests[CGQuestInfo::m_numQuests].m_level = level;
    CGQuestInfo::m_availableQuests[CGQuestInfo::m_numQuests].m_flags = flags;

    if (title) {
        SStrCopy(CGQuestInfo::m_availableQuests[CGQuestInfo::m_numQuests].m_title, title, sizeof(CGQuestInfo::m_availableQuests[0].m_title));
    }

    CGQuestInfo::m_availableQuests[CGQuestInfo::m_numQuests].m_turnIn = turnIn;
    CGQuestInfo::m_availableQuests[CGQuestInfo::m_numQuests].m_repeatable = repeatable;
    CGQuestInfo::m_numQuests++;
}

// VERIFY: 199b28f6 auto
// OFFSET: 0x0058BA00
void CGQuestInfo::AddQuestInProgress(int32_t questId, const char* title, int32_t level, int32_t flags, int32_t repeatable) {
    STORM_ASSERT(m_state == QUEST_GREETING);
    STORM_ASSERT((m_numQuests + m_numInProgress) < (QUESTGIVER_MAX_QUEST_COUNT - 1));

    CGQuestInfo::m_inProgressQuests[CGQuestInfo::m_numInProgress].m_questID = questId;
    CGQuestInfo::m_inProgressQuests[CGQuestInfo::m_numInProgress].m_level = level;
    CGQuestInfo::m_inProgressQuests[CGQuestInfo::m_numInProgress].m_flags = flags;

    if (title) {
        SStrCopy(CGQuestInfo::m_inProgressQuests[CGQuestInfo::m_numInProgress].m_title, title, sizeof(CGQuestInfo::m_inProgressQuests[0].m_title));
    }

    CGQuestInfo::m_inProgressQuests[CGQuestInfo::m_numInProgress].m_turnIn = 0;
    CGQuestInfo::m_inProgressQuests[CGQuestInfo::m_numInProgress].m_repeatable = repeatable;
    CGQuestInfo::m_numInProgress++;
}

// VERIFY: b8734c98 auto
// OFFSET: 0x0058BA70
void CGQuestInfo::EndQuestList() {
    FrameScript_SignalEvent(SCRIPT_EVENT_QUEST_GREETING, nullptr);
}

// VERIFY: 1a14e0c3 manual
// OFFSET: 0x0058BA80
void CGQuestInfo::AddItemRequest(const char* title, const uint32_t* itemIds, const uint32_t* itemCounts, const uint32_t* itemDisplays, int32_t numItems, int32_t requiredMoney, BOOL canComplete, int32_t autoLaunched, int32_t suggestedGroupNum, uint32_t questFlags) {
    STORM_ASSERT(numItems <= 6);

    int32_t i = 0;

    for (; i < numItems; i++) {
        CGQuestInfo::m_questItems[i].m_required.itemID = itemIds[i];
        CGQuestInfo::m_questItems[i].m_required.displayID = itemDisplays[i];
        CGQuestInfo::m_questItems[i].m_required.count = itemCounts[i];
    }

    for (; i < MAX_REQUIRED_ITEMS; i++) {
        CGQuestInfo::m_questItems[i].m_required.itemID = 0;
        CGQuestInfo::m_questItems[i].m_required.displayID = 0;
        CGQuestInfo::m_questItems[i].m_required.count = 1;
    }

    if (title) {
        if (*title) {
            SStrCopy(CGQuestInfo::m_questTitle, title, sizeof(CGQuestInfo::m_questTitle));
        } else {
            SStrCopy(CGQuestInfo::m_questTitle, " ", sizeof(CGQuestInfo::m_questTitle));
        }
    }

    CGQuestInfo::m_requiredMoney = requiredMoney;
    CGQuestInfo::m_canComplete = canComplete;
    CGQuestInfo::m_autoLaunched = autoLaunched;
    CGQuestInfo::m_suggestedGroupNum = suggestedGroupNum;
    CGQuestInfo::m_questFlags = questFlags;
    FrameScript_SignalEvent(SCRIPT_EVENT_QUEST_PROGRESS, nullptr);
}

// VERIFY: 834f12df auto
// OFFSET: 0x0058BBA0
int32_t CGQuestInfo::GetNumQuestChoices() {
    int32_t count = 0;

    for (uint32_t i = 0; i < MAX_REQUIRED_ITEMS; i++) {
        if (!CGQuestInfo::m_questItems[i].m_choice.itemID) {
            break;
        }

        count++;
    }

    return count;
}

// VERIFY: 5df087bb auto
// OFFSET: 0x0058BBC0
int32_t CGQuestInfo::GetQuestItemID(const char* type, uint32_t index) {
    if (index > MAX_REQUIRED_ITEMS) {
        return 0;
    }

    if (!SStrCmpI(type, "reward", STORM_MAX_STR)) {
        return CGQuestInfo::m_questItems[index].m_reward.itemID;
    }

    if (!SStrCmpI(type, "choice", STORM_MAX_STR)) {
        return CGQuestInfo::m_questItems[index].m_choice.itemID;
    }

    if (SStrCmpI(type, "required", STORM_MAX_STR)) {
        return 0;
    }

    return CGQuestInfo::m_questItems[index].m_required.itemID;
}

// VERIFY: ed6659d1 manual
// OFFSET: 0x0058BCB0
bool CGQuestInfo::IsQuestCompleteAt(uint32_t index) {
    if (index >= CGQuestInfo::m_numInProgress) {
        return false;
    }

    uint32_t logIndex = CGQuestLog::GetQuestIndex(CGQuestInfo::m_inProgressQuests[index].m_questID) - 1;
    return CGQuestLog::IsQuestCompleteEx(logIndex, 1) || CGQuestLog::HasNoObjectives(logIndex);
}

// VERIFY: db67485a manual
// OFFSET: 0x0058CBB0
BOOL CGQuestInfo::IsCompletable() {
    if (!CGQuestInfo::m_canComplete) {
        return 0;
    }

    CGPlayer_C* player = static_cast<CGPlayer_C*>(ClntObjMgrObjectPtr(ClntObjMgrGetActivePlayer(), TYPE_PLAYER, __FILE__, __LINE__));

    if (!player) {
        return 0;
    }

    for (uint32_t i = 0; i < MAX_REQUIRED_ITEMS; i++) {
        int32_t itemId = CGQuestInfo::m_questItems[i].m_required.itemID;

        if (!itemId) {
            return 1;
        }

        if (player->m_bag.GetItemTypeCount(itemId, BAG_SEARCH_BANK) < CGQuestInfo::m_questItems[i].m_required.count) {
            return 0;
        }
    }

    return 1;
}

// VERIFY: 11ef127c manual
// OFFSET: 0x0058CC20
void CGQuestInfo::QueryQuest(uint32_t index) {
    if (index > CGQuestInfo::m_numQuests || CGQuestInfo::m_responseSent) {
        return;
    }

    if (!ClntObjMgrObjectPtr(ClntObjMgrGetActivePlayer(), TYPE_PLAYER, __FILE__, __LINE__)) {
        return;
    }

    if (CGQuestInfo::m_availableQuests[index].m_turnIn) {
        CGPlayer_C::CompleteQuest(CGQuestInfo::m_npc, CGQuestInfo::m_availableQuests[index].m_questID);
    } else {
        CGPlayer_C::QueryQuest(CGQuestInfo::m_npc, CGQuestInfo::m_availableQuests[index].m_questID);
    }

    CGQuestInfo::m_responseSent = 1;
}

// VERIFY: bd530fb2 manual
// OFFSET: 0x0058CCB0
void CGQuestInfo::CompleteQuest(uint32_t index) {
    if (index > CGQuestInfo::m_numInProgress || CGQuestInfo::m_responseSent) {
        return;
    }

    if (!ClntObjMgrObjectPtr(ClntObjMgrGetActivePlayer(), TYPE_PLAYER, __FILE__, __LINE__)) {
        return;
    }

    CGTutorial::TriggerTutorial(TUTORIAL::TUTORIAL_QUEST_COMPLETION);
    CGPlayer_C::CompleteQuest(CGQuestInfo::m_npc, CGQuestInfo::m_inProgressQuests[index].m_questID);
    CGQuestInfo::m_responseSent = 1;
}

// VERIFY: 900e22ab manual
// OFFSET: 0x0058CD20
void CGQuestInfo::AcceptQuest() {
    if (CGQuestInfo::m_state != QUEST_OFFER) {
        return;
    }

    if (!ClntObjMgrObjectPtr(ClntObjMgrGetActivePlayer(), TYPE_PLAYER, __FILE__, __LINE__) || CGQuestInfo::m_responseSent) {
        return;
    }

    CGPlayer_C::AcceptQuest(CGQuestInfo::m_npcInform ? CGQuestInfo::m_npcInform : CGQuestInfo::m_npc, CGQuestInfo::m_currentQuest, CGQuestInfo::m_startQuestCheat);
    CGQuestInfo::m_startQuestCheat = 0;
    CGQuestInfo::m_responseSent = 1;

    if (!CGQuestInfo::m_npc) {
        return;
    }

    WOWGUID npc = CGQuestInfo::m_npc;
    CGQuestInfo::m_npc = WOWGUID();
    CGQuestInfo::m_npcInform = WOWGUID();

    if (!CGGossipInfo::s_gossip) {
        CGGameUI::ClearInteractTarget(npc, 0);
    }

    FrameScript_SignalEvent(SCRIPT_EVENT_QUEST_FINISHED, nullptr);
}

// VERIFY: 0ea917e1 manual
// OFFSET: 0x0058CE00
void CGQuestInfo::DeclineQuest() {
    if (CGQuestInfo::m_responseSent) {
        return;
    }

    CGObject_C* object = ClntObjMgrObjectPtr(CGQuestInfo::m_npc, TYPE_OBJECT, __FILE__, __LINE__);

    if (!object) {
        return;
    }

    if ((object->m_obj->m_type & TYPE_UNIT) && (static_cast<CGUnit_C*>(object)->m_unit->unitNpcFlags & UNIT_NPC_FLAGS::UNIT_NPC_FLAG_GOSSIP) && ClntObjMgrGetActivePlayerObj()) {
        CGPlayer_C::TalkToGossip(CGQuestInfo::m_npc);
        CGQuestInfo::m_responseSent = 1;
        return;
    }

    uint32_t type = object->m_obj->m_type;

    if ((type & (TYPE_ITEM | TYPE_PLAYER)) || CGQuestInfo::m_autoLaunched) {
        CGQuestInfo::QuestGiverFinished(0, CGQuestInfo::m_currentQuest, 1);
        return;
    }

    if (type & TYPE_GAMEOBJECT) {
        object->OnRightClick();
    } else {
        CDataStore hello;
        hello.Put(static_cast<uint32_t>(CMSG_QUEST_GIVER_HELLO));
        hello.Put(CGQuestInfo::m_npc.m_guid);
        hello.Finalize();
        ClientServices::Send2(&hello);
    }

    CGQuestInfo::m_responseSent = 1;
}

// VERIFY: 84d8d008 manual
// OFFSET: 0x0058CF40
void CGQuestInfo::GiveQuestItems() {
    if (CGQuestInfo::m_state != QUEST_ACCEPTED || CGQuestInfo::m_responseSent) {
        return;
    }

    if (!ClntObjMgrObjectPtr(ClntObjMgrGetActivePlayer(), TYPE_PLAYER, __FILE__, __LINE__)) {
        return;
    }

    CGTutorial::TriggerTutorial(TUTORIAL::TUTORIAL_QUEST_COMPLETION);
    CGPlayer_C::GiveQuestItems(CGQuestInfo::m_npc, CGQuestInfo::m_currentQuest);
    CGQuestInfo::m_responseSent = 1;
}

// VERIFY: 840a6082 manual
// OFFSET: 0x0058CFA0
int32_t CGQuestInfo::GetReward(int32_t choice) {
    if (CGQuestInfo::m_state != QUEST_REWARD) {
        return 1;
    }

    if (!ClntObjMgrObjectPtr(ClntObjMgrGetActivePlayer(), TYPE_PLAYER, __FILE__, __LINE__) || CGQuestInfo::m_responseSent) {
        return 1;
    }

    int32_t numChoices = CGQuestInfo::GetNumQuestChoices();

    if (numChoices > 0) {
        if (choice >= numChoices || choice < 0) {
            return 0;
        }

        CGQuestInfo::m_lastChosenItem = CGQuestInfo::m_questItems[choice].m_choice.itemID;
    }

    CGTutorial::TriggerTutorial(TUTORIAL::TUTORIAL_QUEST_COMPLETION);
    CGPlayer_C::GetQuestReward(CGQuestInfo::m_npc, CGQuestInfo::m_currentQuest, choice <= 0 ? 0 : choice);
    CGQuestInfo::m_responseSent = 1;
    return 1;
}

// VERIFY: 5dc83631 manual
// OFFSET: 0x0058D190
int32_t CGQuestInfo::QuestItemInfo(const char* type, uint32_t index, char* name, uint32_t nameSize, char* texture, uint32_t textureSize, int32_t* count, int32_t* quality, int32_t* usable) {
    *name = 0;
    *texture = 0;
    *count = 1;
    *quality = 0;
    *usable = 1;

    if (index > MAX_REQUIRED_ITEMS) {
        return 0;
    }

    int32_t itemId;
    int32_t displayId;

    if (!SStrCmpI(type, "reward", STORM_MAX_STR)) {
        itemId = CGQuestInfo::m_questItems[index].m_reward.itemID;
        displayId = CGQuestInfo::m_questItems[index].m_reward.displayID;
        *count = CGQuestInfo::m_questItems[index].m_reward.count;
    } else if (!SStrCmpI(type, "choice", STORM_MAX_STR)) {
        itemId = CGQuestInfo::m_questItems[index].m_choice.itemID;
        displayId = CGQuestInfo::m_questItems[index].m_choice.displayID;
        *count = CGQuestInfo::m_questItems[index].m_choice.count;
    } else if (!SStrCmpI(type, "required", STORM_MAX_STR)) {
        itemId = CGQuestInfo::m_questItems[index].m_required.itemID;
        displayId = CGQuestInfo::m_questItems[index].m_required.displayID;
        *count = CGQuestInfo::m_questItems[index].m_required.count;
    } else {
        return 0;
    }

    ItemStats_C* stats = g_itemDBCache.GetRecord(itemId, CGQuestInfo::m_npc, QuestItemStatsCallback, nullptr, false);

    if (stats) {
        SStrCopy(name, stats->m_name[0], nameSize);
        *quality = stats->m_inventoryType ? stats->m_quality : -1;
    }

    CGItem_C::GetInventoryArtPath(s_questItemTexture, sizeof(s_questItemTexture), displayId);
    SStrCopy(texture, s_questItemTexture, textureSize);

    CGPlayer_C* player = static_cast<CGPlayer_C*>(ClntObjMgrObjectPtr(ClntObjMgrGetActivePlayer(), TYPE_PLAYER, __FILE__, __LINE__));
    int32_t error;

    if (player && stats && !player->CanUseItem(stats, error)) {
        *usable = 0;
    }

    return 1;
}

// VERIFY: 1981b73a auto
// OFFSET: 0x0058B940
void CGQuestInfo::EnterWorld() {
    CGQuestInfo::m_npc = WOWGUID{ 0 };
    CGQuestInfo::m_npcInform = WOWGUID{ 0 };
    CGQuestInfo::m_state = QUEST_GREETING;
    CGQuestInfo::m_currentQuest = 0;
    CGQuestInfo::m_canComplete = 0;
    CGQuestInfo::m_autoLaunched = 0;
    CGQuestInfo::m_requiredMoney = 0;
    CGQuestInfo::m_lastChosenItem = 0;
    CGQuestInfo::m_questFlags = QUEST_TEMPLATE_FLAGS::QUEST_FLAG_NONE;
    CGQuestInfo::ClearState();
    CGQuestInfo::ClearQuestItems();
}

// VERIFY: 8b9ea6e9 auto
// OFFSET: 0x0058BC50
void CGQuestInfo::ConfirmAcceptQuest(int32_t questId, const char* title, const WOWGUID* guid) {
    CGQuestInfo::m_pendingQuest = questId;
    NameCache* nc = g_nameDBCache.GetRecord(guid->m_guid, WOWGUID{ 0 }, nullptr, nullptr, false);

    STORM_ASSERT(nc);

    if (nc) {
        FrameScript_SignalEvent(SCRIPT_EVENT_QUEST_ACCEPT_CONFIRM, "%s%s", nc->m_name, title);
    }
}

// VERIFY: 5ae7745b auto
// OFFSET: 0x0058DD30
void CGQuestInfo::LeaveWorld() {
    CGQuestInfo::QuestGiverFinished(0, CGQuestInfo::m_currentQuest, 1);
}

// VERIFY: a3ee6735 auto
// OFFSET: 0x0058C3A0
static int32_t Script_QuestChooseRewardError(lua_State* L) {
    CGGameUI::DisplayError(ERR_QUEST_MUST_CHOOSE);
    return 0;
}

// VERIFY: b53b4b57 auto
// OFFSET: 0x0058BD10
static int32_t Script_GetTitleText(lua_State* L) {
    lua_pushstring(L, CGQuestInfo::m_questTitle);
    return 1;
}

// VERIFY: 77b20f8a auto
// OFFSET: 0x0058BD30
static int32_t Script_GetGreetingText(lua_State* L) {
    lua_pushstring(L, CGQuestInfo::m_greetingText);
    return 1;
}

// VERIFY: 65b16336 auto
// OFFSET: 0x0058BD50
static int32_t Script_GetQuestText(lua_State* L) {
    lua_pushstring(L, CGQuestInfo::m_questText);
    return 1;
}

// VERIFY: e376d742 auto
// OFFSET: 0x0058BD70
static int32_t Script_GetObjectiveText(lua_State* L) {
    lua_pushstring(L, CGQuestInfo::m_questLogText);
    return 1;
}

// VERIFY: 72726c6f auto
// OFFSET: 0x0058BD90
static int32_t Script_GetProgressText(lua_State* L) {
    lua_pushstring(L, CGQuestInfo::m_progressText);
    return 1;
}

// VERIFY: 092ea285 auto
// OFFSET: 0x0058BDB0
static int32_t Script_GetRewardText(lua_State* L) {
    lua_pushstring(L, CGQuestInfo::m_rewardText);
    return 1;
}

// VERIFY: 0283a0c5 auto
// OFFSET: 0x0058C140
static int32_t Script_GetRewardTalents(lua_State* L) {
    lua_pushinteger(L, CGQuestInfo::m_rewardTalents);
    return 1;
}

// VERIFY: db1d2e60 auto
// OFFSET: 0x0058BDD0
static int32_t Script_GetNumAvailableQuests(lua_State* L) {
    lua_pushnumber(L, CGQuestInfo::GetNumQuests());
    return 1;
}

// VERIFY: 2f7697ab auto
// OFFSET: 0x0058BE00
static int32_t Script_GetNumActiveQuests(lua_State* L) {
    lua_pushnumber(L, CGQuestInfo::GetNumQuestsInProgress());
    return 1;
}

// VERIFY: 945cd00b auto
// OFFSET: 0x0058C0B0
static int32_t Script_GetRewardMoney(lua_State* L) {
    lua_pushnumber(L, CGQuestInfo::m_rewardMoney);
    return 1;
}

// VERIFY: b0875ab9 auto
// OFFSET: 0x0058C0E0
static int32_t Script_GetRewardXP(lua_State* L) {
    lua_pushnumber(L, CGQuestInfo::m_rewardXP);
    return 1;
}

// VERIFY: c101580c auto
// OFFSET: 0x0058C110
static int32_t Script_GetRewardHonor(lua_State* L) {
    lua_pushinteger(L, CGQuestInfo::m_rewardHonor / 10);
    return 1;
}

// VERIFY: 9f65bb76 auto
// OFFSET: 0x0058C160
static int32_t Script_GetQuestMoneyToGet(lua_State* L) {
    lua_pushnumber(L, CGQuestInfo::m_requiredMoney);
    return 1;
}

// VERIFY: d0de3ef0 auto
// OFFSET: 0x0058C3B0
static int32_t Script_GetSuggestedGroupNum(lua_State* L) {
    lua_pushnumber(L, CGQuestInfo::m_suggestedGroupNum);
    return 1;
}

// VERIFY: f7458957 auto
// OFFSET: 0x0058C470
static int32_t Script_GetMaxDailyQuests(lua_State* L) {
    lua_pushnumber(L, MAX_DAILY_QUESTS);
    return 1;
}

// VERIFY: 6dc26a10 auto
// OFFSET: 0x0058C4A0
static int32_t Script_GetRewardArenaPoints(lua_State* L) {
    lua_pushnumber(L, CGQuestInfo::m_rewardArenaPoints);
    return 1;
}

// VERIFY: 4ceaaf96 auto
// OFFSET: 0x0058C430
static int32_t Script_QuestGetAutoAccept(lua_State* L) {
    if (CGQuestInfo::m_questFlags & QUEST_TEMPLATE_FLAGS::QUEST_FLAG_AUTO_ACCEPT) {
        lua_pushnumber(L, 1.0);
    } else {
        lua_pushnil(L);
    }

    return 1;
}

// VERIFY: 87727b0c auto
// OFFSET: 0x0058C4D0
static int32_t Script_QuestIsDaily(lua_State* L) {
    if (CGQuestInfo::m_questFlags & QUEST_TEMPLATE_FLAGS::QUEST_FLAG_DAILY) {
        lua_pushnumber(L, 1.0);
    } else {
        lua_pushnil(L);
    }

    return 1;
}

// VERIFY: dfc603b7 auto
// OFFSET: 0x0058C510
static int32_t Script_QuestIsWeekly(lua_State* L) {
    if (CGQuestInfo::m_questFlags & QUEST_TEMPLATE_FLAGS::QUEST_FLAG_WEEKLY) {
        lua_pushnumber(L, 1.0);
    } else {
        lua_pushnil(L);
    }

    return 1;
}

// VERIFY: 1f1988d2 auto
// OFFSET: 0x0058C3E0
static int32_t Script_QuestFlagsPVP(lua_State* L) {
    if (s_isPvPRealm || !(CGQuestInfo::m_questFlags & QUEST_TEMPLATE_FLAGS::QUEST_FLAG_PVP)) {
        lua_pushnil(L);
        return 1;
    }

    lua_pushnumber(L, 1.0);
    return 1;
}

// VERIFY: fa6d3013 manual
// OFFSET: 0x0058C910
static int32_t Script_ConfirmAcceptQuest(lua_State* L) {
    CDataStore msg;
    msg.Put(static_cast<uint32_t>(CMSG_QUEST_CONFIRM_ACCEPT));
    msg.Put(CGQuestInfo::m_pendingQuest);
    msg.Finalize();
    ClientServices::Send2(&msg);
    return 0;
}

// VERIFY: b325b2e2 auto
// OFFSET: 0x0058C190
static int32_t Script_GetNumQuestRewards(lua_State* L) {
    uint32_t count = 0;

    for (uint32_t i = 0; i < MAX_REQUIRED_ITEMS; i++) {
        if (!CGQuestInfo::m_questItems[i].m_reward.itemID) {
            break;
        }

        count++;
    }

    lua_pushnumber(L, count);
    return 1;
}

// VERIFY: 60a90bc4 auto
// OFFSET: 0x0058C1F0
static int32_t Script_GetNumQuestChoices(lua_State* L) {
    uint32_t count = 0;

    for (uint32_t i = 0; i < MAX_REQUIRED_ITEMS; i++) {
        if (!CGQuestInfo::m_questItems[i].m_choice.itemID) {
            break;
        }

        count++;
    }

    lua_pushnumber(L, count);
    return 1;
}

// VERIFY: fc39ff45 auto
// OFFSET: 0x0058C250
static int32_t Script_GetNumQuestItems(lua_State* L) {
    uint32_t count = 0;

    for (uint32_t i = 0; i < MAX_REQUIRED_ITEMS; i++) {
        if (!CGQuestInfo::m_questItems[i].m_required.displayID) {
            break;
        }

        count++;
    }

    lua_pushnumber(L, count);
    return 1;
}

// VERIFY: a92581b2 manual
// OFFSET: 0x0058BE30
static int32_t Script_GetAvailableTitle(lua_State* L) {
    if (!lua_isnumber(L, 1)) {
        luaL_error(L, "Usage: GetAvailableTitle(index)");
        return 0;
    }

    uint32_t index = static_cast<uint32_t>(lua_tonumber(L, 1)) - 1;

    if (index < CGQuestInfo::GetNumQuests()) {
        lua_pushstring(L, CGQuestInfo::GetAvailableQuest(index).m_title);
    } else {
        lua_pushstring(L, nullptr);
    }

    return 1;
}

// VERIFY: c93c9173 manual
// OFFSET: 0x0058BF70
static int32_t Script_GetAvailableLevel(lua_State* L) {
    if (!lua_isnumber(L, 1)) {
        luaL_error(L, "Usage: GetGetAvailableLevel(index)");
        return 0;
    }

    uint32_t index = static_cast<uint32_t>(lua_tonumber(L, 1)) - 1;
    int32_t level;

    if (index < CGQuestInfo::GetNumQuests()) {
        level = CGQuestInfo::GetAvailableQuest(index).m_level;
    } else {
        level = 0;
    }

    lua_pushnumber(L, level);
    return 1;
}

// VERIFY: 32cdbb3a manual
// OFFSET: 0x0058C010
static int32_t Script_GetActiveLevel(lua_State* L) {
    if (!lua_isnumber(L, 1)) {
        luaL_error(L, "Usage: GetGetActiveLevel(index)");
        return 0;
    }

    uint32_t index = static_cast<uint32_t>(lua_tonumber(L, 1)) - 1;
    int32_t level;

    if (index < CGQuestInfo::GetNumQuestsInProgress()) {
        level = CGQuestInfo::GetQuestInProgress(index).m_level;
    } else {
        level = 0;
    }

    lua_pushnumber(L, level);
    return 1;
}

// VERIFY: 14700cd7 manual
// OFFSET: 0x0058DB30
static int32_t Script_GetDailyQuestsCompleted(lua_State* L) {
    CGPlayer_C* player = static_cast<CGPlayer_C*>(ClntObjMgrObjectPtr(ClntObjMgrGetActivePlayer(), TYPE_PLAYER, __FILE__, __LINE__));
    int32_t count = 0;

    if (player) {
        for (uint32_t i = 0; i < MAX_DAILY_QUESTS; i++) {
            if (player->m_player->m_playerFieldDailyQuests1[i]) {
                count++;
            }
        }
    }

    lua_pushnumber(L, count);
    return 1;
}

// VERIFY: 9d00e6aa manual
// OFFSET: 0x0058BED0
static int32_t Script_GetActiveTitle(lua_State* L) {
    if (!lua_isnumber(L, 1)) {
        luaL_error(L, "Usage: GetActiveTitle(index)");
        return 0;
    }

    uint32_t index = static_cast<uint32_t>(lua_tonumber(L, 1)) - 1;
    lua_pushstring(L, index < CGQuestInfo::GetNumQuestsInProgress() ? CGQuestInfo::GetQuestInProgress(index).m_title : nullptr);
    lua_pushboolean(L, CGQuestInfo::IsQuestCompleteAt(index));
    return 2;
}

// VERIFY: 812d7ec5 auto
// OFFSET: 0x0058C2B0
static int32_t Script_GetQuestItemLink(lua_State* L) {
    if (!lua_isstring(L, 1) || !lua_isnumber(L, 2)) {
        luaL_error(L, "Usage: GetQuestItemLink(\"type\", index)");
        return 0;
    }

    int32_t index = static_cast<int32_t>(lua_tonumber(L, 2));
    int32_t itemId = CGQuestInfo::GetQuestItemID(lua_tostring(L, 1), index - 1);
    ItemStats_C* stats;
    WOWGUID none = { 0 };

    if (itemId && (stats = g_itemDBCache.GetRecord(itemId, none, nullptr, nullptr, false)) != nullptr) {
        lua_pushstring(L, CGTooltip::GetItemHyperlinkString(itemId, stats->m_quality, 0, 0, 0));
    } else {
        lua_pushnil(L);
    }

    return 1;
}

// VERIFY: 7b95c5bb manual
// OFFSET: 0x0058C990
static int32_t Script_GetQuestBackgroundMaterial(lua_State* L) {
    CGObject_C* object = ClntObjMgrObjectPtr(CGQuestInfo::m_npc, TYPE_OBJECT, __FILE__, __LINE__);

    if (object) {
        int32_t material = 0;
        bool found = false;

        if (object->m_obj->m_type & TYPE_ITEM) {
            WOWGUID none = { 0 };
            ItemStats_C* stats = g_itemDBCache.GetRecord(object->m_obj->m_entryID, none, nullptr, nullptr, false);

            if (stats) {
                material = stats->m_pageMaterial;
                found = true;
            }
        } else if (object->m_obj->m_type & TYPE_GAMEOBJECT) {
            material = static_cast<CGGameObject_C*>(object)->GetPageTextMaterial();
            found = true;
        }

        if (found && material > 0) {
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

// VERIFY: c025b640 auto
// OFFSET: 0x0058D350
static int32_t Script_CloseQuest(lua_State* L) {
    CGQuestInfo::QuestGiverFinished(0, CGQuestInfo::m_currentQuest, 1);
    return 0;
}

// VERIFY: 2365dae8 manual
// OFFSET: 0x0058D370
static int32_t Script_IsAvailableQuestTrivial(lua_State* L) {
    if (!lua_isnumber(L, 1)) {
        luaL_error(L, "Usage: IsAvailableQuestTrivial(index)");
        return 0;
    }

    uint32_t index = static_cast<uint32_t>(lua_tonumber(L, 1)) - 1;
    int32_t level = index < CGQuestInfo::GetNumQuests() ? CGQuestInfo::GetAvailableQuest(index).m_level : 0;

    if (CGQuestInfo::IsLowLevel(level)) {
        lua_pushnumber(L, 1.0);
    } else {
        lua_pushnil(L);
    }

    return 1;
}

// VERIFY: b509af8b manual
// OFFSET: 0x0058D420
static int32_t Script_IsActiveQuestTrivial(lua_State* L) {
    if (!lua_isnumber(L, 1)) {
        luaL_error(L, "Usage: IsActiveQuestTrivial(index)");
        return 0;
    }

    uint32_t index = static_cast<uint32_t>(lua_tonumber(L, 1)) - 1;
    int32_t level = index < CGQuestInfo::GetNumQuestsInProgress() ? CGQuestInfo::GetQuestInProgress(index).m_level : 0;

    if (CGQuestInfo::IsLowLevel(level)) {
        lua_pushnumber(L, 1.0);
    } else {
        lua_pushnil(L);
    }

    return 1;
}

// VERIFY: 8e509d27 manual
// OFFSET: 0x0058D4D0
static int32_t Script_SelectAvailableQuest(lua_State* L) {
    if (!lua_isnumber(L, 1)) {
        luaL_error(L, "Usage: SelectAvailableQuest(index)");
        return 0;
    }

    CGQuestInfo::QueryQuest(static_cast<uint32_t>(lua_tonumber(L, 1)) - 1);
    return 0;
}

// VERIFY: 22c936ac manual
// OFFSET: 0x0058D540
static int32_t Script_SelectActiveQuest(lua_State* L) {
    if (!lua_isnumber(L, 1)) {
        luaL_error(L, "Usage: SelectActiveQuest(index)");
        return 0;
    }

    CGQuestInfo::CompleteQuest(static_cast<uint32_t>(lua_tonumber(L, 1)) - 1);
    return 0;
}

// VERIFY: 6e2b3172 auto
// OFFSET: 0x0058D5B0
static int32_t Script_AcceptQuest(lua_State* L) {
    CGQuestInfo::AcceptQuest();
    return 0;
}

// VERIFY: b68f6b2f auto
// OFFSET: 0x0058D5C0
static int32_t Script_DeclineQuest(lua_State* L) {
    CGQuestInfo::DeclineQuest();
    return 0;
}

// VERIFY: 5c779a9f auto
// OFFSET: 0x0058D5D0
static int32_t Script_IsQuestCompletable(lua_State* L) {
    if (CGQuestInfo::IsCompletable()) {
        lua_pushnumber(L, 1.0);
    } else {
        lua_pushnil(L);
    }

    return 1;
}

// VERIFY: 31b3cefe auto
// OFFSET: 0x0058D610
static int32_t Script_CompleteQuest(lua_State* L) {
    CGQuestInfo::GiveQuestItems();
    return 0;
}

// VERIFY: 58f9202d auto
// OFFSET: 0x0058D620
static int32_t Script_GetQuestReward(lua_State* L) {
    int32_t choice = -1;

    if (lua_isnumber(L, 1)) {
        choice = static_cast<int32_t>(lua_tonumber(L, 1)) - 1;
    }

    if (!CGQuestInfo::GetReward(choice)) {
        luaL_error(L, "Invalid reward choice in GetQuestReward([choice])");
        return 0;
    }

    return 0;
}

// VERIFY: eb5a043c auto
// OFFSET: 0x0058D670
static int32_t Script_GetRewardSpell(lua_State* L) {
    int32_t spellId = CGQuestInfo::m_rewardSpell;

    if (spellId) {
        SpellRec spell;

        if (g_spellDB.GetRecord(spellId, &spell)) {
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

            int32_t castId = CGQuestInfo::m_rewardSpellCast;
            bool learns = false;

            if (castId) {
                SpellRec cast;

                if (g_spellDB.GetRecord(castId, &cast)) {
                    for (uint32_t i = 0; i < NUM_SPELL_EFFECTS; i++) {
                        if (cast.m_effect[i] == SPELL_EFFECT_LEARN_SPELL || cast.m_effect[i] == SPELL_EFFECT_LEARN_PET_SPELL) {
                            learns = true;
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
    }

    lua_pushnil(L);
    lua_pushnil(L);
    lua_pushnil(L);
    lua_pushnil(L);
    return 4;
}

// VERIFY: d5ebff83 manual
// OFFSET: 0x0058D810
static int32_t Script_GetRewardTitle(lua_State* L) {
    int32_t titleId = CGQuestInfo::m_rewardTitle;
    CGPlayer_C* player = static_cast<CGPlayer_C*>(ClntObjMgrObjectPtr(ClntObjMgrGetActivePlayer(), TYPE_PLAYER, __FILE__, __LINE__));
    CharTitlesRec* title = g_charTitlesDB.GetRecord(titleId);

    if (!title) {
        lua_pushnil(L);
        return 1;
    }

    int32_t gender = player ? player->m_player->sex : UNITSEX_MALE;
    char format[256];
    format[0] = 0;

    if (gender == UNITSEX_FEMALE) {
        if (strcmp(title->m_name1, "")) {
            strcpy(format, title->m_name1);
        } else {
            strcpy(format, title->m_name);
        }
    } else {
        if (strcmp(title->m_name, "")) {
            strcpy(format, title->m_name);
        } else {
            strcpy(format, title->m_name1);
        }
    }

    char text[256];
    SStrPrintf(text, sizeof(text), format, player ? player->GetUnitName(nullptr, 1) : "");
    lua_pushstring(L, text);
    return 1;
}

// VERIFY: 3968a3dc manual
// OFFSET: 0x0058D980
static int32_t Script_GetQuestItemInfo(lua_State* L) {
    char name[256];
    char texture[260];
    int32_t count;
    int32_t quality;
    int32_t usable;

    if (!lua_isstring(L, 1) || !lua_isnumber(L, 2) || !CGQuestInfo::QuestItemInfo(lua_tostring(L, 1), static_cast<int32_t>(lua_tonumber(L, 2)) - 1, name, sizeof(name), texture, sizeof(texture), &count, &quality, &usable)) {
        luaL_error(L, "Invalid quest item in GetQuestItemInfo(\"type\", index)");
        return 0;
    }

    lua_pushstring(L, name);
    lua_pushstring(L, texture);
    lua_pushnumber(L, count);
    lua_pushnumber(L, quality);

    if (usable) {
        lua_pushnumber(L, 1.0);
    } else {
        lua_pushnil(L);
    }

    return 5;
}

// VERIFY: 8aa11698 auto
// OFFSET: 0x0058DAB0
static int32_t Script_GetQuestSpellLink(lua_State* L) {
    int32_t spellId = CGQuestInfo::m_rewardSpell;
    SpellRec spell;

    if (g_spellDB.GetRecord(spellId, &spell)) {
        lua_pushstring(L, CGTooltip::GetSpellLink(spellId));
    } else {
        lua_pushnil(L);
    }

    return 1;
}

// VERIFY: dfd619a6 auto
// OFFSET: 0x0058DBC0
static int32_t Script_GetAvailableQuestInfo(lua_State* L) {
    if (!lua_isnumber(L, 1)) {
        luaL_error(L, "Usage: GetAvailableQuestInfo(index)");
        return 0;
    }

    uint32_t index = static_cast<uint32_t>(lua_tonumber(L, 1)) - 1;
    int32_t level = index < CGQuestInfo::GetNumQuests() ? CGQuestInfo::GetAvailableQuest(index).m_level : 0;

    if (CGQuestInfo::IsLowLevel(level)) {
        lua_pushnumber(L, 1.0);
    } else {
        lua_pushnil(L);
    }

    index = static_cast<uint32_t>(lua_tonumber(L, 1)) - 1;

    if (index < CGQuestInfo::GetNumQuests() && (CGQuestInfo::GetAvailableQuest(index).m_flags & QUEST_TEMPLATE_FLAGS::QUEST_FLAG_DAILY)) {
        lua_pushnumber(L, 1.0);
    } else {
        lua_pushnil(L);
    }

    index = static_cast<uint32_t>(lua_tonumber(L, 1)) - 1;

    if (index < CGQuestInfo::GetNumQuests() && CGQuestInfo::GetAvailableQuest(index).m_repeatable) {
        lua_pushnumber(L, 1.0);
    } else {
        lua_pushnil(L);
    }

    return 3;
}

// STATIC: 0x00ACEFD8
static FrameScript_Method s_ScriptFunctions[] = {
    { "CloseQuest", &Script_CloseQuest },
    { "GetTitleText", &Script_GetTitleText },
    { "GetGreetingText", &Script_GetGreetingText },
    { "GetQuestText", &Script_GetQuestText },
    { "GetObjectiveText", &Script_GetObjectiveText },
    { "GetProgressText", &Script_GetProgressText },
    { "GetRewardText", &Script_GetRewardText },
    { "GetNumAvailableQuests", &Script_GetNumAvailableQuests },
    { "GetNumActiveQuests", &Script_GetNumActiveQuests },
    { "GetAvailableTitle", &Script_GetAvailableTitle },
    { "GetActiveTitle", &Script_GetActiveTitle },
    { "GetAvailableLevel", &Script_GetAvailableLevel },
    { "GetActiveLevel", &Script_GetActiveLevel },
    { "IsAvailableQuestTrivial", &Script_IsAvailableQuestTrivial },
    { "IsActiveQuestTrivial", &Script_IsActiveQuestTrivial },
    { "SelectAvailableQuest", &Script_SelectAvailableQuest },
    { "SelectActiveQuest", &Script_SelectActiveQuest },
    { "AcceptQuest", &Script_AcceptQuest },
    { "DeclineQuest", &Script_DeclineQuest },
    { "IsQuestCompletable", &Script_IsQuestCompletable },
    { "CompleteQuest", &Script_CompleteQuest },
    { "GetQuestReward", &Script_GetQuestReward },
    { "GetRewardMoney", &Script_GetRewardMoney },
    { "GetRewardXP", &Script_GetRewardXP },
    { "GetRewardHonor", &Script_GetRewardHonor },
    { "GetRewardSpell", &Script_GetRewardSpell },
    { "GetQuestMoneyToGet", &Script_GetQuestMoneyToGet },
    { "GetNumQuestRewards", &Script_GetNumQuestRewards },
    { "GetNumQuestChoices", &Script_GetNumQuestChoices },
    { "GetNumQuestItems", &Script_GetNumQuestItems },
    { "GetQuestItemInfo", &Script_GetQuestItemInfo },
    { "GetQuestItemLink", &Script_GetQuestItemLink },
    { "GetQuestSpellLink", &Script_GetQuestSpellLink },
    { "QuestChooseRewardError", &Script_QuestChooseRewardError },
    { "ConfirmAcceptQuest", &Script_ConfirmAcceptQuest },
    { "GetQuestBackgroundMaterial", &Script_GetQuestBackgroundMaterial },
    { "GetSuggestedGroupNum", &Script_GetSuggestedGroupNum },
    { "QuestFlagsPVP", &Script_QuestFlagsPVP },
    { "QuestGetAutoAccept", &Script_QuestGetAutoAccept },
    { "GetDailyQuestsCompleted", &Script_GetDailyQuestsCompleted },
    { "GetMaxDailyQuests", &Script_GetMaxDailyQuests },
    { "GetRewardTitle", &Script_GetRewardTitle },
    { "GetRewardTalents", &Script_GetRewardTalents },
    { "GetRewardArenaPoints", &Script_GetRewardArenaPoints },
    { "GetAvailableQuestInfo", &Script_GetAvailableQuestInfo },
    { "QuestIsDaily", &Script_QuestIsDaily },
    { "QuestIsWeekly", &Script_QuestIsWeekly },
};

// VERIFY: 9a990fcd auto
// OFFSET: 0x0058C550
void QuestInfoRegisterScriptFunctions() {
    for (uint32_t i = 0; i < sizeof(s_ScriptFunctions) / sizeof(s_ScriptFunctions[0]); i++) {
        FrameScript_RegisterFunction(s_ScriptFunctions[i].name, s_ScriptFunctions[i].method);
    }
}

// VERIFY: a2311e32 auto
// OFFSET: 0x0058C580
void QuestInfoUnregisterScriptFunctions() {
    for (uint32_t i = 0; i < sizeof(s_ScriptFunctions) / sizeof(s_ScriptFunctions[0]); i++) {
        FrameScript_UnregisterFunction(s_ScriptFunctions[i].name);
    }
}
