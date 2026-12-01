#include "WoW/Source/DB/Rec/SkillTiersRec.h"
#include "Engine/Source/BlizzardCore/SFile2-Core.h"

SkillTiersRec::SkillTiersRec() {
}

SkillTiersRec::~SkillTiersRec() {
}

// VERIFY: b72ff1c5 auto
// OFFSET: 0x008B6740
const char* SkillTiersRec::GetFilename() {
    return "DBFilesClient\\SkillTiers.dbc";
}

// VERIFY: 4ec6b928 manual
// OFFSET: 0x008B6750
bool SkillTiersRec::Read(SFileImpl* file, const char* stringBuffer) {
    if (!SFileReadTyped(file, &this->m_id)
        | !SFileReadTyped(file, &this->m_cost)
        | !SFileReadTyped(file, &this->m_value)) {
        return false;
    }

    return true;
}
