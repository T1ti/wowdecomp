#ifndef WOW_SOURCE_DB_REC_MAPREC_H
#define WOW_SOURCE_DB_REC_MAPREC_H

#include <cstddef>
#include <cstdint>
#include "Engine/Source/Storm/H/storm.h"

class SFileImpl;

// Map.dbc flags tested by the client.
enum MAP_FLAGS : int32_t {
    MAP_FLAG_NONE               = 0x00000000,
    // The instance difficulty can change while inside (GetInstanceInfo isDynamic).
    MAP_FLAG_DYNAMIC_DIFFICULTY = 0x00000100,
};

// Map.dbc instance types supported by the 3.3.5 client.
// Other raw values retain their value; UI token lookups fall back to "none".
enum MAP_INSTANCE_TYPE : int32_t {
    MAP_INSTANCE_TYPE_NOT_INSTANCED      = 0,
    MAP_INSTANCE_TYPE_PARTY_DUNGEON      = 1,
    MAP_INSTANCE_TYPE_RAID_DUNGEON       = 2,
    MAP_INSTANCE_TYPE_PVP_BATTLEFIELD    = 3,
    MAP_INSTANCE_TYPE_ARENA_BATTLEFIELD  = 4,
};

// Map.dbc rows the client tests directly, named after m_Directory. Maps below
// MAP_EXPANSION01 (Outland) are the original game's.
enum MAP_ID : int32_t {
    MAP_PVP_ZONE01       = 30,  // Alterac Valley
    MAP_PVP_ZONE03       = 489, // Warsong Gulch
    MAP_PVP_ZONE04       = 529, // Arathi Basin
    MAP_EXPANSION01      = 530, // Outland
    MAP_HELLFIRE_RAMPART = 543, // Hellfire Citadel: Ramparts
    MAP_NETHERSTORM_BG   = 566, // Eye of the Storm
    MAP_NORTHREND        = 571,
    MAP_UTGARDE_PINNACLE = 575,
    MAP_NORTHREND_BG     = 607, // Strand of the Ancients
    MAP_ISLE_OF_CONQUEST = 628,
};

class MapRec {
    public:
    /* 0000 */ int32_t m_ID;
    /* 0004 */ const char* m_Directory;
    /* 0008 */ MAP_INSTANCE_TYPE m_instanceType;
    /* 000C */ int32_t m_flags; // MAP_FLAGS
    /* 0010 */ int32_t m_PVP;
    /* 0014 */ const char* m_MapName_lang;
    /* 0018 */ int32_t m_areaTableID;
    /* 001C */ const char* m_mapDescription0;
    /* 0020 */ const char* m_mapDescription1;
    /* 0024 */ int32_t m_loadingScreenID;
    /* 0028 */ float m_minimapIconScale;
    /* 002C */ int32_t m_corpseMapID;
    /* 0030 */ float m_corpse [2];
    /* 0038 */ int32_t m_timeOfDayOverride;
    /* 003C */ int32_t m_expansionID;
    /* 0040 */ int32_t m_raidOffset;
    /* 0044 */ int32_t m_maxPlayers;

    MapRec();
    ~MapRec();
    static const char* GetFilename();
    bool Read(SFileImpl* file, const char* stringBuffer);

    static int32_t GetNumColumns() {
        return 66;
    }

    static int32_t GetRowSize() {
        return 264;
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
