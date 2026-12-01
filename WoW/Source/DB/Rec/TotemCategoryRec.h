#ifndef WOW_SOURCE_DB_REC_TOTEMCATEGORYREC_H
#define WOW_SOURCE_DB_REC_TOTEMCATEGORYREC_H

#include <cstddef>
#include <cstdint>
#include "Engine/Source/Storm/H/storm.h"

class SFileImpl;

// TotemCategory.dbc row IDs the client hardcodes; names inferred from the 3.3.5 row names.
enum TOTEM_CATEGORY_ID : int32_t {
    TOTEM_CATEGORY_EARTH_TOTEM = 2,
    TOTEM_CATEGORY_AIR_TOTEM = 3,
    TOTEM_CATEGORY_FIRE_TOTEM = 4,
    TOTEM_CATEGORY_WATER_TOTEM = 5,
    TOTEM_CATEGORY_MASTER_TOTEM = 21,
};

class TotemCategoryRec {
    public:
    /* 0000 */ int32_t m_id;
    /* 0004 */ const char* m_name;
    /* 0008 */ int32_t m_totemCategoryType;
    /* 000C */ int32_t m_totemCategoryMask;

    TotemCategoryRec();
    ~TotemCategoryRec();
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
