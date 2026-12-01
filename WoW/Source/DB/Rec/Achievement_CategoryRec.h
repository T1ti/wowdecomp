#ifndef WOW_SOURCE_DB_REC_ACHIEVEMENT_CATEGORYREC_H
#define WOW_SOURCE_DB_REC_ACHIEVEMENT_CATEGORYREC_H

#include <cstddef>
#include <cstdint>
#include "Engine/Source/Storm/H/storm.h"

class SFileImpl;

// Achievement_Category.dbc rows the client tests directly.
enum ACHIEVEMENT_CATEGORY_ID : int32_t {
    // Lua-only pseudo categories: every achievement, every statistic (inferred names).
    ACHIEVEMENT_CATEGORY_ALL_STATISTICS = -2,
    ACHIEVEMENT_CATEGORY_ALL_ACHIEVEMENTS = -1,
    // Root of the statistics tree (DBC name "Statistics").
    ACHIEVEMENT_CATEGORY_STATISTICS = 1,
    // FrameXML FEAT_OF_STRENGTH_ID.
    ACHIEVEMENT_CATEGORY_FEATS_OF_STRENGTH = 81,
};

class Achievement_CategoryRec {
    public:
    /* 0000 */ int32_t m_id;
    /* 0004 */ int32_t m_parent;
    /* 0008 */ const char* m_name;
    /* 000C */ int32_t m_uiOrder;

    Achievement_CategoryRec();
    ~Achievement_CategoryRec();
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
