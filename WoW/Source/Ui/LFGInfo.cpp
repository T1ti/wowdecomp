#include "LFGInfo.h"
#include "WoW/Source/DB/DBClient/DBClient.h"
#include "WoW/Source/DB/Rec/LfgDungeonsRec.h"
#include <cstdlib>
#include <cstring>
#include "Engine/Source/Storm/H/storm.h"
#include "WoW/Source/DB/Rec/LfgDungeonExpansionRec.h"
#include "WoW/Source/DB/Rec/LfgDungeonGroupRec.h"
#include "WoW/Source/DB/Rec/SoundEntriesRec.h"
#include "WoW/Source/WowSvcs/WowSvcsClient/ClientServices.h"
#include "WoW/Source/WowServices/RealmConnection.h"
#include "WoW/Source/Ui/GameUI.h"
#include "WoW/Source/Ui/PartyFrame.h"
#include "WoW/Source/Ui/RaidInfo.h"
#include "WoW/Source/Ui/LootFrame.h"
#include "WoW/Source/Ui/Types.h"
#include "WoW/Source/SoundInterface/SoundInterface2.h"
#include "WoW/Source/Game/GameClient/NameCache.h"
#include "WoW/Source/DB/DBClient/DBCacheInstances.h"
#include "WoW/Source/ObjectMgrClient/ObjectMgrClient.h"
#include "Engine/Source/FrameScript/FrameScript.h"
#include "Engine/Source/Os/TimeManager.h"
#include <ctime>
#include "WoW/Source/Game/ValidateName.h"
#include "Engine/Source/Os/Time.h"
#include "WoW/Source/Ui/LFGHandler.h"
#include "WoW/Source/Object/Types.h"
#include <cstdint>
#include "Engine/Source/FrameScript/FrameScript_Object.h"
#include "Engine/Source/ConsoleBase/ConsoleVar.h"
#include "WoW/Source/Object/ObjectClient/Player_C.h"
#include "WoW/Source/Object/ObjectClient/AuraData.h"
#include "WoW/Source/DB/Rec/ChrClassesRec.h"
#include "Engine/Source/FrameXML/LoadXML.h"
#include "Engine/Source/lua-5.1/src/lua.h"
#include "Engine/Source/lua-5.1/src/lauxlib.h"
#include "WoW/Source/Object/ObjectClient/Item_C.h"
#include "WoW/Source/DB/Rec/MapDifficultyRec.h"
#include "WoW/Source/Object/ItemStats.h"
#include "WoW/Source/Ui/ScriptEvents.h"
#include "WoW/Source/Object/ObjectClient/Unit_C.h"
#include "WoW/Source/WowSvcs/WowSvcsClient/FriendList.h"
#include "WoW/Source/Ui/ChatFrame.h"
#include "WoW/Source/Ui/BattlefieldInfo.h"
#include "WoW/Source/UIUtil/Tooltip.h"
#include "WoW/Source/DB/Rec/AreaTableRec.h"
#include "WoW/Common/Types.h"
#include "Engine/Source/Base/CDataStore.h"
#include "WoW/Source/Net/Types.h"
#include "WoW/Source/DB/Rec/DungeonEncounterRec.h"
#include "WoW/Source/DB/Rec/SpellIconRec.h"
#include "LFGLIST.h"
#include <typeinfo>
#include "LFGListParty.h"
#include "LFGHandler.h"
#include "WoW/Source/Ui/LFGLIST.h"

struct LFGJoinResultError {
    enum RESULT : uint32_t {
        ROLE_CHECK_FAILED_WITH_REASON = 1,
        GROUP_FULL = 2,
        NO_LFG_OBJECT = 4,
        NO_SLOTS_PLAYER = 5,
        NO_SLOTS_PARTY = 6,
        MISMATCHED_SLOTS = 7,
        PARTY_PLAYERS_FROM_DIFFERENT_REALMS = 8,
        MEMBERS_NOT_PRESENT = 9,
        GET_INFO_TIMEOUT = 10,
        INVALID_SLOT = 11,
        DESERTER_PLAYER = 12,
        DESERTER_PARTY = 13,
        RANDOM_COOLDOWN_PLAYER = 14,
        RANDOM_COOLDOWN_PARTY = 15,
        TOO_MANY_MEMBERS = 16,
        CANT_USE_DUNGEONS = 17,
        ROLE_CHECK_FAILED = 18,
    };

    /* 0000 */ RESULT m_result;
    /* 0004 */ UIErrors m_error;
};

// STATIC: 0x00BEAA14
int32_t CGLookingForGroup::m_searchJoinedID;

// STATIC: 0x00BEAA18
uint32_t CGLookingForGroup::m_lastProposalID;

// STATIC: 0x00BEAA24
uint32_t CGLookingForGroup::m_randomDungeonBestChoice;

// STATIC: 0x00BEAA70
TSFixedArray<uint32_t> CGLookingForGroup::m_randomDungeons;

// STATIC: 0x00BEAA7C
TSFixedArray<CGLookingForGroup::LFGEntryInfo> CGLookingForGroup::m_lfdEntries;

// STATIC: 0x00BEAA88
TSFixedArray<CGLookingForGroup::LFGEntryInfo> CGLookingForGroup::m_lfrEntries;

// STATIC: 0x00BEA820
CGLookingForGroup::LFGEntryInfo CGLookingForGroup::m_sortColumns[CGLookingForGroup::SORT_COLUMN::NUM_SORT_COLUMNS];

// STATIC: 0x00BEA858
LFGBootProposal CGLookingForGroup::m_bootProposal;

// STATIC: 0x00BEA980
LFGProposal CGLookingForGroup::m_proposal;

// STATIC: 0x00BEAA10
uint8_t CGLookingForGroup::m_unkBEAA10;

// STATIC: 0x00BEAA98
LFGLIST CGLookingForGroup::m_prevSearchResults;

// STATIC: 0x00ACD660
uint8_t CGLookingForGroup::m_listPlayersFirst;

// STATIC: 0x00BEAB20
LFGLIST CGLookingForGroup::m_searchResults;

// STATIC: 0x00ACD880
LFGInfo CGLookingForGroup::m_localInfo;

// STATIC: 0x00ACD9A0
LFGInfo CGLookingForGroup::m_playerInfo;

// STATIC: 0x00ACDAC0
LFGInfo CGLookingForGroup::m_partyInfo;

// STATIC: 0x00ACDBE0
LFGLockInfo CGLookingForGroup::m_playerLockInfo;

// STATIC: 0x00ACDC08
LFGPartyLockInfo CGLookingForGroup::m_partyLockInfo;

// STATIC: 0x00ACDC18
LFGRewardInfo CGLookingForGroup::m_reward;

// STATIC: 0x00BEAA28
LFGQueueStatus CGLookingForGroup::m_queueStatus;

// STATIC: 0x00BEAA4C
int32_t CGLookingForGroup::m_roleCheckState;

// STATIC: 0x00BEAA50
TSGrowableArray<uint32_t> CGLookingForGroup::m_roleCheckSlots;

// STATIC: 0x00BEAA60
TSGrowableArray<LFGRoleCheckMember> CGLookingForGroup::m_roleCheckMembers;

// VERIFY: 0e4c2bfa manual
// OFFSET: 0x00557260
bool CGLookingForGroup::HasRaidDungeon(LFGInfo* info) {
    if (!info->m_joined) {
        return false;
    }

    for (LFGDungeonEntry* entry = info->m_dungeons.Head(); entry; entry = info->m_dungeons.Next(entry)) {
        LfgDungeonsRec* rec = g_lfgDungeonsDB.GetRecord(entry->m_slot & CGLookingForGroup::SLOT_PACKING::SLOT_DUNGEON_ID_MASK);

        if (rec && rec->m_typeID == CGLookingForGroup::DUNGEON_TYPE::LFG_TYPE_RAID) {
            return true;
        }
    }

    return false;
}

// VERIFY: 9c153620 manual
// OFFSET: 0x005536A0
static int QSortLFGDungeons(const void* a, const void* b) {
    const CGLookingForGroup::LFGEntryInfo* info1 = static_cast<const CGLookingForGroup::LFGEntryInfo*>(a);
    const CGLookingForGroup::LFGEntryInfo* info2 = static_cast<const CGLookingForGroup::LFGEntryInfo*>(b);
    STORM_ASSERT(info1 && info2);

    int32_t leftID = info1->m_id;
    int32_t rightID = info2->m_id;
    bool leftIsGroup = leftID < 0;
    bool rightIsGroup = rightID < 0;
    int32_t leftGroupID = leftIsGroup ? -leftID : info1->m_order;
    int32_t rightGroupID = rightIsGroup ? -rightID : info2->m_order;

    if (leftGroupID != rightGroupID) {
        int32_t leftOrder = -1;
        int32_t rightOrder = -1;

        if (leftGroupID) {
            LfgDungeonGroupRec* group = g_lfgDungeonGroupDB.GetRecord(leftGroupID);
            leftOrder = group ? group->m_orderIndex : 0;
        }

        if (rightGroupID) {
            LfgDungeonGroupRec* group = g_lfgDungeonGroupDB.GetRecord(rightGroupID);
            rightOrder = group ? group->m_orderIndex : 0;
        }

        if (leftOrder != rightOrder) {
            return leftOrder - rightOrder;
        }
    }

    if (leftIsGroup != rightIsGroup) {
        return 2 * !leftIsGroup - 1;
    }

    LfgDungeonsRec* rec1 = g_lfgDungeonsDB.GetRecord(leftID);
    LfgDungeonsRec* rec2 = g_lfgDungeonsDB.GetRecord(rightID);
    STORM_ASSERT(rec1);
    STORM_ASSERT(rec2);

    if (rec1->m_orderIndex != rec2->m_orderIndex) {
        return rec1->m_orderIndex - rec2->m_orderIndex;
    }

    LfgDungeonExpansionRec* leftExpansion = GetLfgDungeonExpansionRec(rec1->m_id, ClientServices::Connection()->m_accountExpansion);
    LfgDungeonExpansionRec* rightExpansion = GetLfgDungeonExpansionRec(rec2->m_id, ClientServices::Connection()->m_accountExpansion);
    int32_t leftLevel = leftExpansion ? leftExpansion->m_hardLevelMin + leftExpansion->m_hardLevelMax : rec1->m_minLevel + rec1->m_maxLevel;
    int32_t rightLevel = rightExpansion ? rightExpansion->m_hardLevelMin + rightExpansion->m_hardLevelMax : rec2->m_minLevel + rec2->m_maxLevel;

    if (leftLevel / 2 != rightLevel / 2) {
        return leftLevel / 2 - rightLevel / 2;
    }

    return SStrCmpUTF8I(rec1->m_name, rec2->m_name, STORM_MAX_STR);
}

// VERIFY: 2c369f9d manual
// OFFSET: 0x005574C0
LFGRewardItem* CGLookingForGroup::GetDungeonRewardItem(uint32_t slot, int32_t index) {
    if (!CGLookingForGroup::m_playerLockInfo.m_valid) {
        return nullptr;
    }

    for (LFGDungeonEntry* dungeon = CGLookingForGroup::m_playerLockInfo.m_dungeons.Head(); dungeon; dungeon = CGLookingForGroup::m_playerLockInfo.m_dungeons.Next(dungeon)) {
        if (dungeon->m_slot != slot) {
            continue;
        }

        for (LFGRewardItem* item = dungeon->m_rewards.Head(); item; item = dungeon->m_rewards.Next(item)) {
            if (!index--) {
                return item;
            }
        }

        return nullptr;
    }

    return nullptr;
}

// VERIFY: ab53bd79 manual
// OFFSET: 0x00558350
void CGLookingForGroup::UpdateLFDEntries() {
    uint32_t count = 0;

    for (int32_t i = 0; i < g_lfgDungeonsDB.GetNumRecords(); i++) {
        LfgDungeonsRec* rec = g_lfgDungeonsDB.GetRecordByIndex(i);

        if (rec && (rec->m_flags & LFG_DUNGEON_FLAG_LFD_LISTED) && rec->m_typeID != CGLookingForGroup::DUNGEON_TYPE::LFG_TYPE_RANDOM_DUNGEON && !(rec->m_flags & LFG_DUNGEON_FLAG_HOLIDAY)) {
            count++;
        }
    }

    for (int32_t i = 0; i < g_lfgDungeonGroupDB.GetNumRecords(); i++) {
        LfgDungeonGroupRec* rec = g_lfgDungeonGroupDB.GetRecordByIndex(i);

        if (rec && rec->m_typeID) {
            count++;
        }
    }

    CGLookingForGroup::m_lfdEntries.SetCount(count);

    uint32_t currNum = 0;

    for (int32_t i = 0; i < g_lfgDungeonsDB.GetNumRecords(); i++) {
        LfgDungeonsRec* rec = g_lfgDungeonsDB.GetRecordByIndex(i);

        if (rec && (rec->m_flags & LFG_DUNGEON_FLAG_LFD_LISTED) && rec->m_typeID != CGLookingForGroup::DUNGEON_TYPE::LFG_TYPE_RANDOM_DUNGEON && !(rec->m_flags & LFG_DUNGEON_FLAG_HOLIDAY)) {
            CGLookingForGroup::m_lfdEntries.m_data[currNum].m_id = rec->m_id;
            CGLookingForGroup::m_lfdEntries.m_data[currNum].m_order = rec->m_groupID;
            currNum++;
        }
    }

    for (int32_t i = 0; i < g_lfgDungeonGroupDB.GetNumRecords(); i++) {
        LfgDungeonGroupRec* rec = g_lfgDungeonGroupDB.GetRecordByIndex(i);

        if (rec && rec->m_typeID) {
            CGLookingForGroup::m_lfdEntries.m_data[currNum].m_id = -rec->m_id;
            CGLookingForGroup::m_lfdEntries.m_data[currNum].m_order = rec->m_parentGroupID;
            currNum++;
        }
    }

    STORM_ASSERT(currNum == count);

    qsort(CGLookingForGroup::m_lfdEntries.m_data, count, sizeof(CGLookingForGroup::LFGEntryInfo), QSortLFGDungeons);
}

// VERIFY: 76abef22 manual
// OFFSET: 0x00558520
void CGLookingForGroup::UpdateLFREntries() {
    uint32_t count = 0;

    for (int32_t i = 0; i < g_lfgDungeonsDB.GetNumRecords(); i++) {
        LfgDungeonsRec* rec = g_lfgDungeonsDB.GetRecordByIndex(i);

        if (rec && rec->m_typeID == CGLookingForGroup::DUNGEON_TYPE::LFG_TYPE_RAID) {
            count++;
        }
    }

    for (int32_t i = 0; i < g_lfgDungeonGroupDB.GetNumRecords(); i++) {
        if (g_lfgDungeonGroupDB.GetRecordByIndex(i)) {
            count++;
        }
    }

    CGLookingForGroup::m_lfrEntries.SetCount(count);

    uint32_t currNum = 0;

    for (int32_t i = 0; i < g_lfgDungeonsDB.GetNumRecords(); i++) {
        LfgDungeonsRec* rec = g_lfgDungeonsDB.GetRecordByIndex(i);

        if (rec && rec->m_typeID == CGLookingForGroup::DUNGEON_TYPE::LFG_TYPE_RAID) {
            CGLookingForGroup::m_lfrEntries.m_data[currNum].m_id = rec->m_id;
            CGLookingForGroup::m_lfrEntries.m_data[currNum].m_order = rec->m_groupID;
            currNum++;
        }
    }

    for (int32_t i = 0; i < g_lfgDungeonGroupDB.GetNumRecords(); i++) {
        LfgDungeonGroupRec* rec = g_lfgDungeonGroupDB.GetRecordByIndex(i);

        if (rec) {
            CGLookingForGroup::m_lfrEntries.m_data[currNum].m_id = -rec->m_id;
            CGLookingForGroup::m_lfrEntries.m_data[currNum].m_order = rec->m_parentGroupID;
            currNum++;
        }
    }

    STORM_ASSERT(currNum == count);

    qsort(CGLookingForGroup::m_lfrEntries.m_data, count, sizeof(CGLookingForGroup::LFGEntryInfo), QSortLFGDungeons);
}

// VERIFY: a1411244 manual
// OFFSET: 0x00558A70
void LFGRewardInfo::Reset() {
    this->m_randomSlot = 0;
    this->m_actualSlot = 0;
    this->m_first = 0;
    this->m_strangers = 0;
    this->m_baseMoney = 0;
    this->m_baseXP = 0;
    this->m_variableMoney = 0;
    this->m_variableXP = 0;

    for (LFGRewardItem* item = this->m_items.Head(); !this->m_items.IsEnd(item); ) {
        LFGRewardItem* next = item->RawNext();
        delete item;
        item = next;
    }
}

// VERIFY: 4c628326 manual
// OFFSET: 0x00558D70
LFGDungeonEntry::~LFGDungeonEntry() {
    for (LFGRewardItem* item = this->m_rewards.Head(); !this->m_rewards.IsEnd(item); ) {
        LFGRewardItem* next = item->RawNext();
        delete item;
        item = next;
    }
}

// VERIFY: 82f6daec manual
// OFFSET: 0x00558E60
void LFGInfo::Reset() {
    this->m_joined = 0;
    this->m_lfgJoined = 0;
    this->m_queued = 0;
    this->m_dirty = 0;
    this->m_noPartial = 0;
    this->m_achievements = 0;
    this->m_roles[0] = 0;
    this->m_roles[1] = 0;
    this->m_roles[2] = 0;

    for (LFGDungeonEntry* dungeon = this->m_dungeons.Head(); !this->m_dungeons.IsEnd(dungeon); ) {
        LFGDungeonEntry* next = dungeon->RawNext();
        delete dungeon;
        dungeon = next;
    }

    this->m_comment[0] = '\0';
    this->m_numDungeons = 0;
}

// VERIFY: f46f62a0 auto
// OFFSET: 0x00559310
void CGLookingForGroup::JoiningParty() {
    CGLookingForGroup::m_playerInfo.Reset();
    CGLookingForGroup::m_partyInfo.Reset();
    CGLookingForGroup::RequestLFGStatus();
    FrameScript_SignalEvent(SCRIPT_EVENT_LFG_UPDATE, "%b", 1);
}

// VERIFY: ced25f9e manual
// OFFSET: 0x00559340
void CGLookingForGroup::ClearDungeonList() {
    for (LFGDungeonEntry* dungeon = CGLookingForGroup::m_localInfo.m_dungeons.Head(); !CGLookingForGroup::m_localInfo.m_dungeons.IsEnd(dungeon); ) {
        LFGDungeonEntry* next = dungeon->RawNext();
        delete dungeon;
        dungeon = next;
    }

    CGLookingForGroup::m_localInfo.m_numDungeons = 0;
    CGLookingForGroup::m_localInfo.m_dirty = 1;
}

// VERIFY: ff1fe1c8 manual
// OFFSET: 0x00559800
void LFGLockInfo::ClearDungeons() {
    for (LFGDungeonEntry* dungeon = this->m_dungeons.Head(); !this->m_dungeons.IsEnd(dungeon); ) {
        LFGDungeonEntry* next = dungeon->RawNext();
        delete dungeon;
        dungeon = next;
    }
}

// INLINED
LFGLockInfo::LFGLockInfo() {
    this->m_valid = 0;
    this->m_guid.m_guid = 0;
    this->ClearDungeons();
}

// VERIFY: 9ea636a6 manual
// OFFSET: 0x0055AD80
LFGLockInfo::~LFGLockInfo() {
    this->m_valid = 0;
    this->m_guid.m_guid = 0;
    this->ClearDungeons();
}

// VERIFY: 05875565 manual
// OFFSET: 0x0055AE20
void LFGPartyLockInfo::Clear() {
    this->m_valid = 0;

    for (LFGLockInfo* member = this->m_members.Head(); !this->m_members.IsEnd(member); ) {
        LFGLockInfo* next = member->RawNext();
        delete member;
        member = next;
    }
}

// VERIFY: 71940fb5 manual
// OFFSET: 0x0055D440
void CGLookingForGroup::InitializeGame() {
    CGLookingForGroup::m_prevSearchResults.Clear();
    CGLookingForGroup::m_searchResults.Clear();
    CGLookingForGroup::m_localInfo.Reset();
    CGLookingForGroup::m_playerInfo.Reset();
    CGLookingForGroup::m_partyInfo.Reset();
    CGLookingForGroup::m_playerLockInfo.m_valid = 0;
    CGLookingForGroup::m_playerLockInfo.m_guid.m_guid = 0;
    CGLookingForGroup::m_playerLockInfo.ClearDungeons();
    CGLookingForGroup::m_partyLockInfo.Clear();
    CGLookingForGroup::m_queueStatus.m_lfgID = 0;
    CGLookingForGroup::m_queueStatus.m_averageWait = 0;
    CGLookingForGroup::m_queueStatus.m_tankWait = 0;
    CGLookingForGroup::m_queueStatus.m_healerWait = 0;
    CGLookingForGroup::m_queueStatus.m_damageWait = 0;
    CGLookingForGroup::m_queueStatus.m_myWait = 0;
    CGLookingForGroup::m_queueStatus.m_tanksNeeded = 0;
    CGLookingForGroup::m_queueStatus.m_healersNeeded = 0;
    CGLookingForGroup::m_queueStatus.m_damageNeeded = 0;
    CGLookingForGroup::m_queueStatus.m_statusTime = 0;
    CGLookingForGroup::m_queueStatus.m_queuedTime = 0;
    CGLookingForGroup::m_reward.Reset();
    CGLookingForGroup::m_unkBEAA10 = 0;
    CGLookingForGroup::m_searchJoinedID = 0;
    CGLookingForGroup::m_randomDungeonBestChoice = 0;
    CGLookingForGroup::m_randomDungeons.Clear();
    CGLookingForGroup::UpdateLFDEntries();
    CGLookingForGroup::UpdateLFREntries();
    CGLookingForGroup::m_proposal.m_dungeonId = 0;
    CGLookingForGroup::m_proposal.m_state = 0;
    CGLookingForGroup::m_proposal.m_proposalId = 0;
    CGLookingForGroup::m_proposal.m_completedMask = 0;
    CGLookingForGroup::m_proposal.m_silent = 0;
    memset(CGLookingForGroup::m_proposal.m_members, 0, sizeof(CGLookingForGroup::m_proposal.m_members));
    CGLookingForGroup::m_roleCheckState = CGLookingForGroup::ROLE_CHECK_NONE;
    CGLookingForGroup::m_roleCheckSlots.m_count = 0;
    CGLookingForGroup::m_roleCheckMembers.m_count = 0;

    for (uint32_t i = 0; i < CGLookingForGroup::SORT_COLUMN::NUM_SORT_COLUMNS; i++) {
        CGLookingForGroup::m_sortColumns[i].m_id = i;
        CGLookingForGroup::m_sortColumns[i].m_order = 0;
    }

    CGLookingForGroup::m_listPlayersFirst = 1;

    ClientServices::SetMessageHandler(SMSG_LFG_LFR_LIST, Packet_SMSG_LFG_SEARCH_RESULTS, nullptr);
    ClientServices::SetMessageHandler(SMSG_LFG_UPDATE_PLAYER, LFGPacketHandler, nullptr);
    ClientServices::SetMessageHandler(SMSG_LFG_UPDATE_PARTY, LFGPacketHandler, nullptr);
    ClientServices::SetMessageHandler(SMSG_LFG_UPDATE_SEARCH, LFGPacketHandler, nullptr);
    ClientServices::SetMessageHandler(SMSG_LFG_QUEUE_STATUS, LFGPacketHandler, nullptr);
    ClientServices::SetMessageHandler(SMSG_LFG_DISABLED, LFGPacketHandler, nullptr);
    ClientServices::SetMessageHandler(SMSG_LFG_PROPOSAL_UPDATE, LFGPacketHandler, nullptr);
    ClientServices::SetMessageHandler(SMSG_LFG_ROLE_CHECK_UPDATE, LFGPacketHandler, nullptr);
    ClientServices::SetMessageHandler(SMSG_LFG_ROLE_CHOSEN, LFGPacketHandler, nullptr);
    ClientServices::SetMessageHandler(SMSG_LFG_JOIN_RESULT, LFGPacketHandler, nullptr);
    ClientServices::SetMessageHandler(SMSG_LFG_BOOT_PROPOSAL_UPDATE, LFGPacketHandler, nullptr);
    ClientServices::SetMessageHandler(SMSG_LFG_PLAYER_INFO, LFGPacketHandler, nullptr);
    ClientServices::SetMessageHandler(SMSG_LFG_PARTY_INFO, LFGPacketHandler, nullptr);
    ClientServices::SetMessageHandler(SMSG_LFG_PLAYER_REWARD, LFGPacketHandler, nullptr);
    ClientServices::SetMessageHandler(SMSG_LFG_TELEPORT_DENIED, LFGPacketHandler, nullptr);
    ClientServices::SetMessageHandler(SMSG_LFG_OFFER_CONTINUE, LFGPacketHandler, nullptr);
    ClientServices::SetMessageHandler(SMSG_OPEN_LFG_DUNGEON_FINDER, Packet_SMSG_LFG_OPEN_FROM_GOSSIP, nullptr);
}

// VERIFY: 40f0cb62 manual
// OFFSET: 0x006349F0
LfgDungeonExpansionRec* GetLfgDungeonExpansionRec(int32_t dungeonID, int32_t expansionLevel) {
    for (int32_t i = 0; i < g_lfgDungeonExpansionDB.GetNumRecords(); i++) {
        if (g_lfgDungeonExpansionDB.GetRecordByIndex(i)->m_lfgID != dungeonID) {
            continue;
        }

        for (int32_t j = i; j < g_lfgDungeonExpansionDB.GetNumRecords(); j++) {
            LfgDungeonExpansionRec* rec = g_lfgDungeonExpansionDB.GetRecordByIndex(j);

            if (rec->m_lfgID != dungeonID) {
                return nullptr;
            }

            if (rec->m_expansionLevel == expansionLevel) {
                return rec;
            }
        }
    }

    return nullptr;
}

// VERIFY: 9f6b8622 auto
// OFFSET: 0x00552850
void LFGProposal::Clear() {
    this->m_dungeonId = 0;
    this->m_state = 0;
    this->m_proposalId = 0;
    this->m_completedMask = 0;
    this->m_silent = 0;
    memset(this->m_members, 0, sizeof(this->m_members));
}

