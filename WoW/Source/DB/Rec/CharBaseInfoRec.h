#ifndef WOW_SOURCE_DB_REC_CHARBASEINFOREC_H
#define WOW_SOURCE_DB_REC_CHARBASEINFOREC_H

#include <cstddef>
#include <cstdint>
#include "Engine/Source/Storm/H/storm.h"

class SFileImpl;

class CharBaseInfoRec {
    public:
    /* 0000 */ int8_t m_raceID;
    /* 0001 */ int8_t m_classID;
    /* 0004 */ int32_t m_generatedID;

    CharBaseInfoRec();
    ~CharBaseInfoRec();
    static const char* GetFilename();
    bool Read(SFileImpl* file, const char* stringBuffer);

    static int32_t GetNumColumns() {
        return 2;
    }

    static int32_t GetRowSize() {
        return 2;
    }

    static bool NeedIDAssigned() {
        return true;
    }

    int32_t GetID() const {
        return this->m_generatedID;
    }

    void SetID(int32_t id) {
        this->m_generatedID = id;
    }
};

#endif
