#include "WoW/Source/DB/Rec/CurrencyCategoryRec.h"
#include "Engine/Source/BlizzardCore/SFile2-Core.h"
#include "WoW/Source/Client.h"

CurrencyCategoryRec::CurrencyCategoryRec() {
}

CurrencyCategoryRec::~CurrencyCategoryRec() {
}

// VERIFY: e1d5d580 auto
// OFFSET: 0x008AE2F0
const char* CurrencyCategoryRec::GetFilename() {
    return "DBFilesClient\\CurrencyCategory.dbc";
}

// VERIFY: 778283c3 auto
// OFFSET: 0x008B1030
bool CurrencyCategoryRec::Read(SFileImpl* file, const char* stringBuffer) {
    uint32_t tempname_langIndices[16];
    uint32_t tempname_flag;

    if (!SFileReadTyped(file, &this->m_id)
        | !SFileReadTyped(file, &this->m_flags)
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
        | !SFileReadTyped(file, &tempname_flag)) {
        return false;
    }

    if (stringBuffer) {
        this->m_name = &stringBuffer[tempname_langIndices[s_locale]];
    } else {
        this->m_name = "";
    }

    return true;
}
