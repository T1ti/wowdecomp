#ifndef WOW_SOURCE_DB_REC_CFG_CATEGORIESREC_H
#define WOW_SOURCE_DB_REC_CFG_CATEGORIESREC_H

#include <cstddef>
#include <cstdint>
#include "Engine/Source/Storm/H/storm.h"

class SFileImpl;

// Cfg_Categories.dbc flags tested by the client.
enum CFG_CATEGORY_FLAGS : int32_t {
    CFG_CATEGORY_FLAG_NONE       = 0x00000000,
    // Is(Invalid)TournamentRealmCategory.
    CFG_CATEGORY_FLAG_TOURNAMENT = 0x00000001,
};

class Cfg_CategoriesRec {
    public:
    /* 0000 */ int32_t m_id;
    /* 0004 */ int32_t m_localeMask;
    /* 0008 */ int32_t m_createCharsetMask;
    /* 000C */ int32_t m_flags; // CFG_CATEGORY_FLAGS
    /* 0010 */ const char* m_name;

    Cfg_CategoriesRec();
    ~Cfg_CategoriesRec();
    static const char* GetFilename();
    bool Read(SFileImpl* file, const char* stringBuffer);

    static int32_t GetNumColumns() {
        return 21;
    }

    static int32_t GetRowSize() {
        return 84;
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