// VERIFY: 8daf3271 manual
// OFFSET: 0x00552870
void LFGQueueStatus::Clear() {
    this->m_lfgID = 0;
    this->m_averageWait = 0;
    this->m_tankWait = 0;
    this->m_healerWait = 0;
    this->m_damageWait = 0;
    this->m_myWait = 0;
    this->m_tanksNeeded = 0;
    this->m_healersNeeded = 0;
    this->m_damageNeeded = 0;
    this->m_statusTime = 0;
    this->m_queuedTime = 0;
}

// VERIFY: 9624669a auto
// OFFSET: 0x00552900
void CGLookingForGroup::ShowProposal(BOOL silent) {
    FrameScript_SignalEvent(SCRIPT_EVENT_LFG_PROPOSAL_UPDATE, nullptr);

    if (CGLookingForGroup::m_lastProposalID != CGLookingForGroup::m_proposal.m_proposalId) {
        CGLookingForGroup::m_lastProposalID = CGLookingForGroup::m_proposal.m_proposalId;

        if (!silent) {
            FrameScript_SignalEvent(SCRIPT_EVENT_LFG_PROPOSAL_SHOW, nullptr);
        }
    }
}

// VERIFY: b8ab3e63 auto
// OFFSET: 0x005570C0
LFGDungeonEntry* LFGInfo::FindDungeon(uint32_t slot) const {
    for (LFGDungeonEntry* dungeon = const_cast<LFGInfo*>(this)->m_dungeons.Head(); !this->m_dungeons.IsEnd(dungeon); dungeon = dungeon->RawNext()) {
        if (dungeon->m_slot == slot) {
            return dungeon;
        }
    }

    return nullptr;
}

// VERIFY: dd19911d manual
// OFFSET: 0x005570F0
bool LFGInfo::Equals(const LFGInfo& other) const {
    if ((this->m_joined != 0) != (other.m_joined != 0) || (this->m_lfgJoined != 0) != (other.m_lfgJoined != 0) || (this->m_queued != 0) != (other.m_queued != 0) || (this->m_noPartial != 0) != (other.m_noPartial != 0) || (this->m_achievements != 0) != (other.m_achievements != 0) || this->m_numDungeons != other.m_numDungeons) {
        return false;
    }

    if (memcmp(this->m_roles, other.m_roles, sizeof(this->m_roles)) || SStrCmp(this->m_comment, other.m_comment, STORM_MAX_STR)) {
        return false;
    }

    LFGInfo* self = const_cast<LFGInfo*>(this);

    for (LFGDungeonEntry* dungeon = self->m_dungeons.Head(); !self->m_dungeons.IsEnd(dungeon); dungeon = self->m_dungeons.Next(dungeon)) {
        if (!other.FindDungeon(dungeon->m_slot)) {
            return false;
        }
    }

    return true;
}

// INLINED
LFGDungeonEntry::LFGDungeonEntry() {
    this->m_slot = 0;
    this->m_rewardDone = 0;
    this->m_locked = 0;
    this->m_lockReason = 0;
    this->m_baseMoney = 0;
    this->m_baseXP = 0;
    this->m_variableMoney = 0;
    this->m_variableXP = 0;
}

// VERIFY: 0df5071f manual
// OFFSET: 0x00559840
LFGDungeonEntry* LFGLockInfo::AddDungeon(uint32_t slot) {
    for (LFGDungeonEntry* dungeon = this->m_dungeons.Head(); !this->m_dungeons.IsEnd(dungeon); dungeon = dungeon->RawNext()) {
        if (dungeon->m_slot == slot) {
            return dungeon;
        }
    }

    LFGDungeonEntry* dungeon = new (__FILE__, __LINE__) LFGDungeonEntry();
    dungeon->m_slot = slot;
    this->m_dungeons.LinkToTail(dungeon);
    return dungeon;
}

// VERIFY: e83e8eb7 auto
// OFFSET: 0x005598D0
LFGInfo::LFGInfo() {
    this->Reset();
}

// VERIFY: 1a192e21 manual
// OFFSET: 0x00559900
LFGInfo::~LFGInfo() {
    this->Reset();
}

// VERIFY: 3eab0733 manual
// OFFSET: 0x00559950
LFGDungeonEntry* LFGInfo::AddDungeon(uint32_t slot) {
    for (LFGDungeonEntry* dungeon = this->m_dungeons.Head(); !this->m_dungeons.IsEnd(dungeon); dungeon = dungeon->RawNext()) {
        if (dungeon->m_slot == slot) {
            return dungeon;
        }
    }

    LFGDungeonEntry* dungeon = new (__FILE__, __LINE__) LFGDungeonEntry();
    dungeon->m_slot = slot;
    this->m_dungeons.LinkToTail(dungeon);
    this->m_numDungeons++;
    return dungeon;
}

// VERIFY: bb433006 manual
// OFFSET: 0x005599F0
void LFGInfo::CopyFrom(const LFGInfo& other) {
    this->m_joined = other.m_joined;
    this->m_lfgJoined = other.m_lfgJoined;
    this->m_queued = other.m_queued;
    this->m_noPartial = other.m_noPartial;
    this->m_achievements = other.m_achievements;
    memcpy(this->m_roles, other.m_roles, sizeof(this->m_roles));
    SStrCopy(this->m_comment, other.m_comment, sizeof(this->m_comment));

    for (LFGDungeonEntry* dungeon = this->m_dungeons.Head(); !this->m_dungeons.IsEnd(dungeon); ) {
        LFGDungeonEntry* next = dungeon->RawNext();

        if (!other.FindDungeon(dungeon->m_slot)) {
            delete dungeon;
            this->m_numDungeons--;
        }

        dungeon = next;
    }

    LFGInfo& source = const_cast<LFGInfo&>(other);

    for (LFGDungeonEntry* dungeon = source.m_dungeons.Head(); !source.m_dungeons.IsEnd(dungeon); dungeon = dungeon->RawNext()) {
        if (!this->FindDungeon(dungeon->m_slot)) {
            this->AddDungeon(dungeon->m_slot);
        }
    }
}

// VERIFY: 704dfe19 auto
// OFFSET: 0x00558C30
static void ClearSearchResults() {
    CGLookingForGroup::m_searchResults.Clear();
    FrameScript_SignalEvent(SCRIPT_EVENT_UPDATE_LFG_LIST, nullptr);
}

// STATIC: 0x00ACDDA8
static const LFGJoinResultError s_joinResultErrors[17] = {
    { LFGJoinResultError::RESULT::ROLE_CHECK_FAILED_WITH_REASON, ERR_LFG_ROLE_CHECK_FAILED },
    { LFGJoinResultError::RESULT::GROUP_FULL, ERR_LFG_GROUP_FULL },
    { LFGJoinResultError::RESULT::NO_LFG_OBJECT, ERR_LFG_NO_LFG_OBJECT },
    { LFGJoinResultError::RESULT::NO_SLOTS_PLAYER, ERR_LFG_NO_SLOTS_PLAYER },
    { LFGJoinResultError::RESULT::NO_SLOTS_PARTY, ERR_LFG_NO_SLOTS_PARTY },
    { LFGJoinResultError::RESULT::MISMATCHED_SLOTS, ERR_LFG_MISMATCHED_SLOTS },
    { LFGJoinResultError::RESULT::PARTY_PLAYERS_FROM_DIFFERENT_REALMS, ERR_LFG_PARTY_PLAYERS_FROM_DIFFERENT_REALMS },
    { LFGJoinResultError::RESULT::MEMBERS_NOT_PRESENT, ERR_LFG_MEMBERS_NOT_PRESENT },
    { LFGJoinResultError::RESULT::GET_INFO_TIMEOUT, ERR_LFG_GET_INFO_TIMEOUT },
    { LFGJoinResultError::RESULT::INVALID_SLOT, ERR_LFG_INVALID_SLOT },
    { LFGJoinResultError::RESULT::DESERTER_PLAYER, ERR_LFG_DESERTER_PLAYER },
    { LFGJoinResultError::RESULT::DESERTER_PARTY, ERR_LFG_DESERTER_PARTY },
    { LFGJoinResultError::RESULT::RANDOM_COOLDOWN_PLAYER, ERR_LFG_RANDOM_COOLDOWN_PLAYER },
    { LFGJoinResultError::RESULT::RANDOM_COOLDOWN_PARTY, ERR_LFG_RANDOM_COOLDOWN_PARTY },
    { LFGJoinResultError::RESULT::TOO_MANY_MEMBERS, ERR_LFG_TOO_MANY_MEMBERS },
    { LFGJoinResultError::RESULT::CANT_USE_DUNGEONS, ERR_LFG_CANT_USE_DUNGEONS },
    { LFGJoinResultError::RESULT::ROLE_CHECK_FAILED, ERR_LFG_ROLE_CHECK_FAILED },
};

// VERIFY: 5418061a manual
// OFFSET: 0x0055B080
void CGLookingForGroup::ParsePartyInfo(CDataStore* msg) {
    uint8_t count;
    msg->Get(count);

    for (uint32_t i = 0; i < count; i++) {
        WOWGUID guid;
        msg->Get(guid.m_guid);
        LFGLockInfo* member = CGLookingForGroup::m_partyLockInfo.AddMember(guid);
        member->ClearDungeons();
        member->m_valid = 1;
        CGLookingForGroup::ParseBlackList(msg, member);
    }
}

// VERIFY: b597272d manual
// OFFSET: 0x0055BDC0
int32_t LFGPacketHandler(void* param, NETMESSAGE msgId, uint32_t time, CDataStore* msg) {
    switch (msgId) {
        case SMSG_LFG_TELEPORT_DENIED: {
            uint32_t reason;
            msg->Get(reason);
            DebugLog("LFGMessage: LFG_TELEPORT_DENIED - Reason: %u", reason);

            switch (reason) {
                case LFG_TELEPORT_DENIED_NONE:
                case LFG_TELEPORT_DENIED_UNKNOWN_5:
                case LFG_TELEPORT_DENIED_UNKNOWN_7:
                    break;

                case LFG_TELEPORT_DENIED_PLAYER_DEAD:
                    CGGameUI::DisplayError(ERR_PLAYER_DEAD);
                    break;

                case LFG_TELEPORT_DENIED_FALLING:
                    CGGameUI::DisplayError(ERR_NOT_WHILE_FALLING);
                    break;

                case LFG_TELEPORT_DENIED_FATIGUE:
                    CGGameUI::DisplayError(ERR_NOT_WHILE_FATIGUED);
                    break;

                case LFG_TELEPORT_DENIED_INVALID_LOCATION:
                    CGGameUI::DisplayError(ERR_INVALID_TELEPORT_LOCATION);
                    CGGameUI::DisplayError(ERR_CLIENT_LOCKED_OUT);
                    break;

                default:
                    CGGameUI::DisplayError(ERR_CLIENT_LOCKED_OUT);
                    break;
            }

            break;
        }

        case SMSG_LFG_PLAYER_REWARD: {
            LFGRewardInfo& reward = CGLookingForGroup::m_reward;
            reward.Reset();
            msg->Get(reward.m_randomSlot);
            msg->Get(reward.m_actualSlot);
            msg->GetInt8(reward.m_first);
            msg->Get(reinterpret_cast<uint32_t&>(reward.m_strangers));
            msg->Get(reinterpret_cast<uint32_t&>(reward.m_baseMoney));
            msg->Get(reinterpret_cast<uint32_t&>(reward.m_baseXP));
            msg->Get(reinterpret_cast<uint32_t&>(reward.m_variableMoney));
            msg->Get(reinterpret_cast<uint32_t&>(reward.m_variableXP));
            DebugLog("LFGMessage: LFG_PLAYER_REWARD - Random Slot: %u, Actual Slot: %u, First: %d, Strangers: %u, Base Money: %d, Base XP: %d, Var Money: %d, Var XP: %d", reward.m_randomSlot, reward.m_actualSlot, reward.m_first, reward.m_strangers, reward.m_baseMoney, reward.m_baseXP, reward.m_variableMoney, reward.m_variableXP);
            uint8_t itemCount = 0;
            msg->Get(itemCount);

            for (uint32_t i = 0; i < itemCount; i++) {
                LFGRewardItem* item = new (__FILE__, __LINE__) LFGRewardItem;
                reward.m_items.LinkToTail(item);
                msg->Get(reinterpret_cast<uint32_t&>(item->m_itemID));
                msg->Get(reinterpret_cast<uint32_t&>(item->m_displayID));
                msg->Get(item->m_quantity);
                DebugLog("LFG_PLAYER_REWARD: Receiving Item %u, Display %u, Quantity: %u", item->m_itemID, item->m_displayID, item->m_quantity);
            }

            int32_t variableMoney = reward.m_variableMoney * reward.m_strangers;
            int32_t variableXP = reward.m_variableXP * reward.m_strangers;

            if (reward.m_baseXP > 0) {
                CGGameUI::DisplayError(ERR_QUEST_REWARD_EXP_I, reward.m_baseXP);
            }

            if (variableXP > 0) {
                CGGameUI::DisplayError(ERR_QUEST_REWARD_EXP_I, variableXP);
            }

            char money[1024];

            if (reward.m_baseMoney > 0) {
                GetCurrencyText(reward.m_baseMoney, money, sizeof(money), ", ");
                CGGameUI::DisplayError(ERR_QUEST_REWARD_MONEY_S, money);
            }

            if (variableMoney > 0) {
                GetCurrencyText(variableMoney, money, sizeof(money), ", ");
                CGGameUI::DisplayError(ERR_QUEST_REWARD_MONEY_S, money);
            }

            FrameScript_SignalEvent(SCRIPT_EVENT_LFG_COMPLETION_REWARD, nullptr);
            break;
        }

        case SMSG_LFG_OFFER_CONTINUE: {
            uint32_t slot;
            msg->Get(slot);
            DebugLog("LFGMessage: LFG_OFFER_CONTINUE - Slot: %u", slot);
            LfgDungeonsRec* dungeon = g_lfgDungeonsDB.GetRecord(slot & CGLookingForGroup::SLOT_PACKING::SLOT_DUNGEON_ID_MASK);

            if (dungeon) {
                FrameScript_SignalEvent(SCRIPT_EVENT_LFG_OFFER_CONTINUE, "%s%d%d", dungeon->m_name, dungeon->m_id, dungeon->m_typeID);
            }

            break;
        }

        case SMSG_LFG_ROLE_CHOSEN: {
            uint64_t guid;
            msg->Get(guid);
            uint32_t accepted;
            msg->GetInt8(accepted);
            uint32_t roles;
            msg->Get(roles);
            DebugLog("LFGMessage: ROLE_CHOSEN - GUID: %016I64X, Accepted: %d, Roles Desired: %x", guid, accepted, roles);
            NameCache* name = g_nameDBCache.GetRecord(guid, WOWGUID(), nullptr, nullptr, false);

            if (!name) {
                break;
            }

            if (accepted) {
                FrameScript_SignalEvent(SCRIPT_EVENT_LFG_ROLE_CHECK_ROLE_CHOSEN, "%s%b%b%b", name->m_name, (roles & ROLE_FLAGS::TANK) != 0, (roles & ROLE_FLAGS::HEALER) != 0, (roles & ROLE_FLAGS::DAMAGER) != 0);
            } else {
                CGGameUI::DisplayError(ERR_LFG_PLAYER_DECLINED_ROLE_CHECK, name->m_name);
            }

            break;
        }

        case SMSG_LFG_PROPOSAL_UPDATE: {
            LFGProposal& proposal = CGLookingForGroup::m_proposal;
            msg->Get(proposal.m_dungeonId);
            msg->Get(proposal.m_state);
            msg->Get(proposal.m_proposalId);
            msg->Get(proposal.m_completedMask);
            msg->GetInt8(proposal.m_silent);
            uint8_t memberCount;
            msg->Get(memberCount);
            uint8_t declinedSelf = 0;
            uint8_t declinedParty = 0;

            for (uint32_t i = 0; i < memberCount; i++) {
                if (i >= LFGProposal::MAX_MEMBERS) {
                    break;
                }

                LFGProposalMember& member = proposal.m_members[i];
                msg->GetData(&member.m_roles, sizeof(member.m_roles));
                msg->GetInt8(member.m_isLocal);
                msg->GetInt8(member.m_inDungeon);
                msg->GetInt8(member.m_inSameGroup);
                msg->GetInt8(member.m_answered);
                msg->GetInt8(member.m_isAccepted);

                if (member.m_answered && !member.m_isAccepted) {
                    if (member.m_isLocal) {
                        declinedSelf = 1;
                    } else if (member.m_inSameGroup) {
                        declinedParty = 1;
                    }
                }
            }

            DebugLog("LFGMessage: LFG_PROPOSAL_UPDATE - Slot: %u, State: %d, ID: %u, Last ID: %u, Completed Mask: %X, silent %d, I Declined: %d, Party Declined: %d", proposal.m_dungeonId, proposal.m_state, proposal.m_proposalId, CGLookingForGroup::m_lastProposalID, proposal.m_completedMask, proposal.m_silent, declinedSelf, declinedParty);
            CGLookingForGroup::ShowProposal(proposal.m_silent);

            if (declinedParty) {
                SI2::PlayUISound(SOUND_ENTRY_ID_LFG_DENIED);
                CGGameUI::DisplayError(ERR_LFG_PROPOSAL_DECLINED_PARTY);
                proposal.Clear();
                FrameScript_SignalEvent(SCRIPT_EVENT_LFG_PROPOSAL_FAILED, nullptr);
            } else if (declinedSelf) {
                SI2::PlayUISound(SOUND_ENTRY_ID_LFG_DENIED);
                CGGameUI::DisplayError(ERR_LFG_PROPOSAL_DECLINED_SELF);
                proposal.Clear();
                FrameScript_SignalEvent(SCRIPT_EVENT_LFG_PROPOSAL_FAILED, nullptr);
            }

            break;
        }

        case SMSG_LFG_ROLE_CHECK_UPDATE: {
            msg->Get(reinterpret_cast<uint32_t&>(CGLookingForGroup::m_roleCheckState));
            uint32_t beginning;
            msg->GetInt8(beginning);
            uint8_t slotCount;
            msg->Get(slotCount);
            CGLookingForGroup::m_roleCheckSlots.SetCount(slotCount);

            for (int32_t i = 0; i < slotCount; i++) {
                msg->Get(CGLookingForGroup::m_roleCheckSlots.m_data[i]);
            }

            uint8_t memberCount;
            msg->Get(memberCount);
            CGLookingForGroup::m_roleCheckMembers.SetCount(memberCount);
            uint32_t localIndex = 0;

            for (uint32_t i = 0; i < memberCount; i++) {
                LFGRoleCheckMember& member = CGLookingForGroup::m_roleCheckMembers.m_data[i];
                msg->Get(member.m_guid.m_guid);
                uint8_t confirmed = 0;
                msg->Get(confirmed);
                member.m_confirmed = confirmed;
                msg->GetData(&member.m_roles, sizeof(member.m_roles));
                msg->Get(member.m_level);

                if (ClntObjMgrGetActivePlayer() == member.m_guid) {
                    localIndex = i;
                }
            }

            DebugLog("LFGMessage: LFG_ROLE_CHECK_UPDATE - Status: %u, Is Beginning: %d, Count: %d", CGLookingForGroup::m_roleCheckState, beginning, memberCount);

            if (beginning) {
                CGGameUI::DisplayError(ERR_LFG_ROLE_CHECK_INITIATED);
                SI2::PlayUISound(SOUND_ENTRY_ID_LFG_DUNGEON_READY);

                for (int32_t i = 0; i < memberCount; i++) {
                    LFGRoleCheckMember& member = CGLookingForGroup::m_roleCheckMembers.m_data[i];

                    if (!member.m_confirmed) {
                        continue;
                    }

                    NameCache* name = g_nameDBCache.GetRecord(member.m_guid.m_guid, WOWGUID(), nullptr, nullptr, false);

                    if (name) {
                        FrameScript_SignalEvent(SCRIPT_EVENT_LFG_ROLE_CHECK_ROLE_CHOSEN, "%s%b%b%b", name->m_name, (member.m_roles & ROLE_FLAGS::TANK) != 0, (member.m_roles & ROLE_FLAGS::HEALER) != 0, (member.m_roles & ROLE_FLAGS::DAMAGER) != 0);
                    }
                }
            }

            FrameScript_SignalEvent(SCRIPT_EVENT_LFG_ROLE_CHECK_UPDATE, nullptr);

            if (!CGLookingForGroup::m_roleCheckMembers.m_data[localIndex].m_confirmed && CGLookingForGroup::m_roleCheckState == CGLookingForGroup::ROLE_CHECK_IN_PROGRESS) {
                FrameScript_SignalEvent(SCRIPT_EVENT_LFG_ROLE_CHECK_SHOW, nullptr);
            } else if (CGLookingForGroup::m_roleCheckState == CGLookingForGroup::ROLE_CHECK_ABORTED) {
                SI2::PlayUISound(SOUND_ENTRY_ID_LFG_DENIED);
                CGGameUI::DisplayError(ERR_LFG_ROLE_CHECK_ABORTED);
                FrameScript_SignalEvent(SCRIPT_EVENT_LFG_ROLE_CHECK_HIDE, nullptr);
            } else {
                if (CGLookingForGroup::m_roleCheckState == CGLookingForGroup::ROLE_CHECK_UNKNOWN_6) {
                    SI2::PlayUISound(SOUND_ENTRY_ID_LFG_DENIED);
                }

                FrameScript_SignalEvent(SCRIPT_EVENT_LFG_ROLE_CHECK_HIDE, nullptr);
            }

            break;
        }

        case SMSG_LFG_JOIN_RESULT: {
            uint32_t result;
            msg->Get(result);
            uint32_t reason;
            msg->Get(reason);
            DebugLog("LFGMessage: LFG_JOIN_RESULT - Result: %u, Reason: %u", result, reason);

            if (result == LFGJoinResultError::RESULT::NO_SLOTS_PARTY) {
                CGLookingForGroup::m_partyLockInfo.Clear();
                CGLookingForGroup::ParsePartyInfo(msg);
                CGLookingForGroup::m_partyLockInfo.m_valid = 1;
            }

            if (result == LFGJoinResultError::RESULT::ROLE_CHECK_FAILED_WITH_REASON) {
                if (reason == 3) {
                    CGGameUI::DisplayError(ERR_LFG_ROLE_CHECK_FAILED_TIMEOUT);
                    break;
                }

                if (reason == 4) {
                    CGGameUI::DisplayError(ERR_LFG_ROLE_CHECK_FAILED_NOT_VIABLE);
                    break;
                }
            }

            for (uint32_t i = 0; i < 17; i++) {
                if (s_joinResultErrors[i].m_result == result) {
                    CGGameUI::DisplayError(s_joinResultErrors[i].m_error);
                    break;
                }
            }

            break;
        }

        case SMSG_LFG_QUEUE_STATUS: {
            LFGQueueStatus& status = CGLookingForGroup::m_queueStatus;
            msg->Get(reinterpret_cast<uint32_t&>(status.m_lfgID));
            msg->Get(reinterpret_cast<uint32_t&>(status.m_averageWait));
            msg->Get(reinterpret_cast<uint32_t&>(status.m_tankWait));
            msg->Get(reinterpret_cast<uint32_t&>(status.m_healerWait));
            msg->Get(reinterpret_cast<uint32_t&>(status.m_damageWait));
            msg->Get(reinterpret_cast<uint32_t&>(status.m_myWait));
            msg->Get(status.m_tanksNeeded);
            msg->Get(status.m_healersNeeded);
            msg->Get(status.m_damageNeeded);
            uint32_t queuedTime;
            msg->Get(queuedTime);
            status.m_queuedTime = OsGetAsyncTimeMs() - 1000 * queuedTime;

            if (!status.m_tanksNeeded && !status.m_healersNeeded && !status.m_damageNeeded) {
                status.m_damageNeeded = 1;
            }

            DebugLog("LFGMessage: LFG_QUEUE_STATUS - LFGID: %d, Wait: %d, Wait Tanks: %d, Wait Healer: %d, Wait DPS: %d, Tanks Needed: %d, Healers Needed: %d, DPS Needed: %d", status.m_lfgID, status.m_averageWait, status.m_tankWait, status.m_healerWait, status.m_damageWait, status.m_tanksNeeded, status.m_healersNeeded, status.m_damageNeeded);
            status.m_statusTime = static_cast<uint32_t>(::time(nullptr));
            FrameScript_SignalEvent(SCRIPT_EVENT_LFG_QUEUE_STATUS_UPDATE, nullptr);
            break;
        }

        case SMSG_LFG_UPDATE_PLAYER: {
            LFGInfo info;
            uint8_t queued = 0;
            uint8_t updateType;
            msg->Get(updateType);
            uint8_t joined;
            msg->Get(joined);
            info.m_joined = joined != 0;
            info.m_lfgJoined = joined != 0;

            if (joined) {
                msg->Get(queued);
                uint8_t flag4;
                msg->Get(flag4);
                uint8_t flag5;
                msg->Get(flag5);
                uint8_t dungeonCount = 0;
                msg->Get(dungeonCount);
                info.m_queued = queued != 0;
                info.m_noPartial = flag4 != 0;
                info.m_achievements = flag5 != 0;

                for (uint32_t i = 0; i < dungeonCount; i++) {
                    uint32_t slot;
                    msg->Get(slot);
                    info.AddDungeon(slot);
                }

                msg->GetString(info.m_comment, sizeof(info.m_comment));
            }

            DebugLog("LFGMessage: LFG_UPDATE_PLAYER - Joined: %d, Queued: %d, Slot Count: %u, Proposal is valid: %d, In Party: %d", joined, queued, info.m_numDungeons, CGLookingForGroup::m_proposal.m_dungeonId, CGRaidInfo::m_numMembers);

            if (CGLookingForGroup::m_proposal.m_dungeonId && (!joined || queued) && !CGPartyInfo::InParty() && !CGRaidInfo::m_numMembers) {
                CGLookingForGroup::m_proposal.Clear();

                if (joined) {
                    CGGameUI::DisplayError(ERR_LFG_PROPOSAL_FAILED);
                }

                if (updateType == 10) {
                    FrameScript_SignalEvent(SCRIPT_EVENT_LFG_PROPOSAL_SUCCEEDED, nullptr);
                } else {
                    FrameScript_SignalEvent(SCRIPT_EVENT_LFG_PROPOSAL_FAILED, nullptr);
                }
            }

            LFGInfo& current = CGLookingForGroup::m_playerInfo;

            if (info.Equals(current)) {
                break;
            }

            bool left = false;

            if (info.m_lfgJoined) {
                if (!current.m_lfgJoined) {
                    SI2::PlayUISound(SOUND_ENTRY_ID_PVP_ENTER_QUEUE);
                    CGGameUI::DisplayError(CGLookingForGroup::HasRaidDungeon(&info) ? ERR_LFG_JOINED_LIST : ERR_LFG_JOINED_QUEUE);
                } else if (!info.m_queued && current.m_queued) {
                    left = true;
                }
            } else if (current.m_lfgJoined || (!info.m_queued && current.m_queued)) {
                left = true;
            }

            if (left && (updateType == 7 || updateType == 15)) {
                SI2::PlayUISound(SOUND_ENTRY_ID_LFG_DENIED);
                CGGameUI::DisplayError(CGLookingForGroup::HasRaidDungeon(&current) ? ERR_LFG_LEFT_LIST : ERR_LFG_LEFT_QUEUE);
            }

            current.CopyFrom(info);

            if (!CGPartyInfo::InParty() && !CGRaidInfo::m_numMembers) {
                if (!info.m_queued) {
                    CGLookingForGroup::m_queueStatus.Clear();
                }

                FrameScript_SignalEvent(SCRIPT_EVENT_LFG_UPDATE, "%b", 0);
            }

            break;
        }

        case SMSG_LFG_UPDATE_PARTY: {
            LFGInfo info;
            uint8_t lfgJoined = 0;
            uint8_t queued = 0;
            uint8_t updateType;
            msg->Get(updateType);
            uint8_t joined;
            msg->Get(joined);
            info.m_joined = joined != 0;
            uint32_t dungeonCount = 0;

            if (joined) {
                msg->Get(lfgJoined);
                msg->Get(queued);
                uint8_t flag4;
                msg->Get(flag4);
                uint8_t flag5;
                msg->Get(flag5);
                info.m_lfgJoined = lfgJoined != 0;
                info.m_queued = queued != 0;
                info.m_noPartial = flag4 != 0;
                info.m_achievements = flag5 != 0;

                for (uint32_t i = 0; i < 3; i++) {
                    msg->Get(info.m_roles[i]);
                }

                uint8_t count = 0;
                msg->Get(count);
                dungeonCount = count;

                for (uint32_t i = 0; i < dungeonCount; i++) {
                    uint32_t slot;
                    msg->Get(slot);
                    info.AddDungeon(slot);
                }

                msg->GetString(info.m_comment, sizeof(info.m_comment));
            }

            DebugLog("LFGMessage: LFG_UPDATE_PARTY - Joined: %d, LfgJoined: %d, Queued: %d, Slot Count: %u, Proposal is valid: %d, In Party: %d", joined, lfgJoined, queued, info.m_numDungeons, CGLookingForGroup::m_proposal.m_dungeonId, CGPartyInfo::InParty());

            if (CGLookingForGroup::m_proposal.m_dungeonId && (!joined || queued) && (CGPartyInfo::InParty() || CGRaidInfo::m_numMembers)) {
                LFGProposal& proposal = CGLookingForGroup::m_proposal;
                proposal.Clear();

                if (joined) {
                    CGGameUI::DisplayError(ERR_LFG_PROPOSAL_FAILED);
                }

                if (updateType == 10 || updateType == 1 || updateType == 16) {
                    FrameScript_SignalEvent(SCRIPT_EVENT_LFG_PROPOSAL_SUCCEEDED, nullptr);
                } else {
                    FrameScript_SignalEvent(SCRIPT_EVENT_LFG_PROPOSAL_FAILED, nullptr);
                }
            }

            LFGInfo& current = CGLookingForGroup::m_partyInfo;

            if (info.Equals(current)) {
                break;
            }

            bool left = false;

            if (info.m_lfgJoined) {
                if (!current.m_lfgJoined && dungeonCount) {
                    SI2::PlayUISound(SOUND_ENTRY_ID_PVP_ENTER_QUEUE);
                    CGGameUI::DisplayError(CGLookingForGroup::HasRaidDungeon(&info) ? ERR_LFG_JOINED_LIST : ERR_LFG_JOINED_QUEUE);
                } else if (!info.m_queued && current.m_queued) {
                    left = true;
                }
            } else if (current.m_lfgJoined || (!info.m_queued && current.m_queued)) {
                left = true;
            }

            if (left && (updateType == 7 || updateType == 15)) {
                SI2::PlayUISound(SOUND_ENTRY_ID_LFG_DENIED);
                CGGameUI::DisplayError(CGLookingForGroup::HasRaidDungeon(&current) ? ERR_LFG_LEFT_LIST : ERR_LFG_LEFT_QUEUE);
            }

            current.CopyFrom(info);

            if (CGPartyInfo::InParty() || CGRaidInfo::m_numMembers) {
                if (!info.m_queued) {
                    CGLookingForGroup::m_queueStatus.Clear();
                }

                FrameScript_SignalEvent(SCRIPT_EVENT_LFG_UPDATE, "%b", 0);
            }

            break;
        }

        case SMSG_LFG_UPDATE_SEARCH: {
            uint8_t joined = 0;
            msg->Get(joined);
            DebugLog("LFGMessage: LFG_UPDATE_SEARCH");

            if (joined || !CGLookingForGroup::m_searchJoinedID) {
                break;
            }

            CGLookingForGroup::m_prevSearchResults.Clear();
            CGLookingForGroup::m_searchJoinedID = 0;
            ClearSearchResults();
            break;
        }

        case SMSG_LFG_BOOT_PROPOSAL_UPDATE: {
            LFGBootProposal& boot = CGLookingForGroup::m_bootProposal;
            msg->GetInt8(boot.m_inProgress);
            msg->GetInt8(boot.m_didVote);
            msg->GetInt8(boot.m_myVote);
            msg->Get(boot.m_target.m_guid);
            msg->Get(boot.m_totalVotes);
            msg->Get(boot.m_bootVotes);
            msg->Get(boot.m_timeLeft);
            msg->Get(boot.m_votesNeeded);
            msg->GetString(boot.m_reason, sizeof(boot.m_reason));
            DebugLog("LFGMessage: LFG_BOOT_PLAYER - In Progress: %d, I Voted: %d, My Vote: %d, Target: %016I64X, Total Votes: %u, Boot Votes: %u, Time Left: %d, Votes Needed: %u, Comment: %s", boot.m_inProgress, boot.m_didVote, boot.m_myVote, boot.m_target.m_guid, boot.m_totalVotes, boot.m_bootVotes, boot.m_timeLeft, boot.m_votesNeeded, boot.m_reason);

            if (!boot.m_inProgress) {
                NameCache* name = g_nameDBCache.GetRecord(boot.m_target.m_guid, WOWGUID(), nullptr, nullptr, false);

                if (name) {
                    CGGameUI::DisplayError(boot.m_bootVotes < boot.m_votesNeeded ? ERR_PARTY_LFG_BOOT_VOTE_FAILED : ERR_PARTY_LFG_BOOT_VOTE_SUCCEEDED, name->m_name);
                }
            }

            FrameScript_SignalEvent(SCRIPT_EVENT_LFG_BOOT_PROPOSAL_UPDATE, nullptr);
            break;
        }

        case SMSG_LFG_PLAYER_INFO: {
            LFGLockInfo& lockInfo = CGLookingForGroup::m_playerLockInfo;
            lockInfo.m_valid = 0;
            lockInfo.m_guid = WOWGUID();
            lockInfo.ClearDungeons();
            uint8_t dungeonCount;
            msg->Get(dungeonCount);
            DebugLog("LFGMessage: MSG_LFG_PLAYER_INFO");

            for (uint32_t i = 0; i < dungeonCount; i++) {
                uint32_t slot;
                msg->Get(slot);
                LFGDungeonEntry* dungeon = lockInfo.AddDungeon(slot);
                uint8_t rewardDone = 0;
                msg->Get(rewardDone);
                dungeon->m_rewardDone = rewardDone != 0;
                msg->Get(reinterpret_cast<uint32_t&>(dungeon->m_baseMoney));
                msg->Get(reinterpret_cast<uint32_t&>(dungeon->m_baseXP));
                msg->Get(reinterpret_cast<uint32_t&>(dungeon->m_variableMoney));
                msg->Get(reinterpret_cast<uint32_t&>(dungeon->m_variableXP));
                uint8_t itemCount;
                msg->Get(itemCount);

                for (uint32_t j = 0; j < itemCount; j++) {
                    LFGRewardItem* item = new (__FILE__, __LINE__) LFGRewardItem;
                    dungeon->m_rewards.LinkToTail(item);
                    msg->Get(reinterpret_cast<uint32_t&>(item->m_itemID));
                    msg->Get(reinterpret_cast<uint32_t&>(item->m_displayID));
                    msg->Get(item->m_quantity);
                }
            }

            CGLookingForGroup::ParseBlackList(msg, &lockInfo);
            lockInfo.m_valid = 1;
            CGLookingForGroup::UpdateRandomDungeons();
            FrameScript_SignalEvent(SCRIPT_EVENT_LFG_LOCK_INFO_RECEIVED, nullptr);
            FrameScript_SignalEvent(SCRIPT_EVENT_LFG_UPDATE_RANDOM_INFO, nullptr);
            break;
        }

        case SMSG_LFG_PARTY_INFO:
            DebugLog("LFGMessage: LFG_PARTY_INFO");
            CGLookingForGroup::m_partyLockInfo.Clear();
            CGLookingForGroup::ParsePartyInfo(msg);
            CGLookingForGroup::m_partyLockInfo.m_valid = 1;
            CGLookingForGroup::UpdateRandomDungeons();
            FrameScript_SignalEvent(SCRIPT_EVENT_LFG_LOCK_INFO_RECEIVED, nullptr);
            FrameScript_SignalEvent(SCRIPT_EVENT_LFG_UPDATE_RANDOM_INFO, nullptr);
            break;

        case SMSG_LFG_DISABLED:
            CGLookingForGroup::m_localInfo.Reset();
            CGLookingForGroup::m_playerInfo.Reset();
            CGLookingForGroup::m_partyInfo.Reset();
            CGLookingForGroup::m_playerLockInfo.m_valid = 0;
            CGLookingForGroup::m_playerLockInfo.m_guid = WOWGUID();
            CGLookingForGroup::m_playerLockInfo.ClearDungeons();
            CGLookingForGroup::m_partyLockInfo.Clear();
            CGLookingForGroup::m_queueStatus.Clear();
            CGLookingForGroup::m_reward.Reset();
            DebugLog("LFGMessage: LFG_DISABLED");
            FrameScript_SignalEvent(SCRIPT_EVENT_LFG_UPDATE, "%b", 0);
            CGGameUI::DisplayError(ERR_SYSTEM_DISABLED);
            break;
    }

    return 1;
}

