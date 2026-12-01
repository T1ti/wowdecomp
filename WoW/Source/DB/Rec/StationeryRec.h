#ifndef WOW_SOURCE_DB_REC_STATIONERYREC_H
#define WOW_SOURCE_DB_REC_STATIONERYREC_H

#include <cstddef>
#include <cstdint>
#include "Engine/Source/Storm/H/storm.h"

class SFileImpl;

class StationeryRec {
    public:
    enum STATIONERY_FLAGS : int32_t {
        DEFAULT = 1,
    };

    /* 0000 */ int32_t m_id;
    /* 0004 */ int32_t m_itemID;
    /* 0008 */ const char* m_texture;
    /* 000C */ int32_t m_flags;

    StationeryRec();
    ~StationeryRec();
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
        return this->m_id;
    }

    void SetID(int32_t id) {
        STORM_ASSERT(0);
    }
};

#endif
