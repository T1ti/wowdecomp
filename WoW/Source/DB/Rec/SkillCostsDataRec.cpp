#include "WoW/Source/DB/Rec/SkillCostsDataRec.h"
#include "Engine/Source/BlizzardCore/SFile2-Core.h"

SkillCostsDataRec::SkillCostsDataRec() {
}

SkillCostsDataRec::~SkillCostsDataRec() {
}

// VERIFY: 8003133c auto
// OFFSET: 0x008B5C70
const char* SkillCostsDataRec::GetFilename() {
    return "DBFilesClient\\SkillCostsData.dbc";
}

// VERIFY: 7e08b63b manual
// OFFSET: 0x008B5C80
bool SkillCostsDataRec::Read(SFileImpl* file, const char* stringBuffer) {
    if (!SFileReadTyped(file, &this->m_id)
        | !SFileReadTyped(file, &this->m_skillCostsID)
        | !SFileReadTyped(file, &this->m_cost)) {
        return false;
    }

    return true;
}
