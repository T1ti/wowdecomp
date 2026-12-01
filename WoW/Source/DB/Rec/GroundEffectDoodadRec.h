#ifndef WOW_SOURCE_DB_REC_GROUNDEFFECTDOODADREC_H
#define WOW_SOURCE_DB_REC_GROUNDEFFECTDOODADREC_H

#include <cstddef>
#include <cstdint>
#include "Engine/Source/Storm/H/storm.h"

class SFileImpl;

class GroundEffectDoodadRec {
    public:
    /* 0000 */ int32_t m_ID;
    /* 0004 */ const char* m_doodadpath;
    /* 0008 */ int32_t m_flags;

    GroundEffectDoodadRec();
    ~GroundEffectDoodadRec();
    static const char* GetFilename();
    bool Read(SFileImpl* file, const char* stringBuffer);

    static int32_t GetNumColumns() {
        return 3;
    }

    static int32_t GetRowSize() {
        return 12;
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
