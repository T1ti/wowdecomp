#include "Tutorial.h"
#include "Engine/Source/Base/CDataStore.h"
#include "WoW/Source/Console/ConsoleVar.h"
#include "Engine/Source/FrameScript/FrameScript.h"
#include "WoW/Source/SoundInterface/SoundInterface2.h"
#include "WoW/Source/Ui/Types.h"
#include "WoW/Source/WowSvcs/WowSvcsClient/ClientServices.h"
#include <cstring>
#include "WoW/Source/Net/Types.h"
#include <cstdint>
#include "Engine/Source/FrameScript/FrameScript_Object.h"
#include "Engine/Source/lua-5.1/src/lauxlib.h"
#include "Engine/Source/lua-5.1/src/lua.h"
#include "WoW/Source/Ui/GameUI.h"

// STATIC: 0x00BD19F0
static int32_t s_tutorialsCompleted[TUTORIAL::NUM_TUTORIALS];

// STATIC: 0x00BD1AE0
TSBitField<TSFixedArray<uint32_t> > CGTutorial::m_tutorialShown;

// STATIC: 0x00BD1AF0
TSBitField<TSFixedArray<uint32_t> > CGTutorial::m_tutorialFlags;

// VERIFY: 101b433c manual
// OFFSET: 0x00530920
int32_t CGTutorial::OnTutorialFlags(void* param, NETMESSAGE msgId, uint32_t eventTime, CDataStore* msg) {
    uint32_t bytes = msg->m_size - msg->m_pos;
    void* data;
    msg->GetDataInSitu(data, bytes);
    CGTutorial::m_tutorialShown.Load(data, bytes, -1);
    CGTutorial::m_tutorialFlags.Load(data, bytes, -1);

    return 1;
}

// VERIFY: fc48c140 auto
// OFFSET: 0x005EEB70
void CGTutorial::InitializeGame() {
}

// VERIFY: 964f2a5a auto
// OFFSET: 0x00530100
static int32_t AddCompletedTutorial(uint32_t tutorial) {
    int32_t index = 0;

    do {
        int32_t completed = s_tutorialsCompleted[index];

        if (completed == static_cast<int32_t>(tutorial + 1)) {
            break;
        }

        if (!completed) {
            s_tutorialsCompleted[index] = tutorial + 1;
            return index;
        }

        index++;
    } while (index < TUTORIAL::NUM_TUTORIALS);

    return index;
}

// VERIFY: 6889e9a0 manual
// OFFSET: 0x00530450
void CGTutorial::FlagTutorial(TUTORIAL tutorial) {
    if (CGTutorial::m_tutorialFlags.IsSet(tutorial)) {
        return;
    }

    CGTutorial::m_tutorialShown.Set(tutorial);
    CGTutorial::m_tutorialFlags.Set(tutorial);
    AddCompletedTutorial(tutorial);

    CDataStore msg;
    msg.Put(static_cast<uint32_t>(CMSG_TUTORIAL_FLAG));
    msg.Put(static_cast<uint32_t>(tutorial));
    msg.Finalize();
    ClientServices::Send2(&msg);
}

// VERIFY: 42da6124 manual
// OFFSET: 0x00530510
void CGTutorial::ClearTutorials() {
    if (CGTutorial::m_tutorialShown.m_numBits) {
        memset(CGTutorial::m_tutorialShown.m_array.m_data, 0xFF, sizeof(uint32_t) * CGTutorial::m_tutorialShown.m_array.m_count);
    }

    if (CGTutorial::m_tutorialFlags.m_numBits) {
        memset(CGTutorial::m_tutorialFlags.m_array.m_data, 0xFF, sizeof(uint32_t) * CGTutorial::m_tutorialFlags.m_array.m_count);
    }

    for (int32_t i = 0; i < TUTORIAL::NUM_TUTORIALS; i++) {
        if (CGTutorial::m_tutorialFlags.m_numBits && CGTutorial::m_tutorialFlags.IsSet(i)) {
            continue;
        }

        for (int32_t j = 0; j < TUTORIAL::NUM_TUTORIALS; j++) {
            if (s_tutorialsCompleted[j] == i + 1) {
                break;
            }

            if (!s_tutorialsCompleted[j]) {
                s_tutorialsCompleted[j] = i + 1;
                break;
            }
        }
    }

    CDataStore msg;
    msg.Put(static_cast<uint32_t>(CMSG_TUTORIAL_CLEAR));
    msg.Finalize();
    ClientServices::Send2(&msg);
}

