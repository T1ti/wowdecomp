#include "RaidInfo.h"
#include <cfloat>
#include <cstring>
#include "Engine/Source/FrameScript/FrameScript.h"
#include "Engine/Source/Storm/H/storm.h"
#include "WoW/Source/DB/DBClient/DBCacheInstances.h"
#include "WoW/Source/ObjectMgrClient/ObjectMgrClient.h"
#include "WoW/Source/Ui/Types.h"
#include "WoW/Source/DB/DBClient/DBClient.h"
#include "WoW/Source/DB/Rec/MapRec.h"
#include "WoW/Source/Ui/GameUI.h"
#include "WoW/Source/Object/ObjectClient/Player_C.h"
#include "WoW/Source/WowSvcs/WowSvcsClient/ClientServices.h"
#include "WoW/Source/Object/Unit.h"
#include "Engine/Source/Base/CDataStore.h"
#include "WoW/Source/Net/Types.h"
#include "WoW/Source/Ui/ScriptEvents.h"
#include "WoW/Source/Client.h"
#include "WoW/Source/Ui/CGAutoCompleteName.h"
#include "WoW/Source/Ui/Tutorial.h"
#include "WoW/Source/Ui/ChatFrame.h"
#include "WoW/Source/Game/GameClient/NameCache.h"
#include "WoW/Source/Object/ObjectClient/Unit_C.h"
#include "Engine/Source/Os/TimeManager.h"
#include <malloc.h>
#include "Engine/Source/Event/Event.h"
#include "Engine/Source/lua-5.1/src/lua.h"
#include "Engine/Source/FrameXML/LoadXML.h"
#include "WoW/Source/Ui/LFGInfo.h"
#include <cstdint>
#include "Engine/Source/FrameScript/FrameScript_Object.h"
#include "WoW/Source/Ui/PartyFrame.h"
#include "Engine/Source/lua-5.1/src/lauxlib.h"
#include "Engine/Source/Os/Time.h"
#include "WoW/Source/DB/Rec/AreaTableRec.h"
#include "WoW/Source/DB/Rec/ChrClassesRec.h"
#include "Engine/Source/FrameScript/Types.h"

// STATIC: 0x00BEB568
CGRaidMember* CGRaidInfo::m_members[CGRaidInfo::MAX_RAID_MEMBERS];

// STATIC: 0x00BEB608
uint32_t CGRaidInfo::m_numMembers;

// STATIC: 0x00BEB618
static int32_t s_pendingNameQueries;

// STATIC: 0x00BEB528
WOWGUID CGRaidInfo::m_raidTargets[CGRaidInfo::NUM_RAID_ICONS];

// STATIC: 0x00BEB60C
uint32_t CGRaidInfo::m_realNumMembers;

// STATIC: 0x00BEB610
WOWGUID CGRaidInfo::m_selectedMember;

// STATIC: 0x00BEB61C
uint32_t CGRaidInfo::m_readyCheckTime;

// STATIC: 0x00BEB620
WOWGUID CGRaidInfo::m_readyCheckInitiator;

// STATIC: 0x00BEB628
uint32_t CGRaidInfo::m_readyCheckTimer;

// STATIC: 0x00BD0CE0
int32_t CGRaidInfo::m_partyReadyCheckReady[CGPartyInfo::MAX_PARTY_MEMBERS];

// STATIC: 0x00BD0CF0
int32_t CGRaidInfo::m_partyReadyCheckPending[CGPartyInfo::MAX_PARTY_MEMBERS];

// STATIC: 0x00ACE788
uint8_t CGRaidInfo::m_rosterCounter = 0xFF;

// VERIFY: 43f57544 auto
// OFFSET: 0x00572490
static void RaidMemberRemovedNameCallback(int32_t id, const WOWGUID& guid, void* param, bool success) {
    if (!success) {
        return;
    }

    WOWGUID none = WOWGUID();
    NameCache* name = g_nameDBCache.GetRecord(guid.m_guid, none, nullptr, nullptr, false);

    if (name) {
        CGGameUI::DisplayError(ERR_RAID_MEMBER_REMOVED_S, name->m_name);
    }
}

// VERIFY: 4899d647 auto
// OFFSET: 0x00572530
void CGRaidInfo::UpdateRealStats(uint32_t count, WOWGUID leader) {
    if (count <= CGRaidInfo::MAX_RAID_MEMBERS) {
        CGRaidInfo::m_realNumMembers = count;
    }

    CGPartyInfo::m_realLeader = leader;
}

// VERIFY: 7768a0f0 auto
// OFFSET: 0x00572560
int32_t Packet_MSG_RAID_READY_CHECK_FINISHED(void* param, NETMESSAGE msgId, uint32_t time, CDataStore* msg) {
    CGRaidInfo::m_readyCheckTime = 0;
    FrameScript_SignalEvent(SCRIPT_EVENT_READY_CHECK_FINISHED, "%b", 0);
    CGRaidInfo::m_readyCheckInitiator = WOWGUID();
    return 1;
}

// VERIFY: 1ed45d01 auto
// OFFSET: 0x005725A0
int32_t Packet_SMSG_RAID_READY_CHECK_ERROR(void* param, NETMESSAGE msgId, uint32_t time, CDataStore* msg) {
    CGGameUI::DisplayError(ERR_READY_CHECK_THROTTLED);
    return 1;
}

// VERIFY: 495286f8 manual
// OFFSET: 0x005725C0
int32_t Packet_MSG_NOTIFY_PARTY_SQUELCH(void* param, NETMESSAGE msgId, uint32_t time, CDataStore* msg) {
    uint32_t squelched;
    msg->Get(squelched);

    if (squelched) {
        CGGameUI::DisplayError(ERR_PLAYER_SILENCED);
    } else {
        CGGameUI::DisplayError(ERR_PLAYER_UNSILENCED);
    }

    return 1;
}

// VERIFY: 03dd0fd2 auto
// OFFSET: 0x00572610
int32_t Packet_SMSG_ECHO_PARTY_SQUELCH(void* param, NETMESSAGE msgId, uint32_t time, CDataStore* msg) {
    WOWGUID guid;
    uint32_t squelched;
    msg->Get(guid.m_guid);
    msg->Get(squelched);
    WOWGUID none = WOWGUID();
    NameCache* name = g_nameDBCache.GetRecord(guid.m_guid, none, nullptr, nullptr, false);

    if (!name) {
        return 1;
    }

    if (!squelched) {
        CGGameUI::DisplayError(ERR_PLAYER_UNSILENCED_ECHO, name->m_name);
        return 1;
    }

    CGGameUI::DisplayError(ERR_PLAYER_SILENCED_ECHO, name->m_name);
    return 1;
}

// VERIFY: 31ede3a3 auto
// OFFSET: 0x005724E0
static void SignalReadyCheckConfirmEvents(const WOWGUID& guid, int32_t ready) {
    int32_t count;
    char** tokens = Script_GetTokenIDsFromGUID(guid, &count);

    for (int32_t i = 0; i < count; i++) {
        FrameScript_SignalEvent(SCRIPT_EVENT_READY_CHECK_CONFIRM, "%s%b", tokens[i], ready);
    }
}

// VERIFY: a7e70558 manual
// OFFSET: 0x00572690
int32_t CGRaidInfo::GetSelectedMemberIndex() {
    if (!CGRaidInfo::m_selectedMember) {
        return -1;
    }

    uint32_t i = 0;

    if (!CGRaidInfo::m_numMembers) {
        return -1;
    }

    while (CGRaidInfo::m_members[i]->m_guid != CGRaidInfo::m_selectedMember) {
        if (++i >= CGRaidInfo::m_numMembers) {
            return -1;
        }
    }

    return i;
}

// VERIFY: df976625 manual
// OFFSET: 0x005726F0
BOOL IsGuidInMyRaid(const WOWGUID& guid) {
    if (!guid) {
        return 0;
    }

    for (uint32_t i = 0; i < CGRaidInfo::m_numMembers; i++) {
        if (CGRaidInfo::m_members[i]->m_guid == guid) {
            return 1;
        }
    }

    return 0;
}

// VERIFY: 2f9aefc8 manual
// OFFSET: 0x00572740
BOOL CGRaidInfo::IsPlayerRaidOfficer(const WOWGUID& guid) {
    if (!guid) {
        return 0;
    }

    for (uint32_t i = 0; i < CGRaidInfo::m_numMembers; i++) {
        if (CGRaidInfo::m_members[i]->m_guid == guid) {
            return CGRaidInfo::m_members[i]->m_rank > CGRaidMember::RANK::MEMBER || CGPartyInfo::m_leader == guid;
        }
    }

    return 0;
}

// VERIFY: 0cbc8b71 manual
// OFFSET: 0x00572ED0
void CGRaidInfo::SetRaidTarget(uint32_t index, const WOWGUID& guid) {
    CGUnit_C* previous = static_cast<CGUnit_C*>(ClntObjMgrObjectPtr(CGRaidInfo::m_raidTargets[index], TYPE_UNIT, __FILE__, __LINE__));
    CGRaidInfo::m_raidTargets[index] = guid;

    if (previous) {
        previous->NamePlateUpdateRaidTarget();
    }

    CGUnit_C* unit = static_cast<CGUnit_C*>(ClntObjMgrObjectPtr(guid, TYPE_UNIT, __FILE__, __LINE__));

    if (unit) {
        unit->NamePlateUpdateRaidTarget();
    }
}

