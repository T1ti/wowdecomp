#ifndef WOW_SOURCE_DB_REC_LFGDUNGEONSREC_H
#define WOW_SOURCE_DB_REC_LFGDUNGEONSREC_H

#include <cstddef>
#include <cstdint>
#include "Engine/Source/Storm/H/storm.h"

class SFileImpl;

// 3.3.5 LFGDungeons.dbc flags. Only these bits are tested by the client.
enum LFG_DUNGEON_FLAGS : int32_t {
    LFG_DUNGEON_FLAG_NONE       = 0x00000000,
    // LFG_DUNGEON_FLAG_CROSS_REALM = 0x00000001,
    // Offered as a specific dungeon choice in the dungeon finder list.
    LFG_DUNGEON_FLAG_LFD_LISTED = 0x00000002,
    // Seasonal holiday dungeon; queued like a random dungeon and reported to Lua as isHoliday.
    LFG_DUNGEON_FLAG_HOLIDAY    = 0x00000004,
};

class LfgDungeonsRec {
    public:
    /* 0000 */ int32_t m_id;
    /* 0004 */ const char* m_name;
    /* 0008 */ int32_t m_minLevel;
    /* 000C */ int32_t m_maxLevel;
    /* 0010 */ int32_t m_targetLevel;
    /* 0014 */ int32_t m_targetLevelMin;
    /* 0018 */ int32_t m_targetLevelMax;
    /* 001C */ int32_t m_mapID;
    /* 0020 */ int32_t m_difficulty;
    /* 0024 */ int32_t m_flags; // LFG_DUNGEON_FLAGS
    /* 0028 */ int32_t m_typeID;
    /* 002C */ int32_t m_faction;
    /* 0030 */ const char* m_textureFilename;
    /* 0034 */ int32_t m_expansionLevel;
    /* 0038 */ int32_t m_orderIndex;
    /* 003C */ int32_t m_groupID;
    /* 0040 */ const char* m_description;

    LfgDungeonsRec();
    ~LfgDungeonsRec();
    static const char* GetFilename();
    bool Read(SFileImpl* file, const char* stringBuffer);

    static int32_t GetNumColumns() {
        return 49;
    }

    static int32_t GetRowSize() {
        return 196;
    }

    static bool NeedIDAssigned() {
        return false;
    }

    int32_t GetID() const {
        return this->m_id;
    }

    void SetID(int32_t id) {
        STORM_ASSERT(0);
    }
};

#endif
