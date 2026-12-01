#ifndef WOW_SOURCE_DB_REC_DUNGEONENCOUNTERREC_H
#define WOW_SOURCE_DB_REC_DUNGEONENCOUNTERREC_H

#include <cstddef>
#include <cstdint>
#include "Engine/Source/Storm/H/storm.h"

class SFileImpl;

class DungeonEncounterRec {
    public:
    /* 0000 */ int32_t m_id;
    /* 0004 */ int32_t m_mapID;
    /* 0008 */ int32_t m_difficulty;
    /* 000C */ int32_t m_orderIndex;
    /* 0010 */ int32_t m_bit;
    /* 0014 */ const char* m_name;
    /* 0018 */ int32_t m_spellIconID;

    DungeonEncounterRec();
    ~DungeonEncounterRec();
    static const char* GetFilename();
    bool Read(SFileImpl* file, const char* stringBuffer);

    static int32_t GetNumColumns() {
        return 23;
    }

    static int32_t GetRowSize() {
        return 92;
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
