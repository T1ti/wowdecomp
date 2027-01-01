#include "WoW/Source/DebugFeatures.h"
#include "WoW/Source/Console/ConsoleCommand.h"
#include "WoW/Source/Console/IConsole.h"
#include "Engine/Source/Event/Event.h"
#include "Engine/Source/Os/TimeManager.h"
#include "Engine/Source/SoundEngine/SoundEngine.h"
#include "Engine/Source/Storm/H/storm.h"
#include "Engine/Source/Tempest/C3Vector.h"
#include "WoW/Source/DB/DBClient/DBClient.h"
#include "WoW/Source/Object/ObjectClient/Object_C.h"
#include "WoW/Source/ObjectMgrClient/ObjectMgrClient.h"
#include "WoW/Source/SoundInterface/SoundInterface2.h"
#include <cstdio>

#ifdef WOWDECOMP_DEBUG_FEATURES

static const uint32_t PING_MIN_FREQUENCY = 100; // milliseconds
static const float PING_HEIGHT = 2.0f; // yards above the player

static uint32_t s_pingSound; // SoundEntries id; 0 = off
static uint32_t s_pingFrequency;
static uint32_t s_lastPingTime;
static C3Vector s_pingPosition;

// Debug feature: console command "SndDebugPingSound <sound id> <interval ms>": plays the sound where the player stood
// (or at the listener) again and again; sound 0 stops it.
// 0.5.3 reference: PingSound (0x004A4CE0).
static int32_t PingSound(const char* command, const char* arguments) {
    if (!arguments || !*arguments) {
        return 1;
    }

    s_lastPingTime = 0;

    if (sscanf(arguments, "%u %u", &s_pingSound, &s_pingFrequency) < 1) {
        s_pingSound = 0;
    }

    if (!s_pingSound) {
        ConsolePrintf("Disabling ping sound");
        return 1;
    }

    if (s_pingFrequency <= PING_MIN_FREQUENCY) {
        s_pingFrequency = PING_MIN_FREQUENCY;
    }

    CGObject_C* player = ClntObjMgrObjectPtr(ClntObjMgrGetActivePlayer(), TYPE_PLAYER, __FILE__, __LINE__);

    if (player) {
        s_pingPosition = player->GetPosition();
        s_pingPosition.z += PING_HEIGHT;
    } else {
        SE2::GetListenerPosition(&s_pingPosition);
    }

    ConsolePrintf("Ping sound %d set for interval of %d milliseconds", s_pingSound, s_pingFrequency);
    return 1;
}

// 0.5.3 reference: SndDebugTick (0x004A4E20).
static void SndDebugTick() {
    if (!s_pingSound) {
        return;
    }

    uint32_t now = OsGetAsyncTimeMs();

    if (static_cast<int32_t>(now - (s_lastPingTime + s_pingFrequency)) < 0) {
        return;
    }

    if (ClntObjMgrObjectPtr(ClntObjMgrGetActivePlayer(), TYPE_PLAYER, __FILE__, __LINE__)) {
        SI2::PlaySoundKit(static_cast<int32_t>(s_pingSound), &s_pingPosition, nullptr, nullptr, 0, nullptr, 0, 0);
        s_lastPingTime = now;
    }
}

// Debug feature: console command "SndDebugRoomType <0-25>": the reverb of that environment until the zone reverb is
// applied again; without a number in that range, back to the zone's.
// 0.5.3 reference: RoomType (0x004A4DE0), which passed every other value (and 25 for a missing or small one) on to
// SndSetRoomType, writing the provider's Room field. This port takes the SNDROOMTYPE the command is named after.
static int32_t RoomType(const char* command, const char* arguments) {
    if (arguments && *arguments >= '0' && *arguments <= '9') {
        uint32_t type = SStrToUnsigned(arguments);

        if (type < NUM_SNDROOMTYPES) {
            SndSetRoomType(static_cast<SNDROOMTYPE>(type));
            return 1;
        }
    }

    SI2::UpdateReverb();
    return 1;
}

// Debug feature: console command "env <SoundProviderPreferences id>".
// 0.5.3 reference: EnvironmentHandler (0x0049F490).
// Registered by 0.5.3 ProviderPrefInitialize.
// 0.5.3 applied the record until the next zone change. This port puts it in the top zone reverb slot, where it stays
// until "env -1"; underwater and zone changes do not replace it meanwhile.
static int32_t EnvironmentHandler(const char* command, const char* arguments) {
    if (arguments && *arguments) {
        SI2::SetZoneReverb(SI2::SOURCE_OVERRIDE, SStrToInt(arguments));
    }

    return 1;
}

// Debug feature: console command "envlist".
// 0.5.3 reference: EnvironmentListHandler (0x0049F4B0).
// Registered by 0.5.3 ProviderPrefInitialize.
static int32_t EnvironmentListHandler(const char* command, const char* arguments) {
    for (int32_t i = g_soundProviderPreferencesDB.GetNumRecords() - 1; i >= 0; i--) {
        const SoundProviderPreferencesRec* rec = g_soundProviderPreferencesDB.GetRecordByIndex(i);

        if (rec) {
            ConsolePrintf("[%d]  %s", rec->m_ID, rec->m_Description);
        }
    }

    return 1;
}

