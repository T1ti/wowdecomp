#include "GossipInfo.h"
#include "WoW/Source/WowSvcs/WowSvcsClient/ClientServices.h"
#include "Engine/Source/FrameScript/FrameScript.h"
#include "WoW/Source/Ui/GameUI.h"
#include "WoW/Source/Ui/QuestFrame.h"
#include "WoW/Source/Ui/Types.h"
#include <malloc.h>
#include "Engine/Source/Base/CDataStore.h"
#include "WoW/Source/Console/IConsole.h"
#include "Engine/Source/Storm/H/storm.h"
#include "Engine/Source/Tempest/crandom.h"
#include "WoW/Source/DB/DBClient/DBCacheInstances.h"
#include "WoW/Source/Object/NPCText.h"
#include "WoW/Source/Object/ObjectClient/Player_C.h"
#include "WoW/Source/Object/ObjectClient/Unit_C.h"
#include "WoW/Source/ObjectMgrClient/ObjectMgrClient.h"
#include "WoW/Source/Ui/ChatFrame.h"
#include "WoW/Source/Net/Types.h"
#include "WoW/Source/Ui/MinimapFrame.h"
#include "Engine/Source/Tempest/cmath.h"
#include "WoW/Source/Game/GameClient/QuestCache.h"
#include <cstdint>
#include "Engine/Source/FrameScript/FrameScript_Object.h"
#include "Engine/Source/lua-5.1/src/lua.h"
#include "Engine/Source/FrameXML/LoadXML.h"
#include "Engine/Source/lua-5.1/src/lauxlib.h"
#include "WoW/Source/Ui/QuestLog.h"
// STATIC: 0x00A12FD0
static const int32_t s_questGreenRange[20] = { 4, 4, 5, 5, 6, 6, 7, 7, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8 };

// STATIC: 0x00BFC968
GossipQuestInfo CGGossipInfo::m_gossipQuests[NUMGOSSIPBUTTONS];

// STATIC: 0x00C00BE8
int32_t CGGossipInfo::s_textPending;

// STATIC: 0x00C016F8
uint32_t CGGossipInfo::s_gossipID;

// STATIC: 0x00C016F0
WOWGUID CGGossipInfo::s_gossip;

// STATIC: 0x00C016FC
uint32_t CGGossipInfo::s_gossipOptionsCount;

// STATIC: 0x00C00BF0
GossipOption CGGossipInfo::s_options[NUMGOSSIPBUTTONS];

// STATIC: 0x00C00EF0
char CGGossipInfo::s_gossipText[2048];

// OFFSET: 0x005EEB70
// Empty in 3.3.5. 0.9.1 reference: CGGossipInfo::EnterWorld (0x00343C74), empty there too.
void CGGossipInfo::EnterWorld() {
}

// VERIFY: ac8f3a04 auto
// OFFSET: 0x0058B6E0
void CGGossipInfo::InitializeGame() {
    ClientServices::SetMessageHandler(SMSG_GOSSIP_MESSAGE, Packet_SMSG_GOSSIP_MESSAGE, nullptr);
    ClientServices::SetMessageHandler(SMSG_GOSSIP_COMPLETE, Packet_SMSG_GOSSIP_COMPLETE, nullptr);
    ClientServices::SetMessageHandler(SMSG_GOSSIP_POI, Packet_SMSG_GOSSIP_POI, nullptr);
}

// VERIFY: 8d00a6fa manual
// OFFSET: 0x0058A550
void CGGossipInfo::SetGossip(const WOWGUID& guid) {
    if (guid == CGGossipInfo::s_gossip) {
        return;
    }

    if (guid) {
        CGGameUI::SetInteractTarget(guid);
        CGGossipInfo::s_gossip = guid;
        return;
    }

    if (!CGQuestInfo::m_npc) {
        CGGameUI::ClearInteractTarget(CGGossipInfo::s_gossip, 0);
    }

    CGGossipInfo::s_gossip = WOWGUID();
    CGGossipInfo::s_gossipID = 0;
    FrameScript_SignalEvent(SCRIPT_EVENT_GOSSIP_CLOSED, nullptr);
}

