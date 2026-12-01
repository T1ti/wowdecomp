#include "WoW/Source/ClientCommands.h"
#include <cstdint>
#include <cstdio>
#include "Engine/Source/BlizzardCore/SFile2-Core.h"
#include "Engine/Source/BlizzardCore/Source/Packages/Streaming/Streaming.h"
#include "Engine/Source/ConsoleBase/ConsoleCommand.h"
#include "Engine/Source/ConsoleBase/IConsole.h"
#include "Engine/Source/ConsoleBase/Types.h"
#include "Engine/Source/Gx/CGxDevice/CGxDevice.h"
#include "Engine/Source/Gxu/GxuLight.h"
#include "Engine/Source/lua-5.1/src/lua.h"
#include "Engine/Source/Os/Gui.h"
#include "Engine/Source/Os/OsFile.h"
#include "Engine/Source/Os/TimeManager.h"
#include "Engine/Source/Storm/H/storm.h"
#include "WoW/Common/ComponentCore/CharacterComponent.h"
#include "WoW/Source/DB/DBClient/DBClient.h"
#include "WoW/Source/Game/ValidateName.h"
#include "WoW/Source/Glue/CGlueMgr.h"
#include "WoW/Source/DebugFeatures.h"
#include "Engine/Source/Base/CDataStore.h"
#include "Engine/Source/Tempest/C3Vector.h"
#include "WoW/Source/Net/Types.h"
#include "WoW/Source/Object/Movement.h"
#include "WoW/Source/Object/ObjectClient/Player_C.h"
#include "WoW/Source/ObjectMgrClient/ObjectMgrClient.h"
#include "WoW/Source/Ui/WorldFrame.h"
#include "WoW/Source/WorldClient/World.h"
#include "WoW/Source/WowSvcs/WowSvcsClient/ClientServices.h"
#include "Engine/Source/Tempest/CMath.h"
#include "WoW/Source/Net/NetClient/NetClient.h"
#include "WoW/Source/Object/ObjectClient/DynamicObject_C.h"
#include "WoW/Source/Object/ObjectClient/GameObject_C.h"
#include "WoW/Source/Object/ObjectClient/ObjectEffect.h"
#include "WoW/Source/UIUtil/InputControl.h"
#include "WoW/Source/WorldClient/CMap.h"
#include "WoW/Source/WorldClient/MapWeather.h"
#include "WoW/Source/WowSvcs/WowSvcsClient/AccountData.h"

// VERIFY: e1f0412e auto
// OFFSET: 0x00406DA0
CDataStore& operator<<(CDataStore& msg, const C3Vector& vec) {
    msg.Put(vec.x);
    msg.Put(vec.y);
    msg.Put(vec.z);
    return msg;
}

// VERIFY: 866f4a05 auto
// OFFSET: 0x00406EC0
int32_t CCommand_TogglePlayer(const char* command, const char* arguments) {
    if (CGWorldFrame::GetActive()) {
        ConsoleWrite(Player_C_TogglePlayerRender() ? "player visible" : "player hidden", DEFAULT_COLOR);
    }

    return 1;
}

// VERIFY: df6c53d5 auto
// OFFSET: 0x00406EF0
void GameClientCommands::Uninstall() {
    ConsoleCommandUnregister("port");
    ConsoleCommandUnregister("charmport");
    ConsoleCommandUnregister("worldport");
    ConsoleCommandUnregister("setrawpos");
    ConsoleCommandUnregister("showplayer");
    ConsoleCommandUnregister("togglehelm");
    ConsoleCommandUnregister("togglecloak");
#ifdef WOWDECOMP_DEBUG_FEATURES
    GameClientCommandsDebugUninstall();
#endif
}

