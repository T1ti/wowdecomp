#ifndef WOW_SOURCE_DB_REC_PETPERSONALITYREC_H
#define WOW_SOURCE_DB_REC_PETPERSONALITYREC_H

#include <cstddef>
#include <cstdint>
#include "Engine/Source/Storm/H/storm.h"

class SFileImpl;

// PetPersonality.dbc record IDs the client selects directly, named from their m_name.
enum PET_PERSONALITY_ID : int32_t {
    PET_PERSONALITY_ID_STANDARD = 1, // "Personality: Standard"
};

class PetPersonalityRec {
    public:
    /* 0000 */ int32_t m_id;
    /* 0004 */ const char* m_name;
    /* 0008 */ int32_t m_happinessThreshold [3];
    /* 0014 */ float m_happinessDamage [3];

    PetPersonalityRec();
    ~PetPersonalityRec();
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
