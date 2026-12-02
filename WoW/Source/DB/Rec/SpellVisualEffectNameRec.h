#ifndef WOW_SOURCE_DB_REC_SPELLVISUALEFFECTNAMEREC_H
#define WOW_SOURCE_DB_REC_SPELLVISUALEFFECTNAMEREC_H

#include <cstddef>
#include <cstdint>
#include "Engine/Source/Storm/H/storm.h"

class SFileImpl;

class SpellVisualEffectNameRec {
    public:
    /* 0000 */ int32_t m_ID;
    /* 0004 */ const char* m_name;
    /* 0008 */ const char* m_fileName; // max 259 bytes: strcpy into a 260-byte path
    /* 000C */ float m_areaEffectSize;
    /* 0010 */ float m_scale;
    /* 0014 */ float m_minAllowedScale;
    /* 0018 */ float m_maxAllowedScale;

    SpellVisualEffectNameRec();
    ~SpellVisualEffectNameRec();
    static const char* GetFilename();
    bool Read(SFileImpl* file, const char* stringBuffer);

    static int32_t GetNumColumns() {
        return 7;
    }

    static int32_t GetRowSize() {
        return 28;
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
