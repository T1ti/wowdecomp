#include "WoW/Source/ClientCommands_Debug.h"
#include "WoW/Source/DebugFeatures.h"

#ifdef WOWDECOMP_DEBUG_FEATURES

#include <cstdint>
#include <cstdio>
#include "Engine/Source/Base/CDataStore.h"
#include "Engine/Source/Frame/CSimpleFrame.h"
#include "Engine/Source/Os/TimeManager.h"
#include "Engine/Source/Storm/H/storm.h"
#include "WoW/Source/Console/ConsoleCommand.h"
#include "WoW/Source/Console/IConsole.h"
#include "WoW/Source/DB/DBClient/DBClient.h"
#include "WoW/Source/Game/GameTime.h"
#include "WoW/Source/Net/Types.h"
#include "WoW/Source/Object/MovementShared.h"
#include "WoW/Source/Object/ObjectClient/Player_C.h"
#include "WoW/Source/Object/ObjectClient/Unit_C.h"
#include "WoW/Source/ObjectMgrClient/ObjectMgrClient.h"
#include "WoW/Source/SoundInterface/SoundInterface2.h"
#include "WoW/Source/Ui/GameUI.h"
#include "WoW/Source/Ui/PetInfo.h"
#include "WoW/Source/Ui/WorldFrame.h"
#include "WoW/Source/WowSvcs/WowSvcsClient/ClientServices.h"
#include "WoW/Source/WowSvcs/WowSvcsClient/FriendList.h"

// Opcodes are taken by name from the 3.3.5 NETMESSAGE enum. Unless a command says otherwise its payload is the
// 0.5.3 client's: no sender survives in 3.3.5, so the layout the 3.3.5 server expects is unverified.

static void SendOpcode(NETMESSAGE opcode) {
    CDataStore msg;
    msg.Put(static_cast<uint32_t>(opcode));
    msg.Finalize();
    ClientServices::SendPacket(&msg);
}

template <class T>
static void SendValue(NETMESSAGE opcode, T value) {
    CDataStore msg;
    msg.Put(static_cast<uint32_t>(opcode));
    msg.Put(value);
    msg.Finalize();
    ClientServices::SendPacket(&msg);
}

static void SendString(NETMESSAGE opcode, const char* string) {
    CDataStore msg;
    msg.Put(static_cast<uint32_t>(opcode));
    msg.PutString(string);
    msg.Finalize();
    ClientServices::SendPacket(&msg);
}

static CGUnit_C* GetActivePlayerTarget(CGPlayer_C* player) {
    return static_cast<CGUnit_C*>(ClntObjMgrObjectPtr(player->m_unit->unitFieldTarget, TYPE_UNIT, __FILE__, __LINE__));
}

// Splits "<level> <name>", the syntax of setfaction and setskill.
static const char* ParseLevelAndName(const char* arguments, bool allowNegative, int32_t& level) {
    level = SStrToInt(arguments);

    while (*arguments && ((*arguments >= '0' && *arguments <= '9') || *arguments == ' ' || *arguments == '\t' || (allowNegative && *arguments == '-'))) {
        arguments++;
    }

    return arguments;
}

// Debug feature: console command "ci".
// 0.5.3 reference: CCommand_CreateItem (0x00404F20).
static int32_t CCommand_CreateItem(const char* command, const char* arguments) {
    SendValue(CMSG_CREATEITEM, static_cast<uint32_t>(SStrToInt(arguments)));
    return 1;
}

// Debug feature: console command "cm".
// 0.5.3 reference: CCommand_CreateMonster (0x00405060).
static int32_t CCommand_CreateMonster(const char* command, const char* arguments) {
    SendValue(CMSG_CREATEMONSTER, static_cast<uint32_t>(SStrToInt(arguments)));
    return 1;
}

// Debug feature: console command "pet". A pet is a monster with the negated entry.
// 0.5.3 reference: CCommand_CreatePet (0x00405120).
static int32_t CCommand_CreatePet(const char* command, const char* arguments) {
    SendValue(CMSG_CREATEMONSTER, static_cast<uint32_t>(-SStrToInt(arguments)));
    return 1;
}

// Debug feature: console command "cgo".
// 0.5.3 reference: CCommand_CreateGameObject (0x00404FC0).
static int32_t CCommand_CreateGameObject(const char* command, const char* arguments) {
    SendValue(CMSG_CREATEGAMEOBJECT, static_cast<uint32_t>(SStrToInt(arguments)));
    return 1;
}

// Debug feature: console command "dm".
// 0.5.3 reference: CCommand_DestroyMonster (0x004051E0).
static int32_t CCommand_DestroyMonster(const char* command, const char* arguments) {
    CGPlayer_C* player = ClntObjMgrGetActivePlayerObj();

    if (!player) {
        return 1;
    }

    CGUnit_C* target = GetActivePlayerTarget(player);

    if (!target) {
        ConsoleWrite("Error, no unit targeted!", DEFAULT_COLOR);
        return 1;
    }

    SendValue(CMSG_DESTROYMONSTER, static_cast<uint64_t>(target->m_obj->m_guid.m_guid));
    return 1;
}

