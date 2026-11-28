#include "AchievementInfo.h"
#include "WoW/Source/DB/DBClient/DBClient.h"
#include "WoW/Source/DB/Rec/AchievementRec.h"
#include "WoW/Source/DB/Rec/Achievement_CriteriaRec.h"
#include "WoW/Source/WowSvcs/WowSvcsClient/ClientServices.h"
#include <ctime>
#include "Engine/Source/FrameScript/FrameScript.h"
#include "WoW/Source/DB/Rec/Achievement_CategoryRec.h"
#include "WoW/Source/Ui/Types.h"
#include "Engine/Source/ConsoleBase/ConsoleVar.h"
#include "WoW/Source/Object/ObjectClient/Effect_C.h"
#include "WoW/Source/Object/ObjectClient/Object_C.h"
#include "WoW/Source/ObjectMgrClient/ObjectMgrClient.h"
#include "WoW/Source/Object/WGUID.h"
#include "WoW/Source/Ui/LootFrame.h"
#include "Engine/Source/Storm/H/storm.h"
#include <cstdint>
#include "Engine/Source/FrameScript/FrameScript_Object.h"
#include "Engine/Source/Base/CDataStore.h"
#include "WoW/Source/Net/Types.h"
#include "WoW/Source/Ui/ScriptEvents.h"
#include "Engine/Source/lua-5.1/src/lua.h"
#include "Engine/Source/lua-5.1/src/lauxlib.h"
#include "WoW/Source/Object/ObjectClient/Player_C.h"
#include "WoW/Source/DB/Rec/SpellIconRec.h"
#include "WoW/Source/DB/DBClient/DBCacheInstances.h"
#include "WoW/Source/Game/GameClient/NameCache.h"
#include "WoW/Source/Ui/ChatFrame.h"
#include "WoW/Source/UIUtil/Tooltip.h"
#include "WoW/Common/WowTime.h"

// STATIC: 0x00ACFD98
TSList<CLIENT_ACHIEVEMENT_CRITERIA, TSGetLink<CLIENT_ACHIEVEMENT_CRITERIA>> s_criteria;

// STATIC: 0x00ACFDA4
TSList<CLIENT_ACHIEVEMENT_CRITERIA, TSGetLink<CLIENT_ACHIEVEMENT_CRITERIA>> s_recentCriteria;

// STATIC: 0x00ACFDB0
TSList<CLIENT_ACHIEVEMENTS, TSGetLink<CLIENT_ACHIEVEMENTS>> s_completedAchievements;

// STATIC: 0x00ACFDBC
TSList<CLIENT_ACHIEVEMENT_CRITERIA, TSGetLink<CLIENT_ACHIEVEMENT_CRITERIA>> s_inspectCriteria;

// STATIC: 0x00ACFDC8
TSList<CLIENT_ACHIEVEMENT_CRITERIA, TSGetLink<CLIENT_ACHIEVEMENT_CRITERIA>> s_inspectRecentCriteria;

// STATIC: 0x00ACFDD4
TSList<CLIENT_ACHIEVEMENTS, TSGetLink<CLIENT_ACHIEVEMENTS>> s_inspectAchievements;

// STATIC: 0x00ACFDE0
TSList<CLIENT_ACHIEVEMENTS, TSGetLink<CLIENT_ACHIEVEMENTS>> s_trackedAchievements;

// STATIC: 0x00ACFDEC
TSList<COMPLETED_QUESTS, TSGetLink<COMPLETED_QUESTS>> s_completedQuests;

// STATIC: 0x00C1F450
static int32_t s_unused_C1F450;

// STATIC: 0x00C1F460
static TSHashTable<ACHIEVEMENTCRITERIALIST, HASHKEY_NONE> s_criteriaByType[124];

// STATIC: 0x00C207C0
TSHashTable<ACHIEVEMENT, HASHKEY_NONE> s_achievements;

// STATIC: 0x00C1F454
int32_t CGAchievementInfo::m_showAchievementUI;
// STATIC: 0x00C1F458
WOWGUID CGAchievementInfo::m_inspect;


// VERIFY: edba74cb manual
// OFFSET: 0x005B5190
int32_t Packet_SMSG_QUERY_QUESTS_COMPLETED_RESPONSE(void* param, NETMESSAGE msgId, uint32_t time, CDataStore* msg) {
    uint32_t count;
    msg->Get(count);
    COMPLETED_QUESTS* node = s_completedQuests.Head();

    while (node) {
        node = s_completedQuests.DeleteNode(node);
    }

    s_completedQuests.Clear();

    for (int32_t i = 0; i < static_cast<int32_t>(count); i++) {
        COMPLETED_QUESTS* quest = s_completedQuests.NewNode(TSLIST_LINK_BEFORE, 0, 0);
        msg->Get(reinterpret_cast<uint32_t&>(quest->m_questId));
    }

    FrameScript_SignalEvent(SCRIPT_EVENT_QUEST_QUERY_COMPLETE, nullptr);
    return 1;
}

// VERIFY: b8b29b87 manual
// OFFSET: 0x005B6DF0
void CGAchievementInfo::InitializeGame() {
    ClientServices::SetMessageHandler(SMSG_ACHIEVEMENT_EARNED, Packet_SMSG_ACHIEVEMENT_EARNED, nullptr);
    ClientServices::SetMessageHandler(SMSG_CRITERIA_UPDATE, Packet_SMSG_CRITERIA_UPDATE, nullptr);
    ClientServices::SetMessageHandler(SMSG_RESPOND_INSPECT_ACHIEVEMENTS, Packet_SMSG_RESPOND_INSPECT_ACHIEVEMENTS, nullptr);
    ClientServices::SetMessageHandler(SMSG_ALL_ACHIEVEMENT_DATA, Packet_SMSG_ALL_ACHIEVEMENT_DATA, nullptr);
    ClientServices::SetMessageHandler(SMSG_CRITERIA_DELETED, Packet_SMSG_CRITERIA_DELETED, nullptr);
    ClientServices::SetMessageHandler(SMSG_ACHIEVEMENT_DELETED, Packet_SMSG_ACHIEVEMENT_DELETED, nullptr);
    ClientServices::SetMessageHandler(SMSG_QUERY_QUESTS_COMPLETED_RESPONSE, Packet_SMSG_QUERY_QUESTS_COMPLETED_RESPONSE, nullptr);

    s_unused_C1F450 = 1;
    CGAchievementInfo::m_showAchievementUI = 0;
    s_criteria.Clear();
    s_recentCriteria.Clear();
    s_completedAchievements.Clear();
    CGAchievementInfo::m_inspect.m_guid = 0;
    s_inspectCriteria.Clear();
    s_inspectRecentCriteria.Clear();
    s_inspectAchievements.Clear();
    s_trackedAchievements.Clear();
    s_completedQuests.Clear();

    for (int32_t i = 0; i < g_achievementDB.GetNumRecords(); i++) {
        AchievementRec* rec = i < 0 || i >= g_achievementDB.GetNumRecords() ? nullptr : &g_achievementDB.m_records[i];
        int32_t id = rec->m_id;

        ACHIEVEMENT* achievement = s_achievements.New(id, HASHKEY_NONE(), 0, 0);
        achievement->m_rec = rec;
    }

    for (int32_t i = 0; i < g_achievement_CriteriaDB.GetNumRecords(); i++) {
        Achievement_CriteriaRec* rec = i < 0 || i >= g_achievement_CriteriaDB.GetNumRecords() ? nullptr : &g_achievement_CriteriaDB.m_records[i];

        if (!rec || !g_achievementDB.GetRecord(rec->m_achievementID) || static_cast<uint32_t>(rec->m_type) > 123) {
            continue;
        }

        ACHIEVEMENTCRITERIALIST* list = s_criteriaByType[rec->m_type].Ptr(rec->m_assetID, HASHKEY_NONE());

        if (!list) {
            list = s_criteriaByType[rec->m_type].New(rec->m_assetID, HASHKEY_NONE(), 0, 0);
        }

        list->m_criteria.NewNode(TSLIST_LINK_BEFORE, 0, 0)->m_criteria = rec;

        ACHIEVEMENT* achievement = s_achievements.Ptr(rec->m_achievementID, HASHKEY_NONE());

        if (achievement) {
            achievement->m_criteria.NewNode(TSLIST_LINK_BEFORE, 0, 0)->m_criteria = rec;
        }
    }
}

// VERIFY: 1479ef2e auto
// OFFSET: 0x005B0DE0
bool CGAchievementInfo::IsCriteriaStat(int32_t criteriaId) {
    Achievement_CriteriaRec* criteria = g_achievement_CriteriaDB.GetRecord(criteriaId);

    if (!criteria) {
        return false;
    }

    AchievementRec* achievement = g_achievementDB.GetRecord(criteria->m_achievementID);

    if (!achievement) {
        return false;
    }

    Achievement_CategoryRec* category = g_achievement_CategoryDB.GetRecord(achievement->m_category);

    if (!category) {
        return false;
    }

    if (category->m_id == ACHIEVEMENT_CATEGORY_STATISTICS) {
        return true;
    }

    category = g_achievement_CategoryDB.GetRecord(category->m_parent);

    if (!category) {
        return false;
    }

    while (category->m_id != ACHIEVEMENT_CATEGORY_STATISTICS) {
        category = g_achievement_CategoryDB.GetRecord(category->m_parent);

        if (!category) {
            return false;
        }
    }

    return true;
}

// VERIFY: 17ab1c39 manual
// OFFSET: 0x005B2520
void CGAchievementInfo::UpdateCriteria(int32_t id, uint64_t counter, uint32_t flags, WowTime date, WOWGUID player, uint32_t timer1, uint32_t timer2) {
    CLIENT_ACHIEVEMENT_CRITERIA* criteria = nullptr;

    for (CLIENT_ACHIEVEMENT_CRITERIA* node = s_criteria.Head(); node; node = s_criteria.Next(node)) {
        if (node->m_id == id) {
            criteria = node;
            break;
        }
    }

    if (!criteria) {
        criteria = s_criteria.NewNode(TSLIST_NEWNODE_UNLINKED, 0, 0);
        CLIENT_ACHIEVEMENT_CRITERIA* position = s_criteria.Head();

        while (position && position->m_date > date) {
            position = s_criteria.Next(position);
        }

        s_criteria.LinkNode(criteria, TSLIST_LINK_BEFORE, position);
    }

    criteria->m_counter = counter;
    criteria->m_id = id;
    criteria->m_flags = flags;
    criteria->m_date = date;
    criteria->m_player = player;
    criteria->m_timer1 = timer1;
    criteria->m_timer2 = timer2;

    if (flags & CRITERIA_PROGRESS_FLAG_RESET) {
        s_criteria.UnlinkNode(criteria);
        delete criteria;
        return;
    }

    if (!CGAchievementInfo::IsCriteriaStat(id)) {
        return;
    }

    CLIENT_ACHIEVEMENT_CRITERIA* recent = s_recentCriteria.NewNode(TSLIST_NEWNODE_UNLINKED, 0, 0);
    recent->m_id = criteria->m_id;
    recent->m_counter = criteria->m_counter;
    recent->m_flags = criteria->m_flags;
    recent->m_date = criteria->m_date;
    recent->m_player = criteria->m_player;
    recent->m_timer1 = criteria->m_timer1;

    Achievement_CriteriaRec* rec = g_achievement_CriteriaDB.GetRecord(recent->m_id);
    CLIENT_ACHIEVEMENT_CRITERIA* node = s_recentCriteria.Head();
    s_recentCriteria.LinkNode(recent, TSLIST_LINK_BEFORE, node);

    for (int32_t count = 0; node; ) {
        Achievement_CriteriaRec* nodeRec = g_achievement_CriteriaDB.GetRecord(node->m_id);

        if (nodeRec) {
            if (node->m_id == recent->m_id || nodeRec->m_achievementID == rec->m_achievementID) {
                s_recentCriteria.UnlinkNode(node);
                delete node;
                node = nullptr;
            } else {
                node = s_recentCriteria.Next(node);
            }
        }

        if (++count >= 5) {
            if (node) {
                s_recentCriteria.UnlinkNode(node);
                delete node;
            }

            return;
        }
    }
}

