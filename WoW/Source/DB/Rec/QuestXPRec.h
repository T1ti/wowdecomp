#ifndef WOW_SOURCE_DB_REC_QUESTXPREC_H
#define WOW_SOURCE_DB_REC_QUESTXPREC_H

#include <cstddef>
#include <cstdint>
#include "Engine/Source/Storm/H/storm.h"

class SFileImpl;

// Inferred name: difficulty columns of a QuestXP.dbc record.
constexpr int32_t NUM_QUEST_XP_DIFFICULTIES = 10;

class QuestXPRec {
    public:
    /* 0000 */ int32_t m_id;
    /* 0004 */ int32_t m_difficulty [NUM_QUEST_XP_DIFFICULTIES];

    QuestXPRec();
    ~QuestXPRec();
    static const char* GetFilename();
    bool Read(SFileImpl* file, const char* stringBuffer);

    static int32_t GetNumColumns() {
        return 11;
    }

    static int32_t GetRowSize() {
        return 44;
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