// VERIFY: 0e473917 manual
// OFFSET: 0x00530630
void CGTutorial::ResetTutorials() {
    if (CGTutorial::m_tutorialShown.m_numBits) {
        memset(CGTutorial::m_tutorialShown.m_array.m_data, 0, sizeof(uint32_t) * CGTutorial::m_tutorialShown.m_array.m_count);
    }

    if (CGTutorial::m_tutorialFlags.m_numBits) {
        memset(CGTutorial::m_tutorialFlags.m_array.m_data, 0, sizeof(uint32_t) * CGTutorial::m_tutorialFlags.m_array.m_count);
    }

    memset(s_tutorialsCompleted, 0, sizeof(s_tutorialsCompleted));
    CDataStore msg;
    msg.Put(static_cast<uint32_t>(CMSG_TUTORIAL_RESET));
    msg.Finalize();
    ClientServices::Send2(&msg);
}

// VERIFY: 2e754cd0 manual
// OFFSET: 0x00530840
void CGTutorial::TriggerTutorial(TUTORIAL tutorial) {
    if (!CGTutorial::m_tutorialShown.m_numBits) {
        return;
    }

    if (CGTutorial::m_tutorialShown.IsSet(tutorial)) {
        return;
    }

    if (CVar::Lookup("showTutorials")->m_intValue) {
        SI2::PlaySoundKit("TutorialPopup", nullptr, nullptr, nullptr);
        FrameScript_SignalEvent(SCRIPT_EVENT_TUTORIAL_TRIGGER, "%d", tutorial + 1);
        CGTutorial::m_tutorialShown.Set(tutorial);
    } else {
        CGTutorial::m_tutorialShown.Set(tutorial);
        CGTutorial::FlagTutorial(tutorial);
    }
}

// VERIFY: fab94e36 manual
// OFFSET: 0x005303A0
void CGTutorial::LoadFlaggedTutorials() {
    memset(s_tutorialsCompleted, 0, sizeof(s_tutorialsCompleted));
    CVarIntListWrapper list(CVar::Lookup("flaggedTutorials"));
    int32_t* tutorial = s_tutorialsCompleted;

    for (uint32_t value = list.GetNextValue(); value; value = list.GetNextValue()) {
        *tutorial++ = value;
    }

    list.Commit();
}

// VERIFY: 01796b88 auto
// OFFSET: 0x005EEB70
void CGTutorial::ShutdownGame() {
}

// VERIFY: 9e9dfba8 manual
// OFFSET: 0x00530140
int32_t CGTutorial::GetNextCompletedTutorial(int32_t tutorial) {
    bool found = false;

    for (int32_t i = 0; i < TUTORIAL::NUM_TUTORIALS; i++) {
        if (found && s_tutorialsCompleted[i]) {
            return s_tutorialsCompleted[i];
        }

        if (s_tutorialsCompleted[i] == tutorial + 1) {
            found = true;
        }
    }

    return TUTORIAL::NUM_TUTORIALS;
}

// VERIFY: 26a4dcd7 manual
// OFFSET: 0x00530190
int32_t CGTutorial::GetPrevCompletedTutorial(int32_t tutorial) {
    bool found = false;

    for (int32_t i = (TUTORIAL::NUM_TUTORIALS - 1); i >= 0; i--) {
        if (found && s_tutorialsCompleted[i]) {
            return s_tutorialsCompleted[i];
        }

        if (s_tutorialsCompleted[i] == tutorial + 1) {
            found = true;
        }
    }

    return 0;
}

// VERIFY: f7491634 manual
// OFFSET: 0x00530300
void CGTutorial::SaveFlaggedTutorials() {
    CVarIntListWrapper list(CVar::Lookup("flaggedTutorials"));

    for (uint32_t i = 0; i < TUTORIAL::NUM_TUTORIALS; i++) {
        if (!s_tutorialsCompleted[i]) {
            break;
        }

        list.AddNextValue(s_tutorialsCompleted[i]);
    }

    list.Commit();
}

// VERIFY: 9c38a03a manual
// OFFSET: 0x00530750
static int32_t Script_FlagTutorial(lua_State* L) {
    if (!lua_isnumber(L, 1)) {
        luaL_error(L, "Usage: FlagTutorial(\"tutorial\")");
        return 0;
    }

    uint32_t tutorial = static_cast<uint32_t>(lua_tonumber(L, 1)) - 1;

    if (tutorial <= (TUTORIAL::NUM_TUTORIALS - 1)) {
        CGTutorial::FlagTutorial(static_cast<TUTORIAL>(tutorial));
    }

    return 0;
}