// VERIFY: d69dd684 manual
// OFFSET: 0x0055AE60
LFGLockInfo* LFGPartyLockInfo::FindMember(WOWGUID guid) {
    for (LFGLockInfo* member = this->m_members.Head(); member; member = this->m_members.Next(member)) {
        if (member->m_guid == guid) {
            return member;
        }
    }

    return nullptr;
}

// VERIFY: d37b8c89 manual
// OFFSET: 0x0055AEA0
LFGLockInfo* LFGPartyLockInfo::AddMember(WOWGUID guid) {
    LFGLockInfo* member = this->FindMember(guid);

    if (member) {
        return member;
    }

    member = new (__FILE__, __LINE__) LFGLockInfo();
    member->m_guid = guid;
    this->m_members.LinkToTail(member);
    return member;
}

// VERIFY: 55669ffa auto
// OFFSET: 0x0055AF20
void CGLookingForGroup::ShutdownGame() {
    CGLookingForGroup::m_prevSearchResults.Clear();
    CGLookingForGroup::m_searchResults.Clear();
    CGLookingForGroup::m_localInfo.Reset();
    CGLookingForGroup::m_playerInfo.Reset();
    CGLookingForGroup::m_partyInfo.Reset();
    CGLookingForGroup::m_playerLockInfo.m_valid = 0;
    CGLookingForGroup::m_playerLockInfo.m_guid = WOWGUID();
    CGLookingForGroup::m_playerLockInfo.ClearDungeons();
    CGLookingForGroup::m_partyLockInfo.Clear();
    CGLookingForGroup::m_queueStatus.Clear();
    CGLookingForGroup::m_reward.Reset();
    ClientServices::ClearMessageHandler(SMSG_LFG_LFR_LIST);
    ClientServices::ClearMessageHandler(SMSG_LFG_UPDATE_PLAYER);
    ClientServices::ClearMessageHandler(SMSG_LFG_UPDATE_PARTY);
    ClientServices::ClearMessageHandler(SMSG_LFG_UPDATE_SEARCH);
    ClientServices::ClearMessageHandler(SMSG_LFG_QUEUE_STATUS);
    ClientServices::ClearMessageHandler(SMSG_LFG_DISABLED);
    ClientServices::ClearMessageHandler(SMSG_LFG_PROPOSAL_UPDATE);
    ClientServices::ClearMessageHandler(SMSG_LFG_ROLE_CHECK_UPDATE);
    ClientServices::ClearMessageHandler(SMSG_LFG_ROLE_CHOSEN);
    ClientServices::ClearMessageHandler(SMSG_LFG_JOIN_RESULT);
    ClientServices::ClearMessageHandler(SMSG_LFG_BOOT_PROPOSAL_UPDATE);
    ClientServices::ClearMessageHandler(SMSG_LFG_PLAYER_INFO);
    ClientServices::ClearMessageHandler(SMSG_LFG_PARTY_INFO);
    ClientServices::ClearMessageHandler(SMSG_LFG_PLAYER_REWARD);
    ClientServices::ClearMessageHandler(SMSG_LFG_TELEPORT_DENIED);
    ClientServices::ClearMessageHandler(SMSG_LFG_OFFER_CONTINUE);
    ClientServices::ClearMessageHandler(SMSG_OPEN_LFG_DUNGEON_FINDER);
}

// VERIFY: 3776dc9d auto
// OFFSET: 0x00559B10
void CGLookingForGroup::ParseBlackList(CDataStore* msg, LFGLockInfo* lockInfo) {
    uint32_t count;
    msg->Get(count);

    for (uint32_t i = 0; i < count; i++) {
        uint32_t slot;
        msg->Get(slot);
        LFGDungeonEntry* entry = lockInfo->AddDungeon(slot);
        entry->m_locked = 1;
        uint32_t reason;
        msg->Get(reason);
        entry->m_lockReason = reason;
    }
}

// VERIFY: 72ac9659 manual
// OFFSET: 0x00559D40
bool CGLookingForGroup::IsRandomDungeonUnlocked(const LfgDungeonsRec* rec) {
    if (!(rec->m_flags & LFG_DUNGEON_FLAG_HOLIDAY)) {
        return false;
    }

    uint32_t slot = (rec->m_id & CGLookingForGroup::SLOT_PACKING::SLOT_DUNGEON_ID_MASK) | (rec->m_typeID << CGLookingForGroup::SLOT_PACKING::SLOT_TYPE_SHIFT);

    for (LFGDungeonEntry* entry = CGLookingForGroup::m_playerLockInfo.m_dungeons.Head(); entry; entry = CGLookingForGroup::m_playerLockInfo.m_dungeons.Next(entry)) {
        if (entry->m_slot == slot) {
            return !entry->m_locked;
        }
    }

    return false;
}

// VERIFY: 589ed3a1 manual
// OFFSET: 0x0055AAF0
void CGLookingForGroup::UpdateRandomDungeons() {
    int32_t numRecords = g_lfgDungeonsDB.GetNumRecords();
    uint32_t count = 0;

    for (int32_t i = 0; i < numRecords; i++) {
        LfgDungeonsRec* rec = i < 0 || i >= g_lfgDungeonsDB.GetNumRecords() ? nullptr : &g_lfgDungeonsDB.m_records[i];

        if (rec->m_typeID == CGLookingForGroup::DUNGEON_TYPE::LFG_TYPE_RANDOM_DUNGEON || CGLookingForGroup::IsRandomDungeonUnlocked(rec)) {
            count++;
        }
    }

    CGLookingForGroup::m_randomDungeons.SetCount(count);
    uint32_t currIndex = 0;

    for (int32_t i = 0; i < numRecords; i++) {
        LfgDungeonsRec* rec = i < 0 || i >= g_lfgDungeonsDB.GetNumRecords() ? nullptr : &g_lfgDungeonsDB.m_records[i];
        uint32_t slot = (rec->m_id & CGLookingForGroup::SLOT_PACKING::SLOT_DUNGEON_ID_MASK) | (rec->m_typeID << CGLookingForGroup::SLOT_PACKING::SLOT_TYPE_SHIFT);

        if (rec->m_typeID == CGLookingForGroup::DUNGEON_TYPE::LFG_TYPE_RANDOM_DUNGEON) {
            CGLookingForGroup::m_randomDungeons.m_data[currIndex++] = slot;
        } else if (rec->m_flags & LFG_DUNGEON_FLAG_HOLIDAY) {
            for (LFGDungeonEntry* entry = CGLookingForGroup::m_playerLockInfo.m_dungeons.Head(); entry; entry = CGLookingForGroup::m_playerLockInfo.m_dungeons.Next(entry)) {
                if (entry->m_slot == slot) {
                    if (!entry->m_locked) {
                        CGLookingForGroup::m_randomDungeons.m_data[currIndex++] = slot;
                    }

                    break;
                }
            }
        }
    }

    STORM_ASSERT(currIndex == count);

    CGLookingForGroup::UpdateRandomDungeonBestChoice();
}

// VERIFY: 15a7a01d manual
// OFFSET: 0x00559B70
void CGLookingForGroup::SetLFGDungeon(uint32_t slot) {
    uint32_t type = slot >> CGLookingForGroup::SLOT_PACKING::SLOT_TYPE_SHIFT;
    bool clear = false;

    if (type == CGLookingForGroup::DUNGEON_TYPE::LFG_TYPE_DUNGEON || type == CGLookingForGroup::DUNGEON_TYPE::LFG_TYPE_HEROIC_DUNGEON) {
        for (LFGDungeonEntry* dungeon = CGLookingForGroup::m_localInfo.m_dungeons.Head(); dungeon; dungeon = CGLookingForGroup::m_localInfo.m_dungeons.Next(dungeon)) {
            uint8_t dungeonType = static_cast<uint8_t>(dungeon->m_slot >> CGLookingForGroup::SLOT_PACKING::SLOT_TYPE_SHIFT);

            if (dungeonType != CGLookingForGroup::DUNGEON_TYPE::LFG_TYPE_DUNGEON && dungeonType != CGLookingForGroup::DUNGEON_TYPE::LFG_TYPE_HEROIC_DUNGEON) {
                clear = true;
                break;
            }
        }
    } else if (type != CGLookingForGroup::DUNGEON_TYPE::LFG_TYPE_RAID || CGPartyInfo::GetNumPartyMembers()) {
        clear = true;
    } else {
        for (LFGDungeonEntry* dungeon = CGLookingForGroup::m_localInfo.m_dungeons.Head(); dungeon; dungeon = CGLookingForGroup::m_localInfo.m_dungeons.Next(dungeon)) {
            if (static_cast<uint8_t>(dungeon->m_slot >> CGLookingForGroup::SLOT_PACKING::SLOT_TYPE_SHIFT) != CGLookingForGroup::DUNGEON_TYPE::LFG_TYPE_RAID) {
                clear = true;
                break;
            }
        }
    }

    if (clear) {
        CGLookingForGroup::ClearDungeonList();
    }

    for (LFGDungeonEntry* dungeon = CGLookingForGroup::m_localInfo.m_dungeons.Head(); dungeon; dungeon = CGLookingForGroup::m_localInfo.m_dungeons.Next(dungeon)) {
        if (dungeon->m_slot == slot) {
            return;
        }
    }

    CGLookingForGroup::m_localInfo.AddDungeon(slot);
    CGLookingForGroup::m_localInfo.m_dirty = 1;
}

// VERIFY: 000b89b3 manual
// OFFSET: 0x00559C90
bool CGLookingForGroup::IsSlotValidForAll(uint32_t slot) {
    if (CGLookingForGroup::m_playerLockInfo.m_valid) {
        for (LFGDungeonEntry* entry = CGLookingForGroup::m_playerLockInfo.m_dungeons.Head(); entry; entry = CGLookingForGroup::m_playerLockInfo.m_dungeons.Next(entry)) {
            if (entry->m_slot == slot) {
                if (entry->m_locked) {
                    return false;
                }

                break;
            }
        }
    }

    if ((slot & CGLookingForGroup::SLOT_PACKING::SLOT_TYPE_MASK) != (CGLookingForGroup::DUNGEON_TYPE::LFG_TYPE_RAID << CGLookingForGroup::SLOT_PACKING::SLOT_TYPE_SHIFT) && CGLookingForGroup::m_partyLockInfo.m_valid) {
        for (LFGLockInfo* member = CGLookingForGroup::m_partyLockInfo.m_members.Head(); member; member = CGLookingForGroup::m_partyLockInfo.m_members.Next(member)) {
            for (LFGDungeonEntry* entry = member->m_dungeons.Head(); entry; entry = member->m_dungeons.Next(entry)) {
                if (entry->m_slot == slot) {
                    if (entry->m_locked) {
                        return false;
                    }

                    break;
                }
            }
        }
    }

    return true;
}

// VERIFY: 0a9ddc1b manual
// OFFSET: 0x00559DA0
static bool IsBetterRandomDungeon(const LfgDungeonsRec* candidate, const LfgDungeonsRec* best) {
    if (!candidate || candidate->m_typeID != CGLookingForGroup::DUNGEON_TYPE::LFG_TYPE_RANDOM_DUNGEON || !CGLookingForGroup::IsSlotValidForAll(candidate->m_id & CGLookingForGroup::SLOT_PACKING::SLOT_DUNGEON_ID_MASK | (CGLookingForGroup::DUNGEON_TYPE::LFG_TYPE_RANDOM_DUNGEON << CGLookingForGroup::SLOT_PACKING::SLOT_TYPE_SHIFT))) {
        return false;
    }

    if (!best) {
        return true;
    }

    if (candidate->m_expansionLevel != best->m_expansionLevel) {
        return candidate->m_expansionLevel > best->m_expansionLevel;
    }

    LfgDungeonExpansionRec* bestExpansion = GetLfgDungeonExpansionRec(best->m_id, ClientServices::Connection()->m_accountExpansion);
    LfgDungeonExpansionRec* candidateExpansion = GetLfgDungeonExpansionRec(candidate->m_id, ClientServices::Connection()->m_accountExpansion);
    int32_t bestLevel = (bestExpansion ? bestExpansion->m_targetLevelMin + bestExpansion->m_targetLevelMax : best->m_targetLevelMin + best->m_targetLevelMax) / 2;
    int32_t candidateLevel = (candidateExpansion ? candidateExpansion->m_targetLevelMin + candidateExpansion->m_targetLevelMax : candidate->m_targetLevelMin + candidate->m_targetLevelMax) / 2;

    if (candidateLevel != bestLevel) {
        return candidateLevel > bestLevel;
    }

    int32_t bestMin = bestExpansion ? bestExpansion->m_hardLevelMin : best->m_minLevel;
    int32_t candidateMin = candidateExpansion ? candidateExpansion->m_hardLevelMin : candidate->m_minLevel;
    return candidateMin > bestMin;
}

// VERIFY: fa41cf18 auto
// OFFSET: 0x00559EA0
bool CGLookingForGroup::UpdateRandomDungeonBestChoice() {
    LfgDungeonsRec* best = nullptr;

    for (uint32_t i = 0; i < CGLookingForGroup::m_randomDungeons.m_count; i++) {
        LfgDungeonsRec* rec = g_lfgDungeonsDB.GetRecord(CGLookingForGroup::m_randomDungeons.m_data[i] & CGLookingForGroup::SLOT_PACKING::SLOT_DUNGEON_ID_MASK);

        if (IsBetterRandomDungeon(rec, best)) {
            best = rec;
        }
    }

    uint32_t previous = CGLookingForGroup::m_randomDungeonBestChoice;

    if (best) {
        CGLookingForGroup::m_randomDungeonBestChoice = best->m_id & CGLookingForGroup::SLOT_PACKING::SLOT_DUNGEON_ID_MASK | (best->m_typeID << CGLookingForGroup::SLOT_PACKING::SLOT_TYPE_SHIFT);
        return previous != CGLookingForGroup::m_randomDungeonBestChoice;
    }

    CGLookingForGroup::m_randomDungeonBestChoice = 0;
    return previous != 0;
}

// VERIFY: 027a866a manual
// OFFSET: 0x00555A00
void CGLookingForGroup::RequestLFGPartyInfo() {
    CDataStore msg;
    msg.Put(static_cast<uint32_t>(CMSG_LFG_PARTY_LOCK_INFO_REQUEST));
    msg.Finalize();
    ClientServices::Send2(&msg);
}

// STATIC: 0x00ACDD50
static int32_t s_commentSendCount = 2;

// STATIC: 0x00BEABA8
static float s_commentSendTime;

// VERIFY: 7afbdf39 manual
// OFFSET: 0x005539A0
void CGLookingForGroup::SetLFGComment(const char* comment) {
    char scrubbed[256];
    ScrubString(comment, scrubbed, 64, sizeof(scrubbed), SCRUB_FLAG_TRUNCATE_NEWLINES);
    SStrCopy(CGLookingForGroup::m_localInfo.m_comment, scrubbed, sizeof(CGLookingForGroup::m_localInfo.m_comment));

    if (!CGLookingForGroup::m_localInfo.m_joined) {
        CGLookingForGroup::m_localInfo.m_dirty = 1;
        return;
    }

    if (++s_commentSendCount > 2) {
        float now = OsGetAsyncTimeSec();

        if (now - s_commentSendTime < 2.0) {
            if (s_commentSendCount > 2) {
                return;
            }
        } else {
            s_commentSendTime = now;
            s_commentSendCount = 0;
        }
    }

    CDataStore msg;
    msg.Put(static_cast<uint32_t>(CMSG_LFG_SET_COMMENT));
    msg.PutString(CGLookingForGroup::m_localInfo.m_comment);
    msg.Finalize();
    ClientServices::Send2(&msg);
}

