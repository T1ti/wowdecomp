#ifndef WOW_SOURCE_DB_REC_SPELLRUNECOSTREC_H
#define WOW_SOURCE_DB_REC_SPELLRUNECOSTREC_H

#include <cstddef>
#include <cstdint>
#include "Engine/Source/Storm/H/storm.h"

class SFileImpl;

class SpellRuneCostRec {
    public:
    /* 0000 */ int32_t m_id;
    /* 0004 */ int32_t m_blood;
    /* 0008 */ int32_t m_unholy;
    /* 000C */ int32_t m_frost;
    /* 0010 */ int32_t m_runicPower;

    SpellRuneCostRec();
    ~SpellRuneCostRec();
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
