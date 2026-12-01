#include "WoW/Source/DB/Rec/PvpDifficultyRec.h"
#include "Engine/Source/BlizzardCore/SFile2-Core.h"

PvpDifficultyRec::PvpDifficultyRec() {
}

PvpDifficultyRec::~PvpDifficultyRec() {
}

// VERIFY: c1e53e13 auto
// OFFSET: 0x008B51F0
const char* PvpDifficultyRec::GetFilename() {
    return "DBFilesClient\\PvpDifficulty.dbc";
}

bool PvpDifficultyRec::Read(SFileImpl* file, const char* stringBuffer) {
    if (!SFileReadTyped(file, &this->m_id)
        | !SFileReadTyped(file, &this->m_mapID)
        | !SFileReadTyped(file, &this->m_rangeIndex)
        | !SFileReadTyped(file, &this->m_minLevel)
        | !SFileReadTyped(file, &this->m_maxLevel)
        | !SFileReadTyped(file, &this->m_difficulty)) {
        return false;
    }

    return true;
}