// VERIFY: 906cd50a manual
// OFFSET: 0x00558F90
void CGLookingForGroup::LeaveLFGSearch() {
    if (!CGLookingForGroup::m_searchJoinedID) {
        return;
    }

    CDataStore msg;
    msg.Put(static_cast<uint32_t>(CMSG_LFG_LFR_LEAVE));
    msg.Put(static_cast<uint32_t>(CGLookingForGroup::m_searchJoinedID));
    msg.Finalize();
    ClientServices::Send2(&msg);
    CGLookingForGroup::m_prevSearchResults.Clear();
    CGLookingForGroup::m_prevSearchResults.m_time = OsGetAsyncTimeMs();
    CGLookingForGroup::m_searchJoinedID = 0;
    CGLookingForGroup::m_searchResults.Clear();
    FrameScript_SignalEvent(SCRIPT_EVENT_UPDATE_LFG_LIST, nullptr);
}

// STATIC: 0x00BEAA1C
static uint32_t s_searchType;

// STATIC: 0x00BEAA20
static uint32_t s_searchID;

// VERIFY: 068db115 auto
// OFFSET: 0x005528A0
void LFGNameCacheCallback(int32_t id, const WOWGUID& guid, void* param, bool success) {
    if (!CGLookingForGroup::m_prevSearchResults.m_pendingNames || !--CGLookingForGroup::m_prevSearchResults.m_pendingNames) {
        FrameScript_SignalEvent(SCRIPT_EVENT_UPDATE_LFG_LIST, nullptr);
    }
}

// VERIFY: 74fc5fd3 auto
// OFFSET: 0x005528D0
int32_t Packet_SMSG_LFG_OPEN_FROM_GOSSIP(void* param, NETMESSAGE msgId, uint32_t time, CDataStore* msg) {
    uint32_t slot;
    msg->Get(slot);
    FrameScript_SignalEvent(SCRIPT_EVENT_LFG_OPEN_FROM_GOSSIP, "%d", slot);
    return 1;
}

// VERIFY: d167d656 manual
// OFFSET: 0x0055B770
int32_t Packet_SMSG_LFG_SEARCH_RESULTS(void* param, NETMESSAGE msgId, uint32_t time, CDataStore* msg) {
    bool changed = false;
    msg->Get(s_searchType);
    msg->Get(s_searchID);
    int32_t lfgID = (s_searchID & CGLookingForGroup::SLOT_PACKING::SLOT_DUNGEON_ID_MASK) | (s_searchType << CGLookingForGroup::SLOT_PACKING::SLOT_TYPE_SHIFT);

    if (lfgID != CGLookingForGroup::m_searchJoinedID) {
        msg->m_read = msg->m_size;
        return 1;
    }

    LFGLIST* list = &CGLookingForGroup::m_prevSearchResults;

    if (static_cast<uint32_t>(lfgID) != list->m_lfgID) {
        changed = true;
    }

    uint8_t incremental = 0;
    msg->Get(incremental);

    if (incremental) {
        uint32_t count;
        msg->Get(count);

        for (uint32_t i = 0; i < count; i++) {
            WOWGUID guid;
            msg->Get(guid.m_guid);

            if (!guid.IsPlayer()) {
                LFGListParty* party = list->m_parties.Ptr(guid.GetLow(), CHashKeyGUID(guid.m_guid));

                if (party) {
                    list->DeleteParty(party);
                }
            } else {
                LFGListPlayer* player = list->m_players.Ptr(guid.GetLow(), CHashKeyGUID(guid.m_guid));

                if (player) {
                    list->RemovePlayer(player);
                    delete player;
                }
            }
        }
    } else {
        list->Clear();
    }

    list->m_lfgID = lfgID;
    uint32_t count;
    msg->Get(count);
    msg->Get(list->m_totalParties);

    for (uint32_t i = 0; i < count; i++) {
        uint64_t guid;
        msg->Get(guid);
        LFGListParty* party = list->m_parties.Ptr(static_cast<uint32_t>(guid), CHashKeyGUID(guid));

        if (!party) {
            party = new (__FILE__, __LINE__) LFGListParty();
            list->m_parties.Insert(party, static_cast<uint32_t>(guid), CHashKeyGUID(guid));
        }

        LFGHandler::ReadGroupInfo(msg, party);

        if (party->indexParty < 0) {
            list->AddParty(party);
        }
    }

    msg->Get(count);
    msg->Get(list->m_totalPlayers);

    for (uint32_t i = 0; i < count; i++) {
        WOWGUID guid;
        msg->Get(guid.m_guid);
        LFGListPlayer* player = list->m_players.Ptr(guid.GetLow(), CHashKeyGUID(guid.m_guid));

        if (!player) {
            player = new (__FILE__, __LINE__) LFGListPlayer();
            list->m_players.Insert(player, guid.GetLow(), CHashKeyGUID(guid.m_guid));

            if (!g_nameDBCache.GetRecord(guid.m_guid, guid, LFGNameCacheCallback, nullptr, false)) {
                list->m_pendingNames++;
            }
        }

        LFGHandler::ReadPlayerInfo(msg, list, player);

        if (player->party) {
            player->party->AddPlayer(player);
        } else if (player->indexPlayer < 0) {
            list->AddPlayer(player);
        }
    }

    if (changed) {
        CGLookingForGroup::m_searchResults.Copy(*list);
        FrameScript_SignalEvent(SCRIPT_EVENT_UPDATE_LFG_LIST, nullptr);
    }

    return 1;
}

// STATIC: 0x00ACDD60
static int32_t s_playerLockRequests = 2;

// STATIC: 0x00ACDD64
static int32_t s_partyLockRequests = 2;

// STATIC: 0x00BEABB8
static float s_playerLockRequestTime;

// STATIC: 0x00BEABBC
static float s_partyLockRequestTime;

// STATIC: 0x00ACD644
static const char* s_lfgTypeTokens[CGLookingForGroup::DUNGEON_TYPE::NUM_LFG_TYPES] = {
    "LFG_TYPE_NONE",
    "LFG_TYPE_DUNGEON",
    "LFG_TYPE_RAID",
    "LFG_TYPE_QUEST",
    "LFG_TYPE_ZONE",
    "LFG_TYPE_HEROIC_DUNGEON",
    "LFG_TYPE_RANDOM_DUNGEON",
};

// STATIC: 0x00BEACD0
static char s_rewardItemTexture[260];

// VERIFY: c406e473 auto
// OFFSET: 0x00552E10
static int32_t Script_GetLFGRoles(lua_State* L) {
    if (s_cvLfgSelectedRoles) {
        int32_t roles = s_cvLfgSelectedRoles->m_intValue;
        lua_pushboolean(L, roles & ROLE_FLAGS::LEADER);
        lua_pushboolean(L, roles & ROLE_FLAGS::TANK);
        lua_pushboolean(L, roles & ROLE_FLAGS::HEALER);
        lua_pushboolean(L, roles & ROLE_FLAGS::DAMAGER);
    } else {
        lua_pushnil(L);
        lua_pushnil(L);
        lua_pushnil(L);
        lua_pushnil(L);
    }

    return 4;
}

// VERIFY: 8d22b555 manual
// OFFSET: 0x00558060
static int32_t Script_GetLFGRandomCooldownExpiration(lua_State* L) {
    CGPlayer_C* player = static_cast<CGPlayer_C*>(ClntObjMgrObjectPtr(ClntObjMgrGetActivePlayer(), TYPE_PLAYER, __FILE__, __LINE__));

    if (!player) {
        return 0;
    }

    int32_t index = player->GetAuraIndex(71328);

    if (index == -1) {
        return 0;
    }

    lua_pushnumber(L, player->GetAura(index)->m_endTime * 0.001);
    return 1;
}

// VERIFY: 56281bf7 manual
// OFFSET: 0x005580E0
static int32_t Script_GetLFGDeserterExpiration(lua_State* L) {
    CGPlayer_C* player = static_cast<CGPlayer_C*>(ClntObjMgrObjectPtr(ClntObjMgrGetActivePlayer(), TYPE_PLAYER, __FILE__, __LINE__));

    if (!player) {
        return 0;
    }

    int32_t index = player->GetAuraIndex(71041);

    if (index == -1) {
        return 0;
    }

    lua_pushnumber(L, player->GetAura(index)->m_endTime * 0.001);
    return 1;
}

// VERIFY: b4e04149 auto
// OFFSET: 0x005548F0
static int32_t Script_GetAvailableRoles(lua_State* L) {
    ChrClassesRec* rec = g_chrClassesDB.GetRecord(ClientServices::GetCharacterClass());
    ROLE_FLAGS_8 roles = CGLookingForGroup::GetClassRoles(rec->m_ID);
    lua_pushboolean(L, roles & ROLE_FLAGS::TANK);
    lua_pushboolean(L, roles & ROLE_FLAGS::HEALER);
    lua_pushboolean(L, roles & ROLE_FLAGS::DAMAGER);
    return 3;
}

// VERIFY: c1cf44e1 auto
// OFFSET: 0x00553D60
static int32_t Script_SetLFGRoles(lua_State* L) {
    int32_t roles = StringToBOOL(L, 1, 0) ? ROLE_FLAGS::LEADER : ROLE_FLAGS::NONE;

    if (StringToBOOL(L, 2, 0)) {
        roles |= ROLE_FLAGS::TANK;
    }

    if (StringToBOOL(L, 3, 0)) {
        roles |= ROLE_FLAGS::HEALER;
    }

    if (StringToBOOL(L, 4, 0)) {
        roles |= ROLE_FLAGS::DAMAGER;
    }

    ChrClassesRec* rec = g_chrClassesDB.GetRecord(ClientServices::GetCharacterClass());
    s_cvLfgSelectedRoles->Set(roles & CGLookingForGroup::GetClassRoles(rec->m_ID), true, false, false, true);
    FrameScript_SignalEvent(SCRIPT_EVENT_LFG_ROLE_UPDATE, nullptr);
    return 0;
}

// VERIFY: 9e5c5761 auto
// OFFSET: 0x00552DD0
static int32_t Script_GetLFGTypes(lua_State* L) {
    lua_checkstack(L, CGLookingForGroup::DUNGEON_TYPE::NUM_LFG_TYPES);

    for (uint32_t i = 0; i < CGLookingForGroup::DUNGEON_TYPE::NUM_LFG_TYPES; i++) {
        lua_pushstring(L, FrameScript_GetText(s_lfgTypeTokens[i], -1, GENDER_NOT_APPLICABLE));
    }

    return CGLookingForGroup::DUNGEON_TYPE::NUM_LFG_TYPES;
}

// VERIFY: 364604e4 auto
// OFFSET: 0x00552950
static void RandomDungeonRewardItemStatsCallback(int32_t id, const WOWGUID& guid, void* param, bool success) {
    if (!success) {
        return;
    }

    WOWGUID none = WOWGUID();

    if (g_itemDBCache.GetRecord(id, none, nullptr, nullptr, false)) {
        FrameScript_SignalEvent(SCRIPT_EVENT_LFG_UPDATE_RANDOM_INFO, nullptr);
    }
}

// VERIFY: cdaad151 manual
// OFFSET: 0x005529A0
static int32_t Script_SearchLFGGetJoinedID(lua_State* L) {
    if (!(CGLookingForGroup::m_searchJoinedID & CGLookingForGroup::SLOT_PACKING::SLOT_DUNGEON_ID_MASK)) {
        return 0;
    }

    lua_pushnumber(L, CGLookingForGroup::m_searchJoinedID & CGLookingForGroup::SLOT_PACKING::SLOT_DUNGEON_ID_MASK);
    return 1;
}

// VERIFY: 6853d33c auto
// OFFSET: 0x00553120
static int32_t Script_GetRandomDungeonBestChoice(lua_State* L) {
    if (CGLookingForGroup::m_randomDungeonBestChoice) {
        lua_pushnumber(L, CGLookingForGroup::m_randomDungeonBestChoice & CGLookingForGroup::SLOT_PACKING::SLOT_DUNGEON_ID_MASK);
        return 1;
    }

    return 0;
}

// VERIFY: 98c59818 manual
// OFFSET: 0x00554E60
static void PushLFDChoiceInfo(lua_State* L, int32_t id) {
    STORM_ASSERT(lua_istable(L, -1)); // 12213: "(lua_type(L, (-1)) == 5)"

    if (id < 0) {
        LfgDungeonGroupRec* rec = g_lfgDungeonGroupDB.GetRecord(-id);
        STORM_ASSERT(rec);
        lua_pushnumber(L, 1.0);
        lua_pushstring(L, rec->m_name);
        lua_settable(L, -3);
        lua_pushnumber(L, 2.0);
        lua_pushnumber(L, rec->m_typeID);
        lua_settable(L, -3);
        return;
    }

    LfgDungeonsRec* rec = g_lfgDungeonsDB.GetRecord(id);
    STORM_ASSERT(rec);
    LfgDungeonExpansionRec* expansion = GetLfgDungeonExpansionRec(rec->m_id, ClientServices::Connection()->m_accountExpansion);
    MapDifficultyRec* difficulty = GetMapDifficultyEntryByMapIdAndDifficulty(rec->m_mapID, rec->m_difficulty, nullptr);
    lua_pushnumber(L, 1.0);
    lua_pushstring(L, rec->m_name);
    lua_settable(L, -3);
    lua_pushnumber(L, 2.0);
    lua_pushnumber(L, rec->m_typeID);
    lua_settable(L, -3);
    lua_pushnumber(L, 3.0);
    lua_pushnumber(L, expansion ? expansion->m_hardLevelMin : rec->m_minLevel);
    lua_settable(L, -3);
    lua_pushnumber(L, 4.0);
    lua_pushnumber(L, expansion ? expansion->m_hardLevelMax : rec->m_maxLevel);
    lua_settable(L, -3);
    lua_pushnumber(L, 5.0);
    lua_pushnumber(L, rec->m_targetLevel);
    lua_settable(L, -3);
    lua_pushnumber(L, 6.0);
    lua_pushnumber(L, expansion ? expansion->m_targetLevelMin : rec->m_targetLevelMin);
    lua_settable(L, -3);
    lua_pushnumber(L, 7.0);
    lua_pushnumber(L, expansion ? expansion->m_targetLevelMax : rec->m_targetLevelMax);
    lua_settable(L, -3);
    lua_pushnumber(L, 8.0);
    lua_pushnumber(L, rec->m_expansionLevel);
    lua_settable(L, -3);
    lua_pushnumber(L, 9.0);
    lua_pushnumber(L, -rec->m_groupID);
    lua_settable(L, -3);
    lua_pushnumber(L, 10.0);
    lua_pushstring(L, rec->m_textureFilename);
    lua_settable(L, -3);
    lua_pushnumber(L, 11.0);
    lua_pushnumber(L, rec->m_difficulty);
    lua_settable(L, -3);
    lua_pushnumber(L, 12.0);

    if (difficulty) {
        lua_pushnumber(L, difficulty->m_maxPlayers);
        lua_settable(L, -3);
    } else {
        lua_pushnil(L);
        lua_settable(L, -3);
    }

    lua_pushnumber(L, 13.0);
    lua_pushstring(L, rec->m_description);
    lua_settable(L, -3);
    lua_pushnumber(L, 14.0);
    lua_pushboolean(L, rec->m_flags & LFG_DUNGEON_FLAG_HOLIDAY);
    lua_settable(L, -3);
}

// VERIFY: 28164d37 manual
// OFFSET: 0x005551E0
static int32_t Script_GetLFDChoiceInfo(lua_State* L) {
    if (lua_type(L, 1) != LUA_TTABLE && lua_type(L, 1) > LUA_TNIL) {
        luaL_error(L, "Usage: GetLFDChoiceInfo([table])");
        return 0;
    }

    if (lua_type(L, 1) == LUA_TTABLE) {
        luaL_checkstack(L, 3, "");
        lua_pushnil(L);

        while (lua_next(L, -2)) {
            lua_settop(L, -2);
            lua_pushvalue(L, -1);
            lua_pushnil(L);
            lua_rawset(L, 1);
        }

        lua_settop(L, 1);
    } else {
        lua_createtable(L, 0, 0);
    }

    uint32_t count = CGLookingForGroup::GetLFDChoiceCount();

    for (uint32_t i = 0; i < count; i++) {
        if (i < CGLookingForGroup::GetLFDChoiceCount()) {
            lua_pushnumber(L, CGLookingForGroup::GetLFDChoice(i).m_id);
            lua_createtable(L, 0, 0);
            PushLFDChoiceInfo(L, CGLookingForGroup::GetLFDChoice(i).m_id);
            lua_settable(L, -3);
        } else {
            STORM_ASSERT(!"This shouldn't happen...");
        }
    }

    count = CGLookingForGroup::GetLFRChoiceCount();

    for (uint32_t i = 0; i < count; i++) {
        if (i >= CGLookingForGroup::GetLFRChoiceCount()) {
            STORM_ASSERT(!"This shouldn't happen...");
            continue;
        }

        double id = CGLookingForGroup::GetLFRChoice(i).m_id;
        lua_pushnumber(L, id);
        lua_gettable(L, -2);

        if (lua_type(L, -1) > LUA_TNIL) {
            lua_settop(L, -2);
        } else {
            lua_settop(L, -2);
            lua_pushnumber(L, id);
            lua_createtable(L, 0, 0);
            PushLFDChoiceInfo(L, CGLookingForGroup::GetLFRChoice(i).m_id);
            lua_settable(L, -3);
        }
    }

    return 1;
}

// VERIFY: e200eb4e manual
// OFFSET: 0x005553B0
static int32_t Script_GetNumRandomDungeons(lua_State* L) {
    lua_pushnumber(L, CGLookingForGroup::m_randomDungeons.Count());
    return 1;
}

// VERIFY: 8bcc206c auto
// OFFSET: 0x00553170
static int32_t Script_CanPartyLFGBackfill(lua_State* L) {
    if (CGPartyInfo::m_realNumMembers && CGPartyInfo::m_realNumMembers < CGPartyInfo::MAX_PARTY_MEMBERS && CGPartyInfo::m_lfgSlot && !(CGPartyInfo::m_playerLFGFlags & CGPartyInfo::LFG_FLAGS::LFG_FLAG_DUNGEON_COMPLETE)) {
        lua_pushboolean(L, 1);
        return 1;
    }

    lua_pushboolean(L, 0);
    return 1;
}

// VERIFY: 430d119c auto
// OFFSET: 0x005556D0
static int32_t Script_GetPartyLFGBackfillInfo(lua_State* L) {
    if (!CGPartyInfo::m_realNumMembers || CGPartyInfo::m_realNumMembers >= CGPartyInfo::MAX_PARTY_MEMBERS || !CGPartyInfo::m_lfgSlot || (CGPartyInfo::m_playerLFGFlags & CGPartyInfo::LFG_FLAGS::LFG_FLAG_DUNGEON_COMPLETE)) {
        return 0;
    }

    LfgDungeonsRec* rec = g_lfgDungeonsDB.GetRecord(CGPartyInfo::m_lfgSlot & CGLookingForGroup::SLOT_PACKING::SLOT_DUNGEON_ID_MASK);
    lua_pushstring(L, rec->m_name);
    lua_pushnumber(L, rec->m_id);
    lua_pushnumber(L, rec->m_typeID);
    return 3;
}

// VERIFY: 582b07ce manual
// OFFSET: 0x00553BA0
static int32_t Script_SearchLFGGetNumResults(lua_State* L) {
    double numPlayers;

    if (CGLookingForGroup::m_searchResults.m_lfgID) {
        lua_pushnumber(L, CGLookingForGroup::m_searchResults.GetPlayerCount() + CGLookingForGroup::m_searchResults.GetPartyCount());
        numPlayers = CGLookingForGroup::m_searchResults.m_totalParties + CGLookingForGroup::m_searchResults.m_totalPlayers;
    } else {
        lua_pushnumber(L, 0.0);
        numPlayers = 0.0;
    }

    lua_pushnumber(L, numPlayers);
    return 2;
}

// VERIFY: c0039394 manual
// OFFSET: 0x00554BE0
static int32_t Script_GetLFDChoiceOrder(lua_State* L) {
    if (lua_type(L, 1) != LUA_TTABLE && lua_type(L, 1) > LUA_TNIL) {
        luaL_error(L, "Usage: GetLFDChoiceOrder([table])");
        return 0;
    }

    if (lua_type(L, 1) == LUA_TTABLE) {
        luaL_checkstack(L, 3, "");
        lua_pushnil(L);

        while (lua_next(L, -2)) {
            lua_settop(L, -2);
            lua_pushvalue(L, -1);
            lua_pushnil(L);
            lua_rawset(L, 1);
        }

        lua_settop(L, 1);
    } else {
        lua_createtable(L, 0, 0);
    }

    uint32_t count = CGLookingForGroup::GetLFDChoiceCount();
    uint32_t key = 1;

    for (uint32_t i = 0; i < count; i++) {
        if (i < CGLookingForGroup::GetLFDChoiceCount()) {
            const const CGLookingForGroup::LFGEntryInfo entry = CGLookingForGroup::GetLFDChoice(i);
            lua_pushnumber(L, key++);
            lua_pushnumber(L, entry.m_id);
            lua_settable(L, -3);
        } else {
            STORM_ASSERT(!"This shouldn't happen...");
        }
    }

    return 1;
}

// VERIFY: 49aafc6d manual
// OFFSET: 0x00554D20
static int32_t Script_GetLFRChoiceOrder(lua_State* L) {
    if (lua_type(L, 1) != LUA_TTABLE && lua_type(L, 1) > LUA_TNIL) {
        luaL_error(L, "Usage: GetLFRChoiceOrder([table])");
        return 0;
    }

    if (lua_type(L, 1) == LUA_TTABLE) {
        luaL_checkstack(L, 3, "");
        lua_pushnil(L);

        while (lua_next(L, -2)) {
            lua_settop(L, -2);
            lua_pushvalue(L, -1);
            lua_pushnil(L);
            lua_rawset(L, 1);
        }

        lua_settop(L, 1);
    } else {
        lua_createtable(L, 0, 0);
    }

    uint32_t count = CGLookingForGroup::GetLFRChoiceCount();
    uint32_t key = 1;

    for (uint32_t i = 0; i < count; i++) {
        if (i < CGLookingForGroup::GetLFRChoiceCount()) {
            const const CGLookingForGroup::LFGEntryInfo entry = CGLookingForGroup::GetLFRChoice(i);
            lua_pushnumber(L, key++);
            lua_pushnumber(L, entry.m_id);
            lua_settable(L, -3);
        } else {
            STORM_ASSERT(!"This shouldn't happen...");
        }
    }

    return 1;
}

// VERIFY: 66873f4c auto
// OFFSET: 0x00552E90
static int32_t Script_GetLFGInfoLocal(lua_State* L) {
    lua_pushboolean(L, CGLookingForGroup::m_localInfo.m_joined);
    lua_pushboolean(L, CGLookingForGroup::m_localInfo.m_noPartial);
    lua_pushboolean(L, CGLookingForGroup::m_localInfo.m_achievements);
    lua_pushstring(L, CGLookingForGroup::m_localInfo.m_comment);
    lua_pushnumber(L, CGLookingForGroup::m_localInfo.m_numDungeons);

    for (uint32_t i = 0; i < 3; i++) {
        lua_pushnumber(L, CGLookingForGroup::m_localInfo.m_roles[i]);
    }

    return 8;
}

// VERIFY: e6f7d5e1 auto
// OFFSET: 0x00552F30
static int32_t Script_GetLFGInfoServer(lua_State* L) {
    LFGInfo* info;
    BOOL inParty;

    if (CGPartyInfo::m_members[0] || CGRaidInfo::m_numMembers) {
        info = &CGLookingForGroup::m_partyInfo;
        inParty = 1;
    } else {
        info = &CGLookingForGroup::m_playerInfo;
        inParty = 0;
    }

    lua_pushboolean(L, inParty);
    lua_pushboolean(L, info->m_joined);
    lua_pushboolean(L, info->m_queued);
    lua_pushboolean(L, info->m_noPartial);
    lua_pushboolean(L, info->m_achievements);
    lua_pushstring(L, info->m_comment);
    lua_pushnumber(L, info->m_numDungeons);

    for (uint32_t i = 0; i < 3; i++) {
        lua_pushnumber(L, info->m_roles[i]);
    }

    return 10;
}

// VERIFY: 1276fa18 manual
// OFFSET: 0x00553F90
static int32_t Script_GetLFGQueueStats(lua_State* L) {
    LFGInfo* info = CGPartyInfo::m_members[0] || CGRaidInfo::m_numMembers ? &CGLookingForGroup::m_partyInfo : &CGLookingForGroup::m_playerInfo;

    if (!info->m_joined || !info->m_queued || !CGLookingForGroup::m_queueStatus.m_lfgID) {
        return 0;
    }

    lua_pushboolean(L, 1);
    lua_pushnumber(L, 0.0);
    lua_pushnumber(L, CGLookingForGroup::m_queueStatus.m_tanksNeeded);
    lua_pushnumber(L, CGLookingForGroup::m_queueStatus.m_healersNeeded);
    lua_pushnumber(L, CGLookingForGroup::m_queueStatus.m_damageNeeded);
    LfgDungeonsRec* rec = g_lfgDungeonsDB.GetRecord(CGLookingForGroup::m_queueStatus.m_lfgID);

    if (rec) {
        lua_pushnumber(L, rec->m_typeID);
        lua_pushstring(L, rec->m_name);
        lua_pushnumber(L, CGLookingForGroup::m_queueStatus.m_tankWait);
        lua_pushnumber(L, CGLookingForGroup::m_queueStatus.m_healerWait);
        lua_pushnumber(L, CGLookingForGroup::m_queueStatus.m_damageWait);
        lua_pushnumber(L, CGLookingForGroup::m_queueStatus.m_myWait);
        lua_pushnumber(L, CGLookingForGroup::m_queueStatus.m_averageWait);
        lua_pushnumber(L, CGLookingForGroup::m_queueStatus.m_queuedTime * 0.001);
        return 13;
    }

    lua_pushnil(L);
    lua_pushnil(L);
    lua_pushnil(L);
    lua_pushnil(L);
    lua_pushnil(L);
    lua_pushnil(L);
    lua_pushnil(L);
    lua_pushnil(L);
    return 13;
}

