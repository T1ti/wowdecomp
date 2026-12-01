#ifndef WOW_SOURCE_DB_REC_SKILLLINEREC_H
#define WOW_SOURCE_DB_REC_SKILLLINEREC_H

#include <cstddef>
#include <cstdint>
#include "Engine/Source/Storm/H/storm.h"
#include <windows.h>

class SFileImpl;

// SkillLineCategory.dbc rows the client tests directly.
enum SKILL_LINE_CATEGORY_ID : int32_t {
    SKILL_LINE_CATEGORY_SECONDARY_SKILLS = 9,
    SKILL_LINE_CATEGORY_PROFESSIONS = 11,
};

// SkillLine.dbc rows the client tests directly, named after m_displayName_lang.
enum SKILL_LINE_ID : int32_t {
    SKILL_LINE_COMPANIONS = 778,
};

class SkillLineRec {
    public:
    /* 0000 */ int32_t m_ID;
    /* 0004 */ int32_t m_categoryID;
    /* 0008 */ int32_t m_skillCostsID;
    /* 000C */ const char* m_displayName_lang;
    /* 0010 */ const char* m_description;
    /* 0014 */ int32_t m_spellIconID;
    /* 0018 */ const char* m_alternateVerb;
    /* 001C */ BOOL m_canLink;

    SkillLineRec();
    ~SkillLineRec();
    static const char* GetFilename();
    bool Read(SFileImpl* file, const char* stringBuffer);

    static int32_t GetNumColumns() {
        return 56;
    }

    static int32_t GetRowSize() {
        return 224;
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
