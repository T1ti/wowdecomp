#include "WoW/Source/DB/Rec/SpellDifficultyRec.h"
#include "Engine/Source/BlizzardCore/SFile2-Core.h"

SpellDifficultyRec::SpellDifficultyRec() {
}

SpellDifficultyRec::~SpellDifficultyRec() {
}

// VERIFY: c498320d auto
// OFFSET: 0x008B7A70
const char* SpellDifficultyRec::GetFilename() {
    return "DBFilesClient\\SpellDifficulty.dbc";
}

bool SpellDifficultyRec::Read(SFileImpl* file, const char* stringBuffer) {
    if (!SFileReadTyped(file, &this->m_id)
        | !SFileReadTyped(file, &this->m_difficultySpellID)) {
        return false;
    }

    return true;
}
