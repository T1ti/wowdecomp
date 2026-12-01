#ifndef WOW_SOURCE_DB_REC_CURRENCYCATEGORYREC_H
#define WOW_SOURCE_DB_REC_CURRENCYCATEGORYREC_H

#include <cstddef>
#include <cstdint>
#include "Engine/Source/Storm/H/storm.h"

class SFileImpl;

// CurrencyCategory.dbc flags; meaning unknown, the currency list sorts flagged categories last.
enum CURRENCY_CATEGORY_FLAGS : int32_t {
    CURRENCY_CATEGORY_FLAG_NONE = 0x0,
    CURRENCY_CATEGORY_FLAG_UNKNOWN_1 = 0x1,
};

class CurrencyCategoryRec {
    public:
    /* 0000 */ int32_t m_id;
    /* 0004 */ int32_t m_flags; // CURRENCY_CATEGORY_FLAGS
    /* 0008 */ const char* m_name;

    CurrencyCategoryRec();
    ~CurrencyCategoryRec();
    static const char* GetFilename();
    bool Read(SFileImpl* file, const char* stringBuffer);

    static int32_t GetNumColumns() {
        return 19;
    }

    static int32_t GetRowSize() {
        return 76;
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
