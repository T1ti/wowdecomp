#include "WoW/Source/DB/Rec/LanguageWordsRec.h"
#include "Engine/Source/BlizzardCore/SFile2-Core.h"

LanguageWordsRec::LanguageWordsRec() {
}

LanguageWordsRec::~LanguageWordsRec() {
}

// VERIFY: a6737d50 auto
// OFFSET: 0x008B19A0
const char* LanguageWordsRec::GetFilename() {
    return "DBFilesClient\\LanguageWords.dbc";
}

// VERIFY: 676b08f4 auto
// OFFSET: 0x008B19B0
bool LanguageWordsRec::Read(SFileImpl* file, const char* stringBuffer) {
    uint32_t tempwordIndices[1];

    if (!SFileReadTyped(file, &this->m_id)
        | !SFileReadTyped(file, &this->m_languageID)
        | !SFileReadTyped(file, &tempwordIndices[0])) {
        return false;
    }

    if (stringBuffer) {
        this->m_word = &stringBuffer[tempwordIndices[0]];
    } else {
        this->m_word = "";
    }

    return true;
}