// VERIFY: c766a268 manual
// OFFSET: 0x00557520
static int32_t Script_GetLFGQueuedList(lua_State* L) {
    if (lua_type(L, 1) != LUA_TTABLE && lua_type(L, 1) > LUA_TNIL) {
        luaL_error(L, "Usage: GetLFDQueuedList([table])");
        return 0;
    }

    if (lua_type(L, 1) == LUA_TTABLE) {
        luaL_checkstack(L, 3, "");
        lua_pushnil(L);

        while (lua_next(L, -2)) {
            lua_settop(L, -2);
            lua_pushvalue(L, -1);
            lua_pushnil(L);
            lua_rawset(L, 1);
        }

        lua_settop(L, 1);
    } else {
        lua_createtable(L, 0, 0);
    }

    LFGInfo* info = CGPartyInfo::m_members[0] || CGRaidInfo::m_numMembers ? &CGLookingForGroup::m_partyInfo : &CGLookingForGroup::m_playerInfo;

    for (LFGDungeonEntry* entry = info->m_dungeons.Head(); entry; entry = info->m_dungeons.Next(entry)) {
        lua_pushnumber(L, entry->m_slot & CGLookingForGroup::SLOT_PACKING::SLOT_DUNGEON_ID_MASK);
        lua_pushboolean(L, 1);
        lua_settable(L, -3);
    }

    return 1;
}

// VERIFY: 3fc37ebb manual
// OFFSET: 0x00557890
static int32_t Script_GetLFDLockPlayerCount(lua_State* L) {
    if (!CGLookingForGroup::m_playerLockInfo.m_valid) {
        lua_pushnumber(L, 0.0);
        return 1;
    }

    if (!CGLookingForGroup::m_partyLockInfo.m_valid) {
        lua_pushnumber(L, 1.0);
        return 1;
    }

    int32_t count = 0;

    for (LFGLockInfo* member = CGLookingForGroup::m_partyLockInfo.m_members.Head(); member; member = CGLookingForGroup::m_partyLockInfo.m_members.Next(member)) {
        count++;
    }

    lua_pushnumber(L, count + 1);
    return 1;
}

// VERIFY: 51dce08f auto
// OFFSET: 0x00557BE0
static int32_t Script_GetLFGDungeonRewardInfo(lua_State* L) {
    // STATIC: 0x00BEABC8
    static char texture[260];

    if (!lua_isnumber(L, 1) || !lua_isnumber(L, 2)) {
        luaL_error(L, "Usage: GetLFGDungeonRewardInfo(dungeonID, lootIndex)");
        return 0;
    }

    int32_t dungeonID = lua_tointeger(L, 1);
    LfgDungeonsRec* rec = g_lfgDungeonsDB.GetRecord(dungeonID);

    if (!rec || (rec->m_typeID != CGLookingForGroup::DUNGEON_TYPE::LFG_TYPE_RANDOM_DUNGEON && !(rec->m_flags & LFG_DUNGEON_FLAG_HOLIDAY))) {
        return 0;
    }

    uint32_t slot = (rec->m_typeID << CGLookingForGroup::SLOT_PACKING::SLOT_TYPE_SHIFT) | (dungeonID & CGLookingForGroup::SLOT_PACKING::SLOT_DUNGEON_ID_MASK);
    LFGRewardItem* item = CGLookingForGroup::GetDungeonRewardItem(slot, lua_tointeger(L, 2) - 1);

    if (!item) {
        return 0;
    }

    WOWGUID none = WOWGUID();
    const char* name = "";
    ItemStats_C* stats = g_itemDBCache.GetRecord(item->m_itemID, none, RandomDungeonRewardItemStatsCallback, nullptr, false);

    if (stats) {
        name = stats->GetName(0);
    }

    CGItem_C::GetInventoryArtPath(texture, sizeof(texture), item->m_displayID);
    lua_pushstring(L, name);
    lua_pushstring(L, texture);
    lua_pushnumber(L, item->m_quantity);
    return 3;
}

// VERIFY: ea869eb8 manual
// OFFSET: 0x00557E40
static int32_t Script_GetLFGCompletionReward(lua_State* L) {
    if (!CGLookingForGroup::m_reward.m_actualSlot) {
        return 0;
    }

    LfgDungeonsRec* rec = g_lfgDungeonsDB.GetRecord(CGLookingForGroup::m_reward.m_actualSlot & CGLookingForGroup::SLOT_PACKING::SLOT_DUNGEON_ID_MASK);

    if (!rec) {
        return 0;
    }

    lua_pushstring(L, rec->m_name);
    lua_pushnumber(L, rec->m_typeID);
    lua_pushstring(L, rec->m_textureFilename);
    lua_pushnumber(L, CGLookingForGroup::m_reward.m_baseMoney);
    lua_pushnumber(L, CGLookingForGroup::m_reward.m_variableMoney);
    lua_pushnumber(L, CGLookingForGroup::m_reward.m_baseXP);
    lua_pushnumber(L, CGLookingForGroup::m_reward.m_variableXP);
    lua_pushnumber(L, CGLookingForGroup::m_reward.m_strangers);
    int32_t count = 0;

    for (LFGRewardItem* item = CGLookingForGroup::m_reward.m_items.Head(); item; item = CGLookingForGroup::m_reward.m_items.Next(item)) {
        count++;
    }

    lua_pushnumber(L, count);
    return 9;
}

// VERIFY: ae8df1b4 manual
// OFFSET: 0x00557F70
static int32_t Script_GetLFGCompletionRewardItem(lua_State* L) {
    if (!lua_isnumber(L, 1)) {
        luaL_error(L, "Usage: GetLFGCompletionRewardItem(index)");
        return 0;
    }

    int32_t index = lua_tointeger(L, 1) - 1;
    LFGRewardItem* item = CGLookingForGroup::m_reward.m_items.Head();

    while (true) {
        if (!item) {
            return 0;
        }

        if (!index--) {
            break;
        }

        item = CGLookingForGroup::m_reward.m_items.Next(item);
    }

    CGItem_C::GetInventoryArtPath(s_rewardItemTexture, sizeof(s_rewardItemTexture), item->m_displayID);
    lua_pushstring(L, s_rewardItemTexture);
    lua_pushnumber(L, item->m_quantity);
    return 2;
}

// VERIFY: ddc1f0e5 auto
// OFFSET: 0x00557660
static int32_t Script_JoinLFG(lua_State* L) {
    if (!CGLookingForGroup::m_localInfo.m_numDungeons) {
        CGGameUI::DisplayError(ERR_LFG_NO_SLOTS_SELECTED);
        return 0;
    }

    if (!s_cvLfgSelectedRoles || !(s_cvLfgSelectedRoles->m_intValue & ~ROLE_FLAGS::LEADER)) {
        CGGameUI::DisplayError(ERR_LFG_NO_ROLES_SELECTED);
        return 0;
    }

    CGLookingForGroup::JoinLFG();
    return 0;
}

// VERIFY: dcf03527 manual
// OFFSET: 0x005576B0
static int32_t Script_GetLFDChoiceLockedState(lua_State* L) {
    if (lua_type(L, 1) != LUA_TTABLE && lua_type(L, 1) > LUA_TNIL) {
        luaL_error(L, "Usage: GetLFDChoiceLockedState([table])");
        return 0;
    }

    if (lua_type(L, 1) == LUA_TTABLE) {
        luaL_checkstack(L, 3, "");
        lua_pushnil(L);

        while (lua_next(L, -2)) {
            lua_settop(L, -2);
            lua_pushvalue(L, -1);
            lua_pushnil(L);
            lua_rawset(L, 1);
        }

        lua_settop(L, 1);
    } else {
        lua_createtable(L, 0, 0);
    }

    if (CGLookingForGroup::m_partyLockInfo.m_valid) {
        for (LFGLockInfo* member = CGLookingForGroup::m_partyLockInfo.m_members.Head(); member; member = CGLookingForGroup::m_partyLockInfo.m_members.Next(member)) {
            for (LFGDungeonEntry* entry = member->m_dungeons.Head(); entry; entry = member->m_dungeons.Next(entry)) {
                if ((entry->m_slot >> CGLookingForGroup::SLOT_PACKING::SLOT_TYPE_SHIFT) != CGLookingForGroup::DUNGEON_TYPE::LFG_TYPE_RAID && entry->m_locked) {
                    lua_pushnumber(L, entry->m_slot & CGLookingForGroup::SLOT_PACKING::SLOT_DUNGEON_ID_MASK);
                    lua_pushnumber(L, entry->m_lockReason);
                    lua_settable(L, -3);
                }
            }
        }
    }

    if (CGLookingForGroup::m_playerLockInfo.m_valid) {
        for (LFGDungeonEntry* entry = CGLookingForGroup::m_playerLockInfo.m_dungeons.Head(); entry; entry = CGLookingForGroup::m_playerLockInfo.m_dungeons.Next(entry)) {
            if (entry->m_locked) {
                lua_pushnumber(L, entry->m_slot & CGLookingForGroup::SLOT_PACKING::SLOT_DUNGEON_ID_MASK);
                lua_pushnumber(L, entry->m_lockReason);
                lua_settable(L, -3);
            }
        }
    }

    return 1;
}

// VERIFY: c82601c8 auto
// OFFSET: 0x005586D0
static int32_t Script_IsListedInLFR(lua_State* L) {
    LFGInfo* info = CGPartyInfo::m_members[0] || CGRaidInfo::m_numMembers ? &CGLookingForGroup::m_partyInfo : &CGLookingForGroup::m_playerInfo;
    lua_pushboolean(L, CGLookingForGroup::HasRaidDungeon(info));
    return 1;
}

// VERIFY: 31a496e4 auto
// OFFSET: 0x00554680
static int32_t Script_GetLFGRoleUpdate(lua_State* L) {
    return CGLookingForGroup::GetLFGRoleUpdate(L);
}

// VERIFY: bd40434c auto
// OFFSET: 0x00554740
static int32_t Script_GetLFGRoleUpdateSlot(lua_State* L) {
    return CGLookingForGroup::GetLFGRoleUpdateSlot(L);
}

// VERIFY: 667e80c2 auto
// OFFSET: 0x00554170
static int32_t PushLFGProposalInfo(lua_State* L) {
    if (!CGLookingForGroup::m_proposal.m_dungeonId) {
        return 0;
    }

    LfgDungeonsRec* dungeon = g_lfgDungeonsDB.GetRecord(CGLookingForGroup::m_proposal.m_dungeonId & CGLookingForGroup::SLOT_PACKING::SLOT_DUNGEON_ID_MASK);

    if (!dungeon) {
        return 0;
    }

    lua_pushboolean(L, 1);
    lua_pushnumber(L, CGLookingForGroup::m_proposal.m_dungeonId >> CGLookingForGroup::SLOT_PACKING::SLOT_TYPE_SHIFT);
    lua_pushnumber(L, CGLookingForGroup::m_proposal.m_dungeonId & CGLookingForGroup::SLOT_PACKING::SLOT_DUNGEON_ID_MASK);
    lua_pushstring(L, dungeon->m_name);
    lua_pushstring(L, dungeon->m_textureFilename);

    ROLE_FLAGS roles = ROLE_FLAGS::NONE;
    uint32_t accepted = 0;

    for (uint32_t i = 0; i < LFGProposal::MAX_MEMBERS; i++) {
        if (CGLookingForGroup::m_proposal.m_members[i].m_isLocal) {
            roles = CGLookingForGroup::m_proposal.m_members[i].m_roles;
            accepted = CGLookingForGroup::m_proposal.m_members[i].m_answered;
            break;
        }
    }

    if (roles & ROLE_FLAGS::TANK) {
        lua_pushstring(L, "TANK");
    } else if (roles & ROLE_FLAGS::HEALER) {
        lua_pushstring(L, "HEALER");
    } else if (roles & ROLE_FLAGS::DAMAGER) {
        lua_pushstring(L, "DAMAGER");
    } else {
        lua_pushstring(L, "UNKNOWN");
    }

    lua_pushboolean(L, accepted);

    uint32_t total = 0;
    uint32_t completed = 0;

    if (dungeon->m_typeID == CGLookingForGroup::DUNGEON_TYPE::LFG_TYPE_RANDOM_DUNGEON) {
        total = 0;
        completed = CGLookingForGroup::m_proposal.m_completedMask != 0;
    } else if (dungeon->m_flags & LFG_DUNGEON_FLAG_HOLIDAY) {
        total = 1;
        completed = CGLookingForGroup::m_proposal.m_completedMask != 0;
    } else {
        DungeonEncounterCountMatchingRows(dungeon->m_mapID, dungeon->m_difficulty, CGLookingForGroup::m_proposal.m_completedMask, &total, &completed);
    }

    lua_pushnumber(L, total);
    lua_pushnumber(L, completed);
    lua_pushnumber(L, LFGProposal::MAX_MEMBERS);
    lua_pushboolean(L, roles & ROLE_FLAGS::LEADER);
    lua_pushboolean(L, (dungeon->m_flags & LFG_DUNGEON_FLAG_HOLIDAY) != 0);
    return 12;
}

// VERIFY: a41527a2 auto
// OFFSET: 0x00554370
static int32_t Script_GetLFGProposal(lua_State* L) {
    return PushLFGProposalInfo(L);
}

// VERIFY: 3e7ae729 manual
// OFFSET: 0x005553F0
static int32_t PushDungeonInfo(lua_State* L, int32_t dungeonId) {
    LfgDungeonsRec* rec = g_lfgDungeonsDB.GetRecord(dungeonId);

    if (!rec) {
        return 0;
    }

    LfgDungeonExpansionRec* expansion = GetLfgDungeonExpansionRec(rec->m_id, ClientServices::Connection()->m_accountExpansion);
    MapDifficultyRec* difficulty = GetMapDifficultyEntryByMapIdAndDifficulty(rec->m_mapID, rec->m_difficulty, nullptr);
    lua_pushstring(L, rec->m_name);
    lua_pushnumber(L, rec->m_typeID);
    lua_pushnumber(L, expansion ? expansion->m_hardLevelMin : rec->m_minLevel);
    lua_pushnumber(L, expansion ? expansion->m_hardLevelMax : rec->m_maxLevel);
    lua_pushnumber(L, rec->m_targetLevel);
    lua_pushnumber(L, expansion ? expansion->m_targetLevelMin : rec->m_targetLevelMin);
    lua_pushnumber(L, expansion ? expansion->m_targetLevelMax : rec->m_targetLevelMax);
    lua_pushnumber(L, rec->m_expansionLevel);
    lua_pushnumber(L, rec->m_groupID);
    lua_pushstring(L, rec->m_textureFilename);
    lua_pushnumber(L, rec->m_difficulty);

    if (difficulty) {
        lua_pushnumber(L, difficulty->m_maxPlayers);
    } else {
        lua_pushnil(L);
    }

    lua_pushstring(L, rec->m_description);
    lua_pushboolean(L, rec->m_flags & LFG_DUNGEON_FLAG_HOLIDAY);
    return 14;
}

// VERIFY: aa8994fc auto
// OFFSET: 0x00555590
static int32_t Script_GetLFGDungeonInfo(lua_State* L) {
    if (!lua_isnumber(L, 1)) {
        luaL_error(L, "Usage: GetLFGDungeonInfo(dungeonID)");
        return 0;
    }

    return PushDungeonInfo(L, lua_tointeger(L, 1));
}

// VERIFY: 70fc345d manual
// OFFSET: 0x00557480
static LFGDungeonEntry* FindPlayerDungeon(uint32_t slot) {
    if (!CGLookingForGroup::m_playerLockInfo.m_valid) {
        return nullptr;
    }

    for (LFGDungeonEntry* entry = CGLookingForGroup::m_playerLockInfo.m_dungeons.Head(); entry; entry = CGLookingForGroup::m_playerLockInfo.m_dungeons.Next(entry)) {
        if (entry->m_slot == slot) {
            return entry;
        }
    }

    return nullptr;
}

// VERIFY: 570d24db manual
// OFFSET: 0x00557930
static int32_t Script_GetLFDLockInfo(lua_State* L) {
    if (!lua_isnumber(L, 1) || !lua_isnumber(L, 2)) {
        luaL_error(L, "Usage: GetLFDLockInfo(dungeonID, playerIndex)");
        return 0;
    }

    int32_t dungeonID = lua_tointeger(L, 1);

    if (dungeonID < 0) {
        return 0;
    }

    int32_t playerIndex = lua_tointeger(L, 2);
    LFGLockInfo* info = nullptr;

    if (playerIndex == 1) {
        if (!CGLookingForGroup::m_playerLockInfo.m_valid) {
            return 0;
        }

        info = &CGLookingForGroup::m_playerLockInfo;
    } else {
        int32_t remaining = playerIndex - 1;

        if (!CGLookingForGroup::m_partyLockInfo.m_valid) {
            return 0;
        }

        for (LFGLockInfo* member = CGLookingForGroup::m_partyLockInfo.m_members.Head(); member; member = CGLookingForGroup::m_partyLockInfo.m_members.Next(member)) {
            if (!--remaining) {
                info = member;
            }
        }

        if (!info) {
            return 0;
        }
    }

    WOWGUID none = WOWGUID();
    NameCache* record = g_nameDBCache.GetRecord(info->m_guid.m_guid, none, nullptr, nullptr, false);
    const char* name = record ? record->m_name : FrameScript_GetText("UNKNOWN", -1, GENDER_NOT_APPLICABLE);
    lua_pushstring(L, name);

    for (LFGDungeonEntry* entry = info->m_dungeons.Head(); entry; entry = info->m_dungeons.Next(entry)) {
        if ((entry->m_slot & CGLookingForGroup::SLOT_PACKING::SLOT_DUNGEON_ID_MASK) == static_cast<uint32_t>(dungeonID)) {
            lua_pushnumber(L, entry->m_locked ? entry->m_lockReason : 0);
            return 2;
        }
    }

    lua_pushnumber(L, 0.0);
    return 2;
}

// VERIFY: 0c2da627 manual
// OFFSET: 0x00557AA0
static int32_t Script_GetLFGDungeonRewards(lua_State* L) {
    if (!lua_isnumber(L, 1)) {
        luaL_error(L, "Usage: GetLFGDungeonRewards(dungeonID)");
        return 0;
    }

    int32_t dungeonId = lua_tointeger(L, 1);
    LfgDungeonsRec* rec = g_lfgDungeonsDB.GetRecord(dungeonId);

    if (!rec) {
        return 0;
    }

    LFGDungeonEntry* entry = FindPlayerDungeon(dungeonId & CGLookingForGroup::SLOT_PACKING::SLOT_DUNGEON_ID_MASK | (rec->m_typeID << CGLookingForGroup::SLOT_PACKING::SLOT_TYPE_SHIFT));

    if (entry) {
        int32_t items = 0;

        for (LFGRewardItem* item = entry->m_rewards.Head(); item; item = entry->m_rewards.Next(item)) {
            items++;
        }

        lua_pushboolean(L, entry->m_rewardDone);
        lua_pushnumber(L, entry->m_baseMoney);
        lua_pushnumber(L, entry->m_variableMoney);
        lua_pushnumber(L, entry->m_baseXP);
        lua_pushnumber(L, entry->m_variableXP);
        lua_pushnumber(L, items);
    } else {
        lua_pushboolean(L, 0);
        lua_pushnumber(L, 0.0);
        lua_pushnumber(L, 0.0);
        lua_pushnumber(L, 0.0);
        lua_pushnumber(L, 0.0);
        lua_pushnumber(L, 0.0);
    }

    return 6;
}

// VERIFY: 399640cb manual
// OFFSET: 0x005555D0
static int32_t Script_GetLFGRandomDungeonInfo(lua_State* L) {
    if (!lua_isnumber(L, 1)) {
        luaL_error(L, "Usage: GetLFGRandomDungeonInfo(index)");
        return 0;
    }

    uint32_t index = lua_tointeger(L, 1) - 1;

    if (index >= CGLookingForGroup::m_randomDungeons.m_count) {
        return 0;
    }

    int32_t dungeonId = CGLookingForGroup::m_randomDungeons.m_data[index] & CGLookingForGroup::SLOT_PACKING::SLOT_DUNGEON_ID_MASK;
    lua_pushnumber(L, dungeonId);
    return PushDungeonInfo(L, dungeonId) + 1;
}

// VERIFY: f9d18845 auto
// OFFSET: 0x005595D0
static int32_t Script_ClearAllLFGDungeons(lua_State* L) {
    CGLookingForGroup::ClearDungeonList();
    return 0;
}

// VERIFY: 002364d9 auto
// OFFSET: 0x00559F50
static int32_t Script_SetLFGDungeon(lua_State* L) {
    if (!lua_isnumber(L, 1)) {
        luaL_error(L, "Usage: SetLFGDungeon(type)");
        return 0;
    }

    int32_t id = static_cast<int32_t>(lua_tonumber(L, 1));
    LfgDungeonsRec* rec = g_lfgDungeonsDB.GetRecord(id);

    if (rec) {
        CGLookingForGroup::SetLFGDungeon((id & CGLookingForGroup::SLOT_PACKING::SLOT_DUNGEON_ID_MASK) | (rec->m_typeID << CGLookingForGroup::SLOT_PACKING::SLOT_TYPE_SHIFT));
    }

    return 0;
}

// VERIFY: 3307daf9 auto
// OFFSET: 0x0055A040
static int32_t Script_IsLFGDungeonJoinable(lua_State* L) {
    if (!lua_isnumber(L, 1)) {
        luaL_error(L, "Usage: IsLFGDungeonJoinable(dungeonID)");
        return 0;
    }

    LfgDungeonsRec* rec = g_lfgDungeonsDB.GetRecord(lua_tointeger(L, 1));

    if (!rec) {
        return 0;
    }

    lua_pushboolean(L, CGLookingForGroup::IsSlotValidForAll(rec->m_id & CGLookingForGroup::SLOT_PACKING::SLOT_DUNGEON_ID_MASK | (rec->m_typeID << CGLookingForGroup::SLOT_PACKING::SLOT_TYPE_SHIFT)));
    return 1;
}

// VERIFY: 45eb8fb4 manual
// OFFSET: 0x005564D0
static int32_t Script_GetLFDChoiceCollapseState(lua_State* L) {
    if (lua_type(L, 1) != LUA_TTABLE && lua_type(L, 1) > LUA_TNIL) {
        luaL_error(L, "Usage: GetLFDChoiceCollapseState([table])");
        return 0;
    }

    if (lua_type(L, 1) == LUA_TTABLE) {
        luaL_checkstack(L, 3, "");
        lua_pushnil(L);

        while (lua_next(L, -2)) {
            lua_settop(L, -2);
            lua_pushvalue(L, -1);
            lua_pushnil(L);
            lua_rawset(L, 1);
        }

        lua_settop(L, 1);
    } else {
        lua_createtable(L, 0, 0);
    }

    uint32_t count;
    count = CGLookingForGroup::GetLFDChoiceCount();

    for (uint32_t i = 0; i < count; i++) {
        if (i >= CGLookingForGroup::GetLFDChoiceCount()) {
            STORM_ASSERT(!"This shouldn't happen...");
            continue;
        }

        const const CGLookingForGroup::LFGEntryInfo entry = CGLookingForGroup::GetLFDChoice(i);

        if (entry.m_id >= 0) {
            LfgDungeonsRec* rec = g_lfgDungeonsDB.GetRecord(entry.m_id);
            STORM_ASSERT(rec);
            lua_pushnumber(L, entry.m_id);
            uint32_t header = rec->m_groupID;
            bool collapsed = false;

            if (s_cvLfdCollapsedHeaders) {
                CVarArrayWrapper wrapper(s_cvLfdCollapsedHeaders);
                collapsed = wrapper.RawGetValue(header) != wrapper.GetDefaultValue();
            }

            lua_pushboolean(L, collapsed);
        } else {
            lua_pushnumber(L, entry.m_id);
            uint32_t header = -entry.m_id;

            if (s_cvLfdCollapsedHeaders) {
                CVarArrayWrapper wrapper(s_cvLfdCollapsedHeaders);
                lua_pushboolean(L, wrapper.RawGetValue(header) != wrapper.GetDefaultValue());
            } else {
                lua_pushboolean(L, 0);
            }
        }

        lua_settable(L, -3);
    }

    count = CGLookingForGroup::GetLFRChoiceCount();

    for (uint32_t i = 0; i < count; i++) {
        if (i >= CGLookingForGroup::GetLFRChoiceCount()) {
            STORM_ASSERT(!"This shouldn't happen...");
            continue;
        }

        const const CGLookingForGroup::LFGEntryInfo entry = CGLookingForGroup::GetLFRChoice(i);

        if (entry.m_id >= 0) {
            LfgDungeonsRec* rec = g_lfgDungeonsDB.GetRecord(entry.m_id);
            STORM_ASSERT(rec);
            lua_pushnumber(L, entry.m_id);
            uint32_t header = rec->m_groupID;
            bool collapsed = false;

            if (s_cvLfdCollapsedHeaders) {
                CVarArrayWrapper wrapper(s_cvLfdCollapsedHeaders);
                collapsed = wrapper.RawGetValue(header) != wrapper.GetDefaultValue();
            }

            lua_pushboolean(L, collapsed);
        } else {
            lua_pushnumber(L, entry.m_id);
            uint32_t header = -entry.m_id;

            if (s_cvLfdCollapsedHeaders) {
                CVarArrayWrapper wrapper(s_cvLfdCollapsedHeaders);
                lua_pushboolean(L, wrapper.RawGetValue(header) != wrapper.GetDefaultValue());
            } else {
                lua_pushboolean(L, 0);
            }
        }

        lua_settable(L, -3);
    }

    return 1;
}