// VERIFY: 3bba49eb auto
// OFFSET: 0x00572F50
BOOL CGRaidInfo::IsPVPRaid() {
    MapRec* map = g_mapDB.GetRecord(CGGameUI::m_iCurrentMapID);

    if (map && map->m_instanceType == MAP_INSTANCE_TYPE::MAP_INSTANCE_TYPE_PVP_BATTLEFIELD) {
        return 1;
    }

    return map->m_instanceType == MAP_INSTANCE_TYPE::MAP_INSTANCE_TYPE_ARENA_BATTLEFIELD;
}

// VERIFY: 0cb73745 auto
// OFFSET: 0x00572D60
void RaidRosterNameCallback(int32_t id, const WOWGUID& guid, void* param, bool success) {
    if (!s_pendingNameQueries || !--s_pendingNameQueries) {
        FrameScript_SignalEvent(SCRIPT_EVENT_RAID_ROSTER_UPDATE, nullptr);
        Script_SendUniqueSignal(SCRIPT_EVENT_PARTY_MEMBERS_CHANGED);
    }
}

// VERIFY: 4fd1911a auto
// OFFSET: 0x00572D90
static void RaidMemberAddedNameCallback(int32_t id, const WOWGUID& guid, void* param, bool success) {
    if (!success) {
        return;
    }

    WOWGUID none = WOWGUID();
    NameCache* name = g_nameDBCache.GetRecord(guid.m_guid, none, nullptr, nullptr, false);

    if (!name) {
        return;
    }

    CGGameUI::DisplayError(ERR_RAID_MEMBER_ADDED_S, name->m_name);
    char fullName[256];

    name->FullName(fullName, sizeof(fullName));

    CGAutoCompleteName::SetName(guid, fullName, false);
}

// VERIFY: 642f8d2b auto
// OFFSET: 0x00572E40
void CGRaidInfo::EnterWorld() {
    uint32_t i = 0;

    for (; i < CGRaidInfo::m_numMembers; i++) {
        if (!CGRaidInfo::m_members[i]->m_guid) {
            break;
        }
    }

    if (i >= CGRaidInfo::m_numMembers) {
        return;
    }

    CGRaidInfo::m_members[i]->m_guid = ClntObjMgrGetActivePlayer();
    CGRaidMember* member = CGRaidInfo::m_members[i];

    if (g_nameDBCache.GetRecord(member->m_guid.m_guid, member->m_guid, RaidRosterNameCallback, nullptr, false)) {
        if (!s_pendingNameQueries) {
            FrameScript_SignalEvent(SCRIPT_EVENT_RAID_ROSTER_UPDATE, nullptr);
        }
    } else {
        s_pendingNameQueries++;
    }
}

// VERIFY: 6bb7db76 manual
// OFFSET: 0x005728C0
uint32_t GetRaidTargetIndexFromGuid(WOWGUID guid) {
    uint32_t index = 0;

    while (CGRaidInfo::m_raidTargets[index] != guid) {
        if (++index >= sizeof(CGRaidInfo::m_raidTargets) / sizeof(CGRaidInfo::m_raidTargets[0])) {
            return CGRaidInfo::NUM_RAID_ICONS;
        }
    }

    return index;
}

// VERIFY: 37639a60 manual
// OFFSET: 0x005727B0
CGPartyMemberState* CGRaidInfo::GetRemoteStats(const WOWGUID& guid) {
    if (!guid) {
        return nullptr;
    }

    for (uint32_t i = 0; i < sizeof(CGRaidInfo::m_members) / sizeof(CGRaidInfo::m_members[0]); i++) {
        if (CGRaidInfo::m_members[i]->m_guid == guid) {
            return &CGRaidInfo::m_members[i]->m_stats;
        }
    }

    return nullptr;
}

// VERIFY: a4ba6b2b manual
// OFFSET: 0x00572850
CGPartyPetState* CGRaidInfo::GetRemotePetStats(const WOWGUID& guid) {
    if (!guid) {
        return nullptr;
    }

    for (uint32_t i = 0; i < sizeof(CGRaidInfo::m_members) / sizeof(CGRaidInfo::m_members[0]); i++) {
        CGRaidMember* member = CGRaidInfo::m_members[i];

        if (member->m_guid && (member->m_stats.m_flags & CGPartyMemberState::MEMBER_FLAG_CONNECTED) && member->m_stats.m_pet.m_guid == guid) {
            return &CGRaidInfo::m_members[i]->m_stats.m_pet;
        }
    }

    return nullptr;
}

// VERIFY: 52124f6c manual
// OFFSET: 0x00573150
BOOL CGRaidInfo::IsPetInRaid(const WOWGUID& guid, int32_t* index) {
    if (!guid) {
        return 0;
    }

    for (uint32_t i = 0; i < CGRaidInfo::m_numMembers; i++) {
        CGRaidMember* member = CGRaidInfo::m_members[i];

        if (!member) {
            continue;
        }

        CGPlayer_C* player = static_cast<CGPlayer_C*>(ClntObjMgrObjectPtr(member->m_guid, TYPE_PLAYER, __FILE__, __LINE__));
        bool match;

        if (player) {
            const WOWGUID& pet = player->m_unit->unitFieldCharm ? player->m_unit->unitFieldCharm : player->m_unit->unitFieldSummon;
            match = pet == guid;
        } else {
            match = (member->m_stats.m_flags & CGPartyMemberState::MEMBER_FLAG_CONNECTED) && member->m_stats.m_pet.m_guid == guid;
        }

        if (match) {
            if (index) {
                *index = i;
            }

            return 1;
        }
    }

    return 0;
}

// VERIFY: ded99c24 manual
// OFFSET: 0x005743B0
int32_t Packet_MSG_RAID_TARGET_UPDATE(void* param, NETMESSAGE msgId, uint32_t time, CDataStore* msg) {
    WOWGUID setter = WOWGUID();
    uint8_t full;
    msg->Get(full);

    if (full) {
        WOWGUID previous[CGRaidInfo::NUM_RAID_ICONS];
        memcpy(previous, CGRaidInfo::m_raidTargets, sizeof(previous));
        memset(CGRaidInfo::m_raidTargets, 0, sizeof(CGRaidInfo::m_raidTargets));

        for (uint32_t i = 0; i < CGRaidInfo::NUM_RAID_ICONS; i++) {
            if (previous[i]) {
                CGUnit_C* unit = static_cast<CGUnit_C*>(ClntObjMgrObjectPtr(previous[i], TYPE_UNIT, __FILE__, __LINE__));

                if (unit) {
                    unit->NamePlateUpdateRaidTarget();
                }
            }
        }
    } else {
        msg->Get(setter.m_guid);
    }

    uint8_t index = 0;
    WOWGUID target = WOWGUID();

    while (!msg->IsRead()) {
        msg->Get(index);
        msg->Get(target.m_guid);

        if (index < CGRaidInfo::NUM_RAID_ICONS) {
            CGRaidInfo::SetRaidTarget(index, target);
        }
    }

    FrameScript_SignalEvent(SCRIPT_EVENT_RAID_TARGET_UPDATE, nullptr);

    if (!full && setter && target) {
        CGChat::InformTargetIcon(setter, target, index);
    }

    return 1;
}

// VERIFY: 9364bff5 manual
// OFFSET: 0x005744F0
int32_t Packet_MSG_RAID_READY_CHECK_CONFIRM(void* param, NETMESSAGE msgId, uint32_t time, CDataStore* msg) {
    WOWGUID guid = WOWGUID();
    msg->Get(guid.m_guid);
    uint8_t ready = 0;

    if (!msg->IsRead()) {
        msg->Get(ready);
    }

    bool pending = false;
    bool found = false;
    char buffer[256];

    if (CGRaidInfo::m_numMembers) {
        bool initiator = CGRaidInfo::m_readyCheckInitiator == ClntObjMgrGetActivePlayer();

        for (uint32_t i = 0; i < CGRaidInfo::m_numMembers; i++) {
            CGRaidMember* member = CGRaidInfo::m_members[i];

            if (member->m_guid == guid) {
                member->m_readyCheckPending = 0;
                CGRaidInfo::m_members[i]->m_readyCheckReady = ready;
                found = true;

                if (!ready) {
                    WOWGUID none = WOWGUID();
                    NameCache* name = g_nameDBCache.GetRecord(CGRaidInfo::m_members[i]->m_guid.m_guid, none, nullptr, nullptr, false);

                    if (name && initiator) {
                        SStrPrintf(buffer, sizeof(buffer), FrameScript_GetText("RAID_MEMBER_NOT_READY", -1, GENDER_NOT_APPLICABLE), name->m_name);
                        CGChat::AddChatMessage(buffer, CHAT_MSG_SYSTEM, nullptr, 0, nullptr, nullptr, nullptr, WOWGUID(), 0, WOWGUID(), 0, false, nullptr);
                    }
                }

                SignalReadyCheckConfirmEvents(guid, ready);
            }

            member = CGRaidInfo::m_members[i];

            if (pending || ((member->m_stats.m_flags & CGPartyMemberState::MEMBER_FLAG_CONNECTED) && member->m_readyCheckPending)) {
                pending = true;

                if (found) {
                    return 1;
                }
            } else {
                pending = false;
            }
        }

        if (pending) {
            return 1;
        }
    } else {
        for (uint32_t i = 0; i < CGPartyInfo::GetNumPartyMembers(); i++) {
            PartyReadyCheckInfo info;
            CGPartyInfo::GetReadyCheckInfo(&info, i);

            if (info.m_guid == guid) {
                info.m_pending = 0;
                info.m_ready = ready;
                CGPartyInfo::SetReadyCheckInfo(&info, i);
                found = true;

                if (!ready) {
                    WOWGUID none = WOWGUID();
                    NameCache* name = g_nameDBCache.GetRecord(info.m_guid.m_guid, none, nullptr, nullptr, false);

                    if (name) {
                        SStrPrintf(buffer, sizeof(buffer), FrameScript_GetText("RAID_MEMBER_NOT_READY", -1, GENDER_NOT_APPLICABLE), name->m_name);
                        CGChat::AddChatMessage(buffer, CHAT_MSG_SYSTEM, nullptr, 0, nullptr, nullptr, nullptr, WOWGUID(), 0, WOWGUID(), 0, false, nullptr);
                    }
                }

                SignalReadyCheckConfirmEvents(guid, ready);
            }

            CGPartyMemberState* state = CGPartyInfo::m_members[i] ? &s_partyMemberStates[i] : nullptr;

            if (pending || (state && (state->m_flags & CGPartyMemberState::MEMBER_FLAG_CONNECTED) && i < CGPartyInfo::MAX_PARTY_MEMBERS && CGRaidInfo::m_partyReadyCheckPending[i])) {
                pending = true;

                if (found) {
                    return 1;
                }
            } else {
                pending = false;
            }
        }

        if (pending) {
            return 1;
        }
    }

    CGRaidInfo::m_readyCheckTime = OsGetAsyncTimeMs() - 1;
    CGRaidInfo::CheckReadyCheckTime();
    return 1;
}