// VERIFY: e47dc9f1 manual
// OFFSET: 0x00406F90
static int32_t TeleportCheat(const char* arguments, int32_t charm) {
    C3Vector position;
    const char whitespace[] = "\t\r\n\" ,";
    CGPlayer_C* player = ClntObjMgrGetActivePlayerObj();

    if (!player) {
        return 1;
    }

    if (*arguments && !IsNumeric(*arguments) && *arguments != '-') {
        CDataStore msg;
        msg.Put(static_cast<uint32_t>(CMSG_TELEPORT_TO_UNIT));
        msg.PutString(arguments);
        msg.Finalize();
        ClientServices::SendPacket(&msg);
        return 1;
    }

    char token[64];
    SStrTokenize(&arguments, token, sizeof(token), whitespace, nullptr);

    if (!token[0]) {
        ConsoleWrite("Usage: port [x y z] [facing]", WARNING_COLOR);
        return 0;
    }

    position.x = SStrToFloat(token);
    SStrTokenize(&arguments, token, sizeof(token), whitespace, nullptr);

    if (!token[0]) {
        return 0;
    }

    position.y = SStrToFloat(token);
    SStrTokenize(&arguments, token, sizeof(token), whitespace, nullptr);
    position.z = token[0] ? SStrToFloat(token) : 0.0f;

    if (!World::IsValidPosition(position.x, position.y, position.z, 0.0f)) {
        ConsoleWrite("Coordinates out of range\n", DEFAULT_COLOR);
        return 1;
    }

    SStrTokenize(&arguments, token, sizeof(token), whitespace, nullptr);
    float facing = token[0] ? SStrToFloat(token) * DEG_TO_RAD : player->GetFacing();

    CDataStore msg;
    msg.Put(static_cast<uint32_t>(charm ? CMSG_MOVE_CHARM_PORT_CHEAT : MSG_MOVE_TELEPORT_CHEAT));
    msg << position;
    msg.Put(facing);
    msg.Finalize();
    ClientServices::SendPacket(&msg);
    return 1;
}

// VERIFY: 1fc36390 auto
// OFFSET: 0x004071D0
int32_t CCommand_Teleport(const char* command, const char* arguments) {
    return TeleportCheat(arguments, 0);
}

// VERIFY: 09e45a63 auto
// OFFSET: 0x004071F0
int32_t CCommand_CharmTeleport(const char* command, const char* arguments) {
    return TeleportCheat(arguments, 1);
}

// VERIFY: 009c53fd manual
// OFFSET: 0x00407210
int32_t CCommand_WorldTeleport(const char* command, const char* arguments) {
    const char whitespace[] = "\t\r\n\" ";
    CGPlayer_C* player = ClntObjMgrGetActivePlayerObj();

    if (!player) {
        return 1;
    }

    uint32_t continent;
    C3Vector position;
    float facing;

    if (IsNumeric(*arguments)) {
        char token[64];
        SStrTokenize(&arguments, token, sizeof(token), whitespace, nullptr);

        if (!token[0]) {
            ConsoleWrite("Usage: worldport <continentID> [x y z] [facing]", WARNING_COLOR);
            return 0;
        }

        continent = SStrToUnsigned(token);
        position = player->GetPosition();

        SStrTokenize(&arguments, token, sizeof(token), whitespace, nullptr);

        if (token[0]) {
            position.x = SStrToFloat(token);
        }

        SStrTokenize(&arguments, token, sizeof(token), whitespace, nullptr);

        if (token[0]) {
            position.y = SStrToFloat(token);
        }

        SStrTokenize(&arguments, token, sizeof(token), whitespace, nullptr);

        if (token[0]) {
            position.z = SStrToFloat(token);
        }

        SStrTokenize(&arguments, token, sizeof(token), whitespace, nullptr);
        facing = token[0] ? SStrToFloat(token) * DEG_TO_RAD : player->GetFacing();
    } else {
        WorldSafeLocsRec* loc = nullptr;
        int32_t i;

        for (i = 0; i < g_worldSafeLocsDB.GetNumRecords(); i++) {
            loc = g_worldSafeLocsDB.GetRecordByIndex(i);

            if (SStrStrI(loc->m_AreaName_lang, arguments)) {
                break;
            }
        }

        if (i >= g_worldSafeLocsDB.GetNumRecords()) {
            ConsolePrintf("Could not find location: %s", arguments);
            return 1;
        }

        continent = loc->m_continent;
        position.x = loc->m_loc[0];
        position.y = loc->m_loc[1];
        position.z = loc->m_loc[2];
        ConsolePrintf("Porting to %s", loc->m_AreaName_lang);
        facing = player->GetFacing();
    }

    if (!g_mapDB.GetRecord(continent)) {
        ConsoleWriteA("Bad world number: %i\n", ERROR_COLOR, continent);
        return 0;
    }

    uint32_t time = OsGetAsyncTimeMs();

    CDataStore msg;
    msg.Put(static_cast<uint32_t>(CMSG_WORLD_TELEPORT));
    msg.Put(time);
    msg.Put(continent);
    msg.Put(static_cast<uint64_t>(0));
    msg.Put(position.x);
    msg.Put(position.y);
    msg.Put(position.z);
    msg.Put(facing);
    msg.Finalize();
    ClientServices::SendPacket(&msg);
    return 1;
}

