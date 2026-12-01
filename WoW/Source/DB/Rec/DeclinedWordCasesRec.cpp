#include "WoW/Source/DB/Rec/DeclinedWordCasesRec.h"
#include "Engine/Source/BlizzardCore/SFile2-Core.h"

DeclinedWordCasesRec::DeclinedWordCasesRec() {
}

DeclinedWordCasesRec::~DeclinedWordCasesRec() {
}

// VERIFY: 1a1f1d88 auto
// OFFSET: 0x008AE690
const char* DeclinedWordCasesRec::GetFilename() {
    return "DBFilesClient\\DeclinedWordCases.dbc";
}

// VERIFY: 61b6354a manual
// OFFSET: 0x008AE6A0
bool DeclinedWordCasesRec::Read(SFileImpl* file, const char* stringBuffer) {
    uint32_t tempdeclinedWordIndices[1];

    if (!SFileReadTyped(file, &this->m_id)
        | !SFileReadTyped(file, &this->m_declinedWordID)
        | !SFileReadTyped(file, &this->m_caseIndex)
        | !SFileReadTyped(file, &tempdeclinedWordIndices[0])) {
        return false;
    }

    if (stringBuffer) {
        this->m_declinedWord = &stringBuffer[tempdeclinedWordIndices[0]];
    } else {
        this->m_declinedWord = "";
    }

    return true;
}