// VERIFY: d7a5866c manual
// OFFSET: 0x005308D0
static int32_t Script_TriggerTutorial(lua_State* L) {
    if (!lua_isnumber(L, 1)) {
        luaL_error(L, "Usage: TriggerTutorial(\"tutorial\")");
        return 0;
    }

    uint32_t tutorial = static_cast<uint32_t>(lua_tonumber(L, 1)) - 1;

    if (tutorial <= (TUTORIAL::NUM_TUTORIALS - 1)) {
        CGTutorial::TriggerTutorial(static_cast<TUTORIAL>(tutorial));
    }

    return 0;
}

// VERIFY: f778febd auto
// OFFSET: 0x005307A0
static int32_t Script_IsTutorialFlagged(lua_State* L) {
    if (!lua_isnumber(L, 1)) {
        luaL_error(L, "Usage: Trigger(\"tutorial\")");
        return 0;
    }

    uint32_t tutorial = static_cast<uint32_t>(lua_tonumber(L, 1)) - 1;

    if (tutorial > (TUTORIAL::NUM_TUTORIALS - 1)) {
        return 0;
    }

    if (IsTutorialFlagged(tutorial)) {
        lua_pushnumber(L, 1.0);
    } else {
        lua_pushnil(L);
    }

    return 1;
}

// VERIFY: c71cc525 auto
// OFFSET: 0x00530700
static int32_t Script_CanResetTutorials(lua_State* L) {
    for (uint32_t i = CGTutorial::m_tutorialShown.m_array.m_count; i; ) {
        i--;

        if (CGTutorial::m_tutorialShown.m_array.m_data[i]) {
            lua_pushnumber(L, 1.0);
            return 1;
        }
    }

    lua_pushnil(L);
    return 1;
}

// VERIFY: 7bfe935d auto
// OFFSET: 0x00530820
static int32_t Script_ClearTutorials(lua_State* L) {
    CGTutorial::ClearTutorials();
    return 0;
}

// VERIFY: 545db5cf auto
// OFFSET: 0x00530830
static int32_t Script_ResetTutorials(lua_State* L) {
    CGTutorial::ResetTutorials();
    return 0;
}

// VERIFY: 53babe68 manual
// OFFSET: 0x005301D0
static int32_t Script_GetNextCompleatedTutorial(lua_State* L) {
    if (!lua_isnumber(L, 1)) {
        luaL_error(L, "Usage: GetNextCompleatedTutorial(\"tutorial\")");
        return 0;
    }

    int32_t tutorial = static_cast<int32_t>(lua_tonumber(L, 1));
    int32_t next = CGTutorial::GetNextCompletedTutorial(tutorial - 1);

    if (next == TUTORIAL::NUM_TUTORIALS) {
        return 0;
    }

    lua_pushnumber(L, next);
    return 1;
}

// VERIFY: 15b806a3 manual
// OFFSET: 0x00530240
static int32_t Script_GetPrevCompleatedTutorial(lua_State* L) {
    if (!lua_isnumber(L, 1)) {
        luaL_error(L, "Usage: GetPrevCompleatedTutorial(\"tutorial\")");
        return 0;
    }

    int32_t tutorial = static_cast<int32_t>(lua_tonumber(L, 1));
    int32_t prev = CGTutorial::GetPrevCompletedTutorial(tutorial - 1);

    if (!prev) {
        return 0;
    }

    lua_pushnumber(L, prev);
    return 1;
}

// STATIC: 0x00ACC868
static FrameScript_Method s_ScriptFunctions[] = {
    { "CanResetTutorials", &Script_CanResetTutorials },
    { "FlagTutorial", &Script_FlagTutorial },
    { "IsTutorialFlagged", &Script_IsTutorialFlagged },
    { "TriggerTutorial", &Script_TriggerTutorial },
    { "ClearTutorials", &Script_ClearTutorials },
    { "ResetTutorials", &Script_ResetTutorials },
    { "GetNextCompleatedTutorial", &Script_GetNextCompleatedTutorial },
    { "GetPrevCompleatedTutorial", &Script_GetPrevCompleatedTutorial },
};

// VERIFY: 901ffa76 auto
// OFFSET: 0x005302B0
void TutorialRegisterScriptFunctions() {
    for (uint32_t i = 0; i < sizeof(s_ScriptFunctions) / sizeof(s_ScriptFunctions[0]); i++) {
        FrameScript_RegisterFunction(s_ScriptFunctions[i].name, s_ScriptFunctions[i].method);
    }
}

// VERIFY: 32936793 auto
// OFFSET: 0x005302E0
void TutorialUnregisterScriptFunctions() {
    for (uint32_t i = 0; i < sizeof(s_ScriptFunctions) / sizeof(s_ScriptFunctions[0]); i++) {
        FrameScript_UnregisterFunction(s_ScriptFunctions[i].name);
    }
}
