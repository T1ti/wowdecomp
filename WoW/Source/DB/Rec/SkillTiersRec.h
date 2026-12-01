#ifndef WOW_SOURCE_DB_REC_SKILLTIERSREC_H
#define WOW_SOURCE_DB_REC_SKILLTIERSREC_H

#include <cstddef>
#include <cstdint>
#include "Engine/Source/Storm/H/storm.h"

class SFileImpl;

// Inferred name: tiers of a SkillTiers.dbc record.
constexpr int32_t NUM_SKILL_TIERS = 16;

class SkillTiersRec {
    public:
    /* 0000 */ int32_t m_id;
    /* 0004 */ int32_t m_cost [NUM_SKILL_TIERS];
    /* 0044 */ int32_t m_value [NUM_SKILL_TIERS];

    SkillTiersRec();
    ~SkillTiersRec();
    static const char* GetFilename();
    bool Read(SFileImpl* file, const char* stringBuffer);

    static int32_t GetNumColumns() {
        return 33;
    }

    static int32_t GetRowSize() {
        return 132;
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
