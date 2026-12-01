#ifndef WOW_SOURCE_DB_REC_TALENTREC_H
#define WOW_SOURCE_DB_REC_TALENTREC_H

#include <cstddef>
#include <cstdint>
#include "Engine/Source/Storm/H/storm.h"

class SFileImpl;

// Inferred names: array lengths of TalentRec::m_spellRank and m_prereqTalent/m_prereqRank.
constexpr int32_t MAX_TALENT_RANKS = 9;
constexpr int32_t MAX_TALENT_PREREQS = 3;

// Talent.dbc flags tested by the client.
enum TALENT_FLAGS : int32_t {
    TALENT_FLAG_NONE        = 0x00000000,
    // GetTalentInfo isExceptional.
    TALENT_FLAG_EXCEPTIONAL = 0x00000001,
};

class TalentRec {
    public:
    /* 0000 */ int32_t m_id;
    /* 0004 */ int32_t m_tabID;
    /* 0008 */ int32_t m_tierID;
    /* 000C */ int32_t m_columnIndex;
    /* 0010 */ int32_t m_spellRank [MAX_TALENT_RANKS];
    /* 0034 */ int32_t m_prereqTalent [MAX_TALENT_PREREQS];
    /* 0040 */ int32_t m_prereqRank [MAX_TALENT_PREREQS];
    /* 004C */ int32_t m_flags; // TALENT_FLAGS
    /* 0050 */ int32_t m_requiredSpellID;
    /* 0054 */ int32_t m_categoryMask [2];

    TalentRec();
    ~TalentRec();
    static const char* GetFilename();
    bool Read(SFileImpl* file, const char* stringBuffer);

    static int32_t GetNumColumns() {
        return 23;
    }

    static int32_t GetRowSize() {
        return 92;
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