// VERIFY: 4dc0a7ac manual
// OFFSET: 0x005747D0
void CGRaidInfo::InitiateReadyCheck(const char* name) {
    uint32_t now = OsGetAsyncTimeMs();
    uint32_t remaining;

    if (CGRaidInfo::m_readyCheckTime && static_cast<int32_t>(now - CGRaidInfo::m_readyCheckTime) < 0) {
        remaining = CGRaidInfo::m_readyCheckTime - now;
    } else {
        remaining = 0;
    }

    FrameScript_SignalEvent(SCRIPT_EVENT_READY_CHECK, "%s%d", name, remaining / 1000);

    if (CGRaidInfo::m_readyCheckInitiator != ClntObjMgrGetActivePlayer()) {
        CGGameUI::DisplayError(ERR_RAID_LEADER_READY_CHECK_START_S, name);
        return;
    }

    if (CGRaidInfo::m_readyCheckTimer) {
        ClientKillTimer(CGRaidInfo::m_readyCheckTimer, CGRaidInfo::ProcessReadyCheckTimer, "ProcessReadyCheckTimer");
        CGRaidInfo::m_readyCheckTimer = 0;
    }

    CGRaidInfo::m_readyCheckTimer = ClientSetTimer(30000, CGRaidInfo::ProcessReadyCheckTimer, nullptr);
}

// VERIFY: be40c141 auto
// OFFSET: 0x00574D00
static void ReadyCheckNameCallback(int32_t id, const WOWGUID& guid, void* param, bool success) {
    WOWGUID none = WOWGUID();
    NameCache* name = g_nameDBCache.GetRecord(guid.m_guid, none, nullptr, nullptr, false);

    if (name) {
        CGRaidInfo::InitiateReadyCheck(name->m_name);
    }
}

// VERIFY: a30fa835 auto
// OFFSET: 0x00574D50
int32_t Packet_MSG_RAID_READY_CHECK(void* param, NETMESSAGE msgId, uint32_t time, CDataStore* msg) {
    WOWGUID initiator;
    msg->Get(initiator.m_guid);
    CGRaidInfo::m_readyCheckInitiator = initiator;
    CGRaidInfo::m_readyCheckTime = OsGetAsyncTimeMs() + 30000;

    if (initiator == ClntObjMgrGetActivePlayer()) {
        CGChat::AddChatMessage(FrameScript_GetText("READY_CHECK_START", -1, GENDER_NOT_APPLICABLE), CHAT_MSG_SYSTEM, nullptr, 0, nullptr, nullptr, nullptr, WOWGUID(), 0, WOWGUID(), 0, false, nullptr);
    }

    if (CGRaidInfo::m_numMembers) {
        CGRaidMember* self = CGRaidInfo::FindMemberByGuid(ClntObjMgrGetActivePlayer());

        if (self && self->m_rank > CGRaidMember::RANK::MEMBER) {
            for (uint32_t i = 0; i < CGRaidInfo::m_numMembers; i++) {
                CGRaidMember* member = CGRaidInfo::m_members[i];

                if (member->m_guid) {
                    if (member->m_guid == initiator) {
                        member->m_readyCheckPending = 0;
                        CGRaidInfo::m_members[i]->m_readyCheckReady = 1;
                    } else {
                        member->m_readyCheckPending = 1;
                    }
                }
            }
        }
    } else if (CGPartyInfo::m_leader == ClntObjMgrGetActivePlayer()) {
        for (uint32_t i = 0; i < CGPartyInfo::GetNumPartyMembers(); i++) {
            if (GetPartyMemberGUID(i)) {
                PartyReadyCheckInfo info;
                CGPartyInfo::GetReadyCheckInfo(&info, i);

                if (info.m_guid == initiator) {
                    info.m_pending = 0;
                    info.m_ready = 1;
                } else {
                    info.m_pending = 1;
                }

                CGPartyInfo::SetReadyCheckInfo(&info, i);
            }
        }
    }

    NameCache* name = g_nameDBCache.GetRecord(initiator.m_guid, initiator, &ReadyCheckNameCallback, nullptr, false);

    if (name) {
        CGRaidInfo::InitiateReadyCheck(name->m_name);
    }

    return 1;
}

// VERIFY: ccf05258 manual
// OFFSET: 0x00574880
void CGRaidInfo::RosterUpdateRefreshReadyCheck(uint32_t removed, WOWGUID leader) {
    if (!CGRaidInfo::m_numMembers || !CGPartyInfo::m_members[0] || leader != CGPartyInfo::m_leader) {
        CGRaidInfo::m_readyCheckTime = 0;
        FrameScript_SignalEvent(SCRIPT_EVENT_READY_CHECK_FINISHED, "%b", 1);
        CGRaidInfo::m_readyCheckInitiator = WOWGUID();

        if (CGRaidInfo::m_readyCheckTimer) {
            ClientKillTimer(CGRaidInfo::m_readyCheckTimer, CGRaidInfo::ProcessReadyCheckTimer, "ProcessReadyCheckTimer");
            CGRaidInfo::m_readyCheckTimer = 0;
        }

        return;
    }

    WOWGUID player = ClntObjMgrGetActivePlayer();
    uint32_t count = CGRaidInfo::m_numMembers;
    bool done;

    if (count) {
        if (!CGRaidInfo::m_readyCheckTime || !removed || !player || !CGRaidInfo::IsPlayerRaidOfficer(player)) {
            return;
        }

        uint32_t i = 0;

        while (i < count && !(CGRaidInfo::m_members[i]->m_readyCheckPending && (CGRaidInfo::m_members[i]->m_stats.m_flags & CGPartyMemberState::MEMBER_FLAG_CONNECTED))) {
            i++;
        }

        done = i == count;
    } else {
        if (!CGRaidInfo::m_readyCheckTime || !removed || !player || player != CGPartyInfo::m_leader) {
            return;
        }

        uint32_t i = 0;

        for (; i < CGPartyInfo::GetNumPartyMembers(); i++) {
            CGPartyMemberState* state = CGPartyInfo::GetMemberState(i);

            if (state && (state->m_flags & CGPartyMemberState::MEMBER_FLAG_CONNECTED) && CGRaidInfo::IsPartyMemberReadyCheckPending(i)) {
                break;
            }
        }

        done = i == CGPartyInfo::GetNumPartyMembers();
    }

    if (done) {
        CGRaidInfo::m_readyCheckTime = OsGetAsyncTimeMs() - 1;
        CGRaidInfo::CheckReadyCheckTime();
    }
}

