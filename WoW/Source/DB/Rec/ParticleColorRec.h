#ifndef WOW_SOURCE_DB_REC_PARTICLECOLORREC_H
#define WOW_SOURCE_DB_REC_PARTICLECOLORREC_H

#include <cstddef>
#include <cstdint>
#include "Engine/Source/Storm/H/storm.h"

class SFileImpl;

class ParticleColorRec {
    public:
    /* 0000 */ int32_t m_id;
    /* 0004 */ int32_t m_start [3];
    /* 0010 */ int32_t m_mid [3];
    /* 001C */ int32_t m_end [3];

    ParticleColorRec();
    ~ParticleColorRec();
    static const char* GetFilename();
    bool Read(SFileImpl* file, const char* stringBuffer);

    static int32_t GetNumColumns() {
        return 10;
    }

    static int32_t GetRowSize() {
        return 40;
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