// Debug feature: console command "targetattack": makes the targeted unit attack the given GUID (decimal).
// 0.5.3 reference: CCommand_TargetAttack (0x004053C0).
static int32_t CCommand_TargetAttack(const char* command, const char* arguments) {
    long long victim = 0;

    if (sscanf(arguments, "%lld", &victim) != 1) {
        ConsoleWrite("GUID needed!", DEFAULT_COLOR);
        return 1;
    }

    CGPlayer_C* player = ClntObjMgrGetActivePlayerObj();

    if (!player) {
        ConsoleWrite("No active player!", DEFAULT_COLOR);
        return 1;
    }

    CGUnit_C* target = GetActivePlayerTarget(player);

    if (!target) {
        ConsoleWrite("Player has no target!", DEFAULT_COLOR);
        return 1;
    }

    CDataStore msg;
    msg.Put(static_cast<uint32_t>(CMSG_MAKEMONSTERATTACKGUID));
    msg.Put(static_cast<uint64_t>(target->m_obj->m_guid.m_guid));
    msg.Put(static_cast<uint64_t>(victim));
    msg.Finalize();
    ClientServices::SendPacket(&msg);
    return 1;
}

// The speed commands change the active mover locally and then report it, as 0.5.3 did. 3.3.5 queues the change
// on CMovement_C without an acknowledgement; the packet is a movement update followed by the value.
static int32_t SetSpeedCheat(const char* arguments, NETMESSAGE opcode, void (CMovement_C::*change)(uint32_t, float)) {
    float value = SStrToFloat(arguments);

    if (!(value > 0.0f)) {
        return 1;
    }

    uint32_t time = OsGetAsyncTimeMs();
    CGUnit_C* mover = static_cast<CGUnit_C*>(ClntObjMgrObjectPtr(CGUnit_C::s_activeMover, TYPE_UNIT, __FILE__, __LINE__));

    if (!mover) {
        return 1;
    }

    (mover->m_movementData.*change)(time, value);

    CDataStore msg;

    if (mover->BuildMovementUpdate(time, opcode, &msg, 0.0f, 0)) {
        msg.Put(value);
        msg.Finalize();
        ClientServices::SendPacket(&msg);
    }

    return 1;
}

// Debug feature: console command "speed".
// 0.5.3 reference: CCommand_Speed (0x00404780).
static int32_t CCommand_Speed(const char* command, const char* arguments) {
    return SetSpeedCheat(arguments, MSG_MOVE_SET_RUN_SPEED_CHEAT, &CMovement_C::OnRunSpeedChange);
}

// Debug feature: console command "walkspeed".
// 0.5.3 reference: CCommand_WalkSpeed (0x004047E0).
static int32_t CCommand_WalkSpeed(const char* command, const char* arguments) {
    return SetSpeedCheat(arguments, MSG_MOVE_SET_WALK_SPEED_CHEAT, &CMovement_C::OnWalkSpeedChange);
}

// Debug feature: console command "swimspeed".
// 0.5.3 reference: CCommand_SwimSpeed (0x00404840).
static int32_t CCommand_SwimSpeed(const char* command, const char* arguments) {
    return SetSpeedCheat(arguments, MSG_MOVE_SET_SWIM_SPEED_CHEAT, &CMovement_C::OnSwimSpeedChange);
}

// Debug feature: console command "turnspeed".
// 0.5.3 reference: CCommand_TurnSpeed (0x004048A0).
static int32_t CCommand_TurnSpeed(const char* command, const char* arguments) {
    return SetSpeedCheat(arguments, MSG_MOVE_SET_TURN_RATE_CHEAT, &CMovement_C::OnTurnRateChange);
}

// Debug feature: console command "TerminalVelocity", in metres per second. Client side only.
// 0.5.3 reference: CCommand_TerminalVelocity (0x004042A0), MovementSetTerminalVelocity.
static int32_t CCommand_TerminalVelocity(const char* command, const char* arguments) {
    const double yardsPerMeter = 1.0936;
    const float metersPerYard = 0.9144f;
    float metersPerSecond;

    if (*arguments) {
        metersPerSecond = SStrToFloat(arguments);

        if (!(metersPerSecond >= 1.0f)) {
            metersPerSecond = 1.0f;
        } else if (metersPerSecond > 60.0f) {
            metersPerSecond = 60.0f;
        }

        CMovementShared::s_terminalVelocity = static_cast<float>(metersPerSecond * yardsPerMeter);
    } else {
        metersPerSecond = CMovementShared::s_terminalVelocity * metersPerYard;
    }

    ConsoleWriteA("Terminal velocity: %g m/s", DEFAULT_COLOR, metersPerSecond);
    return 1;
}

// Debug feature: console command "money".
// 0.5.3 reference: CCommand_Money (0x00404900).
static int32_t CCommand_Money(const char* command, const char* arguments) {
    char token[64];
    SStrTokenize(&arguments, token, sizeof(token), "\t\r\n\" ", nullptr);

    if (!token[0]) {
        ConsoleWrite("Usage: money [copper]", WARNING_COLOR);
        return 0;
    }

    SendValue(CMSG_CHEAT_SETMONEY, static_cast<uint32_t>(SStrToUnsigned(token)));
    return 1;
}