// VERIFY: 0cc63f6b manual
// OFFSET: 0x0058A7B0
void CGGossipInfo::ClearOptions() {
    CGGossipInfo::s_gossipOptionsCount = 0;

    for (uint32_t i = 0; i < NUMGOSSIPBUTTONS; i++) {
        GossipOption& option = CGGossipInfo::s_options[i];

        if (option.m_text) {
            SMemFree(option.m_text, __FILE__, __LINE__, 0);
            option.m_text = nullptr;
        }

        if (option.m_boxText) {
            SMemFree(option.m_boxText, __FILE__, __LINE__, 0);
            option.m_boxText = nullptr;
        }

        option.m_index = -1;
    }

    for (uint32_t i = 0; i < NUMGOSSIPBUTTONS; i++) {
        CGGossipInfo::m_gossipQuests[i].m_questID = 0;
    }
}

// VERIFY: c7f9173c auto
// OFFSET: 0x0058AAE0
static void GossipTextCallback(int32_t id, const WOWGUID& guid, void* param, bool success) {
    if (success) {
        CGGossipInfo::SetGossipText(id);
        return;
    }

    WOWGUID none = { 0 };
    CGGossipInfo::SetGossip(none);
}

// VERIFY: b728608d manual
// OFFSET: 0x0058AC30
void CGGossipInfo::SetGossipText(int32_t textId) {
    NPCText* text = g_npcTextDBCache.GetRecord(textId, s_gossip, GossipTextCallback, nullptr, false);

    if (!text) {
        s_textPending = 1;
        return;
    }

    s_textPending = 0;
    CGPlayer_C* player = static_cast<CGPlayer_C*>(ClntObjMgrObjectPtr(ClntObjMgrGetActivePlayer(), TYPE_PLAYER, __FILE__, __LINE__));
    CGObject_C* object = ClntObjMgrObjectPtr(s_gossip, TYPE_OBJECT, __FILE__, __LINE__);

    if (!player || !object) {
        return;
    }

    int32_t female;

    if (object->IsA(TYPE_UNIT)) {
        female = static_cast<CGUnit_C*>(object)->m_unit->sex == UNITSEX_FEMALE;
    } else {
        female = text->m_text[0][0] == nullptr;
    }

    float total = 0.0f;

    for (uint32_t i = 0; i < NUM_NPC_TEXT_ENTRIES; i++) {
        if (text->m_text[i][female]) {
            total += text->m_probability[i];
        }
    }

    uint32_t bits = (CRandom::uint32_(g_rndSeed) & rmant) | rexp;
    float threshold = (2.0f - *reinterpret_cast<float*>(&bits)) * total;
    float sum = 0.0f;
    int32_t index = -1;

    for (uint32_t i = 0; i < NUM_NPC_TEXT_ENTRIES; i++) {
        if (text->m_text[i][female]) {
            sum += text->m_probability[i];

            // The original comparison also selects on an unordered result.
            if (!(sum < threshold)) {
                index = static_cast<int32_t>(i);
                break;
            }
        }
    }

    if (index < 0) {
        ConsoleWriteA("Missing gossip text!", ERROR_COLOR);
        WOWGUID none = { 0 };
        SetGossip(none);
        return;
    }

    const uint32_t* emoteIds = text->m_emote[index];
    uint32_t emoteCount = 0;

    while (emoteCount < NUM_NPC_TEXT_EMOTES && emoteIds[emoteCount]) {
        emoteCount++;
    }

    if (emoteCount > 0) {
        QUESTGIVEREMOTEQUEUE emotes;
        emotes.m_nodes = static_cast<QUESTGIVEREMOTENODE*>(alloca(emoteCount * sizeof(QUESTGIVEREMOTENODE)));
        emotes.m_count = emoteCount;

        for (uint32_t i = 0; i < emoteCount; i++) {
            emotes.m_nodes[i].emoteID = emoteIds[i];
            emotes.m_nodes[i].delay = text->m_emoteDelay[index][i];
        }

        CGUnit_C* unit = static_cast<CGUnit_C*>(ClntObjMgrObjectPtr(s_gossip, TYPE_UNIT, __FILE__, __LINE__));

        if (unit) {
            unit->PlayEmotes(emotes);
        }
    }

    char buffer[3000];
    WOWGUID playerGuid = ClntObjMgrGetActivePlayer();
    QuestParserParseText(text->m_text[index][female], buffer, sizeof(buffer), playerGuid, nullptr, 0);
    uint32_t language = text->m_language[index];
    uint32_t skill = 0;
    player->GetLanguageSkill(language, skill);
    CGChat::TranslateMessage(language, skill, buffer, s_gossipText, sizeof(s_gossipText), 0, 1);
    FrameScript_SignalEvent(SCRIPT_EVENT_GOSSIP_SHOW, nullptr);
}