// VERIFY: b31d5df0 manual
// OFFSET: 0x005B28D0
void CGAchievementInfo::UpdateAchievement(int32_t id, WowTime date) {
    CLIENT_ACHIEVEMENTS* achievement = nullptr;

    for (CLIENT_ACHIEVEMENTS* node = s_completedAchievements.Head(); node; node = s_completedAchievements.Next(node)) {
        if (node->m_id == id) {
            achievement = node;
            break;
        }
    }

    AchievementRec* rec = g_achievementDB.GetRecord(id);

    if (!rec) {
        return;
    }

    if (!achievement) {
        achievement = s_completedAchievements.NewNode(TSLIST_NEWNODE_UNLINKED, 0, 0);
        CLIENT_ACHIEVEMENTS* position = s_completedAchievements.Head();
        bool found = false;

        while (position && position->m_date >= date && !found) {
            if (position->m_date == date) {
                while (position && position->m_date >= date && !found) {
                    AchievementRec* other = g_achievementDB.GetRecord(position->m_id);

                    if (other && rec->m_uiOrder > other->m_uiOrder) {
                        found = true;
                    } else {
                        position = s_completedAchievements.Next(position);
                    }
                }
            } else {
                position = s_completedAchievements.Next(position);
            }
        }

        s_completedAchievements.LinkNode(achievement, TSLIST_LINK_BEFORE, position);
    }

    achievement->m_id = id;
    achievement->m_date = date;
}

// VERIFY: 27756e9f manual
// OFFSET: 0x005B32F0
int32_t Packet_SMSG_ALL_ACHIEVEMENT_DATA(void* param, NETMESSAGE msgId, uint32_t time, CDataStore* msg) {
    CGAchievementInfo::m_showAchievementUI = 1;
    WowTime date;
    int32_t now = static_cast<int32_t>(::time(nullptr));
    int32_t id;
    msg->Get(reinterpret_cast<uint32_t&>(id));

    while (id >= 0) {
        *msg >> date;
        CGAchievementInfo::UpdateAchievement(id, date);
        msg->Get(reinterpret_cast<uint32_t&>(id));
    }

    msg->Get(reinterpret_cast<uint32_t&>(id));

    while (id >= 0) {
        SmartGUID counter;
        SmartGUID player;
        uint32_t flags;
        uint32_t timer1;
        uint32_t timer2;
        *msg >> counter;
        *msg >> player;
        msg->Get(flags);
        *msg >> date;
        msg->Get(timer1);
        msg->Get(timer2);
        CGAchievementInfo::UpdateCriteria(id, counter.m_guid, flags, date, player, now - timer1, now - timer2);
        Achievement_CriteriaRec* rec = g_achievement_CriteriaDB.GetRecord(id);

        if (rec && rec->m_timerTime) {
            FrameScript_SignalEvent(SCRIPT_EVENT_TRACKED_ACHIEVEMENT_UPDATE, "%d%d%d%d", rec->m_achievementID, rec->m_id, timer1, rec->m_timerTime);
        }

        msg->Get(reinterpret_cast<uint32_t&>(id));
    }

    FrameScript_SignalEvent(SCRIPT_EVENT_CRITERIA_UPDATE, nullptr);
    FrameScript_SignalEvent(SCRIPT_EVENT_RECEIVED_ACHIEVEMENT_LIST, nullptr);
    return 1;
}

// VERIFY: e308b3c1 manual
// OFFSET: 0x005B23E0
int32_t AddTrackedAchievement(int32_t id) {
    int32_t count = 0;

    for (CLIENT_ACHIEVEMENTS* node = s_trackedAchievements.Head(); node; node = s_trackedAchievements.Next(node)) {
        count++;

        if (node->m_id == id) {
            FrameScript_SignalEvent(SCRIPT_EVENT_TRACKED_ACHIEVEMENT_UPDATE, "%d", id);
            return 1;
        }

        if (count == 10) {
            return 0;
        }
    }

    CLIENT_ACHIEVEMENTS* node = s_trackedAchievements.NewNode(TSLIST_LINK_BEFORE, 0, 0);
    node->m_id = id;
    FrameScript_SignalEvent(SCRIPT_EVENT_TRACKED_ACHIEVEMENT_UPDATE, "%d", id);
    return 1;
}

// VERIFY: 8872d360 manual
// OFFSET: 0x005B34A0
int32_t Packet_SMSG_RESPOND_INSPECT_ACHIEVEMENTS(void* param, NETMESSAGE msgId, uint32_t time, CDataStore* msg) {
    WowTime date;
    int32_t now = static_cast<int32_t>(::time(nullptr));
    SmartGUID guid;
    *msg >> guid;
    int32_t id;
    msg->Get(reinterpret_cast<uint32_t&>(id));

    while (id >= 0) {
        *msg >> date;
        CGAchievementInfo::UpdateInspectAchievement(guid, id, date);
        msg->Get(reinterpret_cast<uint32_t&>(id));
    }

    msg->Get(reinterpret_cast<uint32_t&>(id));

    while (id >= 0) {
        SmartGUID counter;
        SmartGUID player;
        uint32_t flags;
        uint32_t timer1;
        uint32_t timer2;
        *msg >> counter;
        *msg >> player;
        msg->Get(flags);
        *msg >> date;
        msg->Get(timer1);
        msg->Get(timer2);
        CGAchievementInfo::UpdateInspectCriteria(guid, id, counter.m_guid, player, flags, date, now - timer1, now - timer2);
        msg->Get(reinterpret_cast<uint32_t&>(id));
    }

    FrameScript_SignalEvent(SCRIPT_EVENT_INSPECT_ACHIEVEMENT_READY, nullptr);
    return 1;
}

// VERIFY: 0126902f manual
// OFFSET: 0x005B3610
int32_t Packet_SMSG_ACHIEVEMENT_DELETED(void* param, NETMESSAGE msgId, uint32_t time, CDataStore* msg) {
    int32_t id;
    msg->Get(reinterpret_cast<uint32_t&>(id));

    for (CLIENT_ACHIEVEMENTS* node = s_completedAchievements.Head(); node; node = s_completedAchievements.Next(node)) {
        if (node->m_id == id) {
            s_completedAchievements.UnlinkNode(node);
            FrameScript_SignalEvent(SCRIPT_EVENT_ACHIEVEMENT_EARNED, "%d", id);
            delete node;
            return 1;
        }
    }

    return 1;
}

// VERIFY: bbcea87a manual
// OFFSET: 0x005B36F0
int32_t Packet_SMSG_CRITERIA_DELETED(void* param, NETMESSAGE msgId, uint32_t time, CDataStore* msg) {
    int32_t id;
    msg->Get(reinterpret_cast<uint32_t&>(id));

    for (CLIENT_ACHIEVEMENT_CRITERIA* node = s_criteria.Head(); node; node = s_criteria.Next(node)) {
        if (node->m_id == id) {
            s_criteria.UnlinkNode(node);
            FrameScript_SignalEvent(SCRIPT_EVENT_CRITERIA_UPDATE, nullptr);
            delete node;
            return 1;
        }
    }

    return 1;
}

// VERIFY: 9a464c17 manual
// OFFSET: 0x005B3840
void CGAchievementInfo::LoadTrackedAchievements() {
    CVarIntListWrapper list(CVar::Lookup("trackedAchievements"));

    for (uint32_t id = list.GetNextValue(); id; id = list.GetNextValue()) {
        AddTrackedAchievement(id);
    }

    list.Commit();
}

// VERIFY: 4767fcb2 manual
// OFFSET: 0x005B4F00
void CGAchievementInfo::ShutdownGame() {
    ClientServices::ClearMessageHandler(SMSG_ACHIEVEMENT_EARNED);
    ClientServices::ClearMessageHandler(SMSG_CRITERIA_UPDATE);
    ClientServices::ClearMessageHandler(SMSG_RESPOND_INSPECT_ACHIEVEMENTS);
    ClientServices::ClearMessageHandler(SMSG_ALL_ACHIEVEMENT_DATA);
    ClientServices::ClearMessageHandler(SMSG_ACHIEVEMENT_DELETED);
    ClientServices::ClearMessageHandler(SMSG_CRITERIA_DELETED);
    ClientServices::ClearMessageHandler(SMSG_QUERY_QUESTS_COMPLETED_RESPONSE);
    s_unused_C1F450 = 0;
    s_criteria.Clear();
    s_recentCriteria.Clear();
    s_completedAchievements.Clear();
    s_inspectCriteria.Clear();
    s_inspectRecentCriteria.Clear();
    s_inspectAchievements.Clear();
    s_trackedAchievements.Clear();
    s_completedQuests.Clear();

    for (uint32_t i = 0; i < 124; i++) {
        ACHIEVEMENTCRITERIALIST* list = s_criteriaByType[i].m_fulllist.Head();

        while (list) {
            ACHIEVEMENTCRITERIALIST* next = s_criteriaByType[i].Next(list);
            list->m_criteria.Clear();
            s_criteriaByType[i].Delete(list);
            list = next;
        }
    }

    ACHIEVEMENT* achievement = s_achievements.m_fulllist.Head();

    while (achievement) {
        ACHIEVEMENT* next = s_achievements.Next(achievement);
        achievement->m_criteria.Clear();
        s_achievements.Delete(achievement);
        achievement = next;
    }
}

// VERIFY: f42c8dbe manual
// OFFSET: 0x005B1FA0
void CGAchievementInfo::SaveTrackedAchievements() {
    CVarIntListWrapper list(CVar::Lookup("trackedAchievements"));

    for (CLIENT_ACHIEVEMENTS* node = s_trackedAchievements.Head(); node; node = s_trackedAchievements.Next(node)) {
        list.AddNextValue(node->m_id);
    }

    list.Commit();
}

// VERIFY: 4929d50d manual
// OFFSET: 0x005B24D0
void CGAchievementInfo::RemoveTrackedAchievement(int32_t id) {
    bool removed = false;

    for (CLIENT_ACHIEVEMENTS* node = s_trackedAchievements.Head(); node; node = s_trackedAchievements.Next(node)) {
        if (node->m_id == id) {
            removed = true;
            s_trackedAchievements.DeleteNode(node);
            break;
        }
    }

    if (removed) {
        FrameScript_SignalEvent(SCRIPT_EVENT_TRACKED_ACHIEVEMENT_UPDATE, "%d", id);
    }
}

// VERIFY: 1dcaec12 manual
// OFFSET: 0x005B2AB0
void CGAchievementInfo::UpdateInspectAchievement(WOWGUID guid, int32_t id, WowTime date) {
    if (CGAchievementInfo::m_inspect != guid) {
        return;
    }

    CLIENT_ACHIEVEMENTS* achievement = nullptr;

    for (CLIENT_ACHIEVEMENTS* node = s_inspectAchievements.Head(); node; node = s_inspectAchievements.Next(node)) {
        if (node->m_id == id) {
            achievement = node;
            break;
        }
    }

    AchievementRec* rec = g_achievementDB.GetRecord(id);

    if (!achievement) {
        achievement = s_inspectAchievements.NewNode(TSLIST_NEWNODE_UNLINKED, 0, 0);
        CLIENT_ACHIEVEMENTS* position = s_inspectAchievements.Head();
        bool found = false;

        while (position && position->m_date >= date && !found) {
            if (position->m_date == date) {
                while (position && position->m_date >= date && !found) {
                    AchievementRec* other = g_achievementDB.GetRecord(position->m_id);

                    if (rec && other && rec->m_uiOrder > other->m_uiOrder) {
                        found = true;
                    } else {
                        position = s_inspectAchievements.Next(position);
                    }
                }
            } else {
                position = s_inspectAchievements.Next(position);
            }
        }

        s_inspectAchievements.LinkNode(achievement, TSLIST_LINK_BEFORE, position);
    }

    achievement->m_id = id;
    achievement->m_date = date;
}

// VERIFY: aa2a9c25 manual
// OFFSET: 0x005B2CB0
void CGAchievementInfo::UpdateInspectCriteria(WOWGUID guid, int32_t id, uint64_t counter, WOWGUID player, uint32_t flags, WowTime date, uint32_t timer1, uint32_t timer2) {
    if (CGAchievementInfo::m_inspect != guid) {
        return;
    }

    CLIENT_ACHIEVEMENT_CRITERIA* criteria = nullptr;

    for (CLIENT_ACHIEVEMENT_CRITERIA* node = s_inspectCriteria.Head(); node; node = s_inspectCriteria.Next(node)) {
        if (node->m_id == id) {
            criteria = node;
            break;
        }
    }

    if (!criteria) {
        criteria = s_inspectCriteria.NewNode(TSLIST_NEWNODE_UNLINKED, 0, 0);
        CLIENT_ACHIEVEMENT_CRITERIA* position = s_inspectCriteria.Head();

        while (position && position->m_date > date) {
            position = s_inspectCriteria.Next(position);
        }

        s_inspectCriteria.LinkNode(criteria, TSLIST_LINK_BEFORE, position);
    }

    criteria->m_counter = counter;
    criteria->m_flags = flags;
    criteria->m_id = id;
    criteria->m_date = date;
    criteria->m_player = player;
    criteria->m_timer1 = timer1;
    criteria->m_timer2 = timer2;

    if (!CGAchievementInfo::IsCriteriaStat(id)) {
        return;
    }

    CLIENT_ACHIEVEMENT_CRITERIA* recent = s_inspectRecentCriteria.NewNode(TSLIST_NEWNODE_UNLINKED, 0, 0);
    recent->m_id = criteria->m_id;
    recent->m_counter = criteria->m_counter;
    recent->m_flags = criteria->m_flags;
    recent->m_date = criteria->m_date;
    recent->m_player = criteria->m_player;
    recent->m_timer1 = criteria->m_timer1;
    recent->m_timer2 = criteria->m_timer2;

    CLIENT_ACHIEVEMENT_CRITERIA* node = s_inspectRecentCriteria.Head();
    s_inspectRecentCriteria.LinkNode(recent, TSLIST_LINK_BEFORE, node);

    for (int32_t count = 0; node; ) {
        if (node->m_id == recent->m_id) {
            s_inspectRecentCriteria.UnlinkNode(node);
            delete node;
            node = nullptr;
        } else {
            node = s_inspectRecentCriteria.Next(node);
        }

        if (++count >= 5) {
            if (node) {
                s_inspectRecentCriteria.UnlinkNode(node);
                delete node;
            }

            return;
        }
    }
}

