#include "GuildRegistrar.h"
#include "Engine/Source/FrameScript/FrameScript.h"
#include "WoW/Source/Ui/GameUI.h"
#include "WoW/Source/Ui/Types.h"
#include <cstring>
#include "Engine/Source/Storm/H/storm.h"
#include "WoW/Source/Client.h"
#include "WoW/Source/Game/ValidateName.h"
#include "WoW/Source/Object/CGPetition.h"
#include "WoW/Source/Object/Player.h"
#include "WoW/Source/Object/ObjectClient/Player_C.h"
#include "WoW/Source/ObjectMgrClient/ObjectMgrClient.h"
#include <cstdint>
#include "Engine/Source/FrameScript/FrameScript_Object.h"
#include "Engine/Source/lua-5.1/src/lua.h"
#include "Engine/Source/lua-5.1/src/lauxlib.h"

// STATIC: 0x00C0E570
WOWGUID CGGuildRegistrar::m_registrar;

// STATIC: 0x00C0E558
GuildPetitionInfo CGGuildRegistrar::m_petition;

// VERIFY: 36f61f9c auto
// OFFSET: 0x00599DD0
void CGGuildRegistrar::EnterWorld() {
    CGGuildRegistrar::m_petition.m_index = 0;
    CGGuildRegistrar::m_petition.m_itemID = 0;
    CGGuildRegistrar::m_petition.m_displayID = 0;
    CGGuildRegistrar::m_petition.m_cost = 0;
    CGGuildRegistrar::m_petition.m_charterType = CGPetition::STATIC_TYPE_GUILD;
    CGGuildRegistrar::m_petition.m_requiredSignatures = 0;
}

// VERIFY: 02414e4e auto
// OFFSET: 0x00599E00
void CGGuildRegistrar::SetRegistrar(WOWGUID registrar, const GuildPetitionInfo* petition) {
    CGGameUI::SetInteractTarget(registrar);
    CGGuildRegistrar::m_petition.m_index = 0;
    CGGuildRegistrar::m_petition.m_itemID = 0;
    CGGuildRegistrar::m_petition.m_displayID = 0;
    CGGuildRegistrar::m_petition.m_cost = 0;
    CGGuildRegistrar::m_petition.m_charterType = CGPetition::STATIC_TYPE_GUILD;
    CGGuildRegistrar::m_petition.m_requiredSignatures = 0;
    CGGuildRegistrar::m_registrar = registrar;
    CGGuildRegistrar::m_petition = *petition;
    FrameScript_SignalEvent(SCRIPT_EVENT_GUILD_REGISTRAR_SHOW, nullptr);
}

// VERIFY: 6f5e7e79 auto
// OFFSET: 0x00599E90
void CGGuildRegistrar::CloseRegistrar() {
    if (!CGGuildRegistrar::m_registrar) {
        return;
    }

    CGGameUI::ClearInteractTarget(CGGuildRegistrar::m_registrar, 0);
    CGGuildRegistrar::m_registrar = WOWGUID();
    FrameScript_SignalEvent(SCRIPT_EVENT_GUILD_REGISTRAR_CLOSED, nullptr);
}

// VERIFY: 57b4dc65 auto
// OFFSET: 0x00599ED0
int32_t CGGuildRegistrar::ValidateAndReportGuildName(const char* name) {
    VALIDATE_NAME_RESULT error = ValidateGuildName(s_locale, name);

    if (!error) {
        return 1;
    }

    CGGameUI::DisplayNameError(error);
    return 0;
}

// VERIFY: e9dccf72 manual
// OFFSET: 0x0059A050
void CGGuildRegistrar::BuyGuildCharter(const char* name) {
    if (!name || !*name || !CGGuildRegistrar::m_registrar) {
        return;
    }

    CGPlayer_C* player = ClntObjMgrGetActivePlayerObj();

    if (!player) {
        return;
    }

    if (player->m_player->playerGuildid) {
        CGGameUI::DisplayError(ERR_ALREADY_IN_GUILD);
        return;
    }

    if (player->GetCoinage() < CGGuildRegistrar::m_petition.m_cost) {
        CGGameUI::DisplayError(ERR_NOT_ENOUGH_MONEY);
        return;
    }

    uint32_t buffer[sizeof(CGPetition) / sizeof(uint32_t)];
    memset(buffer, 0, sizeof(buffer));
    CGPetition* petition = reinterpret_cast<CGPetition*>(buffer);
    SStrCopy(petition->m_title, name, sizeof(petition->m_title));
    petition->m_muid = CGGuildRegistrar::m_petition.m_index;
    CGPlayer_C::BuyPetition(CGGuildRegistrar::m_registrar, petition);
}

