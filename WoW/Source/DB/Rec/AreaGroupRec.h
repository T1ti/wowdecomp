#ifndef WOW_SOURCE_DB_REC_AREAGROUPREC_H
#define WOW_SOURCE_DB_REC_AREAGROUPREC_H

#include <cstddef>
#include <cstdint>
#include "Engine/Source/Storm/H/storm.h"

class SFileImpl;

// Inferred name: areas of an AreaGroup.dbc record.
constexpr int32_t NUM_AREA_GROUP_AREAS = 6;

class AreaGroupRec {
    public:
    /* 0000 */ int32_t m_id;
    /* 0004 */ int32_t m_areaID [NUM_AREA_GROUP_AREAS];
    /* 001C */ int32_t m_nextAreaID;

    AreaGroupRec();
    ~AreaGroupRec();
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
        return this->m_id;
    }

    void SetID(int32_t id) {
        STORM_ASSERT(0);
    }
};

#endif
