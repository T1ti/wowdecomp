#ifndef WOW_SOURCE_DB_REC_SOUNDENTRIESREC_H
#define WOW_SOURCE_DB_REC_SOUNDENTRIESREC_H

#include <cstddef>
#include <cstdint>
#include "Engine/Source/Storm/H/storm.h"

class SFileImpl;

// Inferred name: files of a SoundEntries.dbc record.
constexpr int32_t NUM_SOUND_ENTRY_FILES = 10;

// SoundEntries.dbc flags tested by the client (copied into VSOUNDKITDEF).
enum SOUND_ENTRY_FLAGS : uint32_t {
    SOUND_ENTRY_FLAG_NONE          = 0x00000000,
    // Playback is limited by the active suppressor list; SE2_SUPPRESSOR_MODE can force it on or off.
    SOUND_ENTRY_FLAG_SUPPRESSIBLE  = 0x00000020,
    SOUND_ENTRY_FLAG_LOOPING       = 0x00000200,
    // Pitch is randomized in [0.85, 1.15].
    SOUND_ENTRY_FLAG_RANDOM_PITCH  = 0x00000400,
    // Volume is offset randomly by up to 0.15.
    SOUND_ENTRY_FLAG_RANDOM_VOLUME = 0x00000800,
};

// SoundEntries.dbc record IDs the client plays directly, named from their m_name.
enum SOUND_ENTRY_ID : int32_t {
    SOUND_ENTRY_ID_DEATHBIND = 1141, // "Deathbind Sound"
    SOUND_ENTRY_ID_CLAP = 6576, // "ClapSounds"
    SOUND_ENTRY_ID_PVP_ENTER_QUEUE = 8462, // "PVPENTERQUEUE"
    SOUND_ENTRY_ID_DRUID_MORPH_IMPACT_BASE = 10063, // "DruidMorph_Impact_Base"
    SOUND_ENTRY_ID_AGGRO_ENTER_WARNING_STATE = 15262, // "Aggro_Enter_Warning_State"
    SOUND_ENTRY_ID_AGGRO_PULLED_AGGRO = 15263, // "Aggro_Pulled_Aggro"
    SOUND_ENTRY_ID_LFG_DUNGEON_READY = 17318, // "LFG_DungeonReady"
    SOUND_ENTRY_ID_LFG_DENIED = 17341, // "LFG_Denied"
};

class SoundEntriesRec {
    public:
    /* 0000 */ int32_t m_ID;
    /* 0004 */ int32_t m_soundType;
    /* 0008 */ const char* m_name;
    /* 000C */ const char* m_file [NUM_SOUND_ENTRY_FILES];
    /* 0034 */ int32_t m_Freq [NUM_SOUND_ENTRY_FILES];
    /* 005C */ const char* m_DirectoryBase;
    /* 0060 */ float m_volumeFloat;
    /* 0064 */ int32_t m_flags; // SOUND_ENTRY_FLAGS
    /* 0068 */ float m_minDistance;
    /* 006C */ float m_distanceCutoff;
    /* 0070 */ int32_t m_EAXDef;
    /* 0074 */ int32_t m_soundEntriesAdvancedID;

    SoundEntriesRec();
    ~SoundEntriesRec();
    static const char* GetFilename();
    bool Read(SFileImpl* file, const char* stringBuffer);

    static int32_t GetNumColumns() {
        return 30;
    }

    static int32_t GetRowSize() {
        return 120;
    }

    static bool NeedIDAssigned() {
        return false;
    }

    int32_t GetID() const {
        return this->m_ID;
    }

    void SetID(int32_t id) {
        STORM_ASSERT(0);
    }
};

#endif
