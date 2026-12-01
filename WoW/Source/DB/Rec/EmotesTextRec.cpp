#include "WoW/Source/DB/Rec/EmotesTextRec.h"
#include "Engine/Source/BlizzardCore/SFile2-Core.h"

EmotesTextRec::EmotesTextRec() {
}

EmotesTextRec::~EmotesTextRec() {
}

// VERIFY: 81d856a5 auto
// OFFSET: 0x008AEDF0
const char* EmotesTextRec::GetFilename() {
    return "DBFilesClient\\EmotesText.dbc";
}

// VERIFY: 893cc732 manual
// OFFSET: 0x008AEE00
bool EmotesTextRec::Read(SFileImpl* file, const char* stringBuffer) {
    uint32_t tempnameIndices[1];

    if (!SFileReadTyped(file, &this->m_id)
        | !SFileReadTyped(file, &tempnameIndices[0])
        | !SFileReadTyped(file, &this->m_emoteID)
        | !SFileReadTyped(file, &this->m_emoteText)) {
        return false;
    }

    if (stringBuffer) {
        this->m_name = &stringBuffer[tempnameIndices[0]];
    } else {
        this->m_name = "";
    }

    return true;
}