// VERIFY: 73df7f0a manual
// OFFSET: 0x0058B1B0
int32_t Packet_SMSG_GOSSIP_MESSAGE(void* param, NETMESSAGE msgId, uint32_t time, CDataStore* msg) {
    WOWGUID guid;
    msg->Get(guid.m_guid);
    CGGossipInfo::SetGossip(guid);
    CGGossipInfo::ClearOptions();
    msg->Get(CGGossipInfo::s_gossipID);

    uint32_t textId;
    msg->Get(textId);

    uint32_t count;
    msg->Get(count);

    if (count > NUMGOSSIPBUTTONS) {
        count = NUMGOSSIPBUTTONS;
    }

    CGGossipInfo::s_gossipOptionsCount = count;
    char text[2048];

    for (int32_t i = 0; i < static_cast<int32_t>(count); i++) {
        GossipOption& option = CGGossipInfo::s_options[i];
        msg->Get(reinterpret_cast<uint32_t&>(option.m_index));

        uint8_t type;
        msg->Get(type);

        uint8_t coded;
        msg->Get(coded);

        option.m_type = type;
        option.m_coded = coded;
        msg->Get(option.m_boxMoney);
        msg->GetString(text, sizeof(text));

        if (option.m_text) {
            SMemFree(option.m_text, __FILE__, __LINE__, 0);
        }

        option.m_text = SStrDupA(text, __FILE__, __LINE__);
        msg->GetString(text, sizeof(text));

        if (option.m_boxText) {
            SMemFree(option.m_boxText, __FILE__, __LINE__, 0);
        }

        option.m_boxText = text[0] ? SStrDupA(text, __FILE__, __LINE__) : nullptr;
    }

    msg->Get(count);
    STORM_ASSERT(count <= sizeof(CGGossipInfo::m_gossipQuests) / sizeof(CGGossipInfo::m_gossipQuests[0])); // 12213: "count <= ARRSIZE(m_gossipQuests)"

    for (int32_t i = 0; i < static_cast<int32_t>(count); i++) {
        GossipQuestInfo& quest = CGGossipInfo::m_gossipQuests[i];
        msg->Get(quest.m_questID);
        msg->Get(quest.m_icon);
        msg->Get(reinterpret_cast<uint32_t&>(quest.m_level));
        msg->Get(quest.m_flags);

        uint8_t repeatable = 0;
        msg->Get(repeatable);
        quest.m_repeatable = repeatable;
        msg->GetString(quest.m_title, sizeof(quest.m_title));
    }

    CGGossipInfo::SetGossipText(textId);
    return 1;
}

// VERIFY: a6fc8431 manual
// OFFSET: 0x0058A5D0
int32_t CGGossipInfo::GetNumAvailableQuests() {
    int32_t count = 0;

    for (uint32_t i = 0; i < NUMGOSSIPBUTTONS; i++) {
        if (!CGGossipInfo::m_gossipQuests[i].m_questID) {
            break;
        }

        if (!IsActiveQuestListType(CGGossipInfo::m_gossipQuests[i].m_icon)) {
            count++;
        }
    }

    return count;
}

