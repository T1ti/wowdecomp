#ifndef WOW_SOURCE_DB_REC_ITEMEXTENDEDCOSTREC_H
#define WOW_SOURCE_DB_REC_ITEMEXTENDEDCOSTREC_H

#include <cstddef>
#include <cstdint>
#include "Engine/Source/Storm/H/storm.h"

class SFileImpl;

// Required-item columns per ItemExtendedCost.dbc record (inferred name).
static const uint32_t MAX_ITEM_EXTENDED_COST_ITEMS = 5;

class ItemExtendedCostRec {
    public:
    /* 0000 */ int32_t m_id;
    /* 0004 */ int32_t m_honorPoints;
    /* 0008 */ int32_t m_arenaPoints;
    /* 000C */ int32_t m_arenaBracket;
    /* 0010 */ int32_t m_itemID [MAX_ITEM_EXTENDED_COST_ITEMS];
    /* 0024 */ int32_t m_itemCount [MAX_ITEM_EXTENDED_COST_ITEMS];
    /* 0038 */ int32_t m_requiredArenaRating;
    /* 003C */ int32_t m_itemPurchaseGroup;

    ItemExtendedCostRec();
    ~ItemExtendedCostRec();
    static const char* GetFilename();
    bool Read(SFileImpl* file, const char* stringBuffer);

    static int32_t GetNumColumns() {
        return 16;
    }

    static int32_t GetRowSize() {
        return 64;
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