// Debug feature: console command "save".
// 0.5.3 reference: CCommand_Save (0x00405530).
static int32_t CCommand_Save(const char* command, const char* arguments) {
    SendOpcode(CMSG_SAVE_PLAYER);
    return 1;
}

// Debug feature: console command "deathbind".
// 0.5.3 reference: CCommand_BindPoint (0x004055C0).
static int32_t CCommand_BindPoint(const char* command, const char* arguments) {
    if (ClntObjMgrGetActivePlayerObj()) {
        SendOpcode(CMSG_SETDEATHBINDPOINT);
    }

    return 1;
}

// Debug feature: console command "db".
// 0.5.3 reference: CCommand_DBLookup (0x00403FD0).
static int32_t CCommand_DBLookup(const char* command, const char* arguments) {
    SendString(CMSG_DBLOOKUP, arguments);
    return 1;
}

// Debug feature: console command "beastmaster": on unless the argument is "off".
// 0.5.3 reference: CCommand_Beastmaster (0x00405680).
static int32_t CCommand_Beastmaster(const char* command, const char* arguments) {
    SendValue(CMSG_BEASTMASTER, static_cast<uint8_t>(SStrCmpI(arguments, "off", STORM_MAX_STR) != 0));
    return 1;
}

// Debug feature: console command "sendevent".
// 0.5.3 reference: CCommand_SendEvent (0x00405730).
static int32_t CCommand_SendEvent(const char* command, const char* arguments) {
    SendValue(CMSG_SEND_EVENT, static_cast<uint32_t>(SStrToInt(arguments)));
    return 1;
}

// Debug feature: console command "recharge".
// 0.5.3 reference: CCommand_Recharge (0x004057D0).
static int32_t CCommand_Recharge(const char* command, const char* arguments) {
    SendOpcode(CMSG_RECHARGE);
    return 1;
}

static int32_t SetLevelCheat(const char* arguments, NETMESSAGE opcode) {
    int32_t level = SStrToInt(arguments);

    // The 0.5.3 range; 3.3.5 levels end below it, and the server has the last word.
    if (level <= 0 || level > 100) {
        ConsoleWrite("Invalid level specified\n", DEFAULT_COLOR);
    } else {
        SendValue(opcode, static_cast<uint32_t>(level));
    }

    return 1;
}

// Debug feature: console command "level".
// 0.5.3 reference: CCommand_Level (0x00405860).
static int32_t CCommand_Level(const char* command, const char* arguments) {
    return SetLevelCheat(arguments, CMSG_LEVEL_CHEAT);
}

// Debug feature: console command "petlevel".
// 0.5.3 reference: CCommand_PetLevel (0x00405930).
static int32_t CCommand_PetLevel(const char* command, const char* arguments) {
    return SetLevelCheat(arguments, CMSG_PET_LEVEL_CHEAT);
}

static int32_t SendQuestCheat(const char* arguments, NETMESSAGE opcode, int32_t firstQuest) {
    int32_t questId = SStrToInt(arguments);

    if (questId >= firstQuest) {
        SendValue(opcode, static_cast<uint32_t>(questId));
    } else {
        ConsoleWrite("Invalid quest specified\n", DEFAULT_COLOR);
    }

    return 1;
}

// Debug feature: console command "clearquest".
// 0.5.3 reference: CCommand_ClearQuest (0x00405A00).
static int32_t CCommand_ClearQuest(const char* command, const char* arguments) {
    return SendQuestCheat(arguments, CMSG_CLEAR_QUEST, 0);
}

// Debug feature: console command "flagquest".
// 0.5.3 reference: CCommand_FlagQuest (0x00405AC0).
static int32_t CCommand_FlagQuest(const char* command, const char* arguments) {
    return SendQuestCheat(arguments, CMSG_FLAG_QUEST, 1);
}

// Debug feature: console command "finishquest".
// 0.5.3 reference: CCommand_FlagQuestFinish (0x00405B80).
static int32_t CCommand_FlagQuestFinish(const char* command, const char* arguments) {
    return SendQuestCheat(arguments, CMSG_FLAG_QUEST_FINISH, 1);
}

// Debug feature: console command "TaxiClearAllNodes".
// 0.5.3 reference: CCommand_TaxiClearAllNodes (0x00406020).
static int32_t CCommand_TaxiClearAllNodes(const char* command, const char* arguments) {
    SendOpcode(CMSG_TAXICLEARALLNODES);
    return 1;
}

// Debug feature: console command "TaxiEnableAllNodes".
// 0.5.3 reference: CCommand_TaxiEnableAllNodes (0x004060B0).
static int32_t CCommand_TaxiEnableAllNodes(const char* command, const char* arguments) {
    SendOpcode(CMSG_TAXIENABLEALLNODES);
    return 1;
}

// Debug feature: console command "TaxiShowNodes".
// 0.5.3 reference: CCommand_TaxiShowNodes (0x005E1670).
static int32_t CCommand_TaxiShowNodes(const char* command, const char* arguments) {
    SendOpcode(CMSG_TAXISHOWNODES);
    return 1;
}