// VERIFY: 223cdc99 manual
// OFFSET: 0x005B3020
int32_t Packet_SMSG_ACHIEVEMENT_EARNED(void* param, NETMESSAGE msgId, uint32_t time, CDataStore* msg) {
    WowTime date;
    SmartGUID player;
    int32_t id;
    uint32_t silent;
    *msg >> player;
    msg->Get(reinterpret_cast<uint32_t&>(id));
    *msg >> date;
    msg->Get(silent);

    if (ClntObjMgrGetActivePlayer() == player) {
        CGAchievementInfo::UpdateAchievement(id, date);
    }

    AchievementRec* achievement = g_achievementDB.GetRecord(id);

    if (!achievement || silent) {
        return 1;
    }

    if (!(achievement->m_flags & ACHIEVEMENT_FLAGS::ACHIEVEMENT_FLAG_NO_COMPLETION_VISUAL)) {
        void* memory = SMemAlloc(sizeof(CEffect), __FILE__, __LINE__, 0);
        CEffect* effect = memory ? new (memory) CEffect() : nullptr;
        WOWGUID guid = player;
        effect->AddSpecialEffect(SPECIALEFFECT_ACHIEVEMENTBASE, guid, CGObject_C::EffectOnceHandler);
        effect->m_flags |= CEffect::EFFECT_FLAGS::EFFECT_CALLBACK_LIFETIME;
        effect->Release();
    }

    if (ClntObjMgrGetActivePlayer() == player) {
        CGAchievementInfo::RemoveTrackedAchievement(achievement->m_id);
        FrameScript_SignalEvent(SCRIPT_EVENT_ACHIEVEMENT_EARNED, "%d", achievement->m_id);
    }

    return 1;
}

// VERIFY: 76d5a2f3 manual
// OFFSET: 0x005B3160
int32_t Packet_SMSG_CRITERIA_UPDATE(void* param, NETMESSAGE msgId, uint32_t time, CDataStore* msg) {
    CGAchievementInfo::m_showAchievementUI = 1;
    WowTime date;
    int32_t id;
    SmartGUID counter;
    SmartGUID player;
    uint32_t flags;
    uint32_t timer1;
    uint32_t timer2;
    msg->Get(reinterpret_cast<uint32_t&>(id));
    *msg >> counter;
    *msg >> player;
    msg->Get(flags);
    *msg >> date;
    msg->Get(timer1);
    msg->Get(timer2);
    uint32_t elapsed1 = ::time(nullptr) - timer1;
    uint32_t elapsed2 = ::time(nullptr) - timer2;
    CGAchievementInfo::UpdateCriteria(id, counter.m_guid, flags, date, player, elapsed1, elapsed2);
    FrameScript_SignalEvent(SCRIPT_EVENT_CRITERIA_UPDATE, nullptr);
    Achievement_CriteriaRec* criteria = g_achievement_CriteriaDB.GetRecord(id);

    if (!criteria) {
        return 1;
    }

    if (criteria->m_timerTime) {
        FrameScript_SignalEvent(SCRIPT_EVENT_TRACKED_ACHIEVEMENT_UPDATE, "%d%d%d%d", criteria->m_achievementID, criteria->m_id, timer1, criteria->m_timerTime);
        return 1;
    }

    for (CLIENT_ACHIEVEMENTS* node = s_trackedAchievements.Head(); node; node = s_trackedAchievements.Next(node)) {
        AchievementRec* achievement;

        if (criteria->m_achievementID == node->m_id || ((achievement = g_achievementDB.GetRecord(node->m_id)) && achievement->m_sharesCriteria == criteria->m_achievementID)) {
            FrameScript_SignalEvent(SCRIPT_EVENT_TRACKED_ACHIEVEMENT_UPDATE, "%d", node->m_id);
        }
    }

    return 1;
}

// VERIFY: da39173b auto
// OFFSET: 0x005B0D50
bool CGAchievementInfo::IsRealAchievement(int32_t id) {
    AchievementRec* achievement = g_achievementDB.GetRecord(id);

    if (!achievement) {
        return false;
    }

    Achievement_CategoryRec* category = g_achievement_CategoryDB.GetRecord(achievement->m_category);

    if (!category || category->m_id == ACHIEVEMENT_CATEGORY_STATISTICS) {
        return false;
    }

    for (category = g_achievement_CategoryDB.GetRecord(category->m_parent); category; category = g_achievement_CategoryDB.GetRecord(category->m_parent)) {
        if (category->m_id == ACHIEVEMENT_CATEGORY_STATISTICS) {
            return false;
        }
    }

    return true;
}

// VERIFY: 57bfe33b manual
// OFFSET: 0x005B37C0
bool CGAchievementInfo::IsSupersededByCompleted(int32_t id) {
    for (int32_t i = 0; i < g_achievementDB.GetNumRecords(); i++) {
        AchievementRec* achievement = g_achievementDB.GetRecordByIndex(i);

        if (!achievement || achievement->m_supercedes != id) {
            continue;
        }

        for (CLIENT_ACHIEVEMENTS* completed = s_completedAchievements.Head(); completed; completed = s_completedAchievements.Next(completed)) {
            if (completed->m_id == achievement->m_id) {
                return true;
            }
        }
    }

    return false;
}

// VERIFY: fd00d146 manual
// OFFSET: 0x005B0EA0
uint64_t CGAchievementInfo::BuildOutputString(char* buffer, int32_t size, uint64_t sum, uint64_t highest, int32_t highestId, uint64_t count, uint64_t value, CLIENT_ACHIEVEMENT_CRITERIA* criteria, int32_t flags, int32_t criteriaFlags, bool completed, const AchievementRec* achievement, const Achievement_CriteriaRec* criteriaRec, int32_t required) {
    float perDay = 0.0f;
    CVar* colorblindMode = CVar::Lookup("colorblindMode");
    uint64_t result;

    if (flags & ACHIEVEMENT_FLAGS::ACHIEVEMENT_FLAG_SUM) {
        result = sum;

        if (criteria && (flags & ACHIEVEMENT_FLAGS::ACHIEVEMENT_FLAG_AVERAGE_PER_DAY)) {
            uint32_t days = static_cast<uint32_t>(::time(nullptr) - criteria->m_timer2) / 86400;

            if (days) {
                perDay = static_cast<float>(sum) / static_cast<float>(days);
                result = static_cast<int64_t>(perDay);
            }
        }

        if (criteriaFlags & ACHIEVEMENT_CRITERIA_FLAGS::ACHIEVEMENT_CRITERIA_FLAG_IS_MONEY) {
            if (colorblindMode && colorblindMode->m_intValue) {
                GetCurrencyShortText(static_cast<int32_t>(result), buffer, size, " ");
            } else {
                GetCurrencyTextureString(static_cast<int32_t>(result), buffer, size, 0);
            }
        } else if (perDay != 0.0f) {
            SStrPrintf(buffer, size, "%0.2f", perDay);
        } else if (result) {
            SStrPrintf(buffer, size, "%I64d", result);
        } else if (flags & ACHIEVEMENT_FLAGS::ACHIEVEMENT_FLAG_STATISTIC) {
            SStrPrintf(buffer, size, "--");
        } else {
            SStrPrintf(buffer, size, "0");
        }
    } else if (flags & ACHIEVEMENT_FLAGS::ACHIEVEMENT_FLAG_MAXIMUM) {
        Achievement_CriteriaRec* best = g_achievement_CriteriaDB.GetRecord(highestId);
        result = highest;

        if (best) {
            if (flags & ACHIEVEMENT_FLAGS::ACHIEVEMENT_FLAG_STATISTIC) {
                SStrPrintf(buffer, size, "%I64d (%s)", highest, best->m_description);
            } else {
                SStrPrintf(buffer, size, "%I64d", highest);
            }
        } else if (result) {
            SStrPrintf(buffer, size, "%I64d", result);
        } else if (flags & ACHIEVEMENT_FLAGS::ACHIEVEMENT_FLAG_STATISTIC) {
            SStrPrintf(buffer, size, "--");
        } else {
            SStrPrintf(buffer, size, "0");
        }
    } else if (flags & ACHIEVEMENT_FLAGS::ACHIEVEMENT_FLAG_COMPLETED_CRITERIA_COUNT) {
        result = count;

        if (result) {
            SStrPrintf(buffer, size, "%I64d", result);
        } else if (flags & ACHIEVEMENT_FLAGS::ACHIEVEMENT_FLAG_STATISTIC) {
            SStrPrintf(buffer, size, "--");
        } else {
            SStrPrintf(buffer, size, "0");
        }
    } else if (value) {
        result = value;

        if (criteriaRec && !(flags & ACHIEVEMENT_FLAGS::ACHIEVEMENT_FLAG_STATISTIC) && result >= static_cast<uint64_t>(static_cast<int64_t>(criteriaRec->m_quantity))) {
            result = static_cast<int64_t>(criteriaRec->m_quantity);
        }

        if (flags & ACHIEVEMENT_FLAGS::ACHIEVEMENT_FLAG_AVERAGE_PER_DAY) {
            uint32_t days = static_cast<uint32_t>(::time(nullptr) - criteria->m_timer2) / 86400;

            if (days) {
                perDay = static_cast<float>(result) / static_cast<float>(days);
                result = static_cast<int64_t>(perDay);
            }
        }

        Achievement_CriteriaRec* rec = g_achievement_CriteriaDB.GetRecord(criteria->m_id);

        if (rec && (rec->m_flags & ACHIEVEMENT_CRITERIA_FLAGS::ACHIEVEMENT_CRITERIA_FLAG_IS_DATE)) {
            WowTime time;
            DBDATESTRUCT date;
            WowTime::WowDecodeTimeToDbDate(static_cast<uint32_t>(result), &date);
            SStrPrintf(buffer, size, "%02d/%02d/%d", date.m_month, date.m_day, static_cast<int16_t>(date.m_year));
        } else if (rec && (rec->m_flags & ACHIEVEMENT_CRITERIA_FLAGS::ACHIEVEMENT_CRITERIA_FLAG_IS_MONEY)) {
            if (colorblindMode && colorblindMode->m_intValue) {
                GetCurrencyShortText(static_cast<int32_t>(result), buffer, size, " ");
            } else {
                GetCurrencyTextureString(static_cast<int32_t>(result), buffer, size, 0);
            }
        } else if (!(flags & ACHIEVEMENT_FLAGS::ACHIEVEMENT_FLAG_STATISTIC)) {
            SStrPrintf(buffer, size, "%I64d", result);
        } else if (perDay != 0.0f) {
            SStrPrintf(buffer, size, "%0.2f", perDay);
        } else if (result) {
            SStrPrintf(buffer, size, "%I64d", result);
        } else {
            SStrPrintf(buffer, size, "--");
        }
    } else if (completed && !achievement->m_minimumCriteria) {
        result = static_cast<int64_t>(criteriaRec->m_quantity);

        if (!result) {
            if (flags & ACHIEVEMENT_FLAGS::ACHIEVEMENT_FLAG_STATISTIC) {
                SStrPrintf(buffer, size, "--");
            } else {
                SStrPrintf(buffer, size, "0");
            }
        } else if (criteriaFlags & ACHIEVEMENT_CRITERIA_FLAGS::ACHIEVEMENT_CRITERIA_FLAG_IS_MONEY) {
            if (colorblindMode && colorblindMode->m_intValue) {
                GetCurrencyShortText(static_cast<int32_t>(result), buffer, size, " ");
            } else {
                GetCurrencyTextureString(static_cast<int32_t>(result), buffer, size, 0);
            }
        } else {
            SStrPrintf(buffer, size, "%I64d", result);
        }
    } else {
        if ((criteriaFlags & ACHIEVEMENT_CRITERIA_FLAGS::ACHIEVEMENT_CRITERIA_FLAG_IS_MONEY) && (criteriaFlags & ACHIEVEMENT_CRITERIA_FLAGS::ACHIEVEMENT_CRITERIA_FLAG_PROGRESS_BAR)) {
            if (colorblindMode && colorblindMode->m_intValue) {
                GetCurrencyShortText(0, buffer, size, " ");
            } else {
                GetCurrencyTextureString(0, buffer, size, 0);
            }
        } else if (flags & ACHIEVEMENT_FLAGS::ACHIEVEMENT_FLAG_STATISTIC) {
            SStrPrintf(buffer, size, "--");
        } else {
            SStrPrintf(buffer, size, "%I64d", static_cast<int64_t>(0));
        }

        result = 0;
    }

    if ((criteriaFlags & ACHIEVEMENT_CRITERIA_FLAGS::ACHIEVEMENT_CRITERIA_FLAG_PROGRESS_BAR) && criteriaRec) {
        char total[128];

        if (criteriaFlags & ACHIEVEMENT_CRITERIA_FLAGS::ACHIEVEMENT_CRITERIA_FLAG_IS_MONEY) {
            if (colorblindMode && colorblindMode->m_intValue) {
                GetCurrencyShortText(required ? required : criteriaRec->m_quantity, total, sizeof(total), " ");
            } else {
                GetCurrencyTextureString(required ? required : criteriaRec->m_quantity, total, sizeof(total), 0);
            }
        } else {
            SStrPrintf(total, sizeof(total), "%d", required ? required : criteriaRec->m_quantity);
        }

        SStrPrintf(buffer, size, "%s / %s", buffer, total);
    }

    return result;
}