// VERIFY: bf8c7985 auto
// OFFSET: 0x005567E0
static int32_t Script_GetLFDChoiceEnabledState(lua_State* L) {
    if (lua_type(L, 1) != LUA_TTABLE && lua_type(L, 1) > LUA_TNIL) {
        luaL_error(L, "Usage: GetLFDChoiceEnabledState([table])");
        return 0;
    }

    if (lua_type(L, 1) == LUA_TTABLE) {
        luaL_checkstack(L, 3, "");
        lua_pushnil(L);

        while (lua_next(L, -2)) {
            lua_settop(L, -2);
            lua_pushvalue(L, -1);
            lua_pushnil(L);
            lua_rawset(L, 1);
        }

        lua_settop(L, 1);
    } else {
        lua_createtable(L, 0, 0);
    }

    uint32_t count;
    count = CGLookingForGroup::GetLFDChoiceCount();

    for (uint32_t i = 0; i < count; i++) {
        if (i >= CGLookingForGroup::GetLFDChoiceCount()) {
            STORM_ASSERT(!"This shouldn't happen...");
            continue;
        }

        const const CGLookingForGroup::LFGEntryInfo entry = CGLookingForGroup::GetLFDChoice(i);

        if (entry.m_id <= 0 || !s_cvLfdSelectedDungeons) {
            continue;
        }

        CVarArrayWrapper wrapper(s_cvLfdSelectedDungeons);

        if (wrapper.RawGetValue(entry.m_id) != wrapper.GetDefaultValue()) {
            lua_pushnumber(L, entry.m_id);
            lua_pushboolean(L, 1);
            lua_settable(L, -3);
        }
    }

    count = CGLookingForGroup::GetLFRChoiceCount();

    for (uint32_t i = 0; i < count; i++) {
        if (i >= CGLookingForGroup::GetLFRChoiceCount()) {
            STORM_ASSERT(!"This shouldn't happen...");
            continue;
        }

        const const CGLookingForGroup::LFGEntryInfo entry = CGLookingForGroup::GetLFRChoice(i);

        if (entry.m_id <= 0 || !s_cvLfdSelectedDungeons) {
            continue;
        }

        CVarArrayWrapper wrapper(s_cvLfdSelectedDungeons);

        if (wrapper.RawGetValue(entry.m_id) != wrapper.GetDefaultValue()) {
            lua_pushnumber(L, entry.m_id);
            lua_pushboolean(L, 1);
            lua_settable(L, -3);
        }
    }

    return 1;
}

// VERIFY: 8b0db2c1 auto
// OFFSET: 0x005569D0
static int32_t Script_RequestLFDPlayerLockInfo(lua_State* L) {
    if (++s_playerLockRequests > 2) {
        double now = OsGetAsyncTimeSec();

        if (now - s_playerLockRequestTime >= 10.0) {
            s_playerLockRequestTime = static_cast<float>(now);
            s_playerLockRequests = 0;
        } else if (s_playerLockRequests > 2) {
            lua_pushboolean(L, 0);
            return 1;
        }
    }

    CGLookingForGroup::RequestLFGPlayerInfo();
    lua_pushboolean(L, 1);
    return 1;
}

// VERIFY: 09eb253b auto
// OFFSET: 0x00556A50
static int32_t Script_RequestLFDPartyLockInfo(lua_State* L) {
    if (++s_partyLockRequests > 2) {
        double now = OsGetAsyncTimeSec();

        if (now - s_partyLockRequestTime >= 10.0) {
            s_partyLockRequestTime = static_cast<float>(now);
            s_partyLockRequests = 0;
        } else if (s_partyLockRequests > 2) {
            lua_pushboolean(L, 0);
            return 1;
        }
    }

    CGLookingForGroup::RequestLFGPartyInfo();
    lua_pushboolean(L, 1);
    return 1;
}

// VERIFY: eaa7e759 auto
// OFFSET: 0x00553F50
static int32_t Script_SetLFGComment(lua_State* L) {
    const char* comment = nullptr;

    if (lua_isstring(L, 1)) {
        comment = lua_tolstring(L, 1, nullptr);
    }

    CGLookingForGroup::SetLFGComment(comment);
    return 0;
}

// VERIFY: 44f6b8fc manual
// OFFSET: 0x00555760
static int32_t Script_UnitHasLFGRandomCooldown(lua_State* L) {
    if (!lua_isstring(L, 1)) {
        luaL_error(L, "Usage: UnitHasLFGRandomCooldown(\"unit\")");
        return 0;
    }

    WOWGUID guid = GetGuidByKeyword(lua_tolstring(L, 1, nullptr));

    if (!guid) {
        return 0;
    }

    CGUnit_C* unit = static_cast<CGUnit_C*>(ClntObjMgrObjectPtr(guid, TYPE_UNIT, __FILE__, __LINE__));

    if (unit) {
        lua_pushboolean(L, unit->HasAuraBySpellId(SPELL_ID_DUNGEON_COOLDOWN));
        return 1;
    }

    CGPartyMemberState* state = CGPartyMemberStateRepository::GetState(guid);

    if (!state) {
        return 0;
    }

    for (int32_t i = 0; i < MAX_PARTY_MEMBER_AURAS; i++) {
        if (state->m_auras[i] == SPELL_ID_DUNGEON_COOLDOWN) {
            lua_pushboolean(L, 1);
            return 1;
        }
    }

    lua_pushboolean(L, 0);
    return 1;
}

// VERIFY: d2f5b8c5 manual
// OFFSET: 0x00555840
static int32_t Script_UnitHasLFGDeserter(lua_State* L) {
    if (!lua_isstring(L, 1)) {
        luaL_error(L, "Usage: UnitHasLFGDeserter(\"unit\")");
        return 0;
    }

    WOWGUID guid = GetGuidByKeyword(lua_tolstring(L, 1, nullptr));

    if (!guid) {
        return 0;
    }

    CGUnit_C* unit = static_cast<CGUnit_C*>(ClntObjMgrObjectPtr(guid, TYPE_UNIT, __FILE__, __LINE__));

    if (unit) {
        lua_pushboolean(L, unit->HasAuraBySpellId(SPELL_ID_DUNGEON_DESERTER));
        return 1;
    }

    CGPartyMemberState* state = CGPartyMemberStateRepository::GetState(guid);

    if (!state) {
        return 0;
    }

    for (int32_t i = 0; i < MAX_PARTY_MEMBER_AURAS; i++) {
        if (state->m_auras[i] == SPELL_ID_DUNGEON_DESERTER) {
            lua_pushboolean(L, 1);
            return 1;
        }
    }

    lua_pushboolean(L, 0);
    return 1;
}

// VERIFY: a86675b0 auto
// OFFSET: 0x005594E0
static int32_t Script_SearchLFGLeave(lua_State* L) {
    if (CGGameUI::CanPerformAction(UI_ACTION::UI_ACTION_LFG)) {
        CGLookingForGroup::LeaveLFGSearch();
    }

    return 0;
}

// STATIC: 0x00ACDD54
static int32_t s_roleCheckCount = 2;

// STATIC: 0x00BEABAC
static float s_roleCheckTime;

// STATIC: 0x00ACDD68
static int32_t s_teleportCount = 2;

// STATIC: 0x00BEABC0
static float s_teleportTime;

// VERIFY: c5cfe210 manual
// OFFSET: 0x005529E0
static int32_t AddLFGPlayerInfo(lua_State* L, LFGListPlayer* player) {
    if (player) {
        lua_pushboolean(L, player->roles & ROLE_FLAGS::LEADER);
        lua_pushboolean(L, player->roles & ROLE_FLAGS::TANK);
        lua_pushboolean(L, player->roles & ROLE_FLAGS::HEALER);
        lua_pushboolean(L, player->roles & ROLE_FLAGS::DAMAGER);
        lua_pushnumber(L, player->unk_0064);
        lua_pushnumber(L, player->talents[0]);
        lua_pushnumber(L, player->talents[1]);
        lua_pushnumber(L, player->talents[2]);
        lua_pushboolean(L, player->leader);
        lua_pushnumber(L, player->armor);
        lua_pushnumber(L, player->spellDamage);
        lua_pushnumber(L, player->spellHeal);
        lua_pushnumber(L, player->critMelee);
        lua_pushnumber(L, player->critRanged);
        lua_pushnumber(L, player->critSpell);
        lua_pushnumber(L, player->mp5);
        lua_pushnumber(L, player->mp5Combat);
        lua_pushnumber(L, player->attackPower);
        lua_pushnumber(L, player->agility);
        lua_pushnumber(L, player->maxHealth);
        lua_pushnumber(L, player->maxMana);
        lua_pushnumber(L, player->avgItemLevel);
        lua_pushnumber(L, player->defenseSkill);
        lua_pushnumber(L, player->dodge);
        lua_pushnumber(L, player->block);
        lua_pushnumber(L, player->parry);
        lua_pushnumber(L, player->haste);
        lua_pushnumber(L, player->expertise);
    } else {
        lua_pushnil(L);
        lua_pushnil(L);
        lua_pushnil(L);
        lua_pushnil(L);
        lua_pushnil(L);
        lua_pushnil(L);
        lua_pushnil(L);
        lua_pushnil(L);
        lua_pushboolean(L, 0);
        lua_pushnil(L);
        lua_pushnil(L);
        lua_pushnil(L);
        lua_pushnil(L);
        lua_pushnil(L);
        lua_pushnil(L);
        lua_pushnil(L);
        lua_pushnil(L);
        lua_pushnil(L);
        lua_pushnil(L);
        lua_pushnil(L);
        lua_pushnil(L);
        lua_pushnil(L);
        lua_pushnil(L);
        lua_pushnil(L);
        lua_pushnil(L);
        lua_pushnil(L);
        lua_pushnil(L);
        lua_pushnil(L);
    }

    return 28;
}

// VERIFY: 4b03e77f auto
// OFFSET: 0x00553110
static int32_t Script_GetLFGProposalMember(lua_State* L) {
    return CGLookingForGroup::GetLFGProposalMember(L);
}

// VERIFY: eec094ff manual
// OFFSET: 0x00553530
static bool GetLFGInfoByIndex(uint32_t index, LFGListParty** party, LFGListPlayer** player) {
    LFGLIST* list = &CGLookingForGroup::m_searchResults;

    if (CGLookingForGroup::m_listPlayersFirst) {
        if (index < list->GetPlayerCount()) {
            *party = nullptr;
            *player = list->GetPlayer(index);
            return true;
        }

        if (index - list->GetPlayerCount() < list->GetPartyCount()) {
            LFGListParty* entry = list->GetParty(index - list->GetPlayerCount());
            *party = entry;
            *player = entry ? entry->GetLeader() : nullptr;
            return true;
        }

        return false;
    }

    if (index >= list->GetPartyCount()) {
        if (index - list->GetPartyCount() < list->GetPlayerCount()) {
            *party = nullptr;
            *player = list->GetPlayer(index - list->GetPartyCount());
            return true;
        }

        return false;
    }

    LFGListParty* entry = list->GetParty(index);
    *party = entry;
    *player = entry ? entry->GetLeader() : nullptr;
    return true;
}

// VERIFY: c52dfe5b manual
// OFFSET: 0x00553C30
static int32_t Script_SearchLFGGetEncounterResults(lua_State* L) {
    if (!lua_isnumber(L, 1) || !lua_isnumber(L, 2)) {
        luaL_error(L, "Usage: SearchLFGGetEncounterResults(index, encounterIndex)");
        return 0;
    }

    LfgDungeonsRec* rec = g_lfgDungeonsDB.GetRecord(CGLookingForGroup::m_searchResults.m_lfgID & CGLookingForGroup::SLOT_PACKING::SLOT_DUNGEON_ID_MASK);

    if (!rec) {
        return 0;
    }

    int32_t index = static_cast<int32_t>(lua_tonumber(L, 1));
    double encounter = lua_tonumber(L, 2);
    LFGListPlayer* player = nullptr;
    LFGListParty* party = nullptr;

    if (!GetLFGInfoByIndex(index - 1, &party, &player)) {
        return 0;
    }

    if (!player) {
        return PushDungeonEncounterInfo(L, 0, 0, 0, 0);
    }

    uint32_t mask = party ? party->encounterMask : player->encounterMask;
    return PushDungeonEncounterInfo(L, rec->m_mapID, rec->m_difficulty, static_cast<int32_t>(encounter - 1.0), mask);
}

// VERIFY: f272c3fa manual
// OFFSET: 0x00553E20
static int32_t Script_CompleteLFGRoleCheck(lua_State* L) {
    if (++s_roleCheckCount > 2) {
        float now = OsGetAsyncTimeSec();

        if (now - s_roleCheckTime < 10.0) {
            if (s_roleCheckCount > 2) {
                return 0;
            }
        } else {
            s_roleCheckTime = now;
            s_roleCheckCount = 0;
        }
    }

    if (!s_cvLfgSelectedRoles) {
        return 0;
    }

    ROLE_FLAGS roles = ROLE_FLAGS::NONE;

    if (StringToBOOL(L, 1, 0)) {
        roles = FilterRolesByClass(static_cast<ROLE_FLAGS_8>(s_cvLfgSelectedRoles->m_intValue));

        if (!(roles & ROLE_FLAGS::COMBAT_ROLES)) {
            CGGameUI::DisplayError(ERR_LFG_NO_ROLES_SELECTED);
            lua_pushboolean(L, 0);
            return 1;
        }
    }

    CDataStore msg;
    msg.Put(static_cast<uint32_t>(CMSG_LFG_SET_ROLES));
    msg.Put(static_cast<uint8_t>(roles));
    msg.Finalize();
    ClientServices::Send2(&msg);
    lua_pushboolean(L, 1);
    return 1;
}

// VERIFY: c34393b3 auto
// OFFSET: 0x00554160
static int32_t Script_LeaveLFG(lua_State* L) {
    CGLookingForGroup::LeaveLFG();
    return 0;
}

// VERIFY: 3b50b521 auto
// OFFSET: 0x00554440
static int32_t Script_GetLFGProposalEncounter(lua_State* L) {
    return CGLookingForGroup::GetLFGProposalEncounter(L);
}

// VERIFY: e41907d8 auto
// OFFSET: 0x005545E0
static int32_t Script_AcceptProposal(lua_State* L) {
    if (CGGameUI::CanPerformAction(UI_ACTION::UI_ACTION_LFG)) {
        CGLookingForGroup::ProposalResponse(true);
    }

    return 0;
}

// VERIFY: e3b26d99 auto
// OFFSET: 0x00554600
static int32_t Script_RejectProposal(lua_State* L) {
    CGLookingForGroup::ProposalResponse(false);
    return 0;
}

// VERIFY: dc7cb7a4 auto
// OFFSET: 0x005548E0
static int32_t Script_GetLFGRoleUpdateMember(lua_State* L) {
    return CGLookingForGroup::GetLFGRoleUpdateMember(L);
}

// VERIFY: a316c04f auto
// OFFSET: 0x00554A50
static int32_t Script_SetLFGBootVote(lua_State* L) {
    return CGLookingForGroup::SetLFGBootVote(L);
}

// VERIFY: 4d375cba auto
// OFFSET: 0x00554BD0
static int32_t Script_GetLFGBootProposal(lua_State* L) {
    return CGLookingForGroup::GetLFGBootProposal(L);
}

// VERIFY: 679121ab auto
// OFFSET: 0x00555660
static int32_t Script_IsInLFGDungeon(lua_State* L) {
    if (!CGPartyInfo::m_lfgSlot) {
        return 0;
    }

    LfgDungeonsRec* rec = g_lfgDungeonsDB.GetRecord(CGPartyInfo::m_lfgSlot & CGLookingForGroup::SLOT_PACKING::SLOT_DUNGEON_ID_MASK);

    if (!rec) {
        return 0;
    }

    lua_pushboolean(L, rec->m_mapID == CGGameUI::m_iCurrentMapID && rec->m_difficulty == static_cast<int32_t>(CGGameUI::GetInstanceDifficulty()));
    return 1;
}

// VERIFY: ef0b4eac auto
// OFFSET: 0x00555FD0
static int32_t Script_SearchLFGGetResults(lua_State* L) {
    if (!lua_isnumber(L, 1)) {
        luaL_error(L, "Usage: SearchLFGGetResults(index)");
        return 0;
    }

    uint32_t index = static_cast<uint32_t>(lua_tointeger(L, 1)) - 1;
    LfgDungeonsRec* rec = g_lfgDungeonsDB.GetRecord(CGLookingForGroup::m_searchResults.m_lfgID & CGLookingForGroup::SLOT_PACKING::SLOT_DUNGEON_ID_MASK);

    if (!rec) {
        return 0;
    }

    LFGListPlayer* player = nullptr;
    LFGListParty* party = nullptr;

    if (!GetLFGInfoByIndex(index, &party, &player) || !player) {
        return 0;
    }

    NameCache* name = g_nameDBCache.GetRecord(player->m_key.m_guid.m_guid, WOWGUID(), nullptr, nullptr, false);
    lua_pushstring(L, name ? name->m_name : FrameScript_GetText("UNKNOWN", -1, GENDER_NOT_APPLICABLE));
    lua_pushnumber(L, player->level);
    AreaTableRec* area = g_areaTableDB.GetRecord(player->areaID);
    lua_pushstring(L, area ? area->m_AreaName_lang : FrameScript_GetText("UNKNOWN", -1, GENDER_NOT_APPLICABLE));
    const char* className;

    if (name && (className = CGUnit_C::GetDisplayClassName(nullptr, name))) {
        lua_pushstring(L, className);
    } else {
        lua_pushstring(L, FrameScript_GetText("UNKNOWN", -1, GENDER_NOT_APPLICABLE));
    }

    char comment[256];

    if (party) {
        SStrCopy(comment, party->comment, STORM_MAX_STR);
    } else {
        SStrCopy(comment, player->comment, STORM_MAX_STR);
    }

    ProfanityFilter(comment, false, false);
    lua_pushstring(L, comment);
    lua_pushnumber(L, party ? party->GetNumMembers() : 0);
    lua_pushboolean(L, player->status != 0);
    ChrClassesRec* classRec;

    if (name && (classRec = g_chrClassesDB.GetRecord(name->m_class)) && classRec->m_filename) {
        lua_pushstring(L, classRec->m_filename);
    } else {
        lua_pushnil(L);
    }

    uint32_t mask = party ? party->encounterMask : player->encounterMask;
    uint32_t total = 0;
    uint32_t completed = 0;
    DungeonEncounterCountMatchingRows(rec->m_mapID, rec->m_difficulty, mask, &total, &completed);
    lua_pushnumber(L, total);
    lua_pushnumber(L, completed);
    return AddLFGPlayerInfo(L, player) + 10;
}

// VERIFY: ae53c1d8 manual
// OFFSET: 0x00556280
static int32_t Script_SearchLFGGetPartyResults(lua_State* L) {
    if (!lua_isnumber(L, 1) || !lua_isnumber(L, 2)) {
        luaL_error(L, "Usage: SearchLFGGetPartyResults(index, partyIndex)");
        return 0;
    }

    int32_t index = static_cast<int32_t>(lua_tonumber(L, 1)) - 1;
    int32_t partyIndex = static_cast<int32_t>(lua_tonumber(L, 2)) - 1;
    LFGListParty* party = nullptr;
    LFGListPlayer* leader;

    if (!GetLFGInfoByIndex(index, &party, &leader)) {
        return 0;
    }

    LFGListPlayer* player;
    NameCache* name;

    if (party && (player = party->GetMember(partyIndex)) && (name = g_nameDBCache.GetRecord(player->m_key.m_guid.m_guid, WOWGUID(), nullptr, nullptr, false))) {
        lua_pushstring(L, name->m_name);
        lua_pushnumber(L, player->level);

        if (FriendList::s_friendList->IsIgnored(player->m_key.m_guid, true)) {
            lua_pushstring(L, "ignored");
        } else if (FriendList::s_friendList->IsFriend(player->m_key.m_guid)) {
            lua_pushstring(L, "friend");
        } else {
            lua_pushnil(L);
        }

        const char* className = CGUnit_C::GetDisplayClassName(nullptr, name);
        lua_pushstring(L, className ? className : "");
        AreaTableRec* area = g_areaTableDB.GetRecord(player->areaID);
        lua_pushstring(L, area ? area->m_AreaName_lang : FrameScript_GetText("UNKNOWN", -1, GENDER_NOT_APPLICABLE));
        char comment[256];
        SStrCopy(comment, player->comment, STORM_MAX_STR);
        ProfanityFilter(comment, false, false);
        lua_pushstring(L, comment);
        return AddLFGPlayerInfo(L, player) + 6;
    }

    lua_pushnil(L);
    lua_pushstring(L, "");
    lua_pushnil(L);
    lua_pushnil(L);
    lua_pushnil(L);
    return AddLFGPlayerInfo(L, nullptr) + 5;
}

// VERIFY: 1994e414 auto
// OFFSET: 0x00556AD0
static int32_t Script_SetLFGHeaderCollapsed(lua_State* L) {
    if (!lua_isnumber(L, 1)) {
        luaL_error(L, "Usage: SetLFGHeaderCollapsed(headerID, isCollapsed)");
        return 0;
    }

    int32_t header = static_cast<int32_t>(lua_tonumber(L, 1));
    int32_t collapsed = StringToBOOL(L, 2, 0);

    if (header < 0 && g_lfgDungeonGroupDB.GetRecord(-header)) {
        CGLookingForGroup::SetHeaderCollapsed(-header, collapsed != 0);
    }

    return 0;
}

// VERIFY: 28acc2e2 auto
// OFFSET: 0x00556B60
static int32_t Script_SetLFGDungeonEnabled(lua_State* L) {
    if (!lua_isnumber(L, 1)) {
        luaL_error(L, "Usage: SetLFGDungeonEnabled(dungeonID, isEnabled)");
        return 0;
    }

    int32_t dungeon = static_cast<int32_t>(lua_tonumber(L, 1));
    int32_t enabled = StringToBOOL(L, 2, 1);

    if (dungeon > 0) {
        CGLookingForGroup::SetDungeonEnabled(dungeon, enabled != 0);
    }

    return 0;
}

// VERIFY: d43adb8c manual
// OFFSET: 0x00556BC0
static int32_t Script_LFGTeleport(lua_State* L) {
    CGPlayer_C* player = ClntObjMgrGetActivePlayerObj();

    if (!player) {
        return 0;
    }

    if (++s_teleportCount > 2) {
        float now = OsGetAsyncTimeSec();

        if (now - s_teleportTime < 10.0) {
            if (s_teleportCount > 2) {
                lua_pushboolean(L, 0);
                return 1;
            }
        } else {
            s_teleportTime = now;
            s_teleportCount = 0;
        }
    }

    if (player->IsInCombat()) {
        CGGameUI::DisplayError(ERR_NOT_IN_COMBAT);
        lua_pushboolean(L, 0);
        return 1;
    }

    if (player->IsDeadOrGhost()) {
        CGGameUI::DisplayError(ERR_PLAYER_DEAD);
        lua_pushboolean(L, 0);
        return 1;
    }

    if (player->m_movement->m_flags & MOVEMENTFLAG_FALLING) {
        CGGameUI::DisplayError(ERR_NOT_WHILE_FALLING);
        lua_pushboolean(L, 0);
        return 1;
    }

    if (IsOnTransport(player)) {
        CGGameUI::DisplayError(ERR_CLIENT_LOCKED_OUT);
        lua_pushboolean(L, 0);
        return 1;
    }

    MirrorTimerInfo* timer = CGGameUI::MirrorTimerGetInfo(0);

    if (timer && timer->m_scale < 0) {
        CGGameUI::DisplayError(ERR_NOT_WHILE_FATIGUED);
        lua_pushboolean(L, 0);
        return 1;
    }

    int32_t out = StringToBOOL(L, 1, 0);
    CDataStore msg;
    msg.Put(static_cast<uint32_t>(CMSG_LFG_TELEPORT));
    msg.Put(static_cast<uint8_t>(out != 0));
    msg.Finalize();
    ClientServices::Send2(&msg);
    lua_pushboolean(L, 1);
    return 1;
}

// VERIFY: edcce8b9 auto
// OFFSET: 0x00557D60
static int32_t Script_GetLFGDungeonRewardLink(lua_State* L) {
    if (!lua_isnumber(L, 1) || !lua_isnumber(L, 2)) {
        luaL_error(L, "Usage: GetLFGDungeonRewardLink(dungeonID, lootIndex)");
        return 0;
    }

    uint32_t slot = (lua_tointeger(L, 1) & CGLookingForGroup::SLOT_PACKING::SLOT_DUNGEON_ID_MASK) | (CGLookingForGroup::DUNGEON_TYPE::LFG_TYPE_RANDOM_DUNGEON << CGLookingForGroup::SLOT_PACKING::SLOT_TYPE_SHIFT);
    int32_t index = lua_tointeger(L, 2) - 1;
    LFGRewardItem* item = CGLookingForGroup::GetDungeonRewardItem(slot, index);

    if (!item) {
        return 0;
    }

    ItemStats_C* stats = g_itemDBCache.GetRecord(item->m_itemID, WOWGUID(), nullptr, nullptr, false);

    if (!stats) {
        return 0;
    }

    lua_pushstring(L, CGTooltip::GetItemHyperlinkString(item->m_itemID, stats->m_quality, 0, 0, 0));
    return 1;
}

// VERIFY: b739931e auto
// OFFSET: 0x00559400
static int32_t Script_SearchLFGJoin(lua_State* L) {
    if (!lua_isnumber(L, 1) || !lua_isnumber(L, 2)) {
        luaL_error(L, "Usage: SearchLFGJoin(typeID, lfgID)");
        return 0;
    }

    if (!CGGameUI::CanPerformAction(UI_ACTION::UI_ACTION_LFG)) {
        return 0;
    }

    int32_t type = static_cast<int32_t>(lua_tonumber(L, 1));
    int32_t id = static_cast<int32_t>(lua_tonumber(L, 2));

    if (type < 7 && g_lfgDungeonsDB.GetRecord(id)) {
        CGLookingForGroup::JoinLFGSearch((type << CGLookingForGroup::SLOT_PACKING::SLOT_TYPE_SHIFT) | (id & CGLookingForGroup::SLOT_PACKING::SLOT_DUNGEON_ID_MASK));
    }

    return 0;
}

// VERIFY: 72f2ad5b auto
// OFFSET: 0x00559500
static int32_t Script_ClearLFGDungeon(lua_State* L) {
    if (!lua_isnumber(L, 1) && !lua_isnumber(L, 2)) {
        luaL_error(L, "Usage: ClearLFGDungeon(type, id)");
        return 0;
    }

    uint32_t type = static_cast<uint32_t>(lua_tonumber(L, 1));
    int32_t id = static_cast<int32_t>(lua_tonumber(L, 2));

    if (type < 7 && g_lfgDungeonsDB.GetRecord(id)) {
        CGLookingForGroup::ClearLFGDungeon((type << CGLookingForGroup::SLOT_PACKING::SLOT_TYPE_SHIFT) | (id & CGLookingForGroup::SLOT_PACKING::SLOT_DUNGEON_ID_MASK));
    }

    return 0;
}

// VERIFY: ce8b2ea6 manual
// OFFSET: 0x00559FF0
static int32_t Script_GetLastQueueStatusIndex(lua_State* L) {
    if (CGLookingForGroup::GetQueueStatusIndex() < 0) {
        lua_pushnil(L);
    } else {
        lua_pushnumber(L, CGLookingForGroup::GetQueueStatusIndex() + 1);
    }

    return 1;
}