// Debug feature: console command "ChangeCellZone".
// 0.5.3 reference: CCommand_ChangeCellZone (0x00406140).
static int32_t CCommand_ChangeCellZone(const char* command, const char* arguments) {
    SendValue(CMSG_DEBUG_CHANGECELLZONE, static_cast<uint32_t>(SStrToInt(arguments)));
    return 1;
}

// Debug feature: console command "cameratarget": the camera follows the target. Client side only.
// 0.5.3 reference: CCommand_CameraTarget (0x004063A0).
static int32_t CCommand_CameraTarget(const char* command, const char* arguments) {
    CGWorldFrame* worldFrame = CGWorldFrame::GetActive();
    CGObject_C* target = ClntObjMgrObjectPtr(CGGameUI::m_lockedTarget, TYPE_OBJECT, __FILE__, __LINE__);

    if (worldFrame && target) {
        worldFrame->SetCameraTarget(target, 0);
    }

    return 1;
}

// Debug feature: console command "bootme".
// 0.5.3 reference: BootMeHandler (0x005DF5B0).
static int32_t BootMeHandler(const char* command, const char* arguments) {
    SendOpcode(CMSG_BOOTME);
    return 1;
}

// Debug feature: console command "godmode". 3.3.5 prints the server's SMSG_GOD_MODE answer.
// 0.5.3 reference: GodmodeHandler (0x005E0CC0).
static int32_t GodmodeHandler(const char* command, const char* arguments) {
    SendValue(CMSG_GODMODE, static_cast<uint8_t>(SStrToInt(arguments) != 0));
    return 1;
}

// Debug feature: console command "undressme".
// 0.5.3 reference: UndressMeHandler (0x005E0C90), CGPlayer_C::DeleteWornItems.
static int32_t UndressMeHandler(const char* command, const char* arguments) {
    if (ClntObjMgrGetActivePlayerObj()) {
        SendOpcode(CMSG_UNDRESSPLAYER);
    }

    return 1;
}

// Debug feature: console command "setfaction <level> <faction name>". The name may be shortened.
// 0.5.3 reference: CCommand_SetFaction (0x005E0E00). Without a name 0.5.3 took the first faction.
static int32_t CCommand_SetFaction(const char* command, const char* arguments) {
    int32_t level = 0;
    const char* name = "";

    if ((*arguments >= '0' && *arguments <= '9') || *arguments == '-') {
        name = ParseLevelAndName(arguments, true, level);
    }

    if (*name) {
        for (int32_t i = 0; i < g_factionDB.GetNumRecords(); i++) {
            FactionRec* faction = g_factionDB.GetRecordByIndex(i);

            if (faction->m_reputationIndex >= 0 && !SStrCmpI(faction->m_name_lang, name, SStrLen(name))) {
                CDataStore msg;
                msg.Put(static_cast<uint32_t>(CMSG_SET_FACTION_CHEAT));
                msg.Put(static_cast<uint32_t>(faction->m_ID));
                msg.Put(static_cast<uint32_t>(level));
                msg.Finalize();
                ClientServices::SendPacket(&msg);
                return 1;
            }
        }
    }

    ConsolePrintf("Unknown faction (usage: setfaction <level> <faction name>)");
    return 1;
}

// Debug feature: console command "cinematic".
// 0.5.3 reference: CCommand_Cinematic (0x005E1B70).
static int32_t CCommand_Cinematic(const char* command, const char* arguments) {
    SendValue(CMSG_TRIGGER_CINEMATIC_CHEAT, static_cast<uint32_t>(SStrToInt(arguments)));
    return 1;
}

// 0.5.3 reference: Spell_C_GetSpellByName.
static int32_t FindSpellIdByName(const char* name) {
    SpellRec spell;

    for (int32_t id = 1; id <= g_spellDB.GetMaxID(); id++) {
        if (g_spellDB.GetRecord(id, &spell) && !SStrCmpI(spell.m_name_lang, name, STORM_MAX_STR)) {
            return id;
        }
    }

    ConsoleWriteA("Unknown Spell '%s'", DEFAULT_COLOR, name);
    return -1;
}

// Debug feature: console command "learn <spell id or name>".
// 0.5.3 reference: CCommand_Learn (0x006D2210). Its help offers -1 for all spells, but like 0.5.3 only a
// number starting with a digit is read as an id.
static int32_t CCommand_Learn(const char* command, const char* arguments) {
    int32_t spellId;

    if (*arguments >= '0' && *arguments <= '9') {
        spellId = SStrToInt(arguments);
    } else if (!SStrCmpI(arguments, "all", STORM_MAX_STR)) {
        ConsolePrintf("meh.");
        return 1;
    } else {
        spellId = FindSpellIdByName(arguments);
    }

    if (spellId > 0) {
        SendValue(CMSG_LEARN_SPELL, static_cast<uint32_t>(spellId));
    }

    return 1;
}

// Debug feature: console command "cooldown". 3.3.5 clears the cooldowns on SMSG_COOLDOWN_CHEAT.
// 0.5.3 reference: CCommand_Cooldown (0x006D2310).
static int32_t CCommand_Cooldown(const char* command, const char* arguments) {
    SendValue(CMSG_COOLDOWN_CHEAT, static_cast<uint64_t>(ClntObjMgrGetActivePlayer().m_guid));
    return 1;
}

