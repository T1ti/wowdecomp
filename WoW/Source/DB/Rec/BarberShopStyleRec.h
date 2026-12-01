#ifndef WOW_SOURCE_DB_REC_BARBERSHOPSTYLEREC_H
#define WOW_SOURCE_DB_REC_BARBERSHOPSTYLEREC_H

#include <cstddef>
#include <cstdint>
#include "Engine/Source/Storm/H/storm.h"

class SFileImpl;

// BarberShopStyle.dbc m_type, also the CGBarberShop selector index (GetBarberShopInfo
// type - 1). Hair color has no style records (inferred names).
enum BARBER_SHOP_STYLE_TYPE : int32_t {
    BARBER_SHOP_HAIR_STYLE  = 0,
    BARBER_SHOP_HAIR_COLOR  = 1,
    BARBER_SHOP_FACIAL_HAIR = 2,
    BARBER_SHOP_SKIN_COLOR  = 3,
    NUM_BARBER_SHOP_STYLE_TYPES = 4,
};

class BarberShopStyleRec {
    public:
    /* 0000 */ int32_t m_id;
    /* 0004 */ int32_t m_type; // ENUM BARBER_SHOP_STYLE_TYPE
    /* 0008 */ const char* m_displayName;
    /* 000C */ const char* m_description;
    /* 0010 */ float m_costModifier;
    /* 0014 */ int32_t m_race;
    /* 0018 */ int32_t m_sex;
    /* 001C */ int32_t m_data;

    BarberShopStyleRec();
    ~BarberShopStyleRec();
    static const char* GetFilename();
    bool Read(SFileImpl* file, const char* stringBuffer);

    static int32_t GetNumColumns() {
        return 40;
    }

    static int32_t GetRowSize() {
        return 160;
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
