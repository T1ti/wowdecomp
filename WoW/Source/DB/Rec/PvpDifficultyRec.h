#ifndef WOW_SOURCE_DB_REC_PVPDIFFICULTYREC_H
#define WOW_SOURCE_DB_REC_PVPDIFFICULTYREC_H

#include <cstddef>
#include <cstdint>
#include "Engine/Source/Storm/H/storm.h"

class SFileImpl;

class PvpDifficultyRec {
    public:
    /* 0000 */ int32_t m_id;
    /* 0004 */ int32_t m_mapID;
    /* 0008 */ int32_t m_rangeIndex;
    /* 000C */ int32_t m_minLevel;
    /* 0010 */ int32_t m_maxLevel;
    /* 0014 */ int32_t m_difficulty;

    PvpDifficultyRec();
    ~PvpDifficultyRec();
    static const char* GetFilename();
    bool Read(SFileImpl* file, const char* stringBuffer);

    static int32_t GetNumColumns() {
        return 6;
    }

    static int32_t GetRowSize() {
        return 24;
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
