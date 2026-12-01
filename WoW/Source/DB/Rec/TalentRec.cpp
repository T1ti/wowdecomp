#include "WoW/Source/DB/Rec/TalentRec.h"
#include "Engine/Source/BlizzardCore/SFile2-Core.h"

TalentRec::TalentRec() {
}

TalentRec::~TalentRec() {
}

// VERIFY: 778355fb auto
// OFFSET: 0x008B9960
const char* TalentRec::GetFilename() {
    return "DBFilesClient\\Talent.dbc";
}

// VERIFY: e8abb218 auto
// OFFSET: 0x008B9970
bool TalentRec::Read(SFileImpl* file, const char* stringBuffer) {
    if (!SFileReadTyped(file, &this->m_id)
        | !SFileReadTyped(file, &this->m_tabID)
        | !SFileReadTyped(file, &this->m_tierID)
        | !SFileReadTyped(file, &this->m_columnIndex)
        | !SFileReadTyped(file, &this->m_spellRank)
        | !SFileReadTyped(file, &this->m_prereqTalent)
        | !SFileReadTyped(file, &this->m_prereqRank)
        | !SFileReadTyped(file, &this->m_flags)
        | !SFileReadTyped(file, &this->m_requiredSpellID)
        | !SFileReadTyped(file, &this->m_categoryMask)) {
        return false;
    }

    return true;
}
