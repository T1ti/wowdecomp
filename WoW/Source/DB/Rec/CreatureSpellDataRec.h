#ifndef WOW_SOURCE_DB_REC_CREATURESPELLDATAREC_H
#define WOW_SOURCE_DB_REC_CREATURESPELLDATAREC_H

#include <cstddef>
#include <cstdint>
#include "Engine/Source/Storm/H/storm.h"

class SFileImpl;

// Inferred name: spells of a CreatureSpellData.dbc record.
constexpr int32_t NUM_CREATURE_SPELL_DATA_SPELLS = 4;

class CreatureSpellDataRec {
    public:
    /* 0000 */ int32_t m_id;
    /* 0004 */ int32_t m_spells [NUM_CREATURE_SPELL_DATA_SPELLS];
    /* 0014 */ int32_t m_availability [NUM_CREATURE_SPELL_DATA_SPELLS];

    CreatureSpellDataRec();
    ~CreatureSpellDataRec();
    static const char* GetFilename();
    bool Read(SFileImpl* file, const char* stringBuffer);

    static int32_t GetNumColumns() {
        return 9;
    }

    static int32_t GetRowSize() {
        return 36;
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
