#ifndef WOW_SOURCE_DB_REC_PAPERDOLLITEMFRAMEREC_H
#define WOW_SOURCE_DB_REC_PAPERDOLLITEMFRAMEREC_H

#include <cstddef>
#include <cstdint>
#include "Engine/Source/Storm/H/storm.h"

class SFileImpl;

class PaperDollItemFrameRec {
    public:
    /* 0000 */ const char* m_ItemButtonName;
    /* 0004 */ const char* m_SlotIcon;
    /* 0008 */ int32_t m_SlotNumber;
    /* 000C */ int32_t m_generatedID;

    PaperDollItemFrameRec();
    ~PaperDollItemFrameRec();
    static const char* GetFilename();
    bool Read(SFileImpl* file, const char* stringBuffer);

    static int32_t GetNumColumns() {
        return 3;
    }

    static int32_t GetRowSize() {
        return 12;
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
