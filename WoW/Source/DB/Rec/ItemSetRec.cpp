#include "WoW/Source/DB/Rec/ItemSetRec.h"
#include "Engine/Source/BlizzardCore/SFile2-Core.h"
#include "WoW/Source/Client.h"

ItemSetRec::ItemSetRec() {
}

ItemSetRec::~ItemSetRec() {
}

// VERIFY: ac07651e auto
// OFFSET: 0x008B0CE0
const char* ItemSetRec::GetFilename() {
    return "DBFilesClient\\ItemSet.dbc";
}

// VERIFY: 32af12ad auto
// OFFSET: 0x008B0CF0
bool ItemSetRec::Read(SFileImpl* file, const char* stringBuffer) {
    uint32_t tempname_langIndices[16];
    uint32_t tempname_flag;

    if (!SFileReadTyped(file, &this->m_id)
        | !SFileReadTyped(file, &tempname_langIndices[0])
        | !SFileReadTyped(file, &tempname_langIndices[1])
        | !SFileReadTyped(file, &tempname_langIndices[2])
        | !SFileReadTyped(file, &tempname_langIndices[3])
        | !SFileReadTyped(file, &tempname_langIndices[4])
        | !SFileReadTyped(file, &tempname_langIndices[5])
        | !SFileReadTyped(file, &tempname_langIndices[6])
        | !SFileReadTyped(file, &tempname_langIndices[7])
        | !SFileReadTyped(file, &tempname_langIndices[8])
        | !SFileReadTyped(file, &tempname_langIndices[9])
        | !SFileReadTyped(file, &tempname_langIndices[10])
        | !SFileReadTyped(file, &tempname_langIndices[11])
        | !SFileReadTyped(file, &tempname_langIndices[12])
        | !SFileReadTyped(file, &tempname_langIndices[13])
        | !SFileReadTyped(file, &tempname_langIndices[14])
        | !SFileReadTyped(file, &tempname_langIndices[15])
        | !SFileReadTyped(file, &tempname_flag)
        | !SFileReadTyped(file, &this->m_itemID)
        | !SFileReadTyped(file, &this->m_setSpellID)
        | !SFileReadTyped(file, &this->m_setThreshold)
        | !SFileReadTyped(file, &this->m_requiredSkill)
        | !SFileReadTyped(file, &this->m_requiredSkillRank)) {
        return false;
    }

    if (stringBuffer) {
        this->m_name = &stringBuffer[tempname_langIndices[s_locale]];
    } else {
        this->m_name = "";
    }

    return true;
}
