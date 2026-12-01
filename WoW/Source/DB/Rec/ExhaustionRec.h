#ifndef WOW_SOURCE_DB_REC_EXHAUSTIONREC_H
#define WOW_SOURCE_DB_REC_EXHAUSTIONREC_H

#include <cstddef>
#include <cstdint>
#include "Engine/Source/Storm/H/storm.h"

class SFileImpl;

// Exhaustion.dbc record IDs, also the PLAYER_BYTES_2 rest state; named after
// each record's m_name (3 and 4 are both "XXXTired").
enum EXHAUSTION_ID : int32_t {
    EXHAUSTION_RESTED          = 1,
    EXHAUSTION_NORMAL          = 2,
    EXHAUSTION_TIRED           = 3,
    EXHAUSTION_TIRED_4         = 4,
    EXHAUSTION_EXHAUSTED       = 5,
    EXHAUSTION_REFER_A_FRIEND  = 6,
    NUM_EXHAUSTION_STATES      = 7,
};

class ExhaustionRec {
    public:
    /* 0000 */ int32_t m_id;
    /* 0004 */ int32_t m_xp;
    /* 0008 */ float m_factor;
    /* 000C */ float m_outdoorHours;
    /* 0010 */ float m_innHours;
    /* 0014 */ const char* m_name;
    /* 0018 */ float m_threshold;

    ExhaustionRec();
    ~ExhaustionRec();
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
