#include "WoW/Source/DB/Rec/SpamMessagesRec.h"
#include "Engine/Source/BlizzardCore/SFile2-Core.h"

SpamMessagesRec::SpamMessagesRec() {
}

SpamMessagesRec::~SpamMessagesRec() {
}

// VERIFY: 63561ae2 auto
// OFFSET: 0x008B7290
const char* SpamMessagesRec::GetFilename() {
    return "DBFilesClient\\SpamMessages.dbc";
}

bool SpamMessagesRec::Read(SFileImpl* file, const char* stringBuffer) {
    uint32_t temptextIndices[1];

    if (!SFileReadTyped(file, &this->m_id)
        | !SFileReadTyped(file, &temptextIndices[0])) {
        return false;
    }

    if (stringBuffer) {
        this->m_text = &stringBuffer[temptextIndices[0]];
    } else {
        this->m_text = "";
    }

    return true;
}
