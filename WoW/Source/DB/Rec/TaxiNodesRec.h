#ifndef WOW_SOURCE_DB_REC_TAXINODESREC_H
#define WOW_SOURCE_DB_REC_TAXINODESREC_H

#include <cstddef>
#include <cstdint>
#include "Engine/Source/Storm/H/storm.h"

class SFileImpl;

class TaxiNodesRec {
    public:
    /* 0000 */ int32_t m_ID;
    /* 0004 */ int32_t m_ContinentID;
    /* 0008 */ float m_pos [3];
    /* 0014 */ const char* m_Name_lang;
    /* 0018 */ int32_t m_mountCreatureID [2];

    TaxiNodesRec();
    ~TaxiNodesRec();
    static const char* GetFilename();
    bool Read(SFileImpl* file, const char* stringBuffer);

    static int32_t GetNumColumns() {
        return 24;
    }

    static int32_t GetRowSize() {
        return 96;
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
