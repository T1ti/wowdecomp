#include "WoW/Source/DB/Rec/FactionTemplateRec.h"
#include "Engine/Source/BlizzardCore/SFile2-Core.h"

FactionTemplateRec::FactionTemplateRec() {
}

FactionTemplateRec::~FactionTemplateRec() {
}

// VERIFY: 82e76986 auto
// OFFSET: 0x008AF800
const char* FactionTemplateRec::GetFilename() {
    return "DBFilesClient\\FactionTemplate.dbc";
}

// VERIFY: 3723d25f manual
// OFFSET: 0x008AF810
bool FactionTemplateRec::Read(SFileImpl* file, const char* stringBuffer) {
    if (!SFileReadTyped(file, &this->m_id)
        | !SFileReadTyped(file, &this->m_faction)
        | !SFileReadTyped(file, &this->m_flags)
        | !SFileReadTyped(file, &this->m_factionGroup)
        | !SFileReadTyped(file, &this->m_friendGroup)
        | !SFileReadTyped(file, &this->m_enemyGroup)
        | !SFileReadTyped(file, &this->m_enemies)
        | !SFileReadTyped(file, &this->m_friend)) {
        return false;
    }

    return true;
}