// VERIFY: 419ae02f auto
// OFFSET: 0x0058A660
GossipQuestInfo* CGGossipInfo::GetAvailableQuest(int32_t index) {
    int32_t found = 0;

    for (uint32_t i = 0; i < NUMGOSSIPBUTTONS; i++) {
        if (!CGGossipInfo::m_gossipQuests[i].m_questID) {
            return nullptr;
        }

        if (!IsActiveQuestListType(CGGossipInfo::m_gossipQuests[i].m_icon)) {
            if (found == index) {
                return &CGGossipInfo::m_gossipQuests[i];
            }

            found++;
        }
    }

    return nullptr;
}

// VERIFY: 16fb1584 manual
// OFFSET: 0x0058A6C0
int32_t CGGossipInfo::GetNumActiveQuests() {
    int32_t count = 0;

    for (uint32_t i = 0; i < NUMGOSSIPBUTTONS; i++) {
        if (!CGGossipInfo::m_gossipQuests[i].m_questID) {
            break;
        }

        if (IsActiveQuestListType(CGGossipInfo::m_gossipQuests[i].m_icon)) {
            count++;
        }
    }

    return count;
}

// VERIFY: d3d99b53 auto
// OFFSET: 0x0058A750
GossipQuestInfo* CGGossipInfo::GetActiveQuest(int32_t index) {
    int32_t found = 0;

    for (uint32_t i = 0; i < NUMGOSSIPBUTTONS; i++) {
        if (!CGGossipInfo::m_gossipQuests[i].m_questID) {
            return nullptr;
        }

        if (IsActiveQuestListType(CGGossipInfo::m_gossipQuests[i].m_icon)) {
            if (found == index) {
                return &CGGossipInfo::m_gossipQuests[i];
            }

            found++;
        }
    }

    return nullptr;
}

// VERIFY: 19587bce manual
// OFFSET: 0x0058ABA0
BOOL CGQuestInfo::IsLowLevel(int32_t level) {
    if (level == -1) {
        return 0;
    }

    uint32_t band = static_cast<int32_t>(static_cast<CGPlayer_C*>(ClntObjMgrObjectPtr(ClntObjMgrGetActivePlayer(), TYPE_PLAYER, __FILE__, __LINE__))->m_unit->unitFieldLevel) / 5;
    int32_t range = band < 20 ? s_questGreenRange[band] : 8;
    return level + range < static_cast<int32_t>(static_cast<CGPlayer_C*>(ClntObjMgrObjectPtr(ClntObjMgrGetActivePlayer(), TYPE_PLAYER, __FILE__, __LINE__))->m_unit->unitFieldLevel);
}

// VERIFY: fd70ce48 manual
// OFFSET: 0x0058AF10
void CGGossipInfo::SelectGossipOption(int32_t index, const char* code, int32_t confirmed) {
    if (CGGossipInfo::s_textPending || index < 0 || index >= NUMGOSSIPBUTTONS) {
        return;
    }

    GossipOption& option = CGGossipInfo::s_options[index];

    if (option.m_index == -1) {
        return;
    }

    if (option.m_boxText && !confirmed) {
        FrameScript_SignalEvent(SCRIPT_EVENT_GOSSIP_CONFIRM, "%d%s%d", index + 1, option.m_boxText, option.m_boxMoney);
        return;
    }

    if ((option.m_coded & 1) && (!code || !*code)) {
        FrameScript_SignalEvent(SCRIPT_EVENT_GOSSIP_ENTER_CODE, "%d", index + 1);
        return;
    }

    CGPlayer_C* player = ClntObjMgrGetActivePlayerObj();

    if (player && option.m_boxMoney > player->GetCoinage()) {
        CGGameUI::DisplayError(ERR_NOT_ENOUGH_MONEY);
        return;
    }

    CDataStore msg;
    msg.Put(static_cast<uint32_t>(CMSG_GOSSIP_SELECT_OPTION));
    msg.Put(CGGossipInfo::s_gossip.m_guid);
    msg.Put(CGGossipInfo::s_gossipID);
    msg.Put(static_cast<uint32_t>(option.m_index));

    if (option.m_coded & 1) {
        msg.PutString(code);
    }

    msg.Finalize();
    ClientServices::Send2(&msg);
    CGGossipInfo::ClearOptions();
    FrameScript_SignalEvent(SCRIPT_EVENT_GOSSIP_CONFIRM_CANCEL, nullptr);
}