// VERIFY: 8986a798 manual
// OFFSET: 0x00599F40
static int32_t Script_GetGuildCharterCost(lua_State* L) {
    lua_pushnumber(L, CGGuildRegistrar::m_petition.m_cost);
    return 1;
}

// VERIFY: e1253c79 auto
// OFFSET: 0x00599F00
static int32_t Script_CloseGuildRegistrar(lua_State* L) {
    if (CGGuildRegistrar::m_registrar) {
        CGGameUI::ClearInteractTarget(CGGuildRegistrar::m_registrar, 0);
        CGGuildRegistrar::m_registrar = WOWGUID();
        FrameScript_SignalEvent(SCRIPT_EVENT_GUILD_REGISTRAR_CLOSED, nullptr);
    }

    return 0;
}

// VERIFY: a9ebbc34 auto
// OFFSET: 0x0059A130
static int32_t Script_BuyGuildCharter(lua_State* L) {
    if (!lua_isstring(L, 1)) {
        luaL_error(L, "Usage: BuyGuildCharter(guildName)");
        return 0;
    }

    const char* name = lua_tolstring(L, 1, nullptr);
    VALIDATE_NAME_RESULT error = ValidateGuildName(s_locale, name);

    if (error) {
        CGGameUI::DisplayNameError(error);
        lua_pushnil(L);
    } else {
        CGGuildRegistrar::BuyGuildCharter(name);
        lua_pushnumber(L, 1.0);
    }

    return 1;
}

// VERIFY: bf6ed02f manual
// OFFSET: 0x0059A1C0
static int32_t Script_TurnInGuildCharter(lua_State* L) {
    CGPlayer_C* player = ClntObjMgrGetActivePlayerObj();

    if (player) {
        player->TurnInGuildCharter();
    }

    return 0;
}

// VERIFY: e557935d manual
// OFFSET: 0x0059A1F0
static int32_t Script_GetTabardInfo(lua_State* L) {
    CGPlayer_C* player = ClntObjMgrGetActivePlayerObj();

    if (player) {
        WOWGUID registrar = CGGuildRegistrar::m_registrar;
        player->TalkToTabardVendor(registrar);
    }

    if (CGGuildRegistrar::m_registrar) {
        CGGameUI::ClearInteractTarget(CGGuildRegistrar::m_registrar, 0);
        CGGuildRegistrar::m_registrar = WOWGUID();
        FrameScript_SignalEvent(SCRIPT_EVENT_GUILD_REGISTRAR_CLOSED, nullptr);
    }

    return 0;
}

// STATIC: 0x00ACF5FC
static FrameScript_Method s_ScriptFunctions[] = {
    { "CloseGuildRegistrar", &Script_CloseGuildRegistrar },
    { "GetGuildCharterCost", &Script_GetGuildCharterCost },
    { "BuyGuildCharter", &Script_BuyGuildCharter },
    { "TurnInGuildCharter", &Script_TurnInGuildCharter },
    { "GetTabardInfo", &Script_GetTabardInfo },
};

// VERIFY: e5b8e04b auto
// OFFSET: 0x00599F80
void GuildRegistrarRegisterScriptFunctions() {
    for (uint32_t i = 0; i < sizeof(s_ScriptFunctions) / sizeof(s_ScriptFunctions[0]); i++) {
        FrameScript_RegisterFunction(s_ScriptFunctions[i].name, s_ScriptFunctions[i].method);
    }
}

// VERIFY: ab007013 auto
// OFFSET: 0x00599FB0
void GuildRegistrarUnregisterScriptFunctions() {
    for (uint32_t i = 0; i < sizeof(s_ScriptFunctions) / sizeof(s_ScriptFunctions[0]); i++) {
        FrameScript_UnregisterFunction(s_ScriptFunctions[i].name);
    }
}