// Debug feature: console command "cooldownPet".
// 0.5.3 reference: CCommand_CooldownPet (0x006D23B0).
static int32_t CCommand_CooldownPet(const char* command, const char* arguments) {
    SendValue(CMSG_COOLDOWN_CHEAT, static_cast<uint64_t>(CGPetInfo::GetPet(0).m_guid));
    return 1;
}

// Debug feature: console command "useskill <spell id or name> <count>".
// 0.5.3 reference: CCommand_UseSkill (0x006D2450).
static int32_t CCommand_UseSkill(const char* command, const char* arguments) {
    const char* cursor = arguments;
    int32_t spellId = -1;

    if (*cursor >= '0' && *cursor <= '9') {
        spellId = SStrToInt(cursor);

        while (*cursor >= '0' && *cursor <= '9') {
            cursor++;
        }

        while (*cursor == ' ' || *cursor == '\t') {
            cursor++;
        }
    } else {
        while (*cursor && !(*cursor >= '0' && *cursor <= '9')) {
            cursor++;
        }

        size_t length = cursor - arguments;

        while (length && (arguments[length - 1] == ' ' || arguments[length - 1] == '\t')) {
            length--;
        }

        char name[1024];

        if (length >= sizeof(name)) {
            length = sizeof(name) - 1;
        }

        SStrCopy(name, arguments, length + 1);

        if (name[0]) {
            spellId = FindSpellIdByName(name);
        }
    }

    if (spellId >= 0) {
        CDataStore msg;
        msg.Put(static_cast<uint32_t>(CMSG_USE_SKILL_CHEAT));
        msg.Put(static_cast<uint32_t>(spellId));
        msg.Put(static_cast<uint32_t>(SStrToInt(cursor)));
        msg.Finalize();
        ClientServices::SendPacket(&msg);
    } else {
        ConsolePrintf("Unknown spell %s", arguments);
    }

    return 1;
}

// Debug feature: console command "setskill <level> <skill line name>". The name may be shortened.
// 0.5.3 reference: CCommand_SetSkill (0x006D25E0). Without a name 0.5.3 took the first skill line.
static int32_t CCommand_SetSkill(const char* command, const char* arguments) {
    int32_t level = 0;
    const char* name = "";

    if (*arguments >= '0' && *arguments <= '9') {
        name = ParseLevelAndName(arguments, false, level);
    }

    if (*name) {
        for (int32_t i = 0; i < g_skillLineDB.GetNumRecords(); i++) {
            SkillLineRec* skillLine = g_skillLineDB.GetRecordByIndex(i);

            if (!SStrCmpI(skillLine->m_displayName_lang, name, SStrLen(name))) {
                CDataStore msg;
                msg.Put(static_cast<uint32_t>(CMSG_SET_SKILL_CHEAT));
                msg.Put(static_cast<uint32_t>(skillLine->m_ID));
                msg.Put(static_cast<uint32_t>(level));
                msg.Finalize();
                ClientServices::SendPacket(&msg);
                return 1;
            }
        }
    }

    ConsolePrintf("Unknown skill line (usage: setskill <level> <skill line name>)");
    return 1;
}

// Debug feature: console command "dtime": the client's game time.
// 0.5.3 reference: CCommand_ShowLocalGameTime (0x006B0C20).
static int32_t CCommand_ShowLocalGameTime(const char* command, const char* arguments) {
    ConsoleWriteA("Current game time is %02d:%02d", DEFAULT_COLOR, g_clientGameTime.m_hour, g_clientGameTime.m_minute);
    return 1;
}

// Debug feature: console command "time": asks the server's; 3.3.5 prints the SMSG_SERVERTIME answer.
// 0.5.3 reference: CCommand_ShowServerGameTime (0x006B0C60).
static int32_t CCommand_ShowServerGameTime(const char* command, const char* arguments) {
    SendOpcode(CMSG_SERVERTIME);
    return 1;
}

// "hh", "hh mm" or "hh:mm", limited to a time of day.
static void ParseTimeOfDay(const char* arguments, uint32_t& hour, uint32_t& minute) {
    hour = SStrToInt(arguments);
    const char* separator = SStrChr(arguments, ' ');

    if (!separator) {
        separator = SStrChr(arguments, ':');
    }

    minute = separator ? SStrToInt(separator + 1) : 0;

    if (hour >= 24) {
        hour = 23;
    }

    if (minute >= 60) {
        minute = 59;
    }
}

// Debug feature: console command "gametime <hh:mm>": sets the server's time of day.
// 0.5.3 reference: CCommand_GameTime (0x006B0CF0).
static int32_t CCommand_GameTime(const char* command, const char* arguments) {
    uint32_t hour;
    uint32_t minute;
    ParseTimeOfDay(arguments, hour, minute);

    WowTime time = g_clientGameTime;
    time.m_hour = hour;
    time.m_minute = minute;

    uint32_t encodedTime;
    WowTime::WowEncodeTime(encodedTime, &time);
    SendValue(CMSG_GAMETIME_SET, encodedTime);
    return 1;
}