// VERIFY: 203cf12b manual
// OFFSET: 0x005B2FB0
void CGAchievementInfo::ReleaseInspect() {
    for (CLIENT_ACHIEVEMENT_CRITERIA* node = s_inspectCriteria.Head(); node; ) {
        node = s_inspectCriteria.DeleteNode(node);
    }

    for (CLIENT_ACHIEVEMENT_CRITERIA* node = s_inspectRecentCriteria.Head(); node; ) {
        node = s_inspectRecentCriteria.DeleteNode(node);
    }

    for (CLIENT_ACHIEVEMENTS* node = s_inspectAchievements.Head(); node; ) {
        node = s_inspectAchievements.DeleteNode(node);
    }
}

// VERIFY: 011d99d0 auto
// OFFSET: 0x005EEB70
void CGAchievementInfo::LeaveWorld() {
}

// VERIFY: e0dcaa80 auto
// OFFSET: 0x005B0CE0
static int32_t Script_CanShowAchievementUI(lua_State* L) {
    lua_pushboolean(L, CGAchievementInfo::m_showAchievementUI);
    return 1;
}

// VERIFY: 2eadd0b6 manual
// OFFSET: 0x005B1BB0
static int32_t Script_QueryQuestsCompleted(lua_State* L) {
    CDataStore msg;
    msg.Put(static_cast<uint32_t>(CMSG_QUERY_QUESTS_COMPLETED));
    msg.Finalize();
    ClientServices::Send2(&msg);
    return 0;
}

// VERIFY: 04aea30d manual
// OFFSET: 0x005B1690
static int32_t Script_GetPreviousAchievement(lua_State* L) {
    if (!lua_isnumber(L, 1)) {
        luaL_error(L, "Usage: GetPreviousAchievement(achievementID)");
        return 0;
    }

    AchievementRec* rec = g_achievementDB.GetRecord(static_cast<int32_t>(lua_tonumber(L, 1)));

    if (!rec || !rec->m_supercedes) {
        return 0;
    }

    lua_pushnumber(L, rec->m_supercedes);
    return 1;
}

// VERIFY: 1f10113f auto
// OFFSET: 0x005B18E0
static int32_t Script_GetAchievementCategory(lua_State* L) {
    if (!lua_isnumber(L, 1)) {
        luaL_error(L, "Usage: GetAchievementCategory(achievementID)");
        return 0;
    }

    AchievementRec* rec = g_achievementDB.GetRecord(static_cast<int32_t>(lua_tonumber(L, 1)));

    if (!rec || !rec->m_category || (rec->m_flags & ACHIEVEMENT_FLAGS::ACHIEVEMENT_FLAG_HIDDEN)) {
        return 0;
    }

    lua_pushnumber(L, rec->m_category);
    return 1;
}

// VERIFY: fd1ca539 auto
// OFFSET: 0x005B1970
static int32_t Script_GetAchievementNumRewards(lua_State* L) {
    if (!lua_isnumber(L, 1)) {
        luaL_error(L, "Usage: GetAchievementNumRewards(achievementID)");
        return 0;
    }

    AchievementRec* rec = g_achievementDB.GetRecord(static_cast<int32_t>(lua_tonumber(L, 1)));

    if (rec && !(rec->m_flags & ACHIEVEMENT_FLAGS::ACHIEVEMENT_FLAG_HIDDEN)) {
        lua_pushnumber(L, 1.0);
    } else {
        lua_pushnil(L);
    }

    return 1;
}

// VERIFY: 0f6732e2 auto
// OFFSET: 0x005B1A00
static int32_t Script_GetAchievementReward(lua_State* L) {
    if (!lua_isnumber(L, 1) || !lua_isnumber(L, 2)) {
        luaL_error(L, "Usage: GetAchievementNumRewards(achievementID, rewardIndex)");
        return 0;
    }

    int32_t id = static_cast<int32_t>(lua_tonumber(L, 1));
    lua_tonumber(L, 2);
    AchievementRec* rec = g_achievementDB.GetRecord(id);

    if (rec && !(rec->m_flags & ACHIEVEMENT_FLAGS::ACHIEVEMENT_FLAG_HIDDEN)) {
        lua_pushnumber(L, rec->m_points);
    } else {
        lua_pushnil(L);
    }

    return 1;
}

// VERIFY: 3bbd7b03 manual
// OFFSET: 0x005B1AB0
static int32_t Script_SetAchievementComparisonUnit(lua_State* L) {
    WOWGUID guid = WOWGUID();

    if (!lua_isstring(L, 1)) {
        luaL_error(L, "Usage: AddAchievementComparisonUnit(unitToken)");
        return 0;
    }

    Script_GetGUIDFromToken(lua_tolstring(L, 1, nullptr), guid, false);

    if (!guid) {
        return 0;
    }

    CGAchievementInfo::m_inspect = guid;
    lua_pushnumber(L, 1.0);
    CDataStore msg;
    msg.Put(static_cast<uint32_t>(CMSG_QUERY_INSPECT_ACHIEVEMENTS));
    SmartGUID packed;
    packed.m_guid = guid.m_guid;
    msg << packed;
    msg.Finalize();
    ClientServices::Send2(&msg);
    return 1;
}

// VERIFY: da85ee7f manual
// OFFSET: 0x005B2040
static int32_t Script_GetTrackedAchievements(lua_State* L) {
    int32_t count = 0;

    for (CLIENT_ACHIEVEMENTS* node = s_trackedAchievements.Head(); node; node = s_trackedAchievements.Next(node)) {
        count++;
        lua_pushnumber(L, node->m_id);
    }

    return count;
}

// VERIFY: 8a018839 manual
// OFFSET: 0x005B1EC0
static int32_t Script_HasCompletedAnyAchievement(lua_State* L) {
    lua_pushboolean(L, s_completedAchievements.Head() != nullptr);
    return 1;
}

// VERIFY: 209a02f3 manual
// OFFSET: 0x005B1390
static int32_t Script_GetCategoryList(lua_State* L) {
    int32_t count = 1;

    if (lua_type(L, 1) != LUA_TTABLE) {
        lua_createtable(L, 0, 0);
    }

    for (int32_t i = 0; i < g_achievement_CategoryDB.GetNumRecords(); i++) {
        Achievement_CategoryRec* category = g_achievement_CategoryDB.GetRecordByIndex(i);

        if (!category || category->m_id == ACHIEVEMENT_CATEGORY_STATISTICS) {
            continue;
        }

        Achievement_CategoryRec* parent = g_achievement_CategoryDB.GetRecord(category->m_parent);

        while (parent && parent->m_id != ACHIEVEMENT_CATEGORY_STATISTICS) {
            parent = g_achievement_CategoryDB.GetRecord(parent->m_parent);
        }

        if (parent) {
            continue;
        }

        lua_checkstack(L, 2);
        lua_pushnumber(L, count);
        lua_pushnumber(L, category->m_id);
        lua_settable(L, -3);
        count++;
    }

    return 1;
}

// VERIFY: c2d78337 manual
// OFFSET: 0x005B15C0
static int32_t Script_GetCategoryInfo(lua_State* L) {
    if (!lua_isnumber(L, 1)) {
        luaL_error(L, "Usage: GetCategoryInfo(categoryID)");
        return 0;
    }

    Achievement_CategoryRec* category = g_achievement_CategoryDB.GetRecord(static_cast<int32_t>(lua_tonumber(L, 1)));

    if (!category) {
        return 0;
    }

    lua_pushstring(L, category->m_name);
    lua_pushnumber(L, category->m_parent == ACHIEVEMENT_CATEGORY_STATISTICS ? -1.0 : category->m_parent);
    lua_pushnumber(L, 0.0);
    return 3;
}

// VERIFY: 2fc15aff auto
// OFFSET: 0x005B1DC0
static int32_t Script_GetTotalAchievementPoints(lua_State* L) {
    int32_t points = 0;

    for (CLIENT_ACHIEVEMENTS* node = s_completedAchievements.Head(); node; node = s_completedAchievements.Next(node)) {
        AchievementRec* achievement = g_achievementDB.GetRecord(node->m_id);

        if (achievement) {
            points += achievement->m_points;
        }
    }

    lua_pushnumber(L, points);
    return 1;
}

// VERIFY: 960921b3 manual
// OFFSET: 0x005B38E0
static int32_t Script_GetCategoryNumAchievements(lua_State* L) {
    int32_t total = 0;
    int32_t pending = 0;
    int32_t completed = 0;
    int32_t previous = 0;

    if (!lua_isnumber(L, 1)) {
        luaL_error(L, "Usage: GetCategoryNumAchievements(categoryID)");
        return 0;
    }

    int32_t categoryId = static_cast<int32_t>(lua_tonumber(L, 1));

    for (int32_t i = 0; i < g_achievementDB.GetNumRecords(); i++) {
        AchievementRec* achievement = g_achievementDB.GetRecordByIndex(i);
        bool anyCategory = false;
        bool includeAll = false;

        if (categoryId == ACHIEVEMENT_CATEGORY_ALL_ACHIEVEMENTS && achievement && !(achievement->m_flags & ACHIEVEMENT_FLAGS::ACHIEVEMENT_FLAG_STATISTIC)) {
            anyCategory = true;
            includeAll = true;
        } else if (categoryId == ACHIEVEMENT_CATEGORY_ALL_STATISTICS && achievement && (achievement->m_flags & ACHIEVEMENT_FLAGS::ACHIEVEMENT_FLAG_STATISTIC)) {
            anyCategory = true;
            includeAll = true;
        } else if (lua_type(L, 2) == LUA_TBOOLEAN && lua_toboolean(L, 2)) {
            includeAll = true;
        }

        if (!achievement || (achievement->m_category != categoryId && !anyCategory) || (achievement->m_flags & ACHIEVEMENT_FLAGS::ACHIEVEMENT_FLAG_HIDDEN)) {
            continue;
        }

        CLIENT_ACHIEVEMENTS* done = nullptr;

        for (CLIENT_ACHIEVEMENTS* node = s_completedAchievements.Head(); node; node = s_completedAchievements.Next(node)) {
            if (node->m_id == achievement->m_id) {
                done = node;
                break;
            }
        }

        CLIENT_ACHIEVEMENTS* inspected = nullptr;

        for (CLIENT_ACHIEVEMENTS* node = s_inspectAchievements.Head(); node; node = s_inspectAchievements.Next(node)) {
            if (node->m_id == achievement->m_id) {
                inspected = node;
                break;
            }
        }

        CGPlayer_C* player = ClntObjMgrGetActivePlayerObj();

        if (player && achievement->m_faction != -1 && achievement->m_faction != player->GetPVPFactionIndex() && !inspected) {
            continue;
        }

        if ((achievement->m_category == ACHIEVEMENT_CATEGORY_FEATS_OF_STRENGTH || (achievement->m_flags & ACHIEVEMENT_FLAGS::ACHIEVEMENT_FLAG_HIDE_UNTIL_COMPLETED)) && !done && !inspected) {
            continue;
        }

        if (previous && previous == achievement->m_supercedes) {
            previous = achievement->m_id;

            if (includeAll) {
                total++;
            } else if (inspected) {
                pending++;
            }

            continue;
        }

        if (done) {
            if (!CGAchievementInfo::IsSupersededByCompleted(achievement->m_id) || includeAll) {
                completed++;
                total++;
            }

            continue;
        }

        if (!inspected) {
            previous = achievement->m_id;
            total++;
            continue;
        }

        pending++;
    }

    lua_pushnumber(L, categoryId == ACHIEVEMENT_CATEGORY_FEATS_OF_STRENGTH ? pending + completed : pending + total);
    lua_pushnumber(L, completed);
    return 2;
}

