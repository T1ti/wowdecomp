#include "WoW/Source/DB/Rec/ItemRandomPropertiesRec.h"
#include "Engine/Source/BlizzardCore/SFile2-Core.h"
#include "WoW/Source/Client.h"

ItemRandomPropertiesRec::ItemRandomPropertiesRec() {
}

ItemRandomPropertiesRec::~ItemRandomPropertiesRec() {
}

// VERIFY: 16babe00 auto
// OFFSET: 0x008B0700
const char* ItemRandomPropertiesRec::GetFilename() {
    return "DBFilesClient\\ItemRandomProperties.dbc";
}

// VERIFY: c93210f0 auto
// OFFSET: 0x008B0710
bool ItemRandomPropertiesRec::Read(SFileImpl* file, const char* stringBuffer) {
    uint32_t tempnameIndices[1];
    uint32_t tempnameLang_langIndices[16];
    uint32_t tempnameLang_flag;

    if (!SFileReadTyped(file, &this->m_id)
        | !SFileReadTyped(file, &tempnameIndices[0])
        | !SFileReadTyped(file, &this->m_enchantment)
        | !SFileReadTyped(file, &tempnameLang_langIndices[0])
        | !SFileReadTyped(file, &tempnameLang_langIndices[1])
        | !SFileReadTyped(file, &tempnameLang_langIndices[2])
        | !SFileReadTyped(file, &tempnameLang_langIndices[3])
        | !SFileReadTyped(file, &tempnameLang_langIndices[4])
        | !SFileReadTyped(file, &tempnameLang_langIndices[5])
        | !SFileReadTyped(file, &tempnameLang_langIndices[6])
        | !SFileReadTyped(file, &tempnameLang_langIndices[7])
        | !SFileReadTyped(file, &tempnameLang_langIndices[8])
        | !SFileReadTyped(file, &tempnameLang_langIndices[9])
        | !SFileReadTyped(file, &tempnameLang_langIndices[10])
        | !SFileReadTyped(file, &tempnameLang_langIndices[11])
        | !SFileReadTyped(file, &tempnameLang_langIndices[12])
        | !SFileReadTyped(file, &tempnameLang_langIndices[13])
        | !SFileReadTyped(file, &tempnameLang_langIndices[14])
        | !SFileReadTyped(file, &tempnameLang_langIndices[15])
        | !SFileReadTyped(file, &tempnameLang_flag)) {
        return false;
    }

    if (stringBuffer) {
        this->m_name = &stringBuffer[tempnameIndices[0]];
        this->m_nameLang = &stringBuffer[tempnameLang_langIndices[s_locale]];
    } else {
        this->m_name = "";
        this->m_nameLang = "";
    }

    return true;
}
