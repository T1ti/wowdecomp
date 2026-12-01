#ifndef WOW_SOURCE_DB_REC_WORLDMAPCONTINENTREC_H
#define WOW_SOURCE_DB_REC_WORLDMAPCONTINENTREC_H

#include <cstddef>
#include <cstdint>
#include "Engine/Source/Storm/H/storm.h"

class SFileImpl;

class WorldMapContinentRec {
    public:
    /* 0000 */ int32_t m_ID;
    /* 0004 */ int32_t m_mapID;
    /* 0008 */ int32_t m_leftBoundary;
    /* 000C */ int32_t m_rightBoundary;
    /* 0010 */ int32_t m_topBoundary;
    /* 0014 */ int32_t m_bottomBoundary;
    /* 0018 */ float m_continentOffset [2];
    /* 0020 */ float m_scale;
    /* 0024 */ float m_taxiMin [2];
    /* 002C */ float m_taxiMax [2];
    /* 0034 */ int32_t m_worldMapID;

    WorldMapContinentRec();
    ~WorldMapContinentRec();
    static const char* GetFilename();
    bool Read(SFileImpl* file, const char* stringBuffer);

    static int32_t GetNumColumns() {
        return 14;
    }

    static int32_t GetRowSize() {
        return 56;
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