// VERIFY: a428d377 manual
// OFFSET: 0x005B3CA0
static int32_t Script_GetNumCompletedAchievements(lua_State* L) {
    int32_t total = 0;
    int32_t completed = 0;

    for (int32_t i = 0; i < g_achievementDB.GetNumRecords(); i++) {
        AchievementRec* achievement = g_achievementDB.GetRecordByIndex(i);

        if (!achievement || !CGAchievementInfo::IsRealAchievement(achievement->m_id) || (achievement->m_flags & ACHIEVEMENT_FLAGS::ACHIEVEMENT_FLAG_HIDDEN)) {
            continue;
        }

        CGPlayer_C* player = ClntObjMgrGetActivePlayerObj();

        if (player && achievement->m_faction != -1 && achievement->m_faction != player->GetPVPFactionIndex()) {
            continue;
        }

        CLIENT_ACHIEVEMENTS* done = nullptr;

        for (CLIENT_ACHIEVEMENTS* node = s_completedAchievements.Head(); node; node = s_completedAchievements.Next(node)) {
            if (node->m_id == achievement->m_id) {
                done = node;
                break;
            }
        }

        if (achievement->m_category == ACHIEVEMENT_CATEGORY_FEATS_OF_STRENGTH) {
            continue;
        }

        if (done) {
            completed++;
            total++;
        } else if (!(achievement->m_flags & ACHIEVEMENT_FLAGS::ACHIEVEMENT_FLAG_HIDE_UNTIL_COMPLETED)) {
            total++;
        }
    }

    lua_pushnumber(L, total);
    lua_pushnumber(L, completed);
    return 2;
}

// VERIFY: ed883a88 manual
// OFFSET: 0x005B2350
static CLIENT_ACHIEVEMENT_CRITERIA* GetCriteria(int32_t id) {
    for (CLIENT_ACHIEVEMENT_CRITERIA* node = s_criteria.Head(); node; node = s_criteria.Next(node)) {
        if (node->m_id == id) {
            return node;
        }
    }

    return nullptr;
}

// VERIFY: fc2ec323 manual
// OFFSET: 0x005B2380
static CLIENT_ACHIEVEMENTS* GetCompletedAchievement(int32_t id) {
    for (CLIENT_ACHIEVEMENTS* node = s_completedAchievements.Head(); node; node = s_completedAchievements.Next(node)) {
        if (node->m_id == id) {
            return node;
        }
    }

    return nullptr;
}

// VERIFY: 76ebd783 manual
// OFFSET: 0x005B23B0
static CLIENT_ACHIEVEMENTS* GetInspectAchievement(int32_t id) {
    for (CLIENT_ACHIEVEMENTS* node = s_inspectAchievements.Head(); node; node = s_inspectAchievements.Next(node)) {
        if (node->m_id == id) {
            return node;
        }
    }

    return nullptr;
}

// VERIFY: 917fae55 manual
// OFFSET: 0x005B14B0
static int32_t Script_GetStatisticsCategoryList(lua_State* L) {
    int32_t count = 1;

    if (lua_type(L, 1) != LUA_TTABLE) {
        lua_createtable(L, 0, 0);
    }

    for (int32_t i = 0; i < g_achievement_CategoryDB.GetNumRecords(); i++) {
        Achievement_CategoryRec* category = g_achievement_CategoryDB.GetRecordByIndex(i);

        if (!category) {
            continue;
        }

        Achievement_CategoryRec* parent = g_achievement_CategoryDB.GetRecord(category->m_parent);

        while (parent && parent->m_id != ACHIEVEMENT_CATEGORY_STATISTICS) {
            parent = g_achievement_CategoryDB.GetRecord(parent->m_parent);
        }

        if (!parent) {
            continue;
        }

        lua_checkstack(L, 2);
        lua_pushnumber(L, count);
        lua_pushnumber(L, category->m_id);
        lua_settable(L, -3);
        count++;
    }

    return 1;
}

// VERIFY: 3a8c4c7a auto
// OFFSET: 0x005B1720
static int32_t Script_GetAchievementInfoFromCriteria(lua_State* L) {
    if (!lua_isnumber(L, 1)) {
        luaL_error(L, "Usage: GetAchievementInfoFromCriteria(criteriaID)");
        return 0;
    }

    Achievement_CriteriaRec* criteria = g_achievement_CriteriaDB.GetRecord(static_cast<int32_t>(lua_tonumber(L, 1)));

    if (!criteria) {
        return 0;
    }

    AchievementRec* achievement = g_achievementDB.GetRecord(criteria->m_achievementID);

    if (!achievement) {
        return 0;
    }

    lua_pushnumber(L, criteria->m_achievementID);
    char text[3000];
    WOWGUID guid = ClntObjMgrGetActivePlayer();
    QuestParserParseText(achievement->m_title, text, sizeof(text), guid, nullptr, 0);
    lua_pushstring(L, text);
    lua_pushnumber(L, achievement->m_points);
    guid = ClntObjMgrGetActivePlayer();
    QuestParserParseText(achievement->m_description, text, sizeof(text), guid, nullptr, 0);
    lua_pushstring(L, text);
    lua_pushnumber(L, achievement->m_flags);
    SpellIconRec* icon = g_spellIconDB.GetRecord(achievement->m_iconID);
    lua_pushstring(L, icon ? icon->m_textureFilename : "");
    guid = ClntObjMgrGetActivePlayer();
    QuestParserParseText(achievement->m_reward, text, sizeof(text), guid, nullptr, 0);
    lua_pushstring(L, text);
    return 7;
}

// VERIFY: 60da3a42 auto
// OFFSET: 0x005B1C20
static int32_t Script_GetLatestCompletedAchievements(lua_State* L) {
    int32_t count = 0;

    for (CLIENT_ACHIEVEMENTS* node = s_completedAchievements.Head(); node && count < 5; node = s_completedAchievements.Next(node)) {
        int32_t id = node->m_id;

        if (CGAchievementInfo::IsRealAchievement(id)) {
            lua_pushnumber(L, id);
            count++;
        }
    }

    return count;
}

// VERIFY: 6500aa82 auto
// OFFSET: 0x005B1C90
static int32_t Script_GetLatestUpdatedStats(lua_State* L) {
    int32_t count = 0;

    for (CLIENT_ACHIEVEMENT_CRITERIA* node = s_recentCriteria.Head(); node && count < 5; node = s_recentCriteria.Next(node)) {
        lua_pushnumber(L, node->m_id);
        count++;
    }

    return count;
}

// VERIFY: b22a1e00 auto
// OFFSET: 0x005B1CF0
static int32_t Script_GetLatestCompletedComparisonAchievements(lua_State* L) {
    int32_t count = 0;

    for (CLIENT_ACHIEVEMENTS* node = s_inspectAchievements.Head(); node && count < 5; node = s_inspectAchievements.Next(node)) {
        int32_t id = node->m_id;

        if (CGAchievementInfo::IsRealAchievement(id)) {
            lua_pushnumber(L, id);
            count++;
        }
    }

    return count;
}

// VERIFY: cf76747b auto
// OFFSET: 0x005B1D60
static int32_t Script_GetLatestUpdatedComparisonStats(lua_State* L) {
    int32_t count = 0;

    for (CLIENT_ACHIEVEMENT_CRITERIA* node = s_inspectRecentCriteria.Head(); node && count < 5; node = s_inspectRecentCriteria.Next(node)) {
        lua_pushnumber(L, node->m_id);
        count++;
    }

    return count;
}

// VERIFY: b6547fd9 auto
// OFFSET: 0x005B1E40
static int32_t Script_GetComparisonAchievementPoints(lua_State* L) {
    int32_t points = 0;

    for (CLIENT_ACHIEVEMENTS* node = s_inspectAchievements.Head(); node; node = s_inspectAchievements.Next(node)) {
        AchievementRec* achievement = g_achievementDB.GetRecord(node->m_id);

        if (achievement) {
            points += achievement->m_points;
        }
    }

    lua_pushnumber(L, points);
    return 1;
}

// VERIFY: a5598214 manual
// OFFSET: 0x005B2090
static int32_t Script_IsTrackedAchievement(lua_State* L) {
    int32_t id = static_cast<int32_t>(lua_tonumber(L, 1));

    if (id) {
        for (CLIENT_ACHIEVEMENTS* node = s_trackedAchievements.Head(); node; node = s_trackedAchievements.Next(node)) {
            if (node->m_id == id) {
                lua_pushboolean(L, 1);
                return 1;
            }
        }
    }

    lua_pushboolean(L, 0);
    return 1;
}

// VERIFY: 97128901 manual
// OFFSET: 0x005B2120
static int32_t Script_GetNumTrackedAchievements(lua_State* L) {
    int32_t count = 0;

    for (CLIENT_ACHIEVEMENTS* node = s_trackedAchievements.Head(); node; node = s_trackedAchievements.Next(node)) {
        count++;
    }

    lua_pushnumber(L, count);
    return 1;
}

// VERIFY: 59d37944 manual
// OFFSET: 0x005B3B30
static int32_t Script_GetComparisonCategoryNumAchievements(lua_State* L) {
    int32_t count = 0;

    if (!lua_isnumber(L, 1)) {
        luaL_error(L, "Usage: GetComparisonCategoryNumAchievements(categoryID)");
        return 0;
    }

    int32_t categoryId = static_cast<int32_t>(lua_tonumber(L, 1));

    for (int32_t i = 0; i < g_achievementDB.GetNumRecords(); i++) {
        AchievementRec* achievement = g_achievementDB.GetRecordByIndex(i);
        bool includeAll = false;

        if (categoryId == ACHIEVEMENT_CATEGORY_ALL_ACHIEVEMENTS && achievement && !(achievement->m_flags & ACHIEVEMENT_FLAGS::ACHIEVEMENT_FLAG_STATISTIC)) {
            includeAll = true;
        } else if (categoryId == ACHIEVEMENT_CATEGORY_ALL_STATISTICS && achievement && (achievement->m_flags & ACHIEVEMENT_FLAGS::ACHIEVEMENT_FLAG_STATISTIC)) {
            includeAll = true;
        }

        if (!achievement || (achievement->m_category != categoryId && !includeAll) || (achievement->m_flags & ACHIEVEMENT_FLAGS::ACHIEVEMENT_FLAG_HIDDEN)) {
            continue;
        }

        CGPlayer_C* player = static_cast<CGPlayer_C*>(ClntObjMgrObjectPtr(CGAchievementInfo::m_inspect, TYPE_PLAYER, __FILE__, __LINE__));

        if (player && achievement->m_faction != -1 && achievement->m_faction != player->GetPVPFactionIndex()) {
            continue;
        }

        for (CLIENT_ACHIEVEMENTS* node = s_inspectAchievements.Head(); node; node = s_inspectAchievements.Next(node)) {
            if (node->m_id == achievement->m_id) {
                if (!CGAchievementInfo::IsSupersededByCompleted(achievement->m_id) || includeAll) {
                    count++;
                }

                break;
            }
        }
    }

    lua_pushnumber(L, count);
    return 1;
}

// VERIFY: 4050439b manual
// OFFSET: 0x005B3DC0
static int32_t Script_GetNumComparisonCompletedAchievements(lua_State* L) {
    int32_t total = 0;
    int32_t completed = 0;

    for (int32_t i = 0; i < g_achievementDB.GetNumRecords(); i++) {
        AchievementRec* achievement = g_achievementDB.GetRecordByIndex(i);

        if (!achievement || !CGAchievementInfo::IsRealAchievement(achievement->m_id) || (achievement->m_flags & ACHIEVEMENT_FLAGS::ACHIEVEMENT_FLAG_HIDDEN)) {
            continue;
        }

        CGPlayer_C* player = static_cast<CGPlayer_C*>(ClntObjMgrObjectPtr(CGAchievementInfo::m_inspect, TYPE_PLAYER, __FILE__, __LINE__));

        if (player && achievement->m_faction != -1 && achievement->m_faction != player->GetPVPFactionIndex()) {
            continue;
        }

        CLIENT_ACHIEVEMENTS* inspected = nullptr;

        for (CLIENT_ACHIEVEMENTS* node = s_inspectAchievements.Head(); node; node = s_inspectAchievements.Next(node)) {
            if (node->m_id == achievement->m_id) {
                inspected = node;
                break;
            }
        }

        if (achievement->m_category == ACHIEVEMENT_CATEGORY_FEATS_OF_STRENGTH) {
            continue;
        }

        if (inspected) {
            completed++;
            total++;
        } else if (!(achievement->m_flags & ACHIEVEMENT_FLAGS::ACHIEVEMENT_FLAG_HIDE_UNTIL_COMPLETED)) {
            total++;
        }
    }

    lua_pushnumber(L, total);
    lua_pushnumber(L, completed);
    return 2;
}

