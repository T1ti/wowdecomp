#ifndef WOW_SOURCE_DB_REC_UNITBLOODREC_H
#define WOW_SOURCE_DB_REC_UNITBLOODREC_H

#include <cstddef>
#include <cstdint>
#include "Engine/Source/Storm/H/storm.h"

class SFileImpl;

// Inferred name: ground blood textures of a UnitBlood.dbc record.
constexpr int32_t NUM_UNIT_BLOOD_GROUND_BLOOD = 5;

class UnitBloodRec {
    public:
    /* 0000 */ int32_t m_id;
    /* 0004 */ int32_t m_combatBloodSpurtFront [2];
    /* 000C */ int32_t m_combatBloodSpurtBack [2];
    /* 0014 */ const char* m_groundBlood [NUM_UNIT_BLOOD_GROUND_BLOOD];

    UnitBloodRec();
    ~UnitBloodRec();
    static const char* GetFilename();
    bool Read(SFileImpl* file, const char* stringBuffer);

    static int32_t GetNumColumns() {
        return 10;
    }

    static int32_t GetRowSize() {
        return 40;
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
