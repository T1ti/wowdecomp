#ifndef WOW_SOURCE_DB_REC_FACTIONREC_H
#define WOW_SOURCE_DB_REC_FACTIONREC_H

#include <cstddef>
#include <cstdint>
#include "Engine/Source/Storm/H/storm.h"

class SFileImpl;

// Inferred name: race/class reputation entries of a Faction.dbc record.
constexpr int32_t NUM_FACTION_REPUTATION_ENTRIES = 4;

class FactionRec {
    public:
    /* 0000 */ int32_t m_ID;
    /* 0004 */ int32_t m_reputationIndex;
    /* 0008 */ int32_t m_reputationRaceMask [NUM_FACTION_REPUTATION_ENTRIES];
    /* 0018 */ int32_t m_reputationClassMask [NUM_FACTION_REPUTATION_ENTRIES];
    /* 0028 */ int32_t m_reputationBase [NUM_FACTION_REPUTATION_ENTRIES];
    /* 0038 */ int32_t m_reputationFlags [NUM_FACTION_REPUTATION_ENTRIES]; // FACTION_FLAGS
    /* 0048 */ int32_t m_parentFactionID;
    /* 004C */ float m_parentFactionMod [2];
    /* 0054 */ int32_t m_parentFactionCap [2];
    /* 005C */ const char* m_name_lang;
    /* 0060 */ const char* m_description;

    FactionRec();
    ~FactionRec();
    static const char* GetFilename();
    bool Read(SFileImpl* file, const char* stringBuffer);

    static int32_t GetNumColumns() {
        return 57;
    }

    static int32_t GetRowSize() {
        return 228;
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
