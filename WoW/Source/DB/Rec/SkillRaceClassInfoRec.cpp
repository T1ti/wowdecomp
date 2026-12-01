#include "WoW/Source/DB/Rec/SkillRaceClassInfoRec.h"
#include "Engine/Source/BlizzardCore/SFile2-Core.h"

SkillRaceClassInfoRec::SkillRaceClassInfoRec() {
}

SkillRaceClassInfoRec::~SkillRaceClassInfoRec() {
}

// VERIFY: a651a663 auto
// OFFSET: 0x008B6730
const char* SkillRaceClassInfoRec::GetFilename() {
    return "DBFilesClient\\SkillRaceClassInfo.dbc";
}

bool SkillRaceClassInfoRec::Read(SFileImpl* file, const char* stringBuffer) {
    if (!SFileReadTyped(file, &this->m_id)
        | !SFileReadTyped(file, &this->m_skillID)
        | !SFileReadTyped(file, &this->m_raceMask)
        | !SFileReadTyped(file, &this->m_classMask)
        | !SFileReadTyped(file, &this->m_flags)
        | !SFileReadTyped(file, &this->m_minLevel)
        | !SFileReadTyped(file, &this->m_skillTierID)
        | !SFileReadTyped(file, &this->m_skillCostIndex)) {
        return false;
    }

    return true;
}
