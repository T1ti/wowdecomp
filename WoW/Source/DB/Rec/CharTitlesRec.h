#ifndef WOW_SOURCE_DB_REC_CHARTITLESREC_H
#define WOW_SOURCE_DB_REC_CHARTITLESREC_H

#include <cstddef>
#include <cstdint>
#include "Engine/Source/Storm/H/storm.h"

class SFileImpl;

class CharTitlesRec {
    public:
    /* 0000 */ int32_t m_id;
    /* 0004 */ int32_t m_conditionID;
    /* 0008 */ const char* m_name; // max 255 bytes: strcpy into 256-byte buffers
    /* 000C */ const char* m_name1; // max 255 bytes: strcpy into 256-byte buffers
    /* 0010 */ int32_t m_maskID;

    CharTitlesRec();
    ~CharTitlesRec();
    static const char* GetFilename();
    bool Read(SFileImpl* file, const char* stringBuffer);

    static int32_t GetNumColumns() {
        return 37;
    }

    static int32_t GetRowSize() {
        return 148;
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
