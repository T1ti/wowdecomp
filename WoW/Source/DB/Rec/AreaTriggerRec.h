#ifndef WOW_SOURCE_DB_REC_AREATRIGGERREC_H
#define WOW_SOURCE_DB_REC_AREATRIGGERREC_H

#include <cstddef>
#include <cstdint>
#include "Engine/Source/Storm/H/storm.h"

class SFileImpl;

class AreaTriggerRec {
    public:
    /* 0000 */ int32_t m_ID;
    /* 0004 */ int32_t m_ContinentID;
    /* 0008 */ float m_pos [3];
    /* 0014 */ float m_radius;
    /* 0018 */ float m_boxLength;
    /* 001C */ float m_boxWidth;
    /* 0020 */ float m_boxHeight;
    /* 0024 */ float m_boxYaw;

    AreaTriggerRec();
    ~AreaTriggerRec();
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
        return this->m_ID;
    }

    void SetID(int32_t id) {
        STORM_ASSERT(0);
    }
};

#endif
