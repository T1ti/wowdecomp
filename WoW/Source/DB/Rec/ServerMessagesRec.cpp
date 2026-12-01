#include "WoW/Source/DB/Rec/ServerMessagesRec.h"
#include "Engine/Source/BlizzardCore/SFile2-Core.h"
#include "WoW/Source/Client.h"

ServerMessagesRec::ServerMessagesRec() {
}

ServerMessagesRec::~ServerMessagesRec() {
}

// VERIFY: 05d24ae4 auto
// OFFSET: 0x008B5B60
const char* ServerMessagesRec::GetFilename() {
    return "DBFilesClient\\ServerMessages.dbc";
}

bool ServerMessagesRec::Read(SFileImpl* file, const char* stringBuffer) {
    uint32_t temptext_langIndices[16];
    uint32_t temptext_flag;

    if (!SFileReadTyped(file, &this->m_id)
        | !SFileReadTyped(file, &temptext_langIndices[0])
        | !SFileReadTyped(file, &temptext_langIndices[1])
        | !SFileReadTyped(file, &temptext_langIndices[2])
        | !SFileReadTyped(file, &temptext_langIndices[3])
        | !SFileReadTyped(file, &temptext_langIndices[4])
        | !SFileReadTyped(file, &temptext_langIndices[5])
        | !SFileReadTyped(file, &temptext_langIndices[6])
        | !SFileReadTyped(file, &temptext_langIndices[7])
        | !SFileReadTyped(file, &temptext_langIndices[8])
        | !SFileReadTyped(file, &temptext_langIndices[9])
        | !SFileReadTyped(file, &temptext_langIndices[10])
        | !SFileReadTyped(file, &temptext_langIndices[11])
        | !SFileReadTyped(file, &temptext_langIndices[12])
        | !SFileReadTyped(file, &temptext_langIndices[13])
        | !SFileReadTyped(file, &temptext_langIndices[14])
        | !SFileReadTyped(file, &temptext_langIndices[15])
        | !SFileReadTyped(file, &temptext_flag)) {
        return false;
    }

    if (stringBuffer) {
        this->m_text = &stringBuffer[temptext_langIndices[s_locale]];
    } else {
        this->m_text = "";
    }

    return true;
}