// VERIFY: b9f3085b manual
// OFFSET: 0x0058B070
void CGGossipInfo::SelectGossipAvailableQuest(int32_t index) {
    int32_t found = 0;

    for (uint32_t i = 0; i < NUMGOSSIPBUTTONS; i++) {
        GossipQuestInfo& quest = CGGossipInfo::m_gossipQuests[i];

        if (!quest.m_questID) {
            break;
        }

        if (IsActiveQuestListType(quest.m_icon)) {
            continue;
        }

        if (found == index && ClntObjMgrObjectPtr(ClntObjMgrGetActivePlayer(), TYPE_PLAYER, __FILE__, __LINE__)) {
            WOWGUID gossip = CGGossipInfo::s_gossip;

            if (quest.m_icon != QUEST_LIST_TYPE_TURN_IN) {
                CGPlayer_C::QueryQuest(gossip, quest.m_questID);
            } else {
                CGPlayer_C::CompleteQuest(gossip, quest.m_questID);
            }
        }

        found++;
    }
}

// VERIFY: c971dae1 manual
// OFFSET: 0x0058B120
void CGGossipInfo::SelectGossipActiveQuest(int32_t index) {
    int32_t found = 0;

    for (uint32_t i = 0; i < NUMGOSSIPBUTTONS; i++) {
        GossipQuestInfo& quest = CGGossipInfo::m_gossipQuests[i];

        if (!quest.m_questID) {
            break;
        }

        if (!IsActiveQuestListType(quest.m_icon)) {
            continue;
        }

        if (found == index && ClntObjMgrObjectPtr(ClntObjMgrGetActivePlayer(), TYPE_PLAYER, __FILE__, __LINE__)) {
            WOWGUID gossip = CGGossipInfo::s_gossip;
            CGPlayer_C::CompleteQuest(gossip, quest.m_questID);
        }

        found++;
    }
}

// VERIFY: adc27a92 auto
// OFFSET: 0x0058A520
void CGGossipInfo::ShutdownGame() {
    ClientServices::ClearMessageHandler(SMSG_GOSSIP_MESSAGE);
    ClientServices::ClearMessageHandler(SMSG_GOSSIP_COMPLETE);
    ClientServices::ClearMessageHandler(SMSG_GOSSIP_POI);
}

// VERIFY: afffe065 auto
// OFFSET: 0x0058A840
int32_t Packet_SMSG_GOSSIP_COMPLETE(void* param, NETMESSAGE msgId, uint32_t time, CDataStore* msg) {
    CGGossipInfo::SetGossip(WOWGUID());
    return 1;
}

// VERIFY: 06b6b0c5 auto
// OFFSET: 0x0058A870
int32_t Packet_SMSG_GOSSIP_POI(void* param, NETMESSAGE msgId, uint32_t time, CDataStore* msg) {
    uint32_t flags;
    float x;
    float y;
    uint32_t icon;
    uint32_t importance;
    char name[64];
    msg->Get(flags);
    msg->Get(x);
    msg->Get(y);
    msg->Get(icon);
    msg->Get(importance);
    msg->GetString(name, sizeof(name));
    MinimapSetDynamicPOI(DYNAMIC_POI_GOSSIP, flags, x, y, icon, importance, name);
    return 1;
}

// VERIFY: f5f2eac6 auto
// OFFSET: 0x0058AB20
void CGGossipInfo::LeaveWorld() {
    CGGossipInfo::SetGossip(WOWGUID{ 0 });
    CGGossipInfo::ClearOptions();
}

// STATIC: 0x00ACEF20
static const char* s_gossipTypes[22] = {
    "gossip",
    "vendor",
    "taxi",
    "trainer",
    "healer",
    "binder",
    "banker",
    "petition",
    "tabard",
    "battlemaster",
    "auctioneer",
    "gossip",
    "gossip",
    "gossip",
    nullptr,
    nullptr,
    "gossip",
    "gossip",
    "gossip",
    "gossip",
    "gossip",
    nullptr,
};

