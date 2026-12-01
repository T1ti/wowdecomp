#ifndef WOW_SOURCE_DB_REC_ITEMSETREC_H
#define WOW_SOURCE_DB_REC_ITEMSETREC_H

#include <cstddef>
#include <cstdint>
#include "Engine/Source/Storm/H/storm.h"

class SFileImpl;

// Inferred name: set bonus spells of an ItemSet.dbc record.
constexpr int32_t NUM_ITEM_SET_SPELLS = 8;

// Inferred name: items of an ItemSet.dbc record.
constexpr int32_t NUM_ITEM_SET_ITEMS = 17;

class ItemSetRec {
    public:
    /* 0000 */ int32_t m_id;
    /* 0004 */ const char* m_name;
    /* 0008 */ int32_t m_itemID [NUM_ITEM_SET_ITEMS];
    /* 004C */ int32_t m_setSpellID [NUM_ITEM_SET_SPELLS];
    /* 006C */ int32_t m_setThreshold [NUM_ITEM_SET_SPELLS];
    /* 008C */ int32_t m_requiredSkill;
    /* 0090 */ int32_t m_requiredSkillRank;

    ItemSetRec();
    ~ItemSetRec();
    static const char* GetFilename();
    bool Read(SFileImpl* file, const char* stringBuffer);

    static int32_t GetNumColumns() {
        return 53;
    }

    static int32_t GetRowSize() {
        return 212;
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
