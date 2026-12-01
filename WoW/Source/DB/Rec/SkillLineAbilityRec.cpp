#include "WoW/Source/DB/Rec/SkillLineAbilityRec.h"
#include "Engine/Source/BlizzardCore/SFile2-Core.h"

SkillLineAbilityRec::SkillLineAbilityRec() {
}

SkillLineAbilityRec::~SkillLineAbilityRec() {
}

// VERIFY: b9a78b7b auto
// OFFSET: 0x008B5CF0
const char* SkillLineAbilityRec::GetFilename() {
    return "DBFilesClient\\SkillLineAbility.dbc";
}

// VERIFY: f02255bf auto
// OFFSET: 0x008B5D00
bool SkillLineAbilityRec::Read(SFileImpl* file, const char* stringBuffer) {
    if (!SFileReadTyped(file, &this->m_id)
        | !SFileReadTyped(file, &this->m_skillLine)
        | !SFileReadTyped(file, &this->m_spell)
        | !SFileReadTyped(file, &this->m_raceMask)
        | !SFileReadTyped(file, &this->m_classMask)
        | !SFileReadTyped(file, &this->m_excludeRace)
        | !SFileReadTyped(file, &this->m_excludeClass)
        | !SFileReadTyped(file, &this->m_minSkillLineRank)
        | !SFileReadTyped(file, &this->m_supercededBySpell)
        | !SFileReadTyped(file, &this->m_acquireMethod)
        | !SFileReadTyped(file, &this->m_trivialSkillLineRankHigh)
        | !SFileReadTyped(file, &this->m_trivialSkillLineRankLow)
        | !SFileReadTyped(file, &this->m_characterPoints)) {
        return false;
    }

    return true;
}
