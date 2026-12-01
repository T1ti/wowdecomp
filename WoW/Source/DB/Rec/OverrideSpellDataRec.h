#ifndef WOW_SOURCE_DB_REC_OVERRIDESPELLDATAREC_H
#define WOW_SOURCE_DB_REC_OVERRIDESPELLDATAREC_H

#include <cstddef>
#include <cstdint>
#include "Engine/Source/Storm/H/storm.h"

class SFileImpl;

// Permissions that remain available while an OverrideSpellData record is active.
enum OVERRIDE_SPELL_DATA_FLAGS : int32_t {
    OVERRIDE_SPELL_DATA_FLAG_ALLOW_ITEMS = 0x1,
    // Native action-bar validation gates both attack and ranged-attack actions.
    OVERRIDE_SPELL_DATA_FLAG_ALLOW_ATTACKS = 0x2,
    OVERRIDE_SPELL_DATA_FLAG_ALLOW_NON_OVERRIDE_SPELLS = 0x4,
};

// Spell columns per OverrideSpellData.dbc record.
static const uint32_t MAX_OVERRIDE_SPELLS = 10;

class OverrideSpellDataRec {
    public:
    /* 0000 */ int32_t m_id;
    /* 0004 */ int32_t m_spells [MAX_OVERRIDE_SPELLS];
    /* 002C */ int32_t m_flags;

    OverrideSpellDataRec();
    ~OverrideSpellDataRec();
    static const char* GetFilename();
    bool Read(SFileImpl* file, const char* stringBuffer);

    static int32_t GetNumColumns() {
        return 12;
    }

    static int32_t GetRowSize() {
        return 48;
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
