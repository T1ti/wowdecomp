#ifndef WOW_SOURCE_DB_REC_CHARSTARTOUTFITREC_H
#define WOW_SOURCE_DB_REC_CHARSTARTOUTFITREC_H

#include <cstddef>
#include <cstdint>
#include "Engine/Source/Storm/H/storm.h"

class SFileImpl;

// Inferred name: items of a CharStartOutfit.dbc record.
constexpr int32_t NUM_CHAR_START_OUTFIT_ITEMS = 24;

class CharStartOutfitRec {
    public:
    /* 0000 */ int32_t m_ID;
    /* 0004 */ int8_t m_raceID;
    /* 0005 */ int8_t m_classID;
    /* 0006 */ int8_t m_sexID;
    /* 0007 */ int8_t m_outfitID;
    /* 0008 */ int32_t m_ItemID [NUM_CHAR_START_OUTFIT_ITEMS];
    /* 0068 */ int32_t m_DisplayItemID [NUM_CHAR_START_OUTFIT_ITEMS];
    /* 00C8 */ int32_t m_InventoryType [NUM_CHAR_START_OUTFIT_ITEMS];

    CharStartOutfitRec();
    ~CharStartOutfitRec();
    static const char* GetFilename();
    bool Read(SFileImpl* file, const char* stringBuffer);

    static int32_t GetNumColumns() {
        return 77;
    }

    static int32_t GetRowSize() {
        return 296;
    }

    static bool NeedIDAssigned() {
        return false;
    }

    int32_t GetID() const {
        return this->m_ID;
    }

    void SetID(int32_t id) {
        STORM_ASSERT(0);
    }
};

#endif
