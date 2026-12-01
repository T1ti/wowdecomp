#ifndef WOW_SOURCE_DB_REC_LIGHTINTBANDREC_H
#define WOW_SOURCE_DB_REC_LIGHTINTBANDREC_H

#include <cstddef>
#include <cstdint>
#include "Engine/Source/Storm/H/storm.h"

class SFileImpl;

class LightIntBandRec {
    public:
    /* 0000 */ int32_t m_id;
    /* 0004 */ int32_t m_num;
    /* 0008 */ int32_t m_time [16];
    /* 0048 */ int32_t m_data [16];

    LightIntBandRec();
    ~LightIntBandRec();
    static const char* GetFilename();
    bool Read(SFileImpl* file, const char* stringBuffer);

    static int32_t GetNumColumns() {
        return 34;
    }

    static int32_t GetRowSize() {
        return 136;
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
