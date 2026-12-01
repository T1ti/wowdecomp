#ifndef WOW_SOURCE_DB_REC_FACTIONGROUPREC_H
#define WOW_SOURCE_DB_REC_FACTIONGROUPREC_H

#include <cstddef>
#include <cstdint>
#include "Engine/Source/Storm/H/storm.h"

class SFileImpl;

class FactionGroupRec {
    public:
    /* 0000 */ int32_t m_ID;
    /* 0004 */ int32_t m_maskID;
    /* 0008 */ const char* m_internalName;
    /* 000C */ const char* m_name_lang;

    FactionGroupRec();
    ~FactionGroupRec();
    static const char* GetFilename();
    bool Read(SFileImpl* file, const char* stringBuffer);

    static int32_t GetNumColumns() {
        return 20;
    }

    static int32_t GetRowSize() {
        return 80;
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
