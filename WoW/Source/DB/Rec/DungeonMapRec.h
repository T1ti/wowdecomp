#ifndef WOW_SOURCE_DB_REC_DUNGEONMAPREC_H
#define WOW_SOURCE_DB_REC_DUNGEONMAPREC_H

#include <cstddef>
#include <cstdint>
#include "Engine/Source/Storm/H/storm.h"
#include "Engine/Source/Tempest/CRange.h"

class SFileImpl;

class DungeonMapRec {
    public:
    /* 0000 */ int32_t m_id;
    /* 0004 */ int32_t m_mapID;
    /* 0008 */ int32_t m_floorIndex;
    /* 000C */ CRange m_boundsX;
    /* 0014 */ CRange m_boundsY;
    /* 001C */ int32_t m_parentWorldMapID;

    DungeonMapRec();
    ~DungeonMapRec();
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