// Debug feature: console command "localtime <hh:mm>": shifts the client's time of day. Client side only.
// 0.5.3 reference: CCommand_LocalTime (0x006B0DF0).
static int32_t CCommand_LocalTime(const char* command, const char* arguments) {
    uint32_t hour;
    uint32_t minute;
    ParseTimeOfDay(arguments, hour, minute);
    ClientGameTimeSetLocalTime(hour, minute);
    return 1;
}

// Debug feature: console command "gamespeed", in game minutes per second.
// 0.5.3 reference: CCommand_GameSpeed (0x006B1030).
static int32_t CCommand_GameSpeed(const char* command, const char* arguments) {
    SendValue(CMSG_GAMESPEED_SET, static_cast<float>(SStrToFloat(arguments)));
    return 1;
}

// Debug feature: console command "spawntime <hh:mm>": advances the server's spawn timers.
// 0.5.3 reference: CCommand_SpawnTime (0x006B0F60).
static int32_t CCommand_SpawnTime(const char* command, const char* arguments) {
    uint32_t hour = SStrToInt(arguments);
    const char* separator = SStrChr(arguments, ' ');

    if (!separator) {
        separator = SStrChr(arguments, ':');
    }

    uint32_t minute = separator ? SStrToInt(separator + 1) : 0;
    SendValue(CMSG_ADVANCE_SPAWN_TIME, static_cast<uint32_t>(minute + 60 * hour));
    return 1;
}

// Debug feature: console command "scaleui". Client side only; the uiScale CVar overrides it when next applied.
// 0.5.3 reference: CCommand_ScaleUI (0x004E61B0), CGGameUI::ScaleUI.
static int32_t CCommand_ScaleUI(const char* command, const char* arguments) {
    float scale = SStrToFloat(arguments);

    if (scale > 0.0f && CGGameUI::m_UISimpleParent) {
        CGGameUI::m_UISimpleParent->SetLayoutScale(scale, false);
    }

    return 1;
}

// Debug feature: console command "friends": asks for the friend list, as ShowFriends() does (3.3.5 payload).
// 0.5.3 reference: CCommand_Friends (0x005B1400).
static int32_t CCommand_Friends(const char* command, const char* arguments) {
    SendValue(CMSG_CONTACT_LIST, static_cast<uint32_t>(CONTACT_LIST_FRIEND));
    return 1;
}

// Debug feature: console command "zoneintroreset": lets the zone intro music play again. Client side only.
// 0.5.3 reference: CCommand_ZoneIntroReset (0x004A5BA0); 3.3.5 keeps one next-play time for each sound kit.
static int32_t CCommand_ZoneIntroReset(const char* command, const char* arguments) {
    SI2::InitZoneIntros();
    return 1;
}

// Debug feature: console command "invis": on unless the argument is "off".
// 0.5.3 reference: CCommand_Invis (0x00407830).
static int32_t CCommand_Invis(const char* command, const char* arguments) {
    SendValue(CMSG_GM_INVIS, static_cast<uint32_t>(SStrCmpI(arguments, "off", STORM_MAX_STR) != 0));
    return 1;
}

// Debug feature: console command "bindplayer [name]": the named player, or else the target.
// 0.5.3 reference: CCommand_BindPlayer (0x00407920).
static int32_t CCommand_BindPlayer(const char* command, const char* arguments) {
    CDataStore msg;
    msg.Put(static_cast<uint32_t>(MSG_GM_BIND_OTHER));

    if (*arguments) {
        msg.Put(static_cast<uint8_t>(1));
        msg.PutString(arguments);
    } else {
        msg.Put(static_cast<uint8_t>(0));
        msg.Put(static_cast<uint64_t>(CGGameUI::m_lockedTarget.m_guid));
    }

    msg.Finalize();
    ClientServices::SendPacket(&msg);
    return 1;
}

// Debug feature: console command "summon <name>".
// 0.5.3 reference: CCommand_Summon (0x00407A30).
static int32_t CCommand_Summon(const char* command, const char* arguments) {
    SendString(MSG_GM_SUMMON, arguments);
    return 1;
}

// Debug feature: console command "showlabel".
// 0.5.3 reference: CCommand_ShowLabel (0x00407B00).
static int32_t CCommand_ShowLabel(const char* command, const char* arguments) {
    SendValue(MSG_GM_SHOWLABEL, static_cast<uint32_t>(SStrToInt(arguments)));
    return 1;
}

// Debug feature: console command "setsecurity <name> <group>".
// 0.5.3 reference: CCommand_SetSecurity (0x00407BE0); it also sent an empty name.
static int32_t CCommand_SetSecurity(const char* command, const char* arguments) {
    char name[49];
    SStrTokenize(&arguments, name, sizeof(name), " \t", nullptr);

    if (!name[0]) {
        ConsoleCommandWriteHelp(command);
        return 1;
    }

    char group[32];
    SStrTokenize(&arguments, group, sizeof(group), " \t", nullptr);
    uint32_t securityGroup = SStrToInt(group);
    ConsolePrintf("Setting '%s' to security group %d", name, securityGroup);

    CDataStore msg;
    msg.Put(static_cast<uint32_t>(CMSG_GM_SET_SECURITY_GROUP));
    msg.PutString(name);
    msg.Put(securityGroup);
    msg.Finalize();
    ClientServices::SendPacket(&msg);
    return 1;
}

