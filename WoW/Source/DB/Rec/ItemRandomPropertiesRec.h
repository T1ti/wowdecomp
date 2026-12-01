#ifndef WOW_SOURCE_DB_REC_ITEMRANDOMPROPERTIESREC_H
#define WOW_SOURCE_DB_REC_ITEMRANDOMPROPERTIESREC_H

#include <cstddef>
#include <cstdint>
#include "Engine/Source/Storm/H/storm.h"

class SFileImpl;

// Inferred name: enchantments of an ItemRandomProperties.dbc record.
constexpr int32_t NUM_ITEM_RANDOM_PROPERTY_ENCHANTMENTS = 5;

class ItemRandomPropertiesRec {
    public:
    /* 0000 */ int32_t m_id;
    /* 0004 */ const char* m_name;
    /* 0008 */ int32_t m_enchantment [NUM_ITEM_RANDOM_PROPERTY_ENCHANTMENTS];
    /* 001C */ const char* m_nameLang;

    ItemRandomPropertiesRec();
    ~ItemRandomPropertiesRec();
    static const char* GetFilename();
    bool Read(SFileImpl* file, const char* stringBuffer);

    static int32_t GetNumColumns() {
        return 24;
    }

    static int32_t GetRowSize() {
        return 96;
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
