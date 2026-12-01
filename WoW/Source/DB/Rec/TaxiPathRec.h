#ifndef WOW_SOURCE_DB_REC_TAXIPATHREC_H
#define WOW_SOURCE_DB_REC_TAXIPATHREC_H

#include <cstddef>
#include <cstdint>
#include "Engine/Source/Storm/H/storm.h"

class SFileImpl;

class TaxiPathRec {
    public:
    /* 0000 */ int32_t m_ID;
    /* 0004 */ int32_t m_FromTaxiNode;
    /* 0008 */ int32_t m_ToTaxiNode;
    /* 000C */ int32_t m_Cost;

    TaxiPathRec();
    ~TaxiPathRec();
    static const char* GetFilename();
    bool Read(SFileImpl* file, const char* stringBuffer);

    static int32_t GetNumColumns() {
        return 4;
    }

    static int32_t GetRowSize() {
        return 16;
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
