#include "WoW/Source/DB/Rec/SpellDispelTypeRec.h"
#include "Engine/Source/BlizzardCore/SFile2-Core.h"
#include "WoW/Source/Client.h"

SpellDispelTypeRec::SpellDispelTypeRec() {
}

SpellDispelTypeRec::~SpellDispelTypeRec() {
}

// VERIFY: abfe25a8 auto
// OFFSET: 0x008B7A80
const char* SpellDispelTypeRec::GetFilename() {
    return "DBFilesClient\\SpellDispelType.dbc";
}

// VERIFY: a55a7002 auto
// OFFSET: 0x008B7A90
bool SpellDispelTypeRec::Read(SFileImpl* file, const char* stringBuffer) {
    uint32_t tempname_langIndices[16];
    uint32_t tempname_flag;
    uint32_t tempinternalNameIndices[1];

    if (!SFileReadTyped(file, &this->m_ID)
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
        | !SFileReadTyped(file, &this->m_mask)
        | !SFileReadTyped(file, &this->m_immunityPossible)
        | !SFileReadTyped(file, &tempinternalNameIndices[0])) {
        return false;
    }

    if (stringBuffer) {
        this->m_name_lang = &stringBuffer[tempname_langIndices[s_locale]];
        this->m_internalName = &stringBuffer[tempinternalNameIndices[0]];
    } else {
        this->m_name_lang = "";
        this->m_internalName = "";
    }

    return true;
}
