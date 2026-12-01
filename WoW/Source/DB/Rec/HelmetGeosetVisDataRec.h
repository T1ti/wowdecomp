#ifndef WOW_SOURCE_DB_REC_HELMETGEOSETVISDATAREC_H
#define WOW_SOURCE_DB_REC_HELMETGEOSETVISDATAREC_H

#include <cstddef>
#include <cstdint>
#include "Engine/Source/Storm/H/storm.h"

class SFileImpl;

// Inferred name: hidden geoset groups of a HelmetGeosetVisData.dbc record.
constexpr int32_t NUM_HELMET_HIDE_GEOSETS = 7;

class HelmetGeosetVisDataRec {
    public:
    /* 0000 */ int32_t m_ID;
    /* 0004 */ int32_t m_hideGeoset [NUM_HELMET_HIDE_GEOSETS];

    HelmetGeosetVisDataRec();
    ~HelmetGeosetVisDataRec();
    static const char* GetFilename();
    bool Read(SFileImpl* file, const char* stringBuffer);

    static int32_t GetNumColumns() {
        return 8;
    }

    static int32_t GetRowSize() {
        return 32;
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
