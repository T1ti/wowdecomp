#include "WoW/Source/DB/Rec/ItemRandomSuffixRec.h"
#include "Engine/Source/BlizzardCore/SFile2-Core.h"
#include "WoW/Source/Client.h"

ItemRandomSuffixRec::ItemRandomSuffixRec() {
}

ItemRandomSuffixRec::~ItemRandomSuffixRec() {
}

// VERIFY: 49b84dd0 auto
// OFFSET: 0x008B09E0
const char* ItemRandomSuffixRec::GetFilename() {
    return "DBFilesClient\\ItemRandomSuffix.dbc";
}

// VERIFY: c4c7ee5e auto
// OFFSET: 0x008B09F0
bool ItemRandomSuffixRec::Read(SFileImpl* file, const char* stringBuffer) {
    uint32_t tempname_langIndices[16];
    uint32_t tempname_flag;
    uint32_t tempinternalNameIndices[1];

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
        | !SFileReadTyped(file, &tempinternalNameIndices[0])
        | !SFileReadTyped(file, &this->m_enchantment)
        | !SFileReadTyped(file, &this->m_allocationPct)) {
        return false;
    }

    if (stringBuffer) {
        this->m_name = &stringBuffer[tempname_langIndices[s_locale]];
        this->m_internalName = &stringBuffer[tempinternalNameIndices[0]];
    } else {
        this->m_name = "";
        this->m_internalName = "";
    }

    return true;
}
