#ifndef WOW_SOURCE_DB_REC_CREATUREFAMILYREC_H
#define WOW_SOURCE_DB_REC_CREATUREFAMILYREC_H

#include <cstddef>
#include <cstdint>
#include "Engine/Source/Storm/H/storm.h"

class SFileImpl;

// Inferred name: skill lines of a CreatureFamily.dbc record.
constexpr int32_t NUM_CREATURE_FAMILY_SKILL_LINES = 2;

class CreatureFamilyRec {
    public:
    /* 0000 */ int32_t m_id;
    /* 0004 */ float m_minScale;
    /* 0008 */ int32_t m_minScaleLevel;
    /* 000C */ float m_maxScale;
    /* 0010 */ int32_t m_maxScaleLevel;
    /* 0014 */ int32_t m_skillLine [NUM_CREATURE_FAMILY_SKILL_LINES];
    /* 001C */ int32_t m_petFoodMask;
    /* 0020 */ int32_t m_petTalentType;
    /* 0024 */ int32_t m_categoryEnumID;
    /* 0028 */ const char* m_name;
    /* 002C */ const char* m_iconFile;

    CreatureFamilyRec();
    ~CreatureFamilyRec();
    static const char* GetFilename();
    bool Read(SFileImpl* file, const char* stringBuffer);

    static int32_t GetNumColumns() {
        return 28;
    }

    static int32_t GetRowSize() {
        return 112;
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