// VERIFY: 7baa5663 manual
// OFFSET: 0x00574F10
void CGRaidInfo::UpdateRoster(const WOWGUID* guids, const uint32_t* subgroups, const uint8_t* flags, const uint32_t* roles, const uint8_t* online, uint32_t count, uint8_t battleground) {
    STORM_ASSERT_FATAL(count <= CGRaidInfo::MAX_RAID_MEMBERS); // 3.0: "count <= (sizeof(m_members) / sizeof(m_members[0]))"

    if (count) {
        CGTutorial::TriggerTutorial(TUTORIAL::TUTORIAL_RAID_GROUPS);
    }

    uint32_t oldCount = CGRaidInfo::m_numMembers;
    int32_t joining = oldCount == 0;

    if (s_pendingNameQueries) {
        for (uint32_t i = 0; i < CGRaidInfo::m_numMembers; i++) {
            g_nameDBCache.CancelCallback(CGRaidInfo::m_members[i]->m_guid.m_guid, RaidRosterNameCallback, nullptr);
        }

        oldCount = CGRaidInfo::m_numMembers;
    }

    uint32_t addedCount = 0;
    WOWGUID* added = static_cast<WOWGUID*>(alloca(sizeof(WOWGUID) * count));
    uint32_t removedCount = 0;
    WOWGUID* removed = static_cast<WOWGUID*>(alloca(sizeof(WOWGUID) * oldCount));
    CGPartyMemberState* stats = static_cast<CGPartyMemberState*>(alloca(sizeof(CGPartyMemberState) * count));

    for (uint32_t i = 0; i < count; i++) {
        uint32_t j = 0;

        for (; j < oldCount; j++) {
            if (guids[i] == CGRaidInfo::m_members[j]->m_guid) {
                memcpy(&stats[i], &CGRaidInfo::m_members[j]->m_stats, sizeof(CGPartyMemberState));
                oldCount = CGRaidInfo::m_numMembers;
                break;
            }
        }

        if (j != oldCount) {
            continue;
        }

        memset(&stats[i], 0, sizeof(CGPartyMemberState));
        stats[i].m_health = 1;
        stats[i].m_maxHealth = 1;
        stats[i].m_power = 1;
        stats[i].m_maxPower = 1;

        if (oldCount) {
            NameCache* name = g_nameDBCache.GetRecord(guids[i].m_guid, guids[i], RaidMemberAddedNameCallback, nullptr, false);
            const char* fullNamePtr = nullptr;
            char fullName[256];

            if (name) {
                CGGameUI::DisplayError(ERR_RAID_MEMBER_ADDED_S, name->m_name);

                name->FullName(fullName, sizeof(fullName));

                fullNamePtr = fullName;
            }

            CGAutoCompleteName::AddFlags(guids[i], AUTOCOMPLETE_FLAG_IN_GROUP, 0, fullNamePtr);
            oldCount = CGRaidInfo::m_numMembers;
        }

        added[addedCount++] = guids[i];
    }

    if (CGRaidInfo::m_rosterCounter == battleground) {
        for (uint32_t j = 0; j < oldCount; j++) {
            uint32_t i = 0;

            while (i < count && CGRaidInfo::m_members[j]->m_guid != guids[i]) {
                i++;
            }

            if (i != count) {
                continue;
            }

            NameCache* name = g_nameDBCache.GetRecord(CGRaidInfo::m_members[j]->m_guid.m_guid, CGRaidInfo::m_members[j]->m_guid, RaidMemberRemovedNameCallback, nullptr, false);

            if (name && ClntObjMgrGetActivePlayer()) {
                CGGameUI::DisplayError(ERR_RAID_MEMBER_REMOVED_S, name->m_name);
                CGAutoCompleteName::RemoveFlags(CGRaidInfo::m_members[j]->m_guid, AUTOCOMPLETE_FLAG_IN_GROUP);
            }

            oldCount = CGRaidInfo::m_numMembers;
            removed[removedCount++] = CGRaidInfo::m_members[j]->m_guid;
        }
    }

    CGRaidInfo::m_rosterCounter = battleground;

    if (!oldCount) {
        CGGameUI::DisplayError(ERR_RAID_YOU_JOINED);
        oldCount = CGRaidInfo::m_numMembers;
    }

    PartyReadyCheckInfo* previous = static_cast<PartyReadyCheckInfo*>(alloca(sizeof(PartyReadyCheckInfo) * oldCount));
    WOWGUID leader = WOWGUID();

    for (uint32_t i = 0; i < oldCount; i++) {
        CGRaidMember* member = CGRaidInfo::m_members[i];
        previous[i].m_guid = member->m_guid;
        previous[i].m_pending = member->m_readyCheckPending;
        previous[i].m_ready = member->m_readyCheckReady;

        if (member->m_rank == CGRaidMember::RANK::LEADER) {
            leader = member->m_guid;
        }
    }

    s_pendingNameQueries = 0;
    CGRaidInfo::m_numMembers = count;

    for (uint32_t i = 0; i < CGRaidInfo::m_numMembers; i++) {
        CGRaidMember* member = CGRaidInfo::m_members[i];
        member->m_guid = guids[i];
        member->m_subgroup = subgroups[i];
        member->m_assignments = flags[i];
        member->m_groupRole = roles[i];
        member->m_rank = member->m_guid == CGPartyInfo::m_leader ? CGRaidMember::RANK::LEADER : static_cast<CGRaidMember::RANK>(flags[i] & CGPartyInfo::ASSIGNMENT_FLAGS::ASSISTANT);
        memcpy(&member->m_stats, &stats[i], sizeof(CGPartyMemberState));

        if (online[i]) {
            member->m_stats.m_flags |= CGPartyMemberState::MEMBER_FLAG_CONNECTED;
        } else {
            member->m_stats.m_flags &= ~CGPartyMemberState::MEMBER_FLAG_CONNECTED;
        }

        uint32_t j = 0;

        while (j < oldCount && member->m_guid != previous[j].m_guid) {
            j++;
        }

        if (j < oldCount) {
            member->m_readyCheckPending = previous[j].m_pending;
            member->m_readyCheckReady = previous[j].m_ready;
        } else {
            member->m_readyCheckPending = 0;
            member->m_readyCheckReady = 0;
        }

        if (member->m_guid && !g_nameDBCache.GetRecord(member->m_guid.m_guid, member->m_guid, RaidRosterNameCallback, nullptr, false)) {
            s_pendingNameQueries++;
        }
    }

    for (uint32_t i = 0; i < removedCount; i++) {
        CGUnit_C* unit = static_cast<CGUnit_C*>(ClntObjMgrObjectPtr(removed[i], TYPE_PLAYER, __FILE__, __LINE__));

        if (!unit) {
            CGGameUI::ClearTarget(removed[i], 1);
            continue;
        }

        const WOWGUID& petGuid = unit->m_unit->unitFieldCharm.m_guid ? unit->m_unit->unitFieldCharm : unit->m_unit->unitFieldSummon;

        if (petGuid) {
            CGUnit_C* pet = static_cast<CGUnit_C*>(ClntObjMgrObjectPtr(petGuid, TYPE_UNIT, __FILE__, __LINE__));

            if (pet) {
                pet->UnregisterScript(CGUnit_C::SCRIPT_REGISTRATION_RAID_PET);
            } else {
                CGGameUI::ClearTarget(petGuid, 1);
            }
        }

        unit->UnregisterScript(CGUnit_C::SCRIPT_REGISTRATION_RAID);
    }

    for (uint32_t i = 0; i < addedCount; i++) {
        CGUnit_C* unit = static_cast<CGUnit_C*>(ClntObjMgrObjectPtr(added[i], TYPE_PLAYER, __FILE__, __LINE__));

        if (unit) {
            unit->RegisterScript(CGUnit_C::SCRIPT_REGISTRATION_RAID);
            const WOWGUID& petGuid = unit->m_unit->unitFieldCharm.m_guid ? unit->m_unit->unitFieldCharm : unit->m_unit->unitFieldSummon;
            CGUnit_C* pet = static_cast<CGUnit_C*>(ClntObjMgrObjectPtr(petGuid, TYPE_UNIT, __FILE__, __LINE__));

            if (pet) {
                pet->RegisterScript(CGUnit_C::SCRIPT_REGISTRATION_RAID_PET);
            }
        } else {
            CDataStore msg;
            msg.Put(static_cast<uint32_t>(CMSG_REQUEST_PARTY_MEMBER_STATS));
            msg.Put(added[i].m_guid);
            msg.Finalize();
            ClientServices::Send2(&msg);
        }
    }

    if (!s_pendingNameQueries) {
        FrameScript_SignalEvent(SCRIPT_EVENT_RAID_ROSTER_UPDATE, nullptr);
    }

    FrameScript_SignalEvent(SCRIPT_EVENT_PLAYER_ROLES_ASSIGNED, nullptr);

    if (joining) {
        CDataStore msg;
        msg.Put(static_cast<uint32_t>(MSG_RAID_TARGET_UPDATE));
        msg.Put(static_cast<uint8_t>(255));
        msg.Finalize();
        ClientServices::Send2(&msg);
    }

    CGRaidInfo::RosterUpdateRefreshReadyCheck(removedCount, leader);
}

// VERIFY: 268f30a3 manual
// OFFSET: 0x005756C0
void CGRaidInfo::InitializeGame() {
    ClientServices::SetMessageHandler(MSG_RAID_TARGET_UPDATE, Packet_MSG_RAID_TARGET_UPDATE, nullptr);
    ClientServices::SetMessageHandler(MSG_RAID_READY_CHECK, Packet_MSG_RAID_READY_CHECK, nullptr);
    ClientServices::SetMessageHandler(MSG_RAID_READY_CHECK_CONFIRM, Packet_MSG_RAID_READY_CHECK_CONFIRM, nullptr);
    ClientServices::SetMessageHandler(MSG_RAID_READY_CHECK_FINISHED, Packet_MSG_RAID_READY_CHECK_FINISHED, nullptr);
    ClientServices::SetMessageHandler(SMSG_READY_CHECK_ERROR, Packet_SMSG_RAID_READY_CHECK_ERROR, nullptr);
    ClientServices::SetMessageHandler(MSG_NOTIFY_PARTY_SQUELCH, Packet_MSG_NOTIFY_PARTY_SQUELCH, nullptr);
    ClientServices::SetMessageHandler(SMSG_ECHO_PARTY_SQUELCH, Packet_SMSG_ECHO_PARTY_SQUELCH, nullptr);
    CGRaidInfo::m_numMembers = 0;
    CGRaidInfo::m_realNumMembers = 0;
    CGRaidInfo::m_selectedMember = WOWGUID();
    s_pendingNameQueries = 0;
    CGRaidInfo::m_rosterCounter = 0xFF;
    memset(CGRaidInfo::m_raidTargets, 0, sizeof(CGRaidInfo::m_raidTargets));

    for (uint32_t i = 0; i < sizeof(CGRaidInfo::m_members) / sizeof(CGRaidInfo::m_members[0]); i++) {
        CGRaidInfo::m_members[i] = static_cast<CGRaidMember*>(SMemAlloc(sizeof(CGRaidMember), __FILE__, __LINE__, 0));
        memset(CGRaidInfo::m_members[i], 0, sizeof(CGRaidMember));
    }

    CGRaidInfo::m_readyCheckTime = 0;
    CGRaidInfo::m_readyCheckInitiator = WOWGUID();
    CGRaidInfo::m_readyCheckTimer = 0;
}

// VERIFY: f8514842 manual
// OFFSET: 0x00608130
int32_t CGRaidInfo::GetMemberIndexByGuid(WOWGUID guid) {
    for (uint32_t i = 0; i < CGRaidInfo::m_numMembers; i++) {
        if (CGRaidInfo::m_members[i]->m_guid == guid) {
            return i;
        }
    }

    return -1;
}