// VERIFY: 17decfe3 auto
// OFFSET: 0x00407520
int32_t CCommand_SetRawPos(const char* command, const char* arguments) {
    C3Vector rawPosition;
    const char whitespace[] = "\t\r\n\" ,";
    CGPlayer_C* player = ClntObjMgrGetActivePlayerObj();

    if (!player) {
        return 1;
    }

    if (!*arguments || (!IsNumeric(*arguments) && *arguments != '-')) {
        ConsoleWrite("Usage: setrawpos [x y z] [facing]", WARNING_COLOR);
        return 0;
    }

    char token[64];
    SStrTokenize(&arguments, token, sizeof(token), whitespace, nullptr);

    if (!token[0]) {
        return 0;
    }

    rawPosition.x = SStrToFloat(token);
    SStrTokenize(&arguments, token, sizeof(token), whitespace, nullptr);

    if (!token[0]) {
        return 0;
    }

    rawPosition.y = SStrToFloat(token);
    SStrTokenize(&arguments, token, sizeof(token), whitespace, nullptr);
    rawPosition.z = token[0] ? SStrToFloat(token) : 0.0f;

    C3Vector position = player->m_movement->GetPosition(rawPosition);

    if (!World::IsValidPosition(position, 0.0f)) {
        ConsoleWrite("Coordinates out of range\n", DEFAULT_COLOR);
        return 1;
    }

    SStrTokenize(&arguments, token, sizeof(token), whitespace, nullptr);
    float facing = token[0] ? SStrToFloat(token) * DEG_TO_RAD : player->GetRawFacing();

    CDataStore msg;
    msg.Put(static_cast<uint32_t>(CMSG_MOVE_SET_RAW_POSITION));
    msg << rawPosition;
    msg.Put(facing);
    msg.Finalize();
    ClientServices::SendPacket(&msg);
    return 1;
}

// VERIFY: b76464cf manual
// OFFSET: 0x00407710
int32_t CCommand_ToggleHelm(const char* command, const char* arguments) {
    CGPlayer_C* player = ClntObjMgrGetActivePlayerObj();

    if (player) {
        CDataStore msg;
        msg.Put(static_cast<uint32_t>(CMSG_SHOWING_HELM));
        msg.Put(static_cast<uint8_t>((player->m_player->playerFlags & PLAYER_FLAGS::PLAYER_FLAG_HIDE_HELM) != 0));
        msg.Finalize();
        ClientServices::SendPacket(&msg);
    }

    return 1;
}

// VERIFY: 0523806a manual
// OFFSET: 0x004077C0
int32_t CCommand_ToggleCloak(const char* command, const char* arguments) {
    CGPlayer_C* player = ClntObjMgrGetActivePlayerObj();

    if (player) {
        CDataStore msg;
        msg.Put(static_cast<uint32_t>(CMSG_SHOWING_CLOAK));
        msg.Put(static_cast<uint8_t>((player->m_player->playerFlags & PLAYER_FLAGS::PLAYER_FLAG_HIDE_CLOAK) != 0));
        msg.Finalize();
        ClientServices::SendPacket(&msg);
    }

    return 1;
}

// VERIFY: 0fe7767a auto
// OFFSET: 0x00407870
void GameClientCommands::Install() {
    ConsoleCommandRegister("port", CCommand_Teleport, CATEGORY_DEBUG, nullptr);
    ConsoleCommandRegister("charmport", CCommand_CharmTeleport, CATEGORY_DEBUG, nullptr);
    ConsoleCommandRegister("worldport", CCommand_WorldTeleport, CATEGORY_DEBUG, nullptr);
    ConsoleCommandRegister("setrawpos", CCommand_SetRawPos, CATEGORY_DEBUG, nullptr);
    ConsoleCommandRegister("showplayer", CCommand_TogglePlayer, CATEGORY_GRAPHICS, nullptr);
    ConsoleCommandRegister("togglehelm", CCommand_ToggleHelm, CATEGORY_GAME, nullptr);
    ConsoleCommandRegister("togglecloak", CCommand_ToggleCloak, CATEGORY_GAME, nullptr);
#ifdef WOWDECOMP_DEBUG_FEATURES
    GameClientCommandsDebugInstall();
#endif
}