// Debug feature: sound chunk dump.
// 0.5.3 reference: ShowCurrentChunkINDOORS (0x004AA5D0).
// TODO: not implemented; 3.3.5 has no in-client chunk sound editor (0.5.3 kept its own chunk lists to edit and dump).
static int32_t ShowCurrentChunkINDOORS(const char* command, const char* arguments) {
    return 1;
}

// 0.5.3 reference: ShowCurrentChunkOUTDOORS (0x004A7ED0).
// TODO: not implemented; 3.3.5 has no in-client chunk sound editor (0.5.3 kept its own chunk lists to edit and dump).
static int32_t ShowCurrentChunkOUTDOORS(const char* command, const char* arguments) {
    return 1;
}

// 0.5.3 reference: SndDebugListChunksINDOORS (0x004AA1C0).
// TODO: not implemented; 3.3.5 has no in-client chunk sound editor (0.5.3 kept its own chunk lists to edit and dump).
static int32_t SndDebugListChunksINDOORS(const char* command, const char* arguments) {
    return 1;
}

// 0.5.3 reference: SndDebugListChunksOUTDOORS (0x004A85A0).
// TODO: not implemented; 3.3.5 has no in-client chunk sound editor (0.5.3 kept its own chunk lists to edit and dump).
static int32_t SndDebugListChunksOUTDOORS(const char* command, const char* arguments) {
    return 1;
}

// Debug feature: sound debug tick (EVENT_ID 5).
// 0.5.3 reference: DebugTickHandler (0x004A4E10).
static int32_t DebugTickHandler(const void* data, void* param) {
    SndDebugTick();
    return 1;
}

// 0.5.3 reference: SndDebugDungeonTransition (0x004A4EC0).
// Used the SndDebugDumpChunks string and the ShowCurrentChunk* dumps.
// TODO: not implemented; it registers the chunk sound editor commands, which 3.3.5 has no data for.
void SndDebugDungeonTransition(int32_t indoors, uint32_t id) {
}

// 0.5.3 reference: SndDebugRegisterContinent (0x004A8740).
// TODO: not implemented; only the chunk sound editor used the continent.
void SndDebugRegisterContinent(uint32_t continentId) {
}

// Debug feature: sound room type (EAX-style reverb preset).
// 0.5.3 reference: SndSetRoomType (0x0049F400). 3.3.5 sets the FMOD Ex preset of the environment.
void SndSetRoomType(SNDROOMTYPE type) {
    static const FMOD_REVERB_PROPERTIES s_presets[NUM_SNDROOMTYPES] = {
        FMOD_PRESET_GENERIC, FMOD_PRESET_PADDEDCELL, FMOD_PRESET_ROOM, FMOD_PRESET_BATHROOM, FMOD_PRESET_LIVINGROOM,
        FMOD_PRESET_STONEROOM, FMOD_PRESET_AUDITORIUM, FMOD_PRESET_CONCERTHALL, FMOD_PRESET_CAVE, FMOD_PRESET_ARENA,
        FMOD_PRESET_HANGAR, FMOD_PRESET_CARPETTEDHALLWAY, FMOD_PRESET_HALLWAY, FMOD_PRESET_STONECORRIDOR,
        FMOD_PRESET_ALLEY, FMOD_PRESET_FOREST, FMOD_PRESET_CITY, FMOD_PRESET_MOUNTAINS, FMOD_PRESET_QUARRY,
        FMOD_PRESET_PLAIN, FMOD_PRESET_PARKINGLOT, FMOD_PRESET_SEWERPIPE, FMOD_PRESET_UNDERWATER, FMOD_PRESET_DRUGGED,
        FMOD_PRESET_DIZZY, FMOD_PRESET_PSYCHOTIC,
    };
    static const FMOD_REVERB_PROPERTIES s_off = FMOD_PRESET_OFF;

    if (SE2::IsReverbEnabled()) {
        SE2::SetReverb(type >= 0 && type < NUM_SNDROOMTYPES ? &s_presets[type] : &s_off);
    }
}

// Debug feature: sound debug setup.
// 0.5.3 reference: SndDebugInitialize (0x004A4CA0).
void SndDebugInitialize() {
    EventRegister(EVENT_ID_UPDATE, DebugTickHandler);
    ConsoleCommandRegister("SndDebugPingSound", PingSound, CATEGORY_SOUND, nullptr);
    ConsoleCommandRegister("SndDebugRoomType", RoomType, CATEGORY_SOUND, nullptr);
    ConsoleCommandRegister("env", EnvironmentHandler, CATEGORY_SOUND, nullptr);
    ConsoleCommandRegister("envlist", EnvironmentListHandler, CATEGORY_SOUND, nullptr);
}

// Debug feature: sound debug teardown.
// 0.5.3 reference: SndDebugShutdown (0x004A4E80).
void SndDebugShutdown() {
    EventUnregister(EVENT_ID_UPDATE, DebugTickHandler);
    ConsoleCommandUnregister("SndDebugPingSound");
    ConsoleCommandUnregister("SndDebugRoomType");
    ConsoleCommandUnregister("env");
    ConsoleCommandUnregister("envlist");
}

#endif
