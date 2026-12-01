#ifndef WOW_SOURCE_DB_REC_SPELLFOCUSOBJECTREC_H
#define WOW_SOURCE_DB_REC_SPELLFOCUSOBJECTREC_H

#include <cstddef>
#include <cstdint>
#include "Engine/Source/Storm/H/storm.h"

class SFileImpl;

class SpellFocusObjectRec {
    public:
    /* 0000 */ int32_t m_ID;
    /* 0004 */ const char* m_name_lang;

    SpellFocusObjectRec();
    ~SpellFocusObjectRec();
    static const char* GetFilename();
    bool Read(SFileImpl* file, const char* stringBuffer);

    static int32_t GetNumColumns() {
        return 18;
    }

    static int32_t GetRowSize() {
        return 72;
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
