#ifndef WOW_SOURCE_DB_REC_QUESTFACTIONREWARDREC_H
#define WOW_SOURCE_DB_REC_QUESTFACTIONREWARDREC_H

#include <cstddef>
#include <cstdint>
#include "Engine/Source/Storm/H/storm.h"

class SFileImpl;

// Inferred name: length of QuestFactionRewardRec::m_difficulty, indexed by the quest's reputation reward value.
constexpr int32_t NUM_QUEST_FACTION_REWARD_DIFFICULTIES = 10;

class QuestFactionRewardRec {
    public:
    /* 0000 */ int32_t m_id;
    /* 0004 */ int32_t m_difficulty [NUM_QUEST_FACTION_REWARD_DIFFICULTIES];

    QuestFactionRewardRec();
    ~QuestFactionRewardRec();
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
