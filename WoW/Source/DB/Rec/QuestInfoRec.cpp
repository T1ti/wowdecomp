#include "WoW/Source/DB/Rec/QuestInfoRec.h"
#include "Engine/Source/BlizzardCore/SFile2-Core.h"
#include "WoW/Source/Client.h"

QuestInfoRec::QuestInfoRec() {
}

QuestInfoRec::~QuestInfoRec() {
}

// VERIFY: c32e0167 auto
// OFFSET: 0x008B52E0
const char* QuestInfoRec::GetFilename() {
    return "DBFilesClient\\QuestInfo.dbc";
}

bool QuestInfoRec::Read(SFileImpl* file, const char* stringBuffer) {
    uint32_t tempInfoName_langIndices[16];
    uint32_t tempInfoName_flag;

    if (!SFileReadTyped(file, &this->m_ID)
        | !SFileReadTyped(file, &tempInfoName_langIndices[0])
        | !SFileReadTyped(file, &tempInfoName_langIndices[1])
        | !SFileReadTyped(file, &tempInfoName_langIndices[2])
        | !SFileReadTyped(file, &tempInfoName_langIndices[3])
        | !SFileReadTyped(file, &tempInfoName_langIndices[4])
        | !SFileReadTyped(file, &tempInfoName_langIndices[5])
        | !SFileReadTyped(file, &tempInfoName_langIndices[6])
        | !SFileReadTyped(file, &tempInfoName_langIndices[7])
        | !SFileReadTyped(file, &tempInfoName_langIndices[8])
        | !SFileReadTyped(file, &tempInfoName_langIndices[9])
        | !SFileReadTyped(file, &tempInfoName_langIndices[10])
        | !SFileReadTyped(file, &tempInfoName_langIndices[11])
        | !SFileReadTyped(file, &tempInfoName_langIndices[12])
        | !SFileReadTyped(file, &tempInfoName_langIndices[13])
        | !SFileReadTyped(file, &tempInfoName_langIndices[14])
        | !SFileReadTyped(file, &tempInfoName_langIndices[15])
        | !SFileReadTyped(file, &tempInfoName_flag)) {
        return false;
    }

    if (stringBuffer) {
        this->m_InfoName_lang = &stringBuffer[tempInfoName_langIndices[s_locale]];
    } else {
        this->m_InfoName_lang = "";
    }

    return true;
}