// VERIFY: d5afdfba manual
// OFFSET: 0x005B3EF0
static int32_t Script_GetNextAchievement(lua_State* L) {
    if (!lua_isnumber(L, 1)) {
        luaL_error(L, "Usage: GetNextAchievement(achievementID)");
        return 0;
    }

    int32_t id = static_cast<int32_t>(lua_tonumber(L, 1));

    for (int32_t i = 0; i < g_achievementDB.GetNumRecords(); i++) {
        AchievementRec* achievement = g_achievementDB.GetRecordByIndex(i);

        if (!achievement || achievement->m_supercedes != id) {
            continue;
        }

        lua_pushnumber(L, achievement->m_id);

        for (CLIENT_ACHIEVEMENTS* node = s_completedAchievements.Head(); node; node = s_completedAchievements.Next(node)) {
            if (node->m_id == achievement->m_id) {
                lua_pushboolean(L, 1);
                return 2;
            }
        }

        return 1;
    }

    return 0;
}

// VERIFY: 66fda709 manual
// OFFSET: 0x005B3FC0
static int32_t Script_GetAchievementInfo(lua_State* L) {
    int32_t previous = 0;
    int32_t id = -1;

    if (!lua_isnumber(L, 1)) {
        luaL_error(L, "Usage: GetAchievementInfo(achievementID)");
        return 0;
    }

    if (!lua_isnumber(L, 2)) {
        id = static_cast<int32_t>(lua_tonumber(L, 1));
    } else {
        int32_t categoryId = static_cast<int32_t>(lua_tonumber(L, 1));
        int32_t index = static_cast<int32_t>(lua_tonumber(L, 2));

        for (CLIENT_ACHIEVEMENTS* node = s_completedAchievements.Head(); node && id == -1; node = s_completedAchievements.Next(node)) {
            CLIENT_ACHIEVEMENTS* inspected = nullptr;

            for (CLIENT_ACHIEVEMENTS* other = s_inspectAchievements.Head(); other; other = s_inspectAchievements.Next(other)) {
                if (other->m_id == node->m_id) {
                    inspected = other;
                    break;
                }
            }

            if (!inspected) {
                continue;
            }

            AchievementRec* achievement = g_achievementDB.GetRecord(node->m_id);

            if (categoryId == ACHIEVEMENT_CATEGORY_ALL_ACHIEVEMENTS && !(achievement->m_flags & ACHIEVEMENT_FLAGS::ACHIEVEMENT_FLAG_STATISTIC)) {
                if (!(achievement->m_flags & ACHIEVEMENT_FLAGS::ACHIEVEMENT_FLAG_HIDDEN)) {
                    index--;
                }

                if (!index) {
                    id = achievement->m_id;
                }
            } else if (categoryId == ACHIEVEMENT_CATEGORY_ALL_STATISTICS && achievement && (achievement->m_flags & ACHIEVEMENT_FLAGS::ACHIEVEMENT_FLAG_STATISTIC)) {
                if (!(achievement->m_flags & ACHIEVEMENT_FLAGS::ACHIEVEMENT_FLAG_HIDDEN)) {
                    index--;
                }

                if (!index) {
                    id = achievement->m_id;
                }
            } else if (achievement && achievement->m_category == categoryId && !CGAchievementInfo::IsSupersededByCompleted(achievement->m_id) && !--index) {
                id = achievement->m_id;
            }
        }

        if (id == -1 && index > 0) {
            for (CLIENT_ACHIEVEMENTS* node = s_completedAchievements.Head(); node && id == -1; node = s_completedAchievements.Next(node)) {
                CLIENT_ACHIEVEMENTS* inspected = nullptr;

                for (CLIENT_ACHIEVEMENTS* other = s_inspectAchievements.Head(); other; other = s_inspectAchievements.Next(other)) {
                    if (other->m_id == node->m_id) {
                        inspected = other;
                        break;
                    }
                }

                if (inspected) {
                    continue;
                }

                AchievementRec* achievement = g_achievementDB.GetRecord(node->m_id);

                if (categoryId == ACHIEVEMENT_CATEGORY_ALL_ACHIEVEMENTS && !(achievement->m_flags & ACHIEVEMENT_FLAGS::ACHIEVEMENT_FLAG_STATISTIC)) {
                    if (!(achievement->m_flags & ACHIEVEMENT_FLAGS::ACHIEVEMENT_FLAG_HIDDEN)) {
                        index--;
                    }

                    if (!index) {
                        id = achievement->m_id;
                    }
                } else if (categoryId == ACHIEVEMENT_CATEGORY_ALL_STATISTICS && achievement && (achievement->m_flags & ACHIEVEMENT_FLAGS::ACHIEVEMENT_FLAG_STATISTIC)) {
                    if (!(achievement->m_flags & ACHIEVEMENT_FLAGS::ACHIEVEMENT_FLAG_HIDDEN)) {
                        index--;
                    }

                    if (!index) {
                        id = achievement->m_id;
                    }
                } else if (achievement && achievement->m_category == categoryId && !CGAchievementInfo::IsSupersededByCompleted(achievement->m_id) && !--index) {
                    id = achievement->m_id;
                }
            }

            if (id == -1 && index > 0) {
                for (CLIENT_ACHIEVEMENTS* node = s_inspectAchievements.Head(); node && id == -1; node = s_inspectAchievements.Next(node)) {
                    CLIENT_ACHIEVEMENTS* done = nullptr;

                    for (CLIENT_ACHIEVEMENTS* other = s_completedAchievements.Head(); other; other = s_completedAchievements.Next(other)) {
                        if (other->m_id == node->m_id) {
                            done = other;
                            break;
                        }
                    }

                    if (done) {
                        continue;
                    }

                    AchievementRec* achievement = g_achievementDB.GetRecord(node->m_id);

                    if (categoryId == ACHIEVEMENT_CATEGORY_ALL_ACHIEVEMENTS && !(achievement->m_flags & ACHIEVEMENT_FLAGS::ACHIEVEMENT_FLAG_STATISTIC)) {
                        if (!(achievement->m_flags & ACHIEVEMENT_FLAGS::ACHIEVEMENT_FLAG_HIDDEN)) {
                            index--;
                        }

                        if (!index) {
                            id = achievement->m_id;
                        }
                    } else if (categoryId == ACHIEVEMENT_CATEGORY_ALL_STATISTICS && achievement && (achievement->m_flags & ACHIEVEMENT_FLAGS::ACHIEVEMENT_FLAG_STATISTIC)) {
                        if (!(achievement->m_flags & ACHIEVEMENT_FLAGS::ACHIEVEMENT_FLAG_HIDDEN)) {
                            index--;
                        }

                        if (!index) {
                            id = achievement->m_id;
                        }
                    } else if (achievement && achievement->m_category == categoryId && !CGAchievementInfo::IsSupersededByCompleted(achievement->m_id) && !--index) {
                        id = achievement->m_id;
                    }
                }
            }
        }

        if (id == -1) {
            if (categoryId == ACHIEVEMENT_CATEGORY_FEATS_OF_STRENGTH) {
                return 0;
            }

            for (int32_t i = 0; i < g_achievementDB.GetNumRecords() && id == -1; i++) {
                AchievementRec* achievement = g_achievementDB.GetRecordByIndex(i);
                CGPlayer_C* player = ClntObjMgrGetActivePlayerObj();

                if (player && achievement->m_faction != -1 && achievement->m_faction != player->GetPVPFactionIndex()) {
                    continue;
                }

                if (categoryId == ACHIEVEMENT_CATEGORY_ALL_ACHIEVEMENTS) {
                    if (!(achievement->m_flags & ACHIEVEMENT_FLAGS::ACHIEVEMENT_FLAG_STATISTIC) && achievement->m_category != ACHIEVEMENT_CATEGORY_FEATS_OF_STRENGTH) {
                        if (GetCompletedAchievement(achievement->m_id) || GetInspectAchievement(achievement->m_id)) {
                            continue;
                        }

                        if (!(achievement->m_flags & ACHIEVEMENT_FLAGS::ACHIEVEMENT_FLAG_HIDE_UNTIL_COMPLETED)) {
                            if (!(achievement->m_flags & ACHIEVEMENT_FLAGS::ACHIEVEMENT_FLAG_HIDDEN)) {
                                index--;
                            }

                            if (!index) {
                                id = achievement->m_id;
                            }
                        }

                        continue;
                    }
                } else if (categoryId == ACHIEVEMENT_CATEGORY_ALL_STATISTICS) {
                    if (!achievement) {
                        continue;
                    }

                    if ((achievement->m_flags & ACHIEVEMENT_FLAGS::ACHIEVEMENT_FLAG_STATISTIC) && achievement->m_category != ACHIEVEMENT_CATEGORY_FEATS_OF_STRENGTH) {
                        if (achievement->m_flags & ACHIEVEMENT_FLAGS::ACHIEVEMENT_FLAG_HIDE_UNTIL_COMPLETED) {
                            continue;
                        }

                        if (!(achievement->m_flags & ACHIEVEMENT_FLAGS::ACHIEVEMENT_FLAG_HIDDEN)) {
                            index--;
                        }

                        if (!index) {
                            id = achievement->m_id;
                        }

                        continue;
                    }
                }

                if (!achievement || achievement->m_category != categoryId) {
                    continue;
                }

                CLIENT_ACHIEVEMENTS* done = GetCompletedAchievement(achievement->m_id);
                CLIENT_ACHIEVEMENTS* inspected = GetInspectAchievement(achievement->m_id);

                if (previous && previous == achievement->m_supercedes) {
                    previous = achievement->m_id;
                } else if (!done && !inspected && !(achievement->m_flags & ACHIEVEMENT_FLAGS::ACHIEVEMENT_FLAG_HIDE_UNTIL_COMPLETED)) {
                    previous = achievement->m_id;

                    if (index-- == 1) {
                        id = achievement->m_id;
                    }
                }
            }

            if (id == -1) {
                return 0;
            }
        }
    }

    if (id < 0) {
        return 0;
    }

    AchievementRec* achievement = g_achievementDB.GetRecord(id);

    if (!achievement || (achievement->m_flags & ACHIEVEMENT_FLAGS::ACHIEVEMENT_FLAG_HIDDEN)) {
        return 0;
    }

    CLIENT_ACHIEVEMENTS* done = nullptr;

    for (CLIENT_ACHIEVEMENTS* node = s_completedAchievements.Head(); node; node = s_completedAchievements.Next(node)) {
        if (node->m_id == achievement->m_id) {
            done = node;
            break;
        }
    }

    if ((achievement->m_flags & ACHIEVEMENT_FLAGS::ACHIEVEMENT_FLAG_HIDE_UNTIL_COMPLETED) && !done) {
        return 0;
    }

    lua_pushnumber(L, id);
    char text[3000];
    WOWGUID guid = ClntObjMgrGetActivePlayer();
    QuestParserParseText(achievement->m_title, text, sizeof(text), guid, nullptr, 0);
    lua_pushstring(L, text);
    lua_pushnumber(L, achievement->m_points);

    if (done) {
        lua_pushboolean(L, 1);
        lua_pushnumber(L, done->m_date.m_month + 1);
        lua_pushnumber(L, done->m_date.m_monthDay + 1);
        lua_pushnumber(L, done->m_date.m_year);
    } else {
        lua_pushboolean(L, 0);
        lua_pushnil(L);
        lua_pushnil(L);
        lua_pushnil(L);
    }

    guid = ClntObjMgrGetActivePlayer();
    QuestParserParseText(achievement->m_description, text, sizeof(text), guid, nullptr, 0);
    lua_pushstring(L, text);
    lua_pushnumber(L, achievement->m_flags);
    SpellIconRec* icon = g_spellIconDB.GetRecord(achievement->m_iconID);
    lua_pushstring(L, icon ? icon->m_textureFilename : "");
    guid = ClntObjMgrGetActivePlayer();
    QuestParserParseText(achievement->m_reward, text, sizeof(text), guid, nullptr, 0);
    lua_pushstring(L, text);
    return 11;
}

// VERIFY: c47def18 auto
// OFFSET: 0x005B4760
static int32_t Script_ClearAchievementComparisonUnit(lua_State* L) {
    CGAchievementInfo::ReleaseInspect();
    return 0;
}

