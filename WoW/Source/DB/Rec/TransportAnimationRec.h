#ifndef WOW_SOURCE_DB_REC_TRANSPORTANIMATIONREC_H
#define WOW_SOURCE_DB_REC_TRANSPORTANIMATIONREC_H

#include <cstddef>
#include <cstdint>
#include "Engine/Source/Storm/H/storm.h"

class SFileImpl;

class TransportAnimationRec {
    public:
    /* 0000 */ int32_t m_id;
    /* 0004 */ int32_t m_transportID;
    /* 0008 */ int32_t m_TimeIndex;
    /* 000C */ float m_pos [3];
    /* 0018 */ int32_t m_sequenceID;

    TransportAnimationRec();
    ~TransportAnimationRec();
    static const char* GetFilename();
    bool Read(SFileImpl* file, const char* stringBuffer);

    static int32_t GetNumColumns() {
        return 7;
    }

    static int32_t GetRowSize() {
        return 28;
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