// VERIFY: f3031c34 auto
// OFFSET: 0x004FB0D0
CGRaidMember* CGRaidInfo::GetMember(uint32_t index) {
    if (index >= CGRaidInfo::m_numMembers) {
        return nullptr;
    }

    return CGRaidInfo::m_members[index];
}

// VERIFY: 2a11deb6 manual
// OFFSET: 0x00549670
CGRaidMember* CGRaidInfo::FindMemberByGuid(WOWGUID guid) {
    for (uint32_t i = 0; i < CGRaidInfo::m_numMembers; i++) {
        if (CGRaidInfo::m_members[i]->m_guid == guid) {
            return CGRaidInfo::m_members[i];
        }
    }

    return nullptr;
}

// VERIFY: 2ec03ec8 manual
// OFFSET: 0x00573200
BOOL CGRaidInfo::IsPlayerOrPetInRaid(const WOWGUID& guid) {
    if (!guid) {
        return 0;
    }

    for (uint32_t i = 0; i < CGRaidInfo::m_numMembers; i++) {
        CGRaidMember* member = CGRaidInfo::m_members[i];

        if (!member) {
            continue;
        }

        if (member->m_guid == guid) {
            return 1;
        }

        CGPlayer_C* player = static_cast<CGPlayer_C*>(ClntObjMgrObjectPtr(member->m_guid, TYPE_PLAYER, __FILE__, __LINE__));

        if (player) {
            CGUnitData* unit = player->m_unit;
            const WOWGUID& pet = unit->unitFieldCharm ? unit->unitFieldCharm : unit->unitFieldSummon;

            if (pet == guid) {
                return 1;
            }
        } else if ((member->m_stats.m_flags & CGPartyMemberState::MEMBER_FLAG_CONNECTED) && member->m_stats.m_pet.m_guid == guid) {
            return 1;
        }
    }

    return 0;
}

// VERIFY: 2ceb7b94 manual
// OFFSET: 0x005723E0
int32_t CGRaidInfo::GetPartyMemberIndex(WOWGUID guid) {
    for (int32_t i = 0; i < CGPartyInfo::MAX_PARTY_MEMBERS; i++) {
        if (CGPartyInfo::m_members[i] == guid) {
            return i;
        }
    }

    return -1;
}

// VERIFY: 7ec85a21 manual
// OFFSET: 0x00572450
BOOL CGRaidInfo::IsPartyMemberReadyCheckPending(uint32_t index) {
    return index < CGPartyInfo::MAX_PARTY_MEMBERS ? CGRaidInfo::m_partyReadyCheckPending[index] : 0;
}

// VERIFY: 1c65956c manual
// OFFSET: 0x00572470
BOOL CGRaidInfo::IsPartyMemberReadyCheckReady(uint32_t index) {
    return index < CGPartyInfo::MAX_PARTY_MEMBERS ? CGRaidInfo::m_partyReadyCheckReady[index] : 0;
}

// VERIFY: 052e75dd manual
// OFFSET: 0x00572800
CGPartyMemberState* CGRaidInfo::GetRemoteStatsFromPet(const WOWGUID& petGuid) {
    for (uint32_t i = 0; i < sizeof(CGRaidInfo::m_members) / sizeof(CGRaidInfo::m_members[0]); i++) {
        CGRaidMember* member = CGRaidInfo::m_members[i];

        if (member->m_guid && member->m_stats.m_pet.m_guid == petGuid) {
            return &CGRaidInfo::m_members[i]->m_stats;
        }
    }

    return nullptr;
}

// VERIFY: c00f8c5d manual
// OFFSET: 0x00572900
uint8_t CGRaidInfo::GetPartyAssignments(const WOWGUID& guid) {
    uint32_t i = 0;

    if (!CGRaidInfo::m_numMembers) {
        return 0;
    }

    while (CGRaidInfo::m_members[i]->m_guid != guid) {
        if (++i >= CGRaidInfo::m_numMembers) {
            return 0;
        }
    }

    return CGRaidInfo::m_members[i]->m_assignments;
}

// VERIFY: 747447c0 manual
// OFFSET: 0x00572950
int32_t CGRaidInfo::GetPartyAssignments(lua_State* L, int32_t assignment) {
    uint8_t flag = 0;

    if (assignment == CGPartyInfo::ASSIGNMENT::MAINTANK) {
        flag = CGPartyInfo::ASSIGNMENT_FLAGS::MAIN_TANK;
    } else if (assignment == CGPartyInfo::ASSIGNMENT::MAINASSIST) {
        flag = CGPartyInfo::ASSIGNMENT_FLAGS::MAIN_ASSIST;
    }

    if (lua_isstring(L, 2)) {
        const char* name = lua_tolstring(L, 2, nullptr);
        WOWGUID guid = CGGameUI::ClosestObjectMatch(name, TYPE_PLAYER, UNIT_TARGET_RAID_MEMBER, StringToBOOL(L, 3, 0), FLT_MAX, 0);

        if (!guid) {
            CGGameUI::DisplayError(ERR_TARGET_NOT_IN_GROUP_S, name);
            return 0;
        }

        if (CGRaidInfo::GetPartyAssignments(guid) & flag) {
            lua_pushnumber(L, 1.0);
        } else {
            lua_pushnil(L);
        }

        return 1;
    }

    int32_t count = 0;

    for (uint32_t i = 0; i < CGRaidInfo::m_numMembers; i++) {
        if (flag & CGRaidInfo::m_members[i]->m_assignments) {
            lua_checkstack(L, ++count);
            lua_pushnumber(L, i + 1);
        }
    }

    return count;
}

// VERIFY: 9af530d4 auto
// OFFSET: 0x00572A90
void CGRaidInfo::ClearRecruitAFriend(WOWGUID guid) {
    CGPartyMemberState* stats = CGRaidInfo::GetRemoteStats(guid);

    if (stats) {
        stats->m_flags &= ~CGPartyMemberState::MEMBER_FLAG_REFER_A_FRIEND;
    }
}

// VERIFY: 58d37c92 manual
// OFFSET: 0x00572F90
void CGRaidInfo::ClearRoster() {
    if (CGRaidInfo::m_numMembers) {
        CGGameUI::DisplayError(ERR_RAID_YOU_LEFT);
        CGRaidInfo::m_numMembers = 0;
        FrameScript_SignalEvent(SCRIPT_EVENT_RAID_ROSTER_UPDATE, nullptr);

        for (uint32_t i = 0; i < CGRaidInfo::MAX_RAID_MEMBERS; i++) {
            CGRaidInfo::m_members[i]->m_guid = WOWGUID();
        }
    }

    WOWGUID targets[CGRaidInfo::NUM_RAID_ICONS];
    memcpy(targets, CGRaidInfo::m_raidTargets, sizeof(targets));
    memset(CGRaidInfo::m_raidTargets, 0, sizeof(CGRaidInfo::m_raidTargets));

    for (uint32_t i = 0; i < CGRaidInfo::NUM_RAID_ICONS; i++) {
        if (!targets[i]) {
            continue;
        }

        CGUnit_C* unit = static_cast<CGUnit_C*>(ClntObjMgrObjectPtr(targets[i], TYPE_UNIT, __FILE__, __LINE__));

        if (unit) {
            unit->NamePlateUpdateRaidTarget();
        }
    }

    CGAutoCompleteName::RemoveFlagsFromAllNodes(AUTOCOMPLETE_FLAG_IN_GROUP);
    FrameScript_SignalEvent(SCRIPT_EVENT_RAID_TARGET_UPDATE, nullptr);
    FrameScript_SignalEvent(SCRIPT_EVENT_PLAYER_ROLES_ASSIGNED, nullptr);
}

// VERIFY: 9403a697 manual
// OFFSET: 0x00573070
void CGRaidInfo::EnableMember(CGPlayer_C* player, BOOL enable) {
    WOWGUID guid = player->m_obj->m_guid;
    uint32_t index;

    for (index = 0; index < CGRaidInfo::m_numMembers; index++) {
        if (CGRaidInfo::m_members[index]->m_guid == guid) {
            break;
        }
    }

    if (index == CGRaidInfo::m_numMembers || enable) {
        return;
    }

    player->FillPartyMemberState(&CGRaidInfo::m_members[index]->m_stats);

    CDataStore msg;
    msg.Put(static_cast<uint32_t>(CMSG_REQUEST_PARTY_MEMBER_STATS));
    msg.Put(player->m_obj->m_guid.m_guid);
    msg.Finalize();
    ClientServices::Send2(&msg);
}

// VERIFY: a1f440f2 manual
// OFFSET: 0x005732B0
void CGRaidInfo::SendReadyCheck() {
    WOWGUID player = ClntObjMgrGetActivePlayer();

    if (!player) {
        return;
    }

    if (CGRaidInfo::m_numMembers) {
        if (!CGRaidInfo::IsPlayerRaidOfficer(player)) {
            return;
        }
    } else if (player != CGPartyInfo::m_leader) {
        return;
    }

    uint32_t now = OsGetAsyncTimeMs();

    if (CGRaidInfo::m_readyCheckTime && static_cast<int32_t>(now - CGRaidInfo::m_readyCheckTime) < 0 && CGRaidInfo::m_readyCheckTime != now) {
        CGGameUI::DisplayError(ERR_READY_CHECK_IN_PROGRESS);
        return;
    }

    CDataStore msg;
    msg.Put(static_cast<uint32_t>(MSG_RAID_READY_CHECK));
    msg.Finalize();
    ClientServices::Send2(&msg);
}