// VERIFY: 4a0dc04c manual
// OFFSET: 0x005B4770
static int32_t Script_GetAchievementComparisonInfo(lua_State* L) {
    if (!lua_isnumber(L, 1)) {
        luaL_error(L, "Usage: GetAchievementComparisonInfo(achievementID)");
        return 0;
    }

    int32_t id = static_cast<int32_t>(lua_tonumber(L, 1));

    if (!CGAchievementInfo::m_inspect) {
        return 0;
    }

    CLIENT_ACHIEVEMENTS* inspected = GetInspectAchievement(id);
    AchievementRec* achievement = g_achievementDB.GetRecord(id);

    if (!inspected || !achievement) {
        return 0;
    }

    lua_pushboolean(L, 1);
    lua_pushnumber(L, inspected->m_date.m_month + 1);
    lua_pushnumber(L, inspected->m_date.m_monthDay + 1);
    lua_pushnumber(L, inspected->m_date.m_year);
    lua_pushnumber(L, achievement->m_flags);
    return 5;
}

// VERIFY: 9a10a883 auto
// OFFSET: 0x005B4870
static int32_t Script_AddTrackedAchievement(lua_State* L) {
    int32_t id = static_cast<int32_t>(lua_tonumber(L, 1));

    if (!id || !g_achievementDB.GetRecord(id)) {
        luaL_error(L, "Usage: AddTrackedAchievement(achievementID)");
        return 0;
    }

    AddTrackedAchievement(id);
    return 0;
}

// VERIFY: 7eb57b4e auto
// OFFSET: 0x005B48D0
static int32_t Script_RemoveTrackedAchievement(lua_State* L) {
    int32_t id = static_cast<int32_t>(lua_tonumber(L, 1));

    if (!id) {
        luaL_error(L, "Usage: RemoveTrackedAchievement(achievementID)");
        return 0;
    }

    CGAchievementInfo::RemoveTrackedAchievement(id);
    return 0;
}

// VERIFY: 0c281765 auto
// OFFSET: 0x005B5290
static int32_t Script_GetQuestsCompleted(lua_State* L) {
    if (lua_type(L, 1) != LUA_TTABLE) {
        lua_createtable(L, 0, 0);
    }

    lua_checkstack(L, 2);

    for (COMPLETED_QUESTS* node = s_completedQuests.Head(); node; node = s_completedQuests.Next(node)) {
        lua_pushnumber(L, node->m_questId);
        lua_pushboolean(L, 1);
        lua_settable(L, -3);
    }

    return 1;
}

// VERIFY: 3304a2dc manual
// OFFSET: 0x005B5530
static int32_t Script_GetAchievementNumCriteria(lua_State* L) {
    int32_t count = 0;
    int32_t result = 0;

    if (!lua_isnumber(L, 1)) {
        luaL_error(L, "Usage: GetAchievementNumCriteria(achievementID)");
        return 0;
    }

    ACHIEVEMENT* achievement = s_achievements.Ptr(static_cast<int32_t>(lua_tonumber(L, 1)), HASHKEY_NONE());

    if (!achievement) {
        return 0;
    }

    ACHIEVEMENT* source = achievement;

    if (achievement->m_rec->m_sharesCriteria) {
        source = s_achievements.Ptr(achievement->m_rec->m_sharesCriteria, HASHKEY_NONE());
    }

    if (source && !(achievement->m_rec->m_flags & ACHIEVEMENT_FLAGS::ACHIEVEMENT_FLAG_HIDDEN)) {
        if (achievement->m_rec->m_flags & (ACHIEVEMENT_FLAGS::ACHIEVEMENT_FLAG_MAXIMUM | ACHIEVEMENT_FLAGS::ACHIEVEMENT_FLAG_COMPLETED_CRITERIA_COUNT | ACHIEVEMENT_FLAGS::ACHIEVEMENT_FLAG_PROGRESS_BAR)) {
            count = 1;
        }

        for (SPECIFIC_CRITERIA* node = source->m_criteria.Head(); node; node = source->m_criteria.Next(node)) {
            if (node->m_criteria && !(node->m_criteria->m_flags & ACHIEVEMENT_CRITERIA_FLAGS::ACHIEVEMENT_CRITERIA_FLAG_HIDDEN)) {
                count++;
            }
        }

        result = count;
    }

    lua_pushnumber(L, result);
    return 1;
}

// VERIFY: 1dda108b manual
// OFFSET: 0x005B5620
static int32_t Script_GetStatistic(lua_State* L) {
    if (!lua_isnumber(L, 1)) {
        luaL_error(L, "Usage: GetStatistic(achievementID)");
        return 0;
    }

    int32_t id = static_cast<int32_t>(lua_tonumber(L, 1));
    uint64_t value = 0;
    uint64_t sum = 0;
    uint64_t highest = 0;
    uint64_t count = 0;
    int32_t highestId = -1;
    int32_t criteriaFlags = 0;
    bool tie = false;
    CLIENT_ACHIEVEMENT_CRITERIA* earliest = nullptr;
    ACHIEVEMENT* achievement = s_achievements.Ptr(id, HASHKEY_NONE());

    if (!achievement) {
        return 0;
    }

    ACHIEVEMENT* source = achievement;

    if (achievement->m_rec->m_sharesCriteria) {
        source = s_achievements.Ptr(achievement->m_rec->m_sharesCriteria, HASHKEY_NONE());
    }

    Achievement_CriteriaRec* earliestRec = nullptr;

    if (source) {
        for (SPECIFIC_CRITERIA* spec = source->m_criteria.Head(); spec; spec = source->m_criteria.Next(spec)) {
            for (CLIENT_ACHIEVEMENT_CRITERIA* node = s_criteria.Head(); node; node = s_criteria.Next(node)) {
                if (node->m_id != spec->m_criteria->m_id) {
                    continue;
                }

                int32_t flags = achievement->m_rec->m_flags;

                if (flags & ACHIEVEMENT_FLAGS::ACHIEVEMENT_FLAG_SUM) {
                    sum += node->m_counter;
                }

                if (flags & ACHIEVEMENT_FLAGS::ACHIEVEMENT_FLAG_MAXIMUM) {
                    if (node->m_counter > highest) {
                        highest = node->m_counter;
                        highestId = spec->m_criteria->m_id;
                        tie = false;
                    } else if (node->m_counter == highest) {
                        tie = true;
                    }
                }

                if ((flags & ACHIEVEMENT_FLAGS::ACHIEVEMENT_FLAG_COMPLETED_CRITERIA_COUNT) && node->m_counter >= static_cast<uint64_t>(static_cast<int64_t>(spec->m_criteria->m_quantity))) {
                    count++;
                }

                value = node->m_counter;
                Achievement_CriteriaRec* rec = g_achievement_CriteriaDB.GetRecord(node->m_id);

                if (rec) {
                    criteriaFlags = rec->m_flags;
                }

                if (!earliest || node->m_timer2 < earliest->m_timer2) {
                    earliest = node;
                }

                break;
            }
        }

        if (tie && (source->m_rec->m_flags & ACHIEVEMENT_FLAGS::ACHIEVEMENT_FLAG_HIDE_NAME_ON_TIE)) {
            highestId = 0;
        }

        if (earliest) {
            earliestRec = g_achievement_CriteriaDB.GetRecord(earliest->m_id);
        }
    }

    char text[3000];
    CGAchievementInfo::BuildOutputString(text, sizeof(text), sum, highest, highestId, count, value, earliest, achievement->m_rec->m_flags, criteriaFlags, false, achievement->m_rec, earliestRec, 0);
    lua_pushstring(L, text);
    return 1;
}

// VERIFY: d4e23c37 manual
// OFFSET: 0x005B58B0
static int32_t Script_GetAchievementCriteriaInfo(lua_State* L) {
    if (!lua_isnumber(L, 1)) {
        luaL_error(L, "Usage: GetAchievementCrieriaInfo(achievementID, criteriaIndex)");
        return 0;
    }

    int32_t achievementId = -1;
    bool showAll = false;
    int32_t criteriaId;

    if (lua_isnumber(L, 2)) {
        achievementId = static_cast<int32_t>(lua_tonumber(L, 1));
        int32_t index = static_cast<int32_t>(lua_tonumber(L, 2));
        ACHIEVEMENT* achievement = s_achievements.Ptr(achievementId, HASHKEY_NONE());

        if (!achievement) {
            return 0;
        }

        ACHIEVEMENT* source = achievement;

        if (achievement->m_rec->m_sharesCriteria) {
            source = s_achievements.Ptr(achievement->m_rec->m_sharesCriteria, HASHKEY_NONE());
        }

        if (!source) {
            return 0;
        }

        SPECIFIC_CRITERIA* spec = source->m_criteria.Head();

        for (;; spec = source->m_criteria.Next(spec)) {
            if (!spec) {
                return 0;
            }

            if (!(spec->m_criteria->m_flags & ACHIEVEMENT_CRITERIA_FLAGS::ACHIEVEMENT_CRITERIA_FLAG_HIDDEN) || (achievement->m_rec->m_flags & (ACHIEVEMENT_FLAGS::ACHIEVEMENT_FLAG_MAXIMUM | ACHIEVEMENT_FLAGS::ACHIEVEMENT_FLAG_COMPLETED_CRITERIA_COUNT | ACHIEVEMENT_FLAGS::ACHIEVEMENT_FLAG_PROGRESS_BAR))) {
                if (achievement->m_rec->m_flags & (ACHIEVEMENT_FLAGS::ACHIEVEMENT_FLAG_MAXIMUM | ACHIEVEMENT_FLAGS::ACHIEVEMENT_FLAG_COMPLETED_CRITERIA_COUNT | ACHIEVEMENT_FLAGS::ACHIEVEMENT_FLAG_PROGRESS_BAR)) {
                    showAll = true;
                }

                if (!--index) {
                    break;
                }
            }
        }

        criteriaId = spec->m_criteria->m_id;
    } else {
        criteriaId = static_cast<int32_t>(lua_tonumber(L, 1));
    }

    if (criteriaId < 0) {
        return 0;
    }

    Achievement_CriteriaRec* criteria = g_achievement_CriteriaDB.GetRecord(criteriaId);

    if (!criteria) {
        return 0;
    }

    if (achievementId == -1) {
        achievementId = criteria->m_achievementID;
    }

    AchievementRec* achievementRec = g_achievementDB.GetRecord(achievementId);

    if (!achievementRec || (achievementRec->m_flags & ACHIEVEMENT_FLAGS::ACHIEVEMENT_FLAG_HIDDEN)) {
        return 0;
    }

    CLIENT_ACHIEVEMENT_CRITERIA* progress = GetCriteria(criteriaId);
    CLIENT_ACHIEVEMENTS* done = GetCompletedAchievement(achievementId);
    uint64_t sum = 0;
    uint64_t highest = 0;
    uint64_t count = 0;
    int32_t highestId = -1;
    bool tie = false;
    ACHIEVEMENT* achievement = s_achievements.Ptr(achievementId, HASHKEY_NONE());

    if (!achievement) {
        return 0;
    }

    ACHIEVEMENT* source = achievement;

    if (achievement->m_rec->m_sharesCriteria) {
        source = s_achievements.Ptr(achievement->m_rec->m_sharesCriteria, HASHKEY_NONE());
    }

    if (source) {
        for (SPECIFIC_CRITERIA* spec = source->m_criteria.Head(); spec; spec = source->m_criteria.Next(spec)) {
            CLIENT_ACHIEVEMENT_CRITERIA* node = GetCriteria(spec->m_criteria->m_id);

            if (!node) {
                continue;
            }

            int32_t flags = achievement->m_rec->m_flags;

            if (flags & ACHIEVEMENT_FLAGS::ACHIEVEMENT_FLAG_SUM) {
                sum += node->m_counter;
            }

            if (flags & ACHIEVEMENT_FLAGS::ACHIEVEMENT_FLAG_MAXIMUM) {
                if (node->m_counter > highest) {
                    highest = node->m_counter;
                    highestId = spec->m_criteria->m_id;
                    tie = false;
                } else if (node->m_counter == highest) {
                    tie = true;
                }
            }

            if ((flags & ACHIEVEMENT_FLAGS::ACHIEVEMENT_FLAG_COMPLETED_CRITERIA_COUNT) && node->m_counter >= static_cast<uint64_t>(static_cast<int64_t>(spec->m_criteria->m_quantity))) {
                count++;
            }
        }

        if (tie && (achievement->m_rec->m_flags & ACHIEVEMENT_FLAGS::ACHIEVEMENT_FLAG_HIDE_NAME_ON_TIE)) {
            highestId = 0;
        }
    }

    AchievementRec* rec = achievement->m_rec;
    int32_t criteriaFlags = criteria->m_flags;
    int32_t flags = rec->m_flags;
    int32_t required = 0;

    if (flags & ACHIEVEMENT_FLAGS::ACHIEVEMENT_FLAG_PROGRESS_BAR) {
        criteriaFlags |= ACHIEVEMENT_CRITERIA_FLAGS::ACHIEVEMENT_CRITERIA_FLAG_PROGRESS_BAR;

        if (done && (flags & ACHIEVEMENT_FLAGS::ACHIEVEMENT_FLAG_SUM)) {
            sum = static_cast<int64_t>(criteria->m_quantity);
        }

        if (flags & ACHIEVEMENT_FLAGS::ACHIEVEMENT_FLAG_COMPLETED_CRITERIA_COUNT) {
            required = rec->m_minimumCriteria;
        }
    }

    char text[3000];
    int64_t shown = CGAchievementInfo::BuildOutputString(text, sizeof(text), sum, highest, highestId, count, progress ? progress->m_counter : 0, progress, flags, criteriaFlags, done != nullptr, rec, criteria, required);

    if (!progress || showAll) {
        lua_pushstring(L, criteria->m_description);
        lua_pushnumber(L, criteria->m_type);

        if (!done || achievement->m_rec->m_minimumCriteria) {
            lua_pushboolean(L, 0);
            lua_pushnumber(L, static_cast<double>(shown));
            lua_pushnumber(L, required ? required : criteria->m_quantity);
        } else {
            lua_pushboolean(L, 1);
            lua_pushnumber(L, required ? required : criteria->m_quantity);
            lua_pushnumber(L, required ? required : criteria->m_quantity);
        }

        lua_pushnil(L);
    } else {
        lua_pushstring(L, criteria->m_description);
        lua_pushnumber(L, criteria->m_type);

        if ((!done || achievementRec->m_minimumCriteria) && progress->m_counter < static_cast<uint64_t>(static_cast<int64_t>(criteria->m_quantity))) {
            lua_pushboolean(L, 0);
        } else {
            lua_pushboolean(L, 1);
        }

        lua_pushnumber(L, static_cast<double>(shown));
        lua_pushnumber(L, required ? required : criteria->m_quantity);
        NameCache* name = g_nameDBCache.GetRecord(progress->m_player.m_guid, WOWGUID(), nullptr, nullptr, false);

        if (name) {
            lua_pushstring(L, name->m_name);
        } else {
            lua_pushnil(L);
        }
    }

    lua_pushnumber(L, criteriaFlags);
    lua_pushnumber(L, criteria->m_assetID);
    lua_pushstring(L, text);
    lua_pushnumber(L, criteriaId);
    return 10;
}