// Debug feature: console command "nuke <name>".
// 0.5.3 reference: CCommand_Nuke (0x00407D30); it also sent an empty name.
static int32_t CCommand_Nuke(const char* command, const char* arguments) {
    if (!*arguments) {
        ConsoleCommandWriteHelp(command);
        return 1;
    }

    SendString(CMSG_GM_NUKE, arguments);
    return 1;
}

// 0.5.3 reference: OnGMEvent (0x0060E780), the answers to "bindplayer" and "summon". Its ghost view part is not
// restored.
static int32_t OnGMEvent(void* param, NETMESSAGE msgId, uint32_t time, CDataStore* msg) {
    uint8_t succeeded = 0;
    msg->Get(succeeded);

    if (msgId == MSG_GM_BIND_OTHER) {
        ConsolePrintf(succeeded ? "Player bound to current location" : "bindplayer failed");
    } else if (msgId == MSG_GM_SUMMON) {
        ConsolePrintf(succeeded ? "Server is summoning now" : "Summon failed");
    }

    return 1;
}

// 0.5.3 reference: InstallGMCommands (0x00407600). "ghost" (watch a player) is left out. The two message
// handlers were installed by CGPlayer_C::InstallGMHandlers.
void InstallGMCommands() {
    ConsoleCommandRegister("invis", CCommand_Invis, CATEGORY_GM, "Go GM Invis");
    ConsoleCommandRegister("bindplayer", CCommand_BindPlayer, CATEGORY_GM, "Bind another player to their current loc");
    ConsoleCommandRegister("summon", CCommand_Summon, CATEGORY_GM, "Summon a named player to your location");
    ConsoleCommandRegister("showlabel", CCommand_ShowLabel, CATEGORY_GM, "Toggle showing 'GM' label to other players");
    ConsoleCommandRegister("setsecurity", CCommand_SetSecurity, CATEGORY_GM, "Set another character's security group");
    ConsoleCommandRegister("nuke", CCommand_Nuke, CATEGORY_GM, "Nuke a player (forcibly remove from server completely)");
    ClientServices::SetMessageHandler(MSG_GM_BIND_OTHER, OnGMEvent, nullptr);
    ClientServices::SetMessageHandler(MSG_GM_SUMMON, OnGMEvent, nullptr);
}

// 0.5.3 reference: UninstallGMCommands (0x00407E00).
void UninstallGMCommands() {
    ConsoleCommandUnregister("invis");
    ConsoleCommandUnregister("bindplayer");
    ConsoleCommandUnregister("summon");
    ConsoleCommandUnregister("showlabel");
    ConsoleCommandUnregister("setsecurity");
    ConsoleCommandUnregister("nuke");
    ClientServices::ClearMessageHandler(MSG_GM_BIND_OTHER);
    ClientServices::ClearMessageHandler(MSG_GM_SUMMON);
}