// VERIFY: d4327f37 manual
// OFFSET: 0x00573390
void CGRaidInfo::CheckReadyCheckTime() {
    if (!CGRaidInfo::m_readyCheckTime || !CGRaidInfo::m_readyCheckInitiator || CGRaidInfo::m_readyCheckInitiator != ClntObjMgrGetActivePlayer() || static_cast<int32_t>(OsGetAsyncTimeMs() - CGRaidInfo::m_readyCheckTime) < 0) {
        return;
    }

    if (CGRaidInfo::m_readyCheckTimer) {
        ClientKillTimer(CGRaidInfo::m_readyCheckTimer, CGRaidInfo::ProcessReadyCheckTimer, "ProcessReadyCheckTimer");
        CGRaidInfo::m_readyCheckTimer = 0;
    }

    CGRaidInfo::m_readyCheckTime = 0;
    const char* format = FrameScript_GetText("RAID_MEMBERS_AFK", -1, GENDER_NOT_APPLICABLE);
    BOOL first = 1;
    int32_t allReady = 1;
    char names[512];

    if (CGRaidInfo::m_numMembers) {
        for (uint32_t i = 0; i < CGRaidInfo::m_numMembers; i++) {
            CGRaidMember* member = CGRaidInfo::m_members[i];

            if (!member->m_readyCheckReady) {
                allReady = 0;
            }

            if (!member->m_readyCheckPending) {
                continue;
            }

            WOWGUID none = WOWGUID();
            NameCache* name = g_nameDBCache.GetRecord(member->m_guid.m_guid, none, nullptr, nullptr, false);

            if (!name) {
                continue;
            }

            if (first) {
                SStrCopy(names, name->m_name, sizeof(names));
                first = 0;
            } else {
                SStrPack(names, ", ", sizeof(names));
                SStrPack(names, name->m_name, sizeof(names));
            }
        }
    } else {
        for (uint32_t i = 0; i < CGPartyInfo::GetNumPartyMembers(); i++) {
            if (i >= CGPartyInfo::MAX_PARTY_MEMBERS || !CGRaidInfo::m_partyReadyCheckReady[i]) {
                allReady = 0;
            }

            if (i >= CGPartyInfo::MAX_PARTY_MEMBERS || !CGRaidInfo::m_partyReadyCheckPending[i]) {
                continue;
            }

            WOWGUID none = WOWGUID();
            NameCache* name = g_nameDBCache.GetRecord(GetPartyMemberGUID(i).m_guid, none, nullptr, nullptr, false);

            if (!name) {
                continue;
            }

            if (first) {
                SStrCopy(names, name->m_name, sizeof(names));
                first = 0;
            } else {
                SStrPack(names, ", ", sizeof(names));
                SStrPack(names, name->m_name, sizeof(names));
            }
        }
    }

    if (!first) {
        char text[512];
        SStrPrintf(text, sizeof(text), format, names);
        CGChat::AddChatMessage(text, CHAT_MSG_SYSTEM, nullptr, 0, nullptr, nullptr, nullptr, WOWGUID(), 0, WOWGUID(), 0, false, nullptr);
    } else if (!allReady) {
        CGChat::AddChatMessage(FrameScript_GetText("READY_CHECK_FINISHED", -1, GENDER_NOT_APPLICABLE), CHAT_MSG_SYSTEM, nullptr, 0, nullptr, nullptr, nullptr, WOWGUID(), 0, WOWGUID(), 0, false, nullptr);
    } else {
        CGChat::AddChatMessage(FrameScript_GetText("READY_CHECK_ALL_READY", -1, GENDER_NOT_APPLICABLE), CHAT_MSG_SYSTEM, nullptr, 0, nullptr, nullptr, nullptr, WOWGUID(), 0, WOWGUID(), 0, false, nullptr);
    }

    CDataStore msg;
    msg.Put(static_cast<uint32_t>(MSG_RAID_READY_CHECK_FINISHED));
    msg.Finalize();
    ClientServices::Send2(&msg);
}

// VERIFY: 9571779b manual
// OFFSET: 0x00574310
void CGRaidInfo::ShutdownGame() {
    ClientServices::ClearMessageHandler(MSG_RAID_TARGET_UPDATE);
    ClientServices::ClearMessageHandler(MSG_RAID_READY_CHECK);
    ClientServices::ClearMessageHandler(MSG_RAID_READY_CHECK_CONFIRM);
    ClientServices::ClearMessageHandler(MSG_RAID_READY_CHECK_FINISHED);
    ClientServices::ClearMessageHandler(SMSG_READY_CHECK_ERROR);
    ClientServices::ClearMessageHandler(MSG_NOTIFY_PARTY_SQUELCH);
    ClientServices::ClearMessageHandler(SMSG_ECHO_PARTY_SQUELCH);

    for (uint32_t i = 0; i < CGRaidInfo::MAX_RAID_MEMBERS; i++) {
        delete CGRaidInfo::m_members[i];
        CGRaidInfo::m_members[i] = nullptr;
    }

    if (CGRaidInfo::m_readyCheckTimer) {
        ClientKillTimer(CGRaidInfo::m_readyCheckTimer, CGRaidInfo::ProcessReadyCheckTimer, "ProcessReadyCheckTimer");
    }
}

// VERIFY: 7980cdfb auto
// OFFSET: 0x00573670
int32_t CGRaidInfo::ProcessReadyCheckTimer(const void* data, void* param) {
    CGRaidInfo::m_readyCheckTimer = 0;
    CGRaidInfo::CheckReadyCheckTime();
    return 1;
}

// VERIFY: c54805fa auto
// OFFSET: 0x005EEB70
void CGRaidInfo::LeaveWorld() {
}

// VERIFY: 3ff51581 manual
// OFFSET: 0x00572B40
static int32_t Script_GetNumRaidMembers(lua_State* L) {
    lua_pushnumber(L, CGRaidInfo::m_numMembers);
    return 1;
}

// VERIFY: fcb45632 manual
// OFFSET: 0x00572B80
static int32_t Script_GetRealNumRaidMembers(lua_State* L) {
    lua_pushnumber(L, CGRaidInfo::m_realNumMembers);
    return 1;
}

// VERIFY: 8d0b38de auto
// OFFSET: 0x00573A60
static int32_t Script_IsRaidLeader(lua_State* L) {
    if (ClntObjMgrGetActivePlayer() == CGPartyInfo::m_leader) {
        lua_pushnumber(L, 1.0);
    } else {
        lua_pushnil(L);
    }

    return 1;
}

// VERIFY: ad4569ee auto
// OFFSET: 0x00573AB0
static int32_t Script_IsRealRaidLeader(lua_State* L) {
    if (ClntObjMgrGetActivePlayer() == CGPartyInfo::m_realLeader) {
        lua_pushnumber(L, 1.0);
    } else {
        lua_pushnil(L);
    }

    return 1;
}

// VERIFY: 3a66ce1f auto
// OFFSET: 0x00572BC0
static int32_t Script_SetRaidRosterSelection(lua_State* L) {
    if (!lua_isnumber(L, 1)) {
        luaL_error(L, "Usage: SetRaidRosterSelection(index)");
        return 0;
    }

    uint32_t index = static_cast<uint32_t>(lua_tonumber(L, 1)) - 1;

    if (index >= CGRaidInfo::m_numMembers) {
        CGRaidInfo::m_selectedMember = WOWGUID();
        return 0;
    }

    CGRaidInfo::m_selectedMember = CGRaidInfo::m_members[index]->m_guid;
    return 0;
}

// VERIFY: 452e857c manual
// OFFSET: 0x00572C80
static int32_t Script_GetReadyCheckTimeLeft(lua_State* L) {
    if (CGRaidInfo::m_numMembers || CGPartyInfo::m_members[0]) {
        uint32_t now = OsGetAsyncTimeMs();
        uint32_t remaining;

        if (CGRaidInfo::m_readyCheckTime && static_cast<int32_t>(now - CGRaidInfo::m_readyCheckTime) < 0) {
            remaining = CGRaidInfo::m_readyCheckTime - now;
        } else {
            remaining = 0;
        }

        lua_pushnumber(L, remaining / 1000);
        return 1;
    }

    lua_pushnumber(L, 0.0);
    return 1;
}

// VERIFY: c4260696 manual
// OFFSET: 0x00574A00
static int32_t Script_ConvertToRaid(lua_State* L) {
    if (CGPartyInfo::m_members[0] && CGPartyInfo::m_leader == ClntObjMgrGetActivePlayer()) {
        CGPlayer_C* player = static_cast<CGPlayer_C*>(ClntObjMgrObjectPtr(ClntObjMgrGetActivePlayer(), TYPE_PLAYER, __FILE__, __LINE__));

        if (player && static_cast<int32_t>(player->m_unit->unitFieldLevel) >= 10) {
            CDataStore msg;
            msg.Put(static_cast<uint32_t>(CMSG_GROUP_RAID_CONVERT));
            msg.Finalize();
            ClientServices::Send2(&msg);
        }
    }

    return 0;
}

// VERIFY: 2efa072d manual
// OFFSET: 0x005740C0
static int32_t Script_ConfirmReadyCheck(lua_State* L) {
    if (CGRaidInfo::m_numMembers || CGPartyInfo::m_members[0]) {
        uint32_t now = OsGetAsyncTimeMs();
        uint32_t remaining;

        if (CGRaidInfo::m_readyCheckTime && static_cast<int32_t>(now - CGRaidInfo::m_readyCheckTime) < 0) {
            remaining = CGRaidInfo::m_readyCheckTime - now;
        } else {
            remaining = 0;
        }

        if (remaining) {
            uint8_t ready = StringToBOOL(L, 1, 0);
            CDataStore msg;
            msg.Put(static_cast<uint32_t>(MSG_RAID_READY_CHECK));
            msg.Put(ready);
            msg.Finalize();
            ClientServices::Send2(&msg);
        }
    }

    return 0;
}

