#ifndef WOW_SOURCE_DB_REC_DURABILITYCOSTSREC_H
#define WOW_SOURCE_DB_REC_DURABILITYCOSTSREC_H

#include <cstddef>
#include <cstdint>
#include "Engine/Source/Storm/H/storm.h"

class SFileImpl;

class DurabilityCostsRec {
    public:
    enum SUBCLASS_COST_COUNTS : int32_t {
        NUM_WEAPON_SUBCLASS_COSTS = 21,
        NUM_ARMOR_SUBCLASS_COSTS = 8,
    };

    /* 0000 */ int32_t m_id;
    /* 0004 */ int32_t m_weaponSubClassCost [DurabilityCostsRec::NUM_WEAPON_SUBCLASS_COSTS];
    /* 0058 */ int32_t m_armorSubClassCost [DurabilityCostsRec::NUM_ARMOR_SUBCLASS_COSTS];

    DurabilityCostsRec();
    ~DurabilityCostsRec();
    static const char* GetFilename();
    bool Read(SFileImpl* file, const char* stringBuffer);

    static int32_t GetNumColumns() {
        return 30;
    }

    static int32_t GetRowSize() {
        return 120;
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
