#ifndef WOW_SOURCE_DB_REC_WORLDMAPTRANSFORMSREC_H
#define WOW_SOURCE_DB_REC_WORLDMAPTRANSFORMSREC_H

#include <cstddef>
#include <cstdint>
#include "Engine/Source/Storm/H/storm.h"

class SFileImpl;

class WorldMapTransformsRec {
    public:
    /* 0000 */ int32_t m_id;
    /* 0004 */ int32_t m_mapID;
    /* 0008 */ float m_regionMin [2];
    /* 0010 */ float m_regionMax [2];
    /* 0018 */ int32_t m_newMapID;
    /* 001C */ float m_regionOffset [2];
    /* 0024 */ int32_t m_newDungeonMapID;

    WorldMapTransformsRec();
    ~WorldMapTransformsRec();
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
        return this->m_id;
    }

    void SetID(int32_t id) {
        STORM_ASSERT(0);
    }
};

#endif