// The commands 0.5.3 registered from InstallGameConsoleCommands, PlayerClientInitialize, Spell_C_Initialize,
// ClientInitializeGameTime and the friend list, UI and sound set-up. "pet" creates a pet, as the first of the
// two 0.5.3 registrations of that name.
void GameClientCommandsCheatInstall() {
    ConsoleCommandRegister("ci", CCommand_CreateItem, CATEGORY_GAME, nullptr);
    ConsoleCommandRegister("cm", CCommand_CreateMonster, CATEGORY_GAME, nullptr);
    ConsoleCommandRegister("cgo", CCommand_CreateGameObject, CATEGORY_GAME, nullptr);
    ConsoleCommandRegister("pet", CCommand_CreatePet, CATEGORY_GAME, nullptr);
    ConsoleCommandRegister("dm", CCommand_DestroyMonster, CATEGORY_GAME, nullptr);
    ConsoleCommandRegister("targetattack", CCommand_TargetAttack, CATEGORY_COMBAT, nullptr);
    ConsoleCommandRegister("speed", CCommand_Speed, CATEGORY_DEBUG, nullptr);
    ConsoleCommandRegister("walkspeed", CCommand_WalkSpeed, CATEGORY_DEBUG, nullptr);
    ConsoleCommandRegister("swimspeed", CCommand_SwimSpeed, CATEGORY_DEBUG, nullptr);
    ConsoleCommandRegister("turnspeed", CCommand_TurnSpeed, CATEGORY_DEBUG, nullptr);
    ConsoleCommandRegister("TerminalVelocity", CCommand_TerminalVelocity, CATEGORY_DEBUG, nullptr);
    ConsoleCommandRegister("money", CCommand_Money, CATEGORY_DEBUG, nullptr);
    ConsoleCommandRegister("save", CCommand_Save, CATEGORY_GAME, nullptr);
    ConsoleCommandRegister("deathbind", CCommand_BindPoint, CATEGORY_GAME, nullptr);
    ConsoleCommandRegister("db", CCommand_DBLookup, CATEGORY_DEBUG, "TableName (Name or #ID) Note:Wildcard use * in TableName or Name not ID though");
    ConsoleCommandRegister("beastmaster", CCommand_Beastmaster, CATEGORY_DEBUG, nullptr);
    ConsoleCommandRegister("sendevent", CCommand_SendEvent, CATEGORY_DEBUG, nullptr);
    ConsoleCommandRegister("recharge", CCommand_Recharge, CATEGORY_GAME, nullptr);
    ConsoleCommandRegister("level", CCommand_Level, CATEGORY_DEBUG, nullptr);
    ConsoleCommandRegister("petlevel", CCommand_PetLevel, CATEGORY_DEBUG, nullptr);
    ConsoleCommandRegister("clearquest", CCommand_ClearQuest, CATEGORY_DEBUG, nullptr);
    ConsoleCommandRegister("flagquest", CCommand_FlagQuest, CATEGORY_DEBUG, nullptr);
    ConsoleCommandRegister("finishquest", CCommand_FlagQuestFinish, CATEGORY_DEBUG, nullptr);
    ConsoleCommandRegister("TaxiClearAllNodes", CCommand_TaxiClearAllNodes, CATEGORY_DEBUG, nullptr);
    ConsoleCommandRegister("TaxiEnableAllNodes", CCommand_TaxiEnableAllNodes, CATEGORY_DEBUG, nullptr);
    ConsoleCommandRegister("TaxiShowNodes", CCommand_TaxiShowNodes, CATEGORY_DEBUG, "show all available taxi nodes");
    ConsoleCommandRegister("ChangeCellZone", CCommand_ChangeCellZone, CATEGORY_DEBUG, nullptr);
    ConsoleCommandRegister("cameratarget", CCommand_CameraTarget, CATEGORY_DEBUG, nullptr);

    ConsoleCommandRegister("bootme", BootMeHandler, CATEGORY_DEBUG, "Tell server to forcefully boot us");
    ConsoleCommandRegister("godmode", GodmodeHandler, CATEGORY_GAME, "prevents melee damage by monsters");
    ConsoleCommandRegister("undressme", UndressMeHandler, CATEGORY_GAME, "Removes all worn inventory items");
    ConsoleCommandRegister("setfaction", CCommand_SetFaction, CATEGORY_DEBUG, "set your reputation with a faction");
    ConsoleCommandRegister("cinematic", CCommand_Cinematic, CATEGORY_DEBUG, "Start an in-game cinematic");

    ConsoleCommandRegister("learn", CCommand_Learn, CATEGORY_DEBUG, "Learn a spell (or -1 for all spells)");
    ConsoleCommandRegister("cooldown", CCommand_Cooldown, CATEGORY_DEBUG, "Toggle cooldowns");
    ConsoleCommandRegister("cooldownPet", CCommand_CooldownPet, CATEGORY_DEBUG, "Toggle cooldowns for your pet");
    ConsoleCommandRegister("useskill", CCommand_UseSkill, CATEGORY_DEBUG, "Simulate usage of a spell without actually casting, to test skill rank-ups");
    ConsoleCommandRegister("setskill", CCommand_SetSkill, CATEGORY_DEBUG, "Set skill to a specific level");

    ConsoleCommandRegister("dtime", CCommand_ShowLocalGameTime, CATEGORY_DEBUG, nullptr);
    ConsoleCommandRegister("time", CCommand_ShowServerGameTime, CATEGORY_DEBUG, nullptr);
    ConsoleCommandRegister("gametime", CCommand_GameTime, CATEGORY_DEBUG, nullptr);
    ConsoleCommandRegister("localtime", CCommand_LocalTime, CATEGORY_DEBUG, nullptr);
    ConsoleCommandRegister("gamespeed", CCommand_GameSpeed, CATEGORY_DEBUG, nullptr);
    ConsoleCommandRegister("spawntime", CCommand_SpawnTime, CATEGORY_DEBUG, nullptr);

    ConsoleCommandRegister("scaleui", CCommand_ScaleUI, CATEGORY_DEBUG, nullptr);
    ConsoleCommandRegister("friends", CCommand_Friends, CATEGORY_GAME, nullptr);
    ConsoleCommandRegister("zoneintroreset", CCommand_ZoneIntroReset, CATEGORY_SOUND, nullptr);

    InstallGMCommands();
}

void GameClientCommandsCheatUninstall() {
    static const char* const commands[] = {
        "ci", "cm", "cgo", "pet", "dm", "targetattack", "speed", "walkspeed", "swimspeed", "turnspeed",
        "TerminalVelocity", "money", "save", "deathbind", "db", "beastmaster", "sendevent", "recharge", "level",
        "petlevel", "clearquest", "flagquest", "finishquest", "TaxiClearAllNodes", "TaxiEnableAllNodes",
        "TaxiShowNodes", "ChangeCellZone", "cameratarget", "bootme", "godmode", "undressme", "setfaction",
        "cinematic", "learn", "cooldown", "cooldownPet", "useskill", "setskill", "dtime", "time", "gametime",
        "localtime", "gamespeed", "spawntime", "scaleui", "friends", "zoneintroreset",
    };

    for (uint32_t i = 0; i < sizeof(commands) / sizeof(commands[0]); i++) {
        ConsoleCommandUnregister(commands[i]);
    }

    UninstallGMCommands();
}

#endif
