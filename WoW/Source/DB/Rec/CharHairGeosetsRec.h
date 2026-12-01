#ifndef WOW_SOURCE_DB_REC_CHARHAIRGEOSETSREC_H
#define WOW_SOURCE_DB_REC_CHARHAIRGEOSETSREC_H

#include <cstddef>
#include <cstdint>
#include "Engine/Source/Storm/H/storm.h"
#include <windows.h>

class SFileImpl;

class CharHairGeosetsRec {
    public:
    /* 0000 */ int32_t m_ID;
    /* 0004 */ int32_t m_raceID;
    /* 0008 */ int32_t m_sexID;
    /* 000C */ int32_t m_VariationID;
    /* 0010 */ int32_t m_GeosetID;
    /* 0014 */ BOOL m_Showscalp;

    CharHairGeosetsRec();
    ~CharHairGeosetsRec();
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
        return this->m_ID;
    }

    void SetID(int32_t id) {
        STORM_ASSERT(0);
    }
};

#endif
