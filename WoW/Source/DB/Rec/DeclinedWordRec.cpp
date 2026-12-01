#include "WoW/Source/DB/Rec/DeclinedWordRec.h"
#include "Engine/Source/BlizzardCore/SFile2-Core.h"

DeclinedWordRec::DeclinedWordRec() {
}

DeclinedWordRec::~DeclinedWordRec() {
}

// VERIFY: d8469c5c auto
// OFFSET: 0x008AE680
const char* DeclinedWordRec::GetFilename() {
    return "DBFilesClient\\DeclinedWord.dbc";
}

bool DeclinedWordRec::Read(SFileImpl* file, const char* stringBuffer) {
    uint32_t tempwordIndices[1];

    if (!SFileReadTyped(file, &this->m_id)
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