// VERIFY: bf1376c8 auto
// OFFSET: 0x0055A0C0
static int32_t Script_PartyLFGStartBackfill(lua_State* L) {
    if (!s_cvLfgSelectedRoles || !(s_cvLfgSelectedRoles->m_intValue & ~ROLE_FLAGS::LEADER)) {
        CGGameUI::DisplayError(ERR_LFG_NO_ROLES_SELECTED);
        return 0;
    }

    if (!CGPartyInfo::m_realNumMembers || CGPartyInfo::m_realNumMembers >= CGPartyInfo::MAX_PARTY_MEMBERS || !CGPartyInfo::m_lfgSlot || (CGPartyInfo::m_playerLFGFlags & CGPartyInfo::LFG_FLAGS::LFG_FLAG_DUNGEON_COMPLETE)) {
        return 0;
    }

    CGLookingForGroup::ClearDungeonList();
    CGLookingForGroup::SetLFGDungeon(CGPartyInfo::m_lfgSlot);
    CGLookingForGroup::JoinLFG();
    lua_pushboolean(L, 1);
    return 1;
}

// VERIFY: 2f1b3eba auto
// OFFSET: 0x0055D280
static int32_t Script_RefreshLFGList(lua_State* L) {
    CGLookingForGroup::m_searchResults.Copy(CGLookingForGroup::m_prevSearchResults);
    FrameScript_SignalEvent(SCRIPT_EVENT_UPDATE_LFG_LIST, nullptr);
    return 0;
}

// VERIFY: b5d518ff manual
// OFFSET: 0x0055D2B0
static int32_t Script_SearchLFGSort(lua_State* L) {
    if (!lua_isstring(L, 1)) {
        luaL_error(L, "Usage: SearchLFGSort(\"type\")");
        return 0;
    }

    CGLookingForGroup::SORT_COLUMN type = CGLookingForGroup::SORT_COLUMN::NAME;
    const char* name = lua_tolstring(L, 1, nullptr);

    if (!SStrCmpI(name, "group", STORM_MAX_STR)) {
        CGLookingForGroup::m_listPlayersFirst = !CGLookingForGroup::m_listPlayersFirst;
        FrameScript_SignalEvent(SCRIPT_EVENT_UPDATE_LFG_LIST, nullptr);
        return 0;
    }

    if (!SStrCmpI(name, "name", STORM_MAX_STR)) {
        type = CGLookingForGroup::SORT_COLUMN::NAME;
    } else if (!SStrCmpI(name, "level", STORM_MAX_STR)) {
        type = CGLookingForGroup::SORT_COLUMN::LEVEL;
    } else if (!SStrCmpI(name, "class", STORM_MAX_STR)) {
        type = CGLookingForGroup::SORT_COLUMN::CLASS;
    } else if (!SStrCmpI(name, "zone", STORM_MAX_STR)) {
        type = CGLookingForGroup::SORT_COLUMN::ZONE;
    } else if (!SStrCmpI(name, "tank", STORM_MAX_STR)) {
        type = CGLookingForGroup::SORT_COLUMN::TANK_ROLE;
    } else if (!SStrCmpI(name, "healer", STORM_MAX_STR)) {
        type = CGLookingForGroup::SORT_COLUMN::HEALER_ROLE;
    } else if (!SStrCmpI(name, "damage", STORM_MAX_STR)) {
        type = CGLookingForGroup::SORT_COLUMN::DAMAGE_ROLE;
    }

    int32_t index = 0;

    while (CGLookingForGroup::m_sortColumns[index].m_id != type) {
        if (++index >= CGLookingForGroup::SORT_COLUMN::NUM_SORT_COLUMNS) {
            CGLookingForGroup::ResortLFGLists();
            return 0;
        }
    }

    int32_t order = CGLookingForGroup::m_sortColumns[index].m_order;

    if (!index) {
        order = !order;
    }

    for (int32_t i = index; i > 0; i--) {
        CGLookingForGroup::m_sortColumns[i] = CGLookingForGroup::m_sortColumns[i - 1];
    }

    CGLookingForGroup::m_sortColumns[0].m_id = type;
    CGLookingForGroup::m_sortColumns[0].m_order = order;
    CGLookingForGroup::ResortLFGLists();
    return 0;
}

// STATIC: 0x00ACD668
static FrameScript_Method s_ScriptFunctions[] = {
    { "SetLFGDungeon", &Script_SetLFGDungeon },
    { "ClearLFGDungeon", &Script_ClearLFGDungeon },
    { "ClearAllLFGDungeons", &Script_ClearAllLFGDungeons },
    { "GetLFGInfoLocal", &Script_GetLFGInfoLocal },
    { "GetLFGInfoServer", &Script_GetLFGInfoServer },
    { "GetLFGQueuedList", &Script_GetLFGQueuedList },
    { "SetLFGComment", &Script_SetLFGComment },
    { "LFGTeleport", &Script_LFGTeleport },
    { "JoinLFG", &Script_JoinLFG },
    { "LeaveLFG", &Script_LeaveLFG },
    { "RefreshLFGList", &Script_RefreshLFGList },
    { "SearchLFGJoin", &Script_SearchLFGJoin },
    { "SearchLFGGetJoinedID", &Script_SearchLFGGetJoinedID },
    { "SearchLFGLeave", &Script_SearchLFGLeave },
    { "SearchLFGGetNumResults", &Script_SearchLFGGetNumResults },
    { "SearchLFGGetResults", &Script_SearchLFGGetResults },
    { "SearchLFGGetEncounterResults", &Script_SearchLFGGetEncounterResults },
    { "SearchLFGGetPartyResults", &Script_SearchLFGGetPartyResults },
    { "SearchLFGSort", &Script_SearchLFGSort },
    { "GetLFGTypes", &Script_GetLFGTypes },
    { "GetLFGRoleUpdate", &Script_GetLFGRoleUpdate },
    { "GetLFGRoleUpdateSlot", &Script_GetLFGRoleUpdateSlot },
    { "GetLFGRoleUpdateMember", &Script_GetLFGRoleUpdateMember },
    { "GetLFGRoles", &Script_GetLFGRoles },
    { "SetLFGRoles", &Script_SetLFGRoles },
    { "CompleteLFGRoleCheck", &Script_CompleteLFGRoleCheck },
    { "GetLFGProposal", &Script_GetLFGProposal },
    { "GetLFGProposalMember", &Script_GetLFGProposalMember },
    { "GetLFGProposalEncounter", &Script_GetLFGProposalEncounter },
    { "AcceptProposal", &Script_AcceptProposal },
    { "RejectProposal", &Script_RejectProposal },
    { "GetLFGBootProposal", &Script_GetLFGBootProposal },
    { "SetLFGBootVote", &Script_SetLFGBootVote },
    { "GetLFGQueueStats", &Script_GetLFGQueueStats },
    { "GetLastQueueStatusIndex", &Script_GetLastQueueStatusIndex },
    { "GetLFGDungeonInfo", &Script_GetLFGDungeonInfo },
    { "GetLFGRandomDungeonInfo", &Script_GetLFGRandomDungeonInfo },
    { "IsLFGDungeonJoinable", &Script_IsLFGDungeonJoinable },
    { "SetLFGHeaderCollapsed", &Script_SetLFGHeaderCollapsed },
    { "SetLFGDungeonEnabled", &Script_SetLFGDungeonEnabled },
    { "GetLFGCompletionReward", &Script_GetLFGCompletionReward },
    { "GetLFGCompletionRewardItem", &Script_GetLFGCompletionRewardItem },
    { "IsInLFGDungeon", &Script_IsInLFGDungeon },
    { "CanPartyLFGBackfill", &Script_CanPartyLFGBackfill },
    { "GetPartyLFGBackfillInfo", &Script_GetPartyLFGBackfillInfo },
    { "PartyLFGStartBackfill", &Script_PartyLFGStartBackfill },
    { "GetLFGRandomCooldownExpiration", &Script_GetLFGRandomCooldownExpiration },
    { "UnitHasLFGRandomCooldown", &Script_UnitHasLFGRandomCooldown },
    { "GetLFGDeserterExpiration", &Script_GetLFGDeserterExpiration },
    { "UnitHasLFGDeserter", &Script_UnitHasLFGDeserter },
    { "GetAvailableRoles", &Script_GetAvailableRoles },
    { "GetLFDChoiceOrder", &Script_GetLFDChoiceOrder },
    { "GetLFDChoiceInfo", &Script_GetLFDChoiceInfo },
    { "GetLFDChoiceCollapseState", &Script_GetLFDChoiceCollapseState },
    { "GetLFDChoiceEnabledState", &Script_GetLFDChoiceEnabledState },
    { "GetLFDChoiceLockedState", &Script_GetLFDChoiceLockedState },
    { "GetLFDLockPlayerCount", &Script_GetLFDLockPlayerCount },
    { "GetLFDLockInfo", &Script_GetLFDLockInfo },
    { "RequestLFDPlayerLockInfo", &Script_RequestLFDPlayerLockInfo },
    { "RequestLFDPartyLockInfo", &Script_RequestLFDPartyLockInfo },
    { "GetNumRandomDungeons", &Script_GetNumRandomDungeons },
    { "GetLFGDungeonRewards", &Script_GetLFGDungeonRewards },
    { "GetLFGDungeonRewardInfo", &Script_GetLFGDungeonRewardInfo },
    { "GetLFGDungeonRewardLink", &Script_GetLFGDungeonRewardLink },
    { "GetRandomDungeonBestChoice", &Script_GetRandomDungeonBestChoice },
    { "GetLFRChoiceOrder", &Script_GetLFRChoiceOrder },
    { "IsListedInLFR", &Script_IsListedInLFR },
};

// VERIFY: cc0f9700 auto
// OFFSET: 0x005531D0
void LookingForGroupRegisterScriptFunctions() {
    for (uint32_t i = 0; i < sizeof(s_ScriptFunctions) / sizeof(s_ScriptFunctions[0]); i++) {
        FrameScript_RegisterFunction(s_ScriptFunctions[i].name, s_ScriptFunctions[i].method);
    }
}

// VERIFY: 12e270a0 auto
// OFFSET: 0x00553200
void LookingForGroupUnregisterScriptFunctions() {
    for (uint32_t i = 0; i < sizeof(s_ScriptFunctions) / sizeof(s_ScriptFunctions[0]); i++) {
        FrameScript_UnregisterFunction(s_ScriptFunctions[i].name);
    }
}

// STATIC: 0x00A394B0
static const ROLE_FLAGS_8 s_classRoles[NUM_CLASSES] = {
    static_cast<ROLE_FLAGS_8>(LEADER | TANK | DAMAGER),          // CLASS_WARRIOR
    static_cast<ROLE_FLAGS_8>(LEADER | TANK | HEALER | DAMAGER), // CLASS_PALADIN
    static_cast<ROLE_FLAGS_8>(LEADER | DAMAGER),                 // CLASS_HUNTER
    static_cast<ROLE_FLAGS_8>(LEADER | DAMAGER),                 // CLASS_ROGUE
    static_cast<ROLE_FLAGS_8>(LEADER | HEALER | DAMAGER),        // CLASS_PRIEST
    static_cast<ROLE_FLAGS_8>(LEADER | TANK | DAMAGER),          // CLASS_DEATH_KNIGHT
    static_cast<ROLE_FLAGS_8>(LEADER | HEALER | DAMAGER),        // CLASS_SHAMAN
    static_cast<ROLE_FLAGS_8>(LEADER | DAMAGER),                 // CLASS_MAGE
    static_cast<ROLE_FLAGS_8>(LEADER | DAMAGER),                 // CLASS_WARLOCK
    ROLE8_NONE,                                               // Unused class ID 10
    static_cast<ROLE_FLAGS_8>(LEADER | TANK | HEALER | DAMAGER), // CLASS_DRUID
};

// STATIC: 0x00ACDD6C
static int32_t s_joinAttempts;

// STATIC: 0x00BEABC4
static float s_lastJoinTime;

// VERIFY: 7da483d6 auto
// OFFSET: 0x00552940
ROLE_FLAGS_8 CGLookingForGroup::GetClassRoles(uint32_t classID) {
    return s_classRoles[classID - 1];
}

// VERIFY: 29999d79 manual
// OFFSET: 0x00555920
void CGLookingForGroup::RequestLFGStatus() {
    CDataStore msg;
    msg.Put(static_cast<uint32_t>(CMSG_DF_GET_JOIN_STATUS));
    msg.Finalize();
    ClientServices::Send2(&msg);
}

// VERIFY: 4918a5f7 manual
// OFFSET: 0x00555990
void CGLookingForGroup::RequestLFGPlayerInfo() {
    CDataStore msg;
    msg.Put(static_cast<uint32_t>(CMSG_LFG_PLAYER_LOCK_INFO_REQUEST));
    msg.Finalize();
    ClientServices::Send2(&msg);
}

// VERIFY: 40d9d329 auto
// OFFSET: 0x00557240
void CGLookingForGroup::EnterWorld() {
    CGLookingForGroup::m_lastProposalID = 0;
    CGLookingForGroup::RequestLFGStatus();
    CGLookingForGroup::RequestLFGPlayerInfo();
}

// VERIFY: 62f8faf7 manual
// OFFSET: 0x00553830
void DungeonEncounterCountMatchingRows(int32_t mapId, int32_t difficulty, uint32_t completedMask, uint32_t* total, uint32_t* completed) {
    *total = 0;
    *completed = 0;

    for (int32_t i = 0; i < g_dungeonEncounterDB.GetNumRecords(); i++) {
        DungeonEncounterRec* encounter = g_dungeonEncounterDB.GetRecordByIndex(i);

        if (encounter->m_mapID == mapId && encounter->m_difficulty == difficulty) {
            ++*total;

            if ((1 << encounter->m_bit) & completedMask) {
                ++*completed;
            }
        }
    }
}

// VERIFY: e291b497 auto
// OFFSET: 0x005538B0
int32_t PushDungeonEncounterInfo(lua_State* L, int32_t mapId, int32_t difficulty, int32_t index, uint32_t completedMask) {
    for (int32_t i = 0; i < g_dungeonEncounterDB.GetNumRecords(); i++) {
        DungeonEncounterRec* encounter = g_dungeonEncounterDB.GetRecordByIndex(i);

        if (encounter->m_mapID != mapId || encounter->m_difficulty != difficulty) {
            continue;
        }

        if (index) {
            index--;
            continue;
        }

        lua_pushstring(L, encounter->m_name);
        SpellIconRec* icon;

        if (encounter->m_spellIconID && (icon = g_spellIconDB.GetRecord(encounter->m_spellIconID)) && icon->m_textureFilename) {
            lua_pushstring(L, icon->m_textureFilename);
        } else {
            lua_pushnil(L);
        }

        lua_pushboolean(L, (completedMask & (1 << encounter->m_bit)) != 0);
        return 3;
    }

    lua_pushnil(L);
    lua_pushnil(L);
    lua_pushnil(L);
    return 3;
}

// VERIFY: f5aceb4b auto
// OFFSET: 0x00553B50
ROLE_FLAGS FilterRolesByClass(ROLE_FLAGS_8 roles) {
    ChrClassesRec* rec = g_chrClassesDB.GetRecord(ClientServices::GetCharacterClass());
    return static_cast<ROLE_FLAGS>(roles & s_classRoles[rec->m_ID - 1]);
}

// VERIFY: 49ccd8f7 manual
// OFFSET: 0x00554610
int32_t CGLookingForGroup::GetLFGRoleUpdate(lua_State* L) {
    lua_pushboolean(L, CGLookingForGroup::m_roleCheckState == ROLE_CHECK_IN_PROGRESS);
    lua_pushnumber(L, CGLookingForGroup::m_roleCheckSlots.m_count);
    lua_pushnumber(L, CGLookingForGroup::m_roleCheckMembers.m_count);
    return 3;
}

// VERIFY: 5c5209c5 auto
// OFFSET: 0x00554690
int32_t CGLookingForGroup::GetLFGRoleUpdateSlot(lua_State* L) {
    if (!lua_isnumber(L, 1)) {
        luaL_error(L, "Usage: GetLFGRoleUpdateSlot(index)");
        return 0;
    }

    int32_t index = static_cast<int32_t>(lua_tonumber(L, 1)) - 1;

    if (index < 0 || index >= static_cast<int32_t>(CGLookingForGroup::m_roleCheckSlots.m_count)) {
        return 0;
    }

    lua_pushnumber(L, CGLookingForGroup::m_roleCheckSlots.m_data[index] >> CGLookingForGroup::SLOT_PACKING::SLOT_TYPE_SHIFT);
    lua_pushnumber(L, CGLookingForGroup::m_roleCheckSlots.m_data[index] & CGLookingForGroup::SLOT_PACKING::SLOT_DUNGEON_ID_MASK);
    return 2;
}

// VERIFY: 49637f08 manual
// OFFSET: 0x005572D0
void CGLookingForGroup::JoinLFG() {
    if ((CGLookingForGroup::m_localInfo.m_joined && !CGLookingForGroup::m_localInfo.m_dirty) || !s_cvLfgSelectedRoles) {
        return;
    }

    if (++s_joinAttempts > 2) {
        float now = OsGetAsyncTimeSec();

        if (now - s_lastJoinTime < 10.0f) {
            if (s_joinAttempts > 2) {
                return;
            }
        } else {
            s_lastJoinTime = now;
            s_joinAttempts = 0;
        }
    }

    CDataStore msg;
    ROLE_FLAGS roles = FilterRolesByClass(static_cast<ROLE_FLAGS_8>(s_cvLfgSelectedRoles->m_intValue));

    if (!(roles & ~ROLE_FLAGS::LEADER)) {
        return;
    }

    msg.Put(static_cast<uint32_t>(CMSG_LFG_JOIN));
    msg.Put(static_cast<uint32_t>(roles));
    msg.Put(static_cast<uint8_t>(CGLookingForGroup::m_localInfo.m_noPartial != 0));
    msg.Put(static_cast<uint8_t>(CGLookingForGroup::m_localInfo.m_achievements != 0));
    msg.Put(static_cast<uint8_t>(CGLookingForGroup::m_localInfo.m_numDungeons));

    for (LFGDungeonEntry* dungeon = CGLookingForGroup::m_localInfo.m_dungeons.Head(); dungeon; dungeon = CGLookingForGroup::m_localInfo.m_dungeons.Next(dungeon)) {
        msg.Put(dungeon->m_slot);
    }

    msg.Put(static_cast<uint8_t>(3));

    for (uint32_t i = 0; i < 3; i++) {
        msg.Put(CGLookingForGroup::m_localInfo.m_roles[i]);
    }

    msg.PutString(CGLookingForGroup::m_localInfo.m_comment);
    msg.Finalize();
    CGLookingForGroup::m_localInfo.m_joined = 1;
    CGLookingForGroup::m_localInfo.m_dirty = 0;
    ClientServices::Send2(&msg);
}

// STATIC: 0x00AD87B0
static const char* s_roleTokens[3] = { "TANK", "HEALER", "DAMAGER" };

// STATIC: 0x00ACDD58
static int32_t s_proposalResponseCount = 2;

// STATIC: 0x00BEABB0
static float s_proposalResponseTime;

// STATIC: 0x00ACDD5C
static int32_t s_bootVoteCount = 2;

// STATIC: 0x00BEABB4
static float s_bootVoteTime;

// STATIC: 0x00BEAA0C
static uint32_t s_lastQueueSlot;

// VERIFY: f9311e78 manual
// OFFSET: 0x00553AB0
void CGLookingForGroup::LeaveLFG() {
    if (!CGLookingForGroup::m_localInfo.m_joined) {
        LFGInfo* info = (CGPartyInfo::m_members[0] || CGRaidInfo::m_numMembers) ? &CGLookingForGroup::m_partyInfo : &CGLookingForGroup::m_playerInfo;

        if (!info->m_joined) {
            return;
        }
    }

    CDataStore msg;
    msg.Put(static_cast<uint32_t>(CMSG_LFG_LEAVE));
    msg.Finalize();
    CGLookingForGroup::m_localInfo.m_joined = 0;
    CGLookingForGroup::m_localInfo.m_dirty = 0;
    ClientServices::Send2(&msg);
}

// VERIFY: 2d5334cf manual
// OFFSET: 0x00553000
int32_t CGLookingForGroup::GetLFGProposalMember(lua_State* L) {
    if (!lua_isnumber(L, 1)) {
        luaL_error(L, "Usage: GetLFGProposalMember(index)");
        return 0;
    }

    uint32_t index = static_cast<uint32_t>(lua_tonumber(L, 1)) - 1;

    if (!CGLookingForGroup::m_proposal.m_dungeonId || index > 4) {
        return 0;
    }

    LFGProposalMember* member = &CGLookingForGroup::m_proposal.m_members[index];
    lua_pushboolean(L, member->m_roles & ROLE_FLAGS::LEADER);

    if (member->m_roles & ROLE_FLAGS::TANK) {
        lua_pushstring(L, s_roleTokens[0]);
    } else if (member->m_roles & ROLE_FLAGS::HEALER) {
        lua_pushstring(L, s_roleTokens[1]);
    } else if (member->m_roles & ROLE_FLAGS::DAMAGER) {
        lua_pushstring(L, s_roleTokens[2]);
    } else {
        lua_pushstring(L, "UNKNOWN");
    }

    lua_pushnumber(L, 0.0);
    lua_pushboolean(L, member->m_answered);
    lua_pushboolean(L, member->m_isAccepted);
    lua_pushnil(L);
    lua_pushnil(L);
    return 7;
}

// VERIFY: 71caab52 auto
// OFFSET: 0x00554380
int32_t CGLookingForGroup::GetLFGProposalEncounter(lua_State* L) {
    if (!lua_isnumber(L, 1)) {
        luaL_error(L, "Usage: GetLFGProposalEncounter(index)");
        return 0;
    }

    double index = lua_tonumber(L, 1);
    LfgDungeonsRec* rec;

    if (CGLookingForGroup::m_proposal.m_dungeonId && (rec = g_lfgDungeonsDB.GetRecord(CGLookingForGroup::m_proposal.m_dungeonId & CGLookingForGroup::SLOT_PACKING::SLOT_DUNGEON_ID_MASK))) {
        return PushDungeonEncounterInfo(L, rec->m_mapID, rec->m_difficulty, static_cast<int32_t>(index - 1.0), CGLookingForGroup::m_proposal.m_completedMask);
    }

    return PushDungeonEncounterInfo(L, 0, 0, 0, 0);
}

// VERIFY: 0ad38c35 manual
// OFFSET: 0x00554450
void CGLookingForGroup::ProposalResponse(bool accept) {
    if (!CGLookingForGroup::m_proposal.m_dungeonId) {
        return;
    }

    if (++s_proposalResponseCount > 2) {
        float now = OsGetAsyncTimeSec();

        if (now - s_proposalResponseTime < 10.0) {
            if (s_proposalResponseCount > 2) {
                return;
            }
        } else {
            s_proposalResponseTime = now;
            s_proposalResponseCount = 0;
        }
    }

    CDataStore msg;
    msg.Put(static_cast<uint32_t>(CMSG_LFG_PROPOSAL_RESULT));
    msg.Put(CGLookingForGroup::m_proposal.m_proposalId);
    msg.Put(static_cast<uint8_t>(accept));
    msg.Finalize();
    ClientServices::Send2(&msg);

    if (accept) {
        for (uint32_t i = 0; i < 5; i++) {
            if (CGLookingForGroup::m_proposal.m_members[i].m_isLocal) {
                CGLookingForGroup::m_proposal.m_members[i].m_answered = 1;
                CGLookingForGroup::m_proposal.m_members[i].m_isAccepted = 1;
            }
        }
    } else {
        CGLookingForGroup::m_proposal.Clear();
    }

    FrameScript_SignalEvent(SCRIPT_EVENT_LFG_PROPOSAL_UPDATE, nullptr);
}

// VERIFY: cb5ab203 auto
// OFFSET: 0x00554750
int32_t CGLookingForGroup::GetLFGRoleUpdateMember(lua_State* L) {
    if (!lua_isnumber(L, 1)) {
        luaL_error(L, "Usage: GetLFGRoleUpdateMember(index)");
        return 0;
    }

    int32_t index = static_cast<int32_t>(lua_tonumber(L, 1)) - 1;

    if (index < 0 || index >= static_cast<int32_t>(CGLookingForGroup::m_roleCheckMembers.m_count)) {
        return 0;
    }

    LFGRoleCheckMember* member = &CGLookingForGroup::m_roleCheckMembers.m_data[index];
    lua_pushboolean(L, member->m_confirmed);
    lua_pushnumber(L, member->m_level);
    NameCache* name = g_nameDBCache.GetRecord(member->m_guid.m_guid, WOWGUID(), nullptr, nullptr, false);

    if (name) {
        lua_pushstring(L, name->m_name);
        const char* className = CGUnit_C::GetDisplayClassName(nullptr, name);
        lua_pushstring(L, className ? className : "");
    } else {
        lua_pushnil(L);
        lua_pushnil(L);
    }

    if (member->m_confirmed) {
        lua_pushboolean(L, member->m_roles & ROLE_FLAGS::LEADER);
        lua_pushboolean(L, member->m_roles & ROLE_FLAGS::TANK);
        lua_pushboolean(L, member->m_roles & ROLE_FLAGS::HEALER);
        lua_pushboolean(L, member->m_roles & ROLE_FLAGS::DAMAGER);
    } else {
        lua_pushnil(L);
        lua_pushnil(L);
        lua_pushnil(L);
        lua_pushnil(L);
    }

    return 8;
}

// VERIFY: 0386d671 manual
// OFFSET: 0x00554960
int32_t CGLookingForGroup::SetLFGBootVote(lua_State* L) {
    bool vote = StringToBOOL(L, 1, 0) != 0;

    if (!CGLookingForGroup::m_bootProposal.m_inProgress) {
        return 0;
    }

    if (++s_bootVoteCount > 2) {
        float now = OsGetAsyncTimeSec();

        if (now - s_bootVoteTime < 10.0) {
            if (s_bootVoteCount > 2) {
                return 0;
            }
        } else {
            s_bootVoteTime = now;
            s_bootVoteCount = 0;
        }
    }

    CGLookingForGroup::m_bootProposal.m_myVote = vote;
    CDataStore msg;
    msg.Put(static_cast<uint32_t>(CMSG_LFG_SET_BOOT_VOTE));
    msg.Put(static_cast<uint8_t>(vote));
    msg.Finalize();
    ClientServices::Send2(&msg);
    return 0;
}

