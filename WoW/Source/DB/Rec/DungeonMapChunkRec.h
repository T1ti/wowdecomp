#ifndef WOW_SOURCE_DB_REC_DUNGEONMAPCHUNKREC_H
#define WOW_SOURCE_DB_REC_DUNGEONMAPCHUNKREC_H

#include <cstddef>
#include <cstdint>
#include "Engine/Source/Storm/H/storm.h"

class SFileImpl;

class DungeonMapChunkRec {
    public:
    /* 0000 */ int32_t m_id;
    /* 0004 */ int32_t m_mapID;
    /* 0008 */ int32_t m_wmogroupID;
    /* 000C */ int32_t m_dungeonMapID;
    /* 0010 */ float m_minZ;

    DungeonMapChunkRec();
    ~DungeonMapChunkRec();
    static const char* GetFilename();
    bool Read(SFileImpl* file, const char* stringBuffer);

    static int32_t GetNumColumns() {
        return 5;
    }

    static int32_t GetRowSize() {
        return 20;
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
