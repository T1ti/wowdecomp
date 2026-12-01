#include "WoW/Source/DB/Rec/QuestXPRec.h"
#include "Engine/Source/BlizzardCore/SFile2-Core.h"

QuestXPRec::QuestXPRec() {
}

QuestXPRec::~QuestXPRec() {
}

// VERIFY: 711ec0fc auto
// OFFSET: 0x008B5300
const char* QuestXPRec::GetFilename() {
    return "DBFilesClient\\QuestXP.dbc";
}

bool QuestXPRec::Read(SFileImpl* file, const char* stringBuffer) {
    if (!SFileReadTyped(file, &this->m_id)
        | !SFileReadTyped(file, &this->m_difficulty)) {
        return false;
    }

    return true;
}