// VERIFY: a6457528 auto
// OFFSET: 0x00573B00
static int32_t Script_IsRaidOfficer(lua_State* L) {
    CGRaidMember* member = CGRaidInfo::FindMemberByGuid(ClntObjMgrGetActivePlayer());

    if (member && member->m_rank > CGRaidMember::RANK::MEMBER) {
        lua_pushnumber(L, 1.0);
    } else {
        lua_pushnil(L);
    }

    return 1;
}

// VERIFY: 9510fc76 manual
// OFFSET: 0x00574180
static int32_t Script_GetReadyCheckStatus(lua_State* L) {
    WOWGUID guid = GetGuidByKeyword(lua_tolstring(L, 1, nullptr));
    const char* status = nullptr;

    if (!CGRaidInfo::m_numMembers) {
        if (!CGPartyInfo::m_members[0] || CGPartyInfo::m_leader != ClntObjMgrGetActivePlayer()) {
            lua_pushstring(L, status);
            return 1;
        }

        int32_t index = CGRaidInfo::GetPartyMemberIndex(guid);
        uint32_t now = OsGetAsyncTimeMs();

        if (!CGRaidInfo::m_readyCheckTime || static_cast<int32_t>(now - CGRaidInfo::m_readyCheckTime) >= 0 || CGRaidInfo::m_readyCheckTime == now) {
            lua_pushstring(L, status);
            return 1;
        }

        if (index == -1) {
            if (guid == CGRaidInfo::m_readyCheckInitiator) {
                status = "ready";
            }

            lua_pushstring(L, status);
            return 1;
        }

        if (CGRaidInfo::IsPartyMemberReadyCheckPending(index)) {
            lua_pushstring(L, "waiting");
            return 1;
        }

        if (CGRaidInfo::IsPartyMemberReadyCheckReady(index)) {
            lua_pushstring(L, "ready");
            return 1;
        }

        lua_pushstring(L, "notready");
        return 1;
    }

    CGRaidMember* self = CGRaidInfo::FindMemberByGuid(ClntObjMgrGetActivePlayer());

    if (!self || self->m_rank <= CGRaidMember::RANK::MEMBER) {
        lua_pushstring(L, status);
        return 1;
    }

    CGRaidMember* member = CGRaidInfo::FindMemberByGuid(guid);
    uint32_t now = OsGetAsyncTimeMs();

    if (!CGRaidInfo::m_readyCheckTime || static_cast<int32_t>(now - CGRaidInfo::m_readyCheckTime) >= 0 || CGRaidInfo::m_readyCheckTime == now || !member) {
        lua_pushstring(L, status);
        return 1;
    }

    if (guid == CGRaidInfo::m_readyCheckInitiator) {
        lua_pushstring(L, "ready");
        return 1;
    }

    if (member->m_readyCheckPending) {
        lua_pushstring(L, "waiting");
        return 1;
    }

    if (member->m_readyCheckReady) {
        lua_pushstring(L, "ready");
        return 1;
    }

    lua_pushstring(L, "notready");
    return 1;
}

// VERIFY: 6d2243ec auto
// OFFSET: 0x00572AB0
static int32_t Script_GetRaidTargetIndex(lua_State* L) {
    if (!lua_isstring(L, 1)) {
        luaL_error(L, "Usage: GetRaidTargetIndex(unit)");
        return 0;
    }

    uint32_t index = GetRaidTargetIndexFromGuid(GetGuidByKeyword(lua_tolstring(L, 1, nullptr)));

    if (index == CGRaidInfo::NUM_RAID_ICONS) {
        lua_pushnil(L);
    } else {
        lua_pushnumber(L, index + 1);
    }

    return 1;
}

// VERIFY: 24f2f0b5 auto
// OFFSET: 0x00572C50
static int32_t Script_GetRaidRosterSelection(lua_State* L) {
    lua_pushnumber(L, CGRaidInfo::GetSelectedMemberIndex() + 1);
    return 1;
}

// VERIFY: 41c24d2f manual
// OFFSET: 0x00573690
static int32_t Script_GetRaidRosterInfo(lua_State* L) {
    if (!lua_isnumber(L, 1)) {
        luaL_error(L, "Usage: GetRaidRosterInfo(index)");
        return 0;
    }

    uint32_t index = static_cast<int32_t>(lua_tonumber(L, 1)) - 1;
    CGRaidMember* member;
    NameCache* name;
    WOWGUID none = WOWGUID();

    if (index >= CGRaidInfo::m_numMembers || !(member = CGRaidInfo::m_members[index]) || !(name = g_nameDBCache.GetRecord(member->m_guid.m_guid, none, nullptr, nullptr, false))) {
        lua_pushnil(L);
        lua_pushnumber(L, 0.0);
        lua_pushnumber(L, 1.0);
        lua_pushnumber(L, 1.0);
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
        return 14;
    }

    char fullName[308];
    lua_pushstring(L, name->FullName(fullName, 305));
    lua_pushnumber(L, member->m_rank);
    lua_pushnumber(L, member->m_subgroup + 1);
    CGUnit_C* unit = static_cast<CGUnit_C*>(ClntObjMgrObjectPtr(member->m_guid, TYPE_UNIT, __FILE__, __LINE__));

    if (unit) {
        lua_pushnumber(L, static_cast<int32_t>(unit->m_unit->unitFieldLevel));
    } else if (member->m_stats.m_flags & CGPartyMemberState::MEMBER_FLAG_CONNECTED) {
        lua_pushnumber(L, member->m_stats.m_level);
    } else {
        lua_pushnumber(L, 0.0);
    }

    ChrClassesRec* chrClass = g_chrClassesDB.GetRecord(name->m_class);
    const char* className = CGUnit_C::GetDisplayClassName(nullptr, name);

    if (chrClass && className) {
        lua_pushstring(L, className);
        lua_pushstring(L, chrClass->m_filename);
    } else {
        lua_pushnil(L);
        lua_pushnil(L);
    }

    if (unit || (member->m_stats.m_flags & CGPartyMemberState::MEMBER_FLAG_CONNECTED)) {
        int32_t zoneID = unit ? CGGameUI::m_areaID : member->m_stats.m_zoneID;
        AreaTableRec* area = g_areaTableDB.GetRecord(zoneID);

        if (area) {
            lua_pushstring(L, area->m_areaName);
        } else {
            lua_pushnil(L);
        }

        lua_pushnumber(L, 1.0);
    } else {
        lua_pushstring(L, FrameScript_GetText("PLAYER_OFFLINE", -1, GENDER_NOT_APPLICABLE));
        lua_pushnil(L);
    }

    bool dead;

    if (unit) {
        dead = unit->m_unit->unitFieldHealth <= 0;
    } else {
        dead = (member->m_stats.m_flags & CGPartyMemberState::MEMBER_FLAG_DEAD) && (member->m_stats.m_flags & CGPartyMemberState::MEMBER_FLAG_CONNECTED);
    }

    if (dead) {
        lua_pushnumber(L, 1.0);
    } else {
        lua_pushnil(L);
    }

    if (member->m_assignments & CGPartyInfo::ASSIGNMENT_FLAGS::MAIN_TANK) {
        lua_pushstring(L, "MAINTANK");
    } else if (member->m_assignments & CGPartyInfo::ASSIGNMENT_FLAGS::MAIN_ASSIST) {
        lua_pushstring(L, "MAINASSIST");
    } else {
        lua_pushnil(L);
    }

    if (CGPartyInfo::m_lootMethod == LOOT_METHOD_MASTERLOOTER && CGPartyInfo::m_lootMaster == member->m_guid) {
        lua_pushnumber(L, 1.0);
    } else {
        lua_pushnil(L);
    }

    if (member->m_groupRole & ROLE_FLAGS::TANK) {
        lua_pushnumber(L, 1.0);
    } else {
        lua_pushnil(L);
    }

    if (member->m_groupRole & ROLE_FLAGS::HEALER) {
        lua_pushnumber(L, 1.0);
    } else {
        lua_pushnil(L);
    }

    if (member->m_groupRole & ROLE_FLAGS::DAMAGER) {
        lua_pushnumber(L, 1.0);
    } else {
        lua_pushnil(L);
    }

    return 14;
}

// VERIFY: 5dd0653b manual
// OFFSET: 0x00573B50
static int32_t Script_SetRaidSubgroup(lua_State* L) {
    if (!lua_isnumber(L, 1) || !lua_isnumber(L, 2)) {
        luaL_error(L, "Usage: SetRaidSubgroup(index, subgroup)");
        return 0;
    }

    if (!CGGameUI::CanPerformAction(UI_ACTION::UI_ACTION_RAID_SUBGROUP)) {
        return 0;
    }

    uint32_t index = static_cast<uint32_t>(lua_tonumber(L, 1)) - 1;
    uint32_t subgroup = static_cast<uint32_t>(lua_tonumber(L, 2)) - 1;

    if (subgroup >= CGRaidInfo::NUM_RAID_GROUPS) {
        luaL_error(L, "Usage: SetRaidSubgroup(index, subgroup)");
        return 0;
    }

    CGRaidMember* member = CGRaidInfo::GetMember(index);

    if (!member || member->m_subgroup == subgroup) {
        return 0;
    }

    WOWGUID none = WOWGUID();
    NameCache* name = g_nameDBCache.GetRecord(member->m_guid.m_guid, none, nullptr, nullptr, false);

    if (!name) {
        return 0;
    }

    CDataStore msg;
    msg.Put(static_cast<uint32_t>(CMSG_GROUP_CHANGE_SUB_GROUP));
    msg.PutString(name->m_name);
    msg.Put(static_cast<uint8_t>(subgroup));
    msg.Finalize();
    ClientServices::Send2(&msg);
    return 0;
}