// VERIFY: e97b7e00 manual
// OFFSET: 0x0058A920
static int32_t Script_GetNumGossipOptions(lua_State* L) {
    lua_pushnumber(L, CGGossipInfo::s_gossipOptionsCount);
    return 1;
}

// VERIFY: 2aa162f8 manual
// OFFSET: 0x0058AB50
static int32_t Script_ForceGossip(lua_State* L) {
    bool force = false;
    CGUnit_C* unit = static_cast<CGUnit_C*>(ClntObjMgrObjectPtr(CGGossipInfo::s_gossip, TYPE_UNIT, __FILE__, __LINE__));

    if (unit) {
        force = unit->IsForceGossip();
    }

    lua_pushboolean(L, force);
    return 1;
}

// VERIFY: bd0c95ec auto
// OFFSET: 0x0058A900
static int32_t Script_GetGossipText(lua_State* L) {
    lua_pushstring(L, CGGossipInfo::s_gossipText);
    return 1;
}

// VERIFY: 3429fd49 auto
// OFFSET: 0x0058A9E0
static int32_t Script_GetGossipOptions(lua_State* L) {
    int32_t count = 0;

    for (GossipOption* option = CGGossipInfo::s_options; option < reinterpret_cast<GossipOption*>(CGGossipInfo::s_gossipText); option++) {
        if (option && option->m_index >= 0) {
            lua_checkstack(L, 2);
            lua_pushstring(L, option->m_text);
            lua_pushstring(L, s_gossipTypes[option->m_type]);
            count++;
        }
    }

    return 2 * count;
}

// VERIFY: 2c77e3ed manual
// OFFSET: 0x0058A960
static int32_t Script_GetNumGossipAvailableQuests(lua_State* L) {
    lua_pushnumber(L, CGGossipInfo::GetNumAvailableQuests());
    return 1;
}

// VERIFY: 9166f232 manual
// OFFSET: 0x0058A9A0
static int32_t Script_GetNumGossipActiveQuests(lua_State* L) {
    lua_pushnumber(L, CGGossipInfo::GetNumActiveQuests());
    return 1;
}

// VERIFY: 9e58002d auto
// OFFSET: 0x0058AA40
static int32_t Script_CloseGossip(lua_State* L) {
    WOWGUID none = { 0 };
    CGGossipInfo::SetGossip(none);
    return 0;
}

// VERIFY: 4fc9b751 auto
// OFFSET: 0x0058B3A0
static int32_t Script_GetGossipAvailableQuests(lua_State* L) {
    uint32_t total = static_cast<uint32_t>(CGGossipInfo::GetNumAvailableQuests());
    int32_t count = 0;

    for (uint32_t i = 0; i < total; i++) {
        GossipQuestInfo* quest = CGGossipInfo::GetAvailableQuest(i);

        if (!quest) {
            continue;
        }

        lua_checkstack(L, 5);
        lua_pushstring(L, quest->m_title);
        lua_pushnumber(L, quest->m_level);

        if (CGQuestInfo::IsLowLevel(quest->m_level)) {
            lua_pushnumber(L, 1.0);
        } else {
            lua_pushnil(L);
        }

        if (quest->m_flags & QUEST_TEMPLATE_FLAGS::QUEST_FLAG_DAILY) {
            lua_pushnumber(L, 1.0);
        } else {
            lua_pushnil(L);
        }

        if (quest->m_repeatable) {
            lua_pushnumber(L, 1.0);
        } else {
            lua_pushnil(L);
        }

        count++;
    }

    return 5 * count;
}

