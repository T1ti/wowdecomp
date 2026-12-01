#include "WoW/Source/DB/Rec/QuestFactionRewardRec.h"
#include "Engine/Source/BlizzardCore/SFile2-Core.h"

QuestFactionRewardRec::QuestFactionRewardRec() {
}

QuestFactionRewardRec::~QuestFactionRewardRec() {
}

// VERIFY: 7c550fa2 auto
// OFFSET: 0x008B52D0
const char* QuestFactionRewardRec::GetFilename() {
    return "DBFilesClient\\QuestFactionReward.dbc";
}

bool QuestFactionRewardRec::Read(SFileImpl* file, const char* stringBuffer) {
    if (!SFileReadTyped(file, &this->m_id)
        | !SFileReadTyped(file, &this->m_difficulty)) {
        return false;
    }

    return true;
}
