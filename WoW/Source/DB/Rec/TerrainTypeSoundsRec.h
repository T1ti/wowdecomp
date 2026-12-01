#ifndef WOW_SOURCE_DB_REC_TERRAINTYPESOUNDSREC_H
#define WOW_SOURCE_DB_REC_TERRAINTYPESOUNDSREC_H

#include <cstddef>
#include <cstdint>
#include "Engine/Source/Storm/H/storm.h"

class SFileImpl;

class TerrainTypeSoundsRec {
    public:
    /* 0000 */ int32_t m_id;

    TerrainTypeSoundsRec();
    ~TerrainTypeSoundsRec();
    static const char* GetFilename();
    bool Read(SFileImpl* file, const char* stringBuffer);

    static int32_t GetNumColumns() {
        return 1;
    }

    static int32_t GetRowSize() {
        return 4;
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