// VERIFY: c1bdf078 manual
// OFFSET: 0x00573C90
static int32_t Script_SwapRaidSubgroup(lua_State* L) {
    if (!lua_isnumber(L, 1) || !lua_isnumber(L, 2)) {
        luaL_error(L, "Usage: SwapRaidSubgroup(index1, index2)");
        return 0;
    }

    if (!CGGameUI::CanPerformAction(UI_ACTION::UI_ACTION_RAID_SUBGROUP)) {
        return 0;
    }

    uint32_t index1 = static_cast<uint32_t>(lua_tonumber(L, 1)) - 1;
    uint32_t index2 = static_cast<uint32_t>(lua_tonumber(L, 2)) - 1;
    CGRaidMember* member1 = index1 < CGRaidInfo::m_numMembers ? CGRaidInfo::m_members[index1] : nullptr;
    CGRaidMember* member2 = index2 < CGRaidInfo::m_numMembers ? CGRaidInfo::m_members[index2] : nullptr;

    if (!member1 || !member2 || member1->m_subgroup == member2->m_subgroup) {
        return 0;
    }

    WOWGUID none1 = WOWGUID();
    NameCache* name1 = g_nameDBCache.GetRecord(member1->m_guid.m_guid, none1, nullptr, nullptr, false);
    WOWGUID none2 = WOWGUID();
    NameCache* name2 = g_nameDBCache.GetRecord(member2->m_guid.m_guid, none2, nullptr, nullptr, false);

    if (name1 && name2) {
        CDataStore msg;
        msg.Put(static_cast<uint32_t>(CMSG_GROUP_SWAP_SUB_GROUP));
        msg.PutString(name1->m_name);
        msg.PutString(name2->m_name);
        msg.Finalize();
        ClientServices::Send2(&msg);
    }

    return 0;
}

// VERIFY: 9cf2e897 manual
// OFFSET: 0x00573E10
static int32_t Script_PromoteToLeader(lua_State* L) {
    if (!lua_isstring(L, 1)) {
        luaL_error(L, "Usage: PromoteToLeader(name)");
        return 0;
    }

    int32_t exact = StringToBOOL(L, 2, 0);
    WOWGUID guid = CGGameUI::ClosestObjectMatch(lua_tolstring(L, 1, nullptr), TYPE_PLAYER, UNIT_TARGET_RAID_MEMBER, exact, FLT_MAX, 0);

    if (guid) {
        CDataStore msg;
        msg.Put(static_cast<uint32_t>(CMSG_GROUP_SET_LEADER));
        msg.Put(guid.m_guid);
        msg.Finalize();
        ClientServices::Send2(&msg);
    }

    return 0;
}

// VERIFY: 6fd6d06a manual
// OFFSET: 0x00573EF0
static int32_t Script_PromoteToAssistant(lua_State* L) {
    if (!lua_isstring(L, 1)) {
        luaL_error(L, "Usage: PromoteToAssistant(name)");
        return 0;
    }

    int32_t exact = StringToBOOL(L, 2, 0);
    WOWGUID guid = CGGameUI::ClosestObjectMatch(lua_tolstring(L, 1, nullptr), TYPE_PLAYER, UNIT_TARGET_RAID_MEMBER, exact, FLT_MAX, 0);

    if (guid) {
        CDataStore msg;
        msg.Put(static_cast<uint32_t>(CMSG_SET_ASSISTANT_LEADER));
        msg.Put(guid.m_guid);
        msg.Put(static_cast<uint8_t>(1));
        msg.Finalize();
        ClientServices::Send2(&msg);
    }

    return 0;
}

// VERIFY: 0848eb14 manual
// OFFSET: 0x00573FD0
static int32_t Script_DemoteAssistant(lua_State* L) {
    if (!lua_isstring(L, 1)) {
        luaL_error(L, "Usage: DemoteAssistant(name)");
        return 0;
    }

    int32_t exact = StringToBOOL(L, 2, 0);
    WOWGUID guid = CGGameUI::ClosestObjectMatch(lua_tolstring(L, 1, nullptr), TYPE_PLAYER, UNIT_TARGET_RAID_MEMBER, exact, FLT_MAX, 0);

    if (guid) {
        CDataStore msg;
        msg.Put(static_cast<uint32_t>(CMSG_SET_ASSISTANT_LEADER));
        msg.Put(guid.m_guid);
        msg.Put(static_cast<uint8_t>(0));
        msg.Finalize();
        ClientServices::Send2(&msg);
    }

    return 0;
}

// VERIFY: 4c3de34f auto
// OFFSET: 0x005740B0
static int32_t Script_DoReadyCheck(lua_State* L) {
    CGRaidInfo::SendReadyCheck();
    return 0;
}

// VERIFY: bb0d26ff manual
// OFFSET: 0x00574AB0
static int32_t Script_SetRaidTarget(lua_State* L) {
    if (!lua_isstring(L, 1) || !lua_isnumber(L, 2)) {
        luaL_error(L, "Usage: SetRaidTarget(unit, index)");
        return 0;
    }

    WOWGUID guid = GetGuidByKeyword(lua_tolstring(L, 1, nullptr));

    if (!guid) {
        return 0;
    }

    uint32_t index = static_cast<uint8_t>(lua_tonumber(L, 2)) - 1;

    if (index < CGRaidInfo::NUM_RAID_ICONS) {
        if (guid && !CGRaidInfo::IsPlayerOrPetInRaid(guid) && !CGPartyInfo::IsPlayerOrPetInParty(guid)) {
            CGUnit_C* unit = static_cast<CGUnit_C*>(ClntObjMgrObjectPtr(guid, TYPE_UNIT, __FILE__, __LINE__));

            if (!unit) {
                CGGameUI::DisplayError(ERR_GENERIC_NO_TARGET);
                return 0;
            }

            CGPlayer_C* player = ClntObjMgrGetActivePlayerObj();

            if (player && unit != player && (unit->m_obj->m_type & TYPE_PLAYER) && !player->CanCooperate(unit)) {
                CGGameUI::DisplayError(ERR_INVALID_RAID_TARGET);
                return 0;
            }
        }
    } else {
        index = GetRaidTargetIndexFromGuid(guid);
        guid = WOWGUID();
    }

    if (index >= CGRaidInfo::NUM_RAID_ICONS) {
        return 0;
    }

    if (CGRaidInfo::m_numMembers || CGPartyInfo::InParty()) {
        CDataStore msg;
        msg.Put(static_cast<uint32_t>(MSG_RAID_TARGET_UPDATE));
        msg.Put(static_cast<uint8_t>(index));
        msg.Put(guid.m_guid);
        msg.Finalize();
        ClientServices::Send2(&msg);
        return 0;
    }

    uint32_t current = GetRaidTargetIndexFromGuid(guid);

    if (current == index || current < CGRaidInfo::NUM_RAID_ICONS) {
        WOWGUID none = WOWGUID();
        CGRaidInfo::SetRaidTarget(current, none);
    }

    if (current != index) {
        CGRaidInfo::SetRaidTarget(index, guid);
    }

    FrameScript_SignalEvent(SCRIPT_EVENT_RAID_TARGET_UPDATE, nullptr);
    return 0;
}

// STATIC: 0x00ACE790
static FrameScript_Method s_ScriptFunctions[] = {
    { "GetNumRaidMembers", &Script_GetNumRaidMembers },
    { "GetRealNumRaidMembers", &Script_GetRealNumRaidMembers },
    { "GetRaidRosterInfo", &Script_GetRaidRosterInfo },
    { "SetRaidRosterSelection", &Script_SetRaidRosterSelection },
    { "GetRaidRosterSelection", &Script_GetRaidRosterSelection },
    { "IsRaidLeader", &Script_IsRaidLeader },
    { "IsRealRaidLeader", &Script_IsRealRaidLeader },
    { "IsRaidOfficer", &Script_IsRaidOfficer },
    { "SetRaidSubgroup", &Script_SetRaidSubgroup },
    { "SwapRaidSubgroup", &Script_SwapRaidSubgroup },
    { "ConvertToRaid", &Script_ConvertToRaid },
    { "PromoteToLeader", &Script_PromoteToLeader },
    { "PromoteToAssistant", &Script_PromoteToAssistant },
    { "DemoteAssistant", &Script_DemoteAssistant },
    { "SetRaidTarget", &Script_SetRaidTarget },
    { "GetRaidTargetIndex", &Script_GetRaidTargetIndex },
    { "DoReadyCheck", &Script_DoReadyCheck },
    { "ConfirmReadyCheck", &Script_ConfirmReadyCheck },
    { "GetReadyCheckTimeLeft", &Script_GetReadyCheckTimeLeft },
    { "GetReadyCheckStatus", &Script_GetReadyCheckStatus },
};

// VERIFY: 8b29d591 auto
// OFFSET: 0x00572D10
void RaidInfoRegisterScriptFunctions() {
    for (uint32_t i = 0; i < sizeof(s_ScriptFunctions) / sizeof(s_ScriptFunctions[0]); i++) {
        FrameScript_RegisterFunction(s_ScriptFunctions[i].name, s_ScriptFunctions[i].method);
    }
}

// VERIFY: 04880dc6 auto
// OFFSET: 0x00572D40
void RaidInfoUnregisterScriptFunctions() {
    for (uint32_t i = 0; i < sizeof(s_ScriptFunctions) / sizeof(s_ScriptFunctions[0]); i++) {
        FrameScript_UnregisterFunction(s_ScriptFunctions[i].name);
    }
}