// VERIFY: 142d94de manual
// OFFSET: 0x00554A60
int32_t CGLookingForGroup::GetLFGBootProposal(lua_State* L) {
    lua_pushboolean(L, CGLookingForGroup::m_bootProposal.m_inProgress);

    if (!CGLookingForGroup::m_bootProposal.m_inProgress) {
        return 1;
    }

    lua_pushboolean(L, CGLookingForGroup::m_bootProposal.m_didVote);
    lua_pushboolean(L, CGLookingForGroup::m_bootProposal.m_myVote);
    NameCache* name = g_nameDBCache.GetRecord(CGLookingForGroup::m_bootProposal.m_target.m_guid, WOWGUID(), nullptr, nullptr, false);

    if (name) {
        char fullName[256];

        name->FullName(fullName, sizeof(fullName));

        lua_pushstring(L, fullName);
    } else {
        lua_pushnil(L);
    }

    lua_pushnumber(L, CGLookingForGroup::m_bootProposal.m_totalVotes);
    lua_pushnumber(L, CGLookingForGroup::m_bootProposal.m_bootVotes);
    lua_pushnumber(L, CGLookingForGroup::m_bootProposal.m_timeLeft);
    ProfanityFilter(CGLookingForGroup::m_bootProposal.m_reason, false, false);
    lua_pushstring(L, CGLookingForGroup::m_bootProposal.m_reason);
    return 8;
}

// VERIFY: c482e6b9 auto
// OFFSET: 0x00555F30
bool CGLookingForGroup::SetHeaderCollapsed(uint32_t header, bool collapsed) {
    if (!s_cvLfdCollapsedHeaders) {
        return false;
    }

    CVarArrayWrapper wrapper(s_cvLfdCollapsedHeaders);
    return wrapper.RawSetValue(header, collapsed != wrapper.GetDefaultValue());
}

// VERIFY: 4c9a2a42 auto
// OFFSET: 0x00555F80
bool CGLookingForGroup::SetDungeonEnabled(uint32_t dungeon, bool enabled) {
    if (!s_cvLfdSelectedDungeons) {
        return false;
    }

    CVarArrayWrapper wrapper(s_cvLfdSelectedDungeons);
    return wrapper.RawSetValue(dungeon, enabled != wrapper.GetDefaultValue());
}

// VERIFY: 60bc3b0b manual
// OFFSET: 0x00558ED0
void CGLookingForGroup::JoinLFGSearch(int32_t lfgID) {
    if (CGLookingForGroup::m_searchJoinedID == lfgID) {
        return;
    }

    CGLookingForGroup::m_prevSearchResults.Clear();
    CGLookingForGroup::m_prevSearchResults.m_time = OsGetAsyncTimeMs();
    CGLookingForGroup::m_searchJoinedID = lfgID;
    CGLookingForGroup::m_searchResults.Clear();
    FrameScript_SignalEvent(SCRIPT_EVENT_UPDATE_LFG_LIST, nullptr);
    CDataStore msg;
    msg.Put(static_cast<uint32_t>(CMSG_LFG_LFR_JOIN));
    msg.Put(static_cast<uint32_t>(lfgID));
    msg.Finalize();
    ClientServices::Send2(&msg);
}

// VERIFY: b3b222bd manual
// OFFSET: 0x005593A0
void CGLookingForGroup::ClearLFGDungeon(uint32_t slot) {
    for (LFGDungeonEntry* entry = CGLookingForGroup::m_localInfo.m_dungeons.Head(); entry; entry = CGLookingForGroup::m_localInfo.m_dungeons.Next(entry)) {
        if (entry->m_slot == slot) {
            delete entry;
            CGLookingForGroup::m_localInfo.m_numDungeons--;
            CGLookingForGroup::m_localInfo.m_dirty = 1;
            return;
        }
    }
}

// VERIFY: 35836964 manual
// OFFSET: 0x00559C40
int32_t CGLookingForGroup::GetQueueStatusIndex() {
    LFGInfo* info = (CGPartyInfo::m_members[0] || CGRaidInfo::m_numMembers) ? &CGLookingForGroup::m_partyInfo : &CGLookingForGroup::m_playerInfo;
    int32_t index = 0;

    for (LFGDungeonEntry* entry = info->m_dungeons.Head(); entry; entry = info->m_dungeons.Next(entry)) {
        if (entry->m_slot == s_lastQueueSlot) {
            return index;
        }

        index++;
    }

    return -1;
}

// VERIFY: f4faa7f6 manual
// OFFSET: 0x0055B120
void CGLookingForGroup::ClearPartyInfo() {
    CGLookingForGroup::m_partyLockInfo.Clear();

    if (CGLookingForGroup::m_roleCheckState == ROLE_CHECK_IN_PROGRESS) {
        CGLookingForGroup::m_roleCheckState = ROLE_CHECK_NONE;
        CGLookingForGroup::m_roleCheckSlots.m_count = 0;
        CGLookingForGroup::m_roleCheckMembers.m_count = 0;
        FrameScript_SignalEvent(SCRIPT_EVENT_LFG_ROLE_CHECK_HIDE, nullptr);
    }

    if (CGLookingForGroup::m_proposal.m_dungeonId) {
        CGLookingForGroup::m_proposal.Clear();
        FrameScript_SignalEvent(SCRIPT_EVENT_LFG_PROPOSAL_FAILED, nullptr);
    }
}

// VERIFY: d3c6c263 manual
// OFFSET: 0x00555A70
static int QSortLFGParty(const void* a, const void* b) {
    LFGListParty* partyA = *static_cast<LFGListParty* const*>(a);
    LFGListParty* partyB = *static_cast<LFGListParty* const*>(b);
    LFGListPlayer* leaderA = partyA->GetLeader();
    LFGListPlayer* leaderB = partyB->GetLeader();

    if (!leaderA) {
        return leaderB ? -1 : 0;
    }

    if (!leaderB) {
        return 1;
    }

    for (uint32_t i = 0; i < CGLookingForGroup::SORT_COLUMN::NUM_SORT_COLUMNS; i++) {
        int32_t result = 0;

        switch (CGLookingForGroup::m_sortColumns[i].m_id) {
            case CGLookingForGroup::SORT_COLUMN::ZONE: {
                AreaTableRec* areaA = g_areaTableDB.GetRecord(leaderA->areaID);
                AreaTableRec* areaB = g_areaTableDB.GetRecord(leaderB->areaID);

                if (areaA && areaB) {
                    result = SStrSortUTF8I(areaA->m_AreaName_lang, areaB->m_AreaName_lang, STORM_MAX_STR);
                }

                break;
            }

            case CGLookingForGroup::SORT_COLUMN::LEVEL:
                if (leaderA->level != leaderB->level) {
                    result = leaderA->level < leaderB->level ? -1 : 1;
                }

                break;

            case CGLookingForGroup::SORT_COLUMN::CLASS: {
                NameCache* nameA = g_nameDBCache.GetRecord(leaderA->m_key.m_guid.m_guid, WOWGUID(), nullptr, nullptr, false);
                NameCache* nameB = g_nameDBCache.GetRecord(leaderB->m_key.m_guid.m_guid, WOWGUID(), nullptr, nullptr, false);
                ChrClassesRec* classA;
                ChrClassesRec* classB;

                if (nameA && nameB && (classA = g_chrClassesDB.GetRecord(nameA->m_class)) && (classB = g_chrClassesDB.GetRecord(nameB->m_class))) {
                    result = SStrSortUTF8I(classA->m_name_lang, classB->m_name_lang, STORM_MAX_STR);
                }

                break;
            }

            case CGLookingForGroup::SORT_COLUMN::NAME: {
                NameCache* nameA = g_nameDBCache.GetRecord(leaderA->m_key.m_guid.m_guid, WOWGUID(), nullptr, nullptr, false);
                NameCache* nameB = g_nameDBCache.GetRecord(leaderB->m_key.m_guid.m_guid, WOWGUID(), nullptr, nullptr, false);

                if (nameA && nameB) {
                    result = SStrCmp(nameA->m_name, nameB->m_name, STORM_MAX_STR);
                }

                break;
            }

            default:
                break;
        }

        if (result) {
            return CGLookingForGroup::m_sortColumns[i].m_order ? -result : result;
        }
    }

    return 0;
}

// VERIFY: 484b867b manual
// OFFSET: 0x00555CD0
static int QSortLFGPlayer(const void* a, const void* b) {
    LFGListPlayer* playerA = *static_cast<LFGListPlayer* const*>(a);
    LFGListPlayer* playerB = *static_cast<LFGListPlayer* const*>(b);

    for (uint32_t i = 0; i < CGLookingForGroup::SORT_COLUMN::NUM_SORT_COLUMNS; i++) {
        int32_t result = 0;

        switch (CGLookingForGroup::m_sortColumns[i].m_id) {
            case CGLookingForGroup::SORT_COLUMN::ZONE: {
                AreaTableRec* areaA = g_areaTableDB.GetRecord(playerA->areaID);
                AreaTableRec* areaB = g_areaTableDB.GetRecord(playerB->areaID);

                if (areaA && areaB) {
                    result = SStrSortUTF8I(areaA->m_AreaName_lang, areaB->m_AreaName_lang, STORM_MAX_STR);
                }

                break;
            }

            case CGLookingForGroup::SORT_COLUMN::LEVEL:
                if (playerA->level != playerB->level) {
                    result = playerA->level < playerB->level ? -1 : 1;
                }

                break;

            case CGLookingForGroup::SORT_COLUMN::CLASS: {
                NameCache* nameA = g_nameDBCache.GetRecord(playerA->m_key.m_guid.m_guid, WOWGUID(), nullptr, nullptr, false);
                NameCache* nameB = g_nameDBCache.GetRecord(playerB->m_key.m_guid.m_guid, WOWGUID(), nullptr, nullptr, false);
                ChrClassesRec* classA;
                ChrClassesRec* classB;

                if (nameA && nameB && (classA = g_chrClassesDB.GetRecord(nameA->m_class)) && (classB = g_chrClassesDB.GetRecord(nameB->m_class))) {
                    result = SStrSortUTF8I(classA->m_name_lang, classB->m_name_lang, STORM_MAX_STR);
                }

                break;
            }

            case CGLookingForGroup::SORT_COLUMN::NAME: {
                NameCache* nameA = g_nameDBCache.GetRecord(playerA->m_key.m_guid.m_guid, WOWGUID(), nullptr, nullptr, false);
                NameCache* nameB = g_nameDBCache.GetRecord(playerB->m_key.m_guid.m_guid, WOWGUID(), nullptr, nullptr, false);

                if (nameA && nameB) {
                    result = SStrCmp(nameA->m_name, nameB->m_name, STORM_MAX_STR);
                }

                break;
            }

            case CGLookingForGroup::SORT_COLUMN::TANK_ROLE:
                result = (playerB->roles & ROLE_FLAGS::TANK) - (playerA->roles & ROLE_FLAGS::TANK);
                break;

            case CGLookingForGroup::SORT_COLUMN::HEALER_ROLE:
                result = (playerB->roles & ROLE_FLAGS::HEALER) - (playerA->roles & ROLE_FLAGS::HEALER);
                break;

            case CGLookingForGroup::SORT_COLUMN::DAMAGE_ROLE:
                result = (playerB->roles & ROLE_FLAGS::DAMAGER) - (playerA->roles & ROLE_FLAGS::DAMAGER);
                break;

            default:
                break;
        }

        if (result) {
            return CGLookingForGroup::m_sortColumns[i].m_order ? -result : result;
        }
    }

    return 0;
}

// VERIFY: 334efcd1 auto
// OFFSET: 0x0055B700
void CGLookingForGroup::ResortLFGLists() {
    LFGLIST* list = &CGLookingForGroup::m_prevSearchResults;

    if (list->m_partyList.m_count) {
        qsort(list->m_partyList.m_data, list->m_partyList.m_count, sizeof(LFGListParty*), QSortLFGParty);
    }

    if (list->m_playerList.m_count) {
        qsort(list->m_playerList.m_data, list->m_playerList.m_count, sizeof(LFGListPlayer*), QSortLFGPlayer);
    }

    list->Reindex();
    CGLookingForGroup::m_searchResults.Copy(*list);
    FrameScript_SignalEvent(SCRIPT_EVENT_UPDATE_LFG_LIST, nullptr);
}

// VERIFY: 6e9c76a9 auto
// OFFSET: 0x005534E0
void LFGLIST::Reindex() {
    for (uint32_t i = 0; i < this->m_playerList.Count(); i++) {
        STORM_ASSERT(m_playerList[i]->indexPlayer >= 0);
        this->m_playerList.m_data[i]->indexPlayer = i;
    }

    for (uint32_t i = 0; i < this->m_partyList.Count(); i++) {
        STORM_ASSERT(m_partyList[i]->indexParty >= 0);
        this->m_partyList.m_data[i]->indexParty = i;
    }
}

// VERIFY: f92b1a5a manual
// OFFSET: 0x00556F90
void LFGLIST::RemovePlayer(LFGListPlayer* player) {
    int32_t index = player->indexPlayer;

    if (index >= 0) {
        uint32_t count = this->m_playerList.Count();
        STORM_ASSERT(static_cast<uint32_t>(player->indexPlayer) < count); // 12213: "player->indexPlayer < count"
        STORM_ASSERT(player == m_playerList[player->indexPlayer]);

        for (; static_cast<uint32_t>(index) < count - 1; index++) {
            this->m_playerList.m_data[index] = this->m_playerList.m_data[index + 1];
            this->m_playerList.m_data[index]->indexPlayer = index;
        }

        this->m_playerList.SetCount(count - 1);
        player->indexPlayer = -1;
    }

    if (player->party) {
        player->party->RemovePlayer(player);
    }
}

// VERIFY: bd6a3fa4 manual
// OFFSET: 0x00557030
void LFGLIST::RemoveParty(LFGListParty* party) {
    int32_t index = party->indexParty;

    if (index < 0) {
        return;
    }

    uint32_t count = this->m_partyList.Count();
    STORM_ASSERT(static_cast<uint32_t>(party->indexParty) < count); // 12213: "party->indexParty < count"
    STORM_ASSERT(party == m_partyList[party->indexParty]);

    for (; static_cast<uint32_t>(index) < count - 1; index++) {
        this->m_partyList.m_data[index] = this->m_partyList.m_data[index + 1];
        this->m_partyList.m_data[index]->indexParty = index;
    }

    this->m_partyList.SetCount(count - 1);
    party->indexParty = -1;
}

// VERIFY: f402cb87 manual
// OFFSET: 0x005589D0
void LFGLIST::DeleteParty(LFGListParty* party) {
    for (int32_t i = party->playerList.Count() - 1; i >= 0; i--) {
        LFGListPlayer* player = party->playerList.m_data[i];
        this->RemovePlayer(player);
        delete player;
    }

    this->RemoveParty(party);
    delete party;
}

// VERIFY: b3ae5f7f manual
// OFFSET: 0x00558AF0
void LFGLIST::Clear() {
    LFGListPlayer* player = this->m_players.m_fulllist.Head();

    while (player) {
        LFGListPlayer* next = this->m_players.m_fulllist.Next(player);
        g_nameDBCache.CancelCallback(player->m_key.m_guid.m_guid, LFGNameCacheCallback, nullptr);
        delete player;
        player = next;
    }

    this->m_playerList.m_count = 0;
    this->m_players.Clear();

    LFGListParty* party = this->m_parties.m_fulllist.Head();

    while (party) {
        LFGListParty* next = this->m_parties.m_fulllist.Next(party);
        delete party;
        party = next;
    }

    this->m_partyList.m_count = 0;
    this->m_lfgID = 0;
    this->m_time = 0;
    this->m_totalPlayers = 0;
    this->m_totalParties = 0;
    this->unused_0010 = 0;
    this->m_pendingNames = 0;
}

// VERIFY: e64be9d0 manual
// OFFSET: 0x0055AA40
LFGLIST::~LFGLIST() {
    for (int32_t i = this->m_partyList.Count() - 1; i >= 0; i--) {
        this->DeleteParty(this->m_partyList.m_data[i]);
    }

    for (int32_t i = this->m_playerList.Count() - 1; i >= 0; i--) {
        LFGListPlayer* player = this->m_playerList.m_data[i];
        this->RemovePlayer(player);
        delete player;
    }
}

// VERIFY: dc50019e manual
// OFFSET: 0x0055B1A0
bool LFGLIST::Copy(const LFGLIST& otherList) {
    STORM_ASSERT(&otherList != this);

    this->Clear();
    this->m_lfgID = otherList.m_lfgID;
    this->m_time = otherList.m_time;
    this->m_totalPlayers = otherList.m_totalPlayers;
    this->m_totalParties = otherList.m_totalParties;
    this->unused_0010 = otherList.unused_0010;
    this->m_pendingNames = otherList.m_pendingNames;

    for (LFGListPlayer* player = otherList.m_players.m_fulllist.Head(); player; player = otherList.m_players.m_fulllist.Next(player)) {
        uint64_t guid = player->m_key.m_guid.m_guid;
        LFGListPlayer* copy = new (__FILE__, __LINE__) LFGListPlayer(*player);
        copy->indexPlayer = -1;
        copy->indexParty = -1;
        copy->party = nullptr;
        this->m_players.Insert(copy, static_cast<uint32_t>(guid), CHashKeyGUID(guid));
    }

    for (uint32_t i = 0; i < otherList.m_playerList.Count(); i++) {
        uint64_t guid = otherList.m_playerList.m_data[i]->m_key.m_guid.m_guid;
        LFGListPlayer* player = this->m_players.Ptr(static_cast<uint32_t>(guid), CHashKeyGUID(guid));

        if (player->party) {
            player->party->AddPlayer(player);
        } else if (player->indexPlayer < 0) {
            this->AddPlayer(player);
        }
    }

    for (LFGListParty* party = otherList.m_parties.m_fulllist.Head(); party; party = otherList.m_parties.m_fulllist.Next(party)) {
        uint64_t guid = party->m_key.m_guid.m_guid;
        LFGListParty* copy = new (__FILE__, __LINE__) LFGListParty(*party);
        copy->indexParty = -1;

        for (uint32_t j = 0; j < party->playerList.Count(); j++) {
            uint64_t memberGuid = party->playerList.m_data[j]->m_key.m_guid.m_guid;
            LFGListPlayer* player = this->m_players.Ptr(static_cast<uint32_t>(memberGuid), CHashKeyGUID(memberGuid));
            player->party = copy;
            copy->AddPlayer(player);
        }

        this->m_parties.Insert(copy, static_cast<uint32_t>(guid), CHashKeyGUID(guid));
    }

    for (uint32_t i = 0; i < otherList.m_partyList.Count(); i++) {
        uint64_t guid = otherList.m_partyList.m_data[i]->m_key.m_guid.m_guid;
        LFGListParty* party = this->m_parties.Ptr(static_cast<uint32_t>(guid), CHashKeyGUID(guid));

        if (party->indexParty < 0) {
            this->AddParty(party);
        }
    }

    this->Reindex();

    return true;
}

// VERIFY: d16f7f09 manual
// OFFSET: 0x00553490
LFGListPlayer* LFGListParty::GetMember(uint32_t index) const {
    if (index + 1 >= this->playerList.Count()) {
        return nullptr;
    }

    return this->playerList.m_data[index + 1];
}

// VERIFY: 56468a50 manual
// OFFSET: 0x005534C0
uint32_t LFGListParty::GetNumMembers() const {
    uint32_t count = this->playerList.Count();
    return count <= 1 ? 0 : count - 1;
}

// VERIFY: b8ecd60a manual
// OFFSET: 0x00556E60
void LFGListParty::AddPlayer(LFGListPlayer* player) {
    if (player->indexParty >= 0) {
        return;
    }

    uint32_t count = this->playerList.Count();
    this->playerList.SetCount(count + 1);

    if (player->leader) {
        for (int32_t i = count; i > 0; i--) {
            this->playerList.m_data[i] = this->playerList.m_data[i - 1];
            this->playerList.m_data[i]->indexParty = i;
        }

        this->playerList.m_data[0] = player;
        player->indexParty = 0;
    } else {
        this->playerList.m_data[count] = player;
        player->indexParty = count;
    }
}

// VERIFY: 493e9107 manual
// OFFSET: 0x00556EF0
void LFGListParty::RemovePlayer(LFGListPlayer* player) {
    int32_t index = player->indexParty;

    if (index < 0) {
        return;
    }

    uint32_t count = this->playerList.Count();
    STORM_ASSERT(static_cast<uint32_t>(player->indexParty) < count); // 12213: "player->indexParty < count"
    STORM_ASSERT(player == playerList[player->indexParty]);

    for (; static_cast<uint32_t>(index) < count - 1; index++) {
        this->playerList.m_data[index] = this->playerList.m_data[index + 1];
        this->playerList.m_data[index]->indexParty = index;
    }

    this->playerList.SetCount(count - 1);
    player->indexParty = -1;
}

// VERIFY: 2ee43711 auto
// OFFSET: 0x00558160
LFGListParty::LFGListParty(const LFGListParty& source) : indexParty(-1) {
    SStrCopy(this->comment, source.comment, sizeof(this->comment));
    this->roles[0] = source.roles[0];
    this->roles[1] = source.roles[1];
    this->roles[2] = source.roles[2];
    this->unk_0128 = source.unk_0128;
    this->encounterMask = source.encounterMask;
}

// VERIFY: b695eb19 manual
// OFFSET: 0x00558200
LFGListPlayer::LFGListPlayer(const LFGListPlayer& source) : indexPlayer(source.indexPlayer), indexParty(source.indexParty), party(source.party), level(source.level), m_class(source.m_class), race(source.race), armor(source.armor), spellDamage(source.spellDamage), spellHeal(source.spellHeal), critMelee(source.critMelee), critRanged(source.critRanged), critSpell(source.critSpell), mp5(source.mp5), mp5Combat(source.mp5Combat), attackPower(source.attackPower), agility(source.agility), maxHealth(source.maxHealth), maxMana(source.maxMana), unk_0064(source.unk_0064), avgItemLevel(source.avgItemLevel), defenseSkill(source.defenseSkill), dodge(source.dodge), block(source.block), parry(source.parry), haste(source.haste), expertise(source.expertise), areaID(source.areaID), status(source.status), leader(source.leader), roles(source.roles), unk_0198(source.unk_0198), encounterMask(source.encounterMask) {
    this->talents[0] = source.talents[0];
    this->talents[1] = source.talents[1];
    this->talents[2] = source.talents[2];
    memcpy(this->comment, source.comment, sizeof(this->comment));
}

// VERIFY: cb07f000 auto
// OFFSET: 0x00553620
void LFGHandler::ReadGroupInfo(CDataStore* msg, LFGListParty* party) {
    uint32_t flags = 0;
    msg->Get(flags);

    if (flags & LFG_LIST_UPDATE_COMMENT) {
        msg->GetString(party->comment, sizeof(party->comment));
    }

    if (flags & LFG_LIST_UPDATE_ROLES) {
        for (uint32_t i = 0; i < 3; i++) {
            msg->Get(party->roles[i]);
        }
    }

    if (flags & LFG_LIST_UPDATE_ENCOUNTERS) {
        msg->Get(party->unk_0128);
        msg->Get(party->encounterMask);
    }
}

// VERIFY: 41fc65c5 manual
// OFFSET: 0x00559050
void LFGHandler::ReadPlayerInfo(CDataStore* msg, LFGLIST* list, LFGListPlayer* player) {
    uint32_t flags = 0;
    msg->Get(flags);

    if (flags & LFG_LIST_UPDATE_CHARACTER_INFO) {
        msg->Get(player->level);
        msg->Get(player->m_class);
        msg->Get(player->race);

        for (uint32_t i = 0; i < MAX_TALENT_TABS; i++) {
            msg->Get(player->talents[i]);
        }

        msg->Get(player->armor);
        msg->Get(player->spellDamage);
        msg->Get(player->spellHeal);
        msg->Get(player->critMelee);
        msg->Get(player->critRanged);
        msg->Get(player->critSpell);
        msg->Get(player->mp5);
        msg->Get(player->mp5Combat);
        msg->Get(player->attackPower);
        msg->Get(player->agility);
        msg->Get(player->maxHealth);
        msg->Get(player->maxMana);
        msg->Get(player->unk_0064);
        msg->Get(player->avgItemLevel);
        msg->Get(player->defenseSkill);
        msg->Get(player->dodge);
        msg->Get(player->block);
        msg->Get(player->parry);
        msg->Get(player->haste);
        msg->Get(player->expertise);
    }

    if (flags & LFG_LIST_UPDATE_COMMENT) {
        msg->GetString(player->comment, sizeof(player->comment));
    }

    if (flags & LFG_LIST_UPDATE_LEADER) {
        uint32_t wasLeader = player->leader;
        uint8_t leader = 0;
        msg->Get(leader);
        player->leader = leader;

        if ((wasLeader != 0) != (leader != 0) && player->party) {
            player->party->RemovePlayer(player);
            player->party->AddPlayer(player);
        }
    }

    if (flags & LFG_LIST_UPDATE_GROUP_GUID) {
        uint64_t current = player->party ? player->party->m_key.m_guid.m_guid : 0;
        uint64_t guid = 0;
        msg->Get(guid);

        if (current != guid) {
            list->RemovePlayer(player);
            LFGListParty* party = guid ? list->m_parties.Ptr(static_cast<uint32_t>(guid), CHashKeyGUID(guid)) : nullptr;
            player->party = party;

            if (party) {
                party->AddPlayer(player);
            } else if (player->indexPlayer < 0) {
                list->AddPlayer(player);
            }
        }
    }

    if (flags & LFG_LIST_UPDATE_ROLES) {
        msg->GetData(&player->roles, sizeof(player->roles));
    }

    if (flags & LFG_LIST_UPDATE_AREA) {
        msg->Get(reinterpret_cast<uint32_t&>(player->areaID));
    }

    if (flags & LFG_LIST_UPDATE_STATUS) {
        msg->Get(player->status);
    }

    if (flags & LFG_LIST_UPDATE_ENCOUNTERS) {
        msg->Get(player->unk_0198);
        msg->Get(player->encounterMask);
    }
}
