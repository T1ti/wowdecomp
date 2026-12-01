#ifndef WOW_SOURCE_DB_REC_SPELLICONREC_H
#define WOW_SOURCE_DB_REC_SPELLICONREC_H

#include <cstddef>
#include <cstdint>
#include "Engine/Source/Storm/H/storm.h"

class SFileImpl;

// SpellIcon.dbc record IDs the client selects directly, named from their texture file.
enum SPELL_ICON_ID : int32_t {
    SPELL_ICON_ID_SACRIFICIAL_SHIELD = 693, // "Interface\Icons\Spell_Shadow_SacrificialShield"
};

class SpellIconRec {
    public:
    /* 0000 */ int32_t m_id;
    /* 0004 */ const char* m_textureFilename;

    SpellIconRec();
    ~SpellIconRec();
    static const char* GetFilename();
    bool Read(SFileImpl* file, const char* stringBuffer);

    static int32_t GetNumColumns() {
        return 2;
    }

    static int32_t GetRowSize() {
        return 8;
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
