#ifndef WOW_SOURCE_DB_REC_GTNPCMANACOSTSCALERREC_H
#define WOW_SOURCE_DB_REC_GTNPCMANACOSTSCALERREC_H

#include <cstddef>
#include <cstdint>
#include "Engine/Source/Storm/H/storm.h"

class SFileImpl;

class gtNPCManaCostScalerRec {
    public:
    /* 0000 */ float m_data;
    /* 0004 */ int32_t m_generatedID;

    gtNPCManaCostScalerRec();
    ~gtNPCManaCostScalerRec();
    static const char* GetFilename();
    bool Read(SFileImpl* file, const char* stringBuffer);

    static int32_t GetNumColumns() {
        return 1;
    }

    static int32_t GetRowSize() {
        return 4;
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
