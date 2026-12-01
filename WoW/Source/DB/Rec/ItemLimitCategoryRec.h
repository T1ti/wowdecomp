#ifndef WOW_SOURCE_DB_REC_ITEMLIMITCATEGORYREC_H
#define WOW_SOURCE_DB_REC_ITEMLIMITCATEGORYREC_H

#include <cstddef>
#include <cstdint>
#include "Engine/Source/Storm/H/storm.h"

class SFileImpl;

// ItemLimitCategory.dbc flags tested by the client.
enum ITEM_LIMIT_CATEGORY_FLAGS : int32_t {
    ITEM_LIMIT_CATEGORY_FLAG_NONE     = 0x00000000,
    // Tooltip uses ITEM_LIMIT_CATEGORY_MULTIPLE instead of ITEM_LIMIT_CATEGORY.
    ITEM_LIMIT_CATEGORY_FLAG_MULTIPLE = 0x00000001,
};

class ItemLimitCategoryRec {
    public:
    /* 0000 */ int32_t m_id;
    /* 0004 */ const char* m_name;
    /* 0008 */ int32_t m_quantity;
    /* 000C */ int32_t m_flags; // ITEM_LIMIT_CATEGORY_FLAGS

    ItemLimitCategoryRec();
    ~ItemLimitCategoryRec();
    static const char* GetFilename();
    bool Read(SFileImpl* file, const char* stringBuffer);

    static int32_t GetNumColumns() {
        return 20;
    }

    static int32_t GetRowSize() {
        return 80;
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
