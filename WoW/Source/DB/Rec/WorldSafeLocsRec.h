#ifndef WOW_SOURCE_DB_REC_WORLDSAFELOCSREC_H
#define WOW_SOURCE_DB_REC_WORLDSAFELOCSREC_H

#include <cstddef>
#include <cstdint>
#include "Engine/Source/Storm/H/storm.h"

class SFileImpl;

class WorldSafeLocsRec {
    public:
    /* 0000 */ int32_t m_ID;
    /* 0004 */ int32_t m_continent;
    /* 0008 */ float m_loc [3];
    /* 0014 */ const char* m_AreaName_lang;

    WorldSafeLocsRec();
    ~WorldSafeLocsRec();
    static const char* GetFilename();
    bool Read(SFileImpl* file, const char* stringBuffer);

    static int32_t GetNumColumns() {
        return 22;
    }

    static int32_t GetRowSize() {
        return 88;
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