// VERIFY: 79e4bd10 manual
// OFFSET: 0x0058B490
static int32_t Script_GetGossipActiveQuests(lua_State* L) {
    uint32_t total = static_cast<uint32_t>(CGGossipInfo::GetNumActiveQuests());
    int32_t count = 0;

    for (uint32_t i = 0; i < total; i++) {
        GossipQuestInfo* quest = CGGossipInfo::GetActiveQuest(i);

        if (!quest) {
            continue;
        }

        lua_checkstack(L, 4);
        lua_pushstring(L, quest->m_title);
        lua_pushnumber(L, quest->m_level);

        if (CGQuestInfo::IsLowLevel(quest->m_level)) {
            lua_pushnumber(L, 1.0);
        } else {
            lua_pushnil(L);
        }

        int32_t index = CGQuestLog::GetQuestIndex(quest->m_questID);

        if (index > 0 && (CGQuestLog::IsQuestCompleteEx(index - 1, 1) || CGQuestLog::HasNoObjectives(index - 1))) {
            lua_pushnumber(L, 1.0);
        } else {
            lua_pushnil(L);
        }

        count++;
    }

    return 4 * count;
}

// VERIFY: e59d4d4e manual
// OFFSET: 0x0058B590
static int32_t Script_SelectGossipOption(lua_State* L) {
    if (!lua_isnumber(L, 1)) {
        return luaL_error(L, "Usage: SelectGossipOption(index)");
    }

    int32_t index = static_cast<int32_t>(lua_tonumber(L, 1)) - 1;
    int32_t confirmed = StringToBOOL(L, 3, 0);
    CGGossipInfo::SelectGossipOption(index, lua_tolstring(L, 2, nullptr), confirmed);
    return 0;
}

// VERIFY: 89ac0b6a manual
// OFFSET: 0x0058B600
static int32_t Script_SelectGossipAvailableQuest(lua_State* L) {
    if (!lua_isnumber(L, 1)) {
        return luaL_error(L, "Usage: SelectGossipAvailableQuest(index)");
    }

    CGGossipInfo::SelectGossipAvailableQuest(static_cast<int32_t>(lua_tonumber(L, 1)) - 1);
    return 0;
}

// VERIFY: a699660e manual
// OFFSET: 0x0058B670
static int32_t Script_SelectGossipActiveQuest(lua_State* L) {
    if (!lua_isnumber(L, 1)) {
        return luaL_error(L, "Usage: SelectGossipActiveQuest(index)");
    }

    CGGossipInfo::SelectGossipActiveQuest(static_cast<int32_t>(lua_tonumber(L, 1)) - 1);
    return 0;
}

// STATIC: 0x00ACEF78
static FrameScript_Method s_ScriptFunctions[] = {
    { "GetGossipText", &Script_GetGossipText },
    { "GetNumGossipOptions", &Script_GetNumGossipOptions },
    { "GetNumGossipAvailableQuests", &Script_GetNumGossipAvailableQuests },
    { "GetNumGossipActiveQuests", &Script_GetNumGossipActiveQuests },
    { "GetGossipOptions", &Script_GetGossipOptions },
    { "GetGossipAvailableQuests", &Script_GetGossipAvailableQuests },
    { "GetGossipActiveQuests", &Script_GetGossipActiveQuests },
    { "SelectGossipOption", &Script_SelectGossipOption },
    { "SelectGossipAvailableQuest", &Script_SelectGossipAvailableQuest },
    { "SelectGossipActiveQuest", &Script_SelectGossipActiveQuest },
    { "CloseGossip", &Script_CloseGossip },
    { "ForceGossip", &Script_ForceGossip },
};

// VERIFY: 872f7321 auto
// OFFSET: 0x0058AA60
void GossipInfoRegisterScriptFunctions() {
    for (uint32_t i = 0; i < sizeof(s_ScriptFunctions) / sizeof(s_ScriptFunctions[0]); i++) {
        FrameScript_RegisterFunction(s_ScriptFunctions[i].name, s_ScriptFunctions[i].method);
    }
}

// VERIFY: f7d24819 auto
// OFFSET: 0x0058AA90
void GossipInfoUnregisterScriptFunctions() {
    for (uint32_t i = 0; i < sizeof(s_ScriptFunctions) / sizeof(s_ScriptFunctions[0]); i++) {
        FrameScript_UnregisterFunction(s_ScriptFunctions[i].name);
    }
}
