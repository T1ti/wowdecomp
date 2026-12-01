#include "WoW/Source/DB/Rec/ChatProfanityRec.h"
#include "Engine/Source/BlizzardCore/SFile2-Core.h"

ChatProfanityRec::ChatProfanityRec() {
}

ChatProfanityRec::~ChatProfanityRec() {
}

// VERIFY: a7be01b0 auto
// OFFSET: 0x008ABA90
const char* ChatProfanityRec::GetFilename() {
    return "DBFilesClient\\ChatProfanity.dbc";
}

// VERIFY: d01fb327 auto
// OFFSET: 0x008BCB60
bool ChatProfanityRec::Read(SFileImpl* file, const char* stringBuffer) {
    uint32_t temptextIndices[1];

    if (!SFileReadTyped(file, &this->m_id)
        | !SFileReadTyped(file, &temptextIndices[0])
        | !SFileReadTyped(file, &this->m_language)) {
        return false;
    }

    if (stringBuffer) {
        this->m_text = &stringBuffer[temptextIndices[0]];
    } else {
        this->m_text = "";
    }

    return true;
}