// VERIFY: 9555ffc2 manual
// OFFSET: 0x005B5E70
static int32_t Script_GetComparisonStatistic(lua_State* L) {
    if (!lua_isnumber(L, 1)) {
        luaL_error(L, "Usage: GetComparisonStatistic(achievementID)");
        return 0;
    }

    int32_t id = static_cast<int32_t>(lua_tonumber(L, 1));
    uint64_t value = 0;
    uint64_t sum = 0;
    uint64_t highest = 0;
    uint64_t count = 0;
    int32_t highestId = -1;
    int32_t criteriaFlags = 0;
    bool tie = false;
    ACHIEVEMENT* achievement = s_achievements.Ptr(id, HASHKEY_NONE());

    if (!achievement) {
        return 0;
    }

    ACHIEVEMENT* source = achievement;
    CLIENT_ACHIEVEMENT_CRITERIA* earliest = nullptr;

    if (achievement->m_rec->m_sharesCriteria) {
        source = s_achievements.Ptr(achievement->m_rec->m_sharesCriteria, HASHKEY_NONE());
    }

    Achievement_CriteriaRec* earliestRec = nullptr;

    if (source) {
        for (SPECIFIC_CRITERIA* spec = source->m_criteria.Head(); spec; spec = source->m_criteria.Next(spec)) {
            int32_t criteriaId = spec->m_criteria->m_id;

            for (CLIENT_ACHIEVEMENT_CRITERIA* node = s_inspectCriteria.Head(); node; node = s_inspectCriteria.Next(node)) {
                if (node->m_id != criteriaId) {
                    continue;
                }

                int32_t flags = achievement->m_rec->m_flags;

                if (flags & ACHIEVEMENT_FLAGS::ACHIEVEMENT_FLAG_SUM) {
                    sum += node->m_counter;
                }

                if (flags & ACHIEVEMENT_FLAGS::ACHIEVEMENT_FLAG_MAXIMUM) {
                    if (node->m_counter > highest) {
                        highest = node->m_counter;
                        highestId = spec->m_criteria->m_id;
                        tie = false;
                    } else if (node->m_counter == highest) {
                        tie = true;
                    }
                }

                if ((flags & ACHIEVEMENT_FLAGS::ACHIEVEMENT_FLAG_COMPLETED_CRITERIA_COUNT) && node->m_counter >= static_cast<uint64_t>(static_cast<int64_t>(spec->m_criteria->m_quantity))) {
                    count++;
                }

                value = node->m_counter;
                Achievement_CriteriaRec* rec = g_achievement_CriteriaDB.GetRecord(node->m_id);

                if (rec) {
                    criteriaFlags = rec->m_flags;
                }

                if (!earliest || node->m_timer2 < earliest->m_timer2) {
                    earliest = node;
                }

                break;
            }
        }

        if (tie && (source->m_rec->m_flags & ACHIEVEMENT_FLAGS::ACHIEVEMENT_FLAG_HIDE_NAME_ON_TIE)) {
            highestId = 0;
        }

        if (earliest) {
            earliestRec = g_achievement_CriteriaDB.GetRecord(earliest->m_id);
        }
    }

    char text[3000];
    CGAchievementInfo::BuildOutputString(text, sizeof(text), sum, highest, highestId, count, value, earliest, achievement->m_rec->m_flags, criteriaFlags, false, achievement->m_rec, earliestRec, 0);
    lua_pushstring(L, text);
    return 1;
}

// VERIFY: f5d25aa2 manual
// OFFSET: 0x005B6110
static int32_t Script_GetAchievementLink(lua_State* L) {
    if (!lua_isnumber(L, 1)) {
        luaL_error(L, "Usage: GetAchievementLink(achievementID)");
        return 0;
    }

    int32_t id = static_cast<int32_t>(lua_tonumber(L, 1));
    AchievementRec* achievement = g_achievementDB.GetRecord(id);

    if (!achievement) {
        return 0;
    }

    int32_t index = 0;
    uint32_t criteriaBits[4] = { 0, 0, 0, 0 };
    CLIENT_ACHIEVEMENTS* done = GetCompletedAchievement(achievement->m_id);
    CGPlayer_C* player = ClntObjMgrGetActivePlayerObj();
    ACHIEVEMENT* source = s_achievements.Ptr(id, HASHKEY_NONE());

    if (source->m_rec->m_sharesCriteria) {
        source = s_achievements.Ptr(source->m_rec->m_sharesCriteria, HASHKEY_NONE());
    }

    if (source) {
        for (SPECIFIC_CRITERIA* spec = source->m_criteria.Head(); spec; spec = source->m_criteria.Next(spec)) {
            Achievement_CriteriaRec* criteria = spec->m_criteria;

            if (criteria->m_flags & ACHIEVEMENT_CRITERIA_FLAGS::ACHIEVEMENT_CRITERIA_FLAG_HIDDEN) {
                continue;
            }

            for (CLIENT_ACHIEVEMENT_CRITERIA* node = s_criteria.Head(); node; node = s_criteria.Next(node)) {
                if (node->m_id != criteria->m_id) {
                    continue;
                }

                if (node->m_counter >= static_cast<uint64_t>(static_cast<int64_t>(spec->m_criteria->m_quantity))) {
                    if (index < 32) {
                        criteriaBits[0] |= 1 << index;
                    } else if (index < 64) {
                        criteriaBits[1] |= 1 << (index - 32);
                    } else if (index < 96) {
                        criteriaBits[2] |= 1 << (index - 64);
                    } else if (index < 128) {
                        criteriaBits[3] |= 1 << (index - 96);
                    } else {
                        STORM_ASSERT(!"Count is >= 128, we need more room in the mask!");
                    }
                }

                break;
            }

            index++;
        }
    }

    if (done) {
        if (!source->m_rec->m_minimumCriteria) {
            criteriaBits[0] = 0xFFFFFFFF;
            criteriaBits[1] = 0xFFFFFFFF;
            criteriaBits[2] = 0xFFFFFFFF;
            criteriaBits[3] = 0xFFFFFFFF;
        }

        lua_pushstring(L, CGTooltip::GetAchievementHyperlink(id, player->m_obj->m_guid, 1, done->m_date, criteriaBits[0], criteriaBits[1], criteriaBits[2], criteriaBits[3]));
        return 1;
    }

    WowTime time;
    lua_pushstring(L, CGTooltip::GetAchievementHyperlink(id, player->m_obj->m_guid, 0, time, criteriaBits[0], criteriaBits[1], criteriaBits[2], criteriaBits[3]));
    return 1;
}

// STATIC: 0x00ACFC70
static FrameScript_Method s_ScriptFunctions[] = {
    { "GetCategoryList", &Script_GetCategoryList },
    { "GetStatisticsCategoryList", &Script_GetStatisticsCategoryList },
    { "GetCategoryInfo", &Script_GetCategoryInfo },
    { "GetCategoryNumAchievements", &Script_GetCategoryNumAchievements },
    { "GetComparisonCategoryNumAchievements", &Script_GetComparisonCategoryNumAchievements },
    { "GetAchievementInfo", &Script_GetAchievementInfo },
    { "GetAchievementNumRewards", &Script_GetAchievementNumRewards },
    { "GetAchievementReward", &Script_GetAchievementReward },
    { "GetAchievementNumCriteria", &Script_GetAchievementNumCriteria },
    { "GetAchievementCriteriaInfo", &Script_GetAchievementCriteriaInfo },
    { "SetAchievementComparisonUnit", &Script_SetAchievementComparisonUnit },
    { "ClearAchievementComparisonUnit", &Script_ClearAchievementComparisonUnit },
    { "GetAchievementComparisonInfo", &Script_GetAchievementComparisonInfo },
    { "GetPreviousAchievement", &Script_GetPreviousAchievement },
    { "GetNextAchievement", &Script_GetNextAchievement },
    { "GetAchievementCategory", &Script_GetAchievementCategory },
    { "GetAchievementLink", &Script_GetAchievementLink },
    { "GetNumCompletedAchievements", &Script_GetNumCompletedAchievements },
    { "GetNumComparisonCompletedAchievements", &Script_GetNumComparisonCompletedAchievements },
    { "GetLatestCompletedAchievements", &Script_GetLatestCompletedAchievements },
    { "GetLatestUpdatedStats", &Script_GetLatestUpdatedStats },
    { "GetLatestCompletedComparisonAchievements", &Script_GetLatestCompletedComparisonAchievements },
    { "GetLatestUpdatedComparisonStats", &Script_GetLatestUpdatedComparisonStats },
    { "GetTotalAchievementPoints", &Script_GetTotalAchievementPoints },
    { "GetAchievementInfoFromCriteria", &Script_GetAchievementInfoFromCriteria },
    { "GetStatistic", &Script_GetStatistic },
    { "GetComparisonStatistic", &Script_GetComparisonStatistic },
    { "GetComparisonAchievementPoints", &Script_GetComparisonAchievementPoints },
    { "CanShowAchievementUI", &Script_CanShowAchievementUI },
    { "GetTrackedAchievements", &Script_GetTrackedAchievements },
    { "AddTrackedAchievement", &Script_AddTrackedAchievement },
    { "RemoveTrackedAchievement", &Script_RemoveTrackedAchievement },
    { "IsTrackedAchievement", &Script_IsTrackedAchievement },
    { "GetNumTrackedAchievements", &Script_GetNumTrackedAchievements },
    { "HasCompletedAnyAchievement", &Script_HasCompletedAnyAchievement },
    { "QueryQuestsCompleted", &Script_QueryQuestsCompleted },
    { "GetQuestsCompleted", &Script_GetQuestsCompleted },
};

// VERIFY: 5d0272df auto
// OFFSET: 0x005B0D00
void AchievementInfoRegisterScriptFunctions() {
    for (uint32_t i = 0; i < sizeof(s_ScriptFunctions) / sizeof(s_ScriptFunctions[0]); i++) {
        FrameScript_RegisterFunction(s_ScriptFunctions[i].name, s_ScriptFunctions[i].method);
    }
}

// VERIFY: f7d67813 auto
// OFFSET: 0x005B0D30
void AchievementInfoUnregisterScriptFunctions() {
    for (uint32_t i = 0; i < sizeof(s_ScriptFunctions) / sizeof(s_ScriptFunctions[0]); i++) {
        FrameScript_UnregisterFunction(s_ScriptFunctions[i].name);
    }
}
