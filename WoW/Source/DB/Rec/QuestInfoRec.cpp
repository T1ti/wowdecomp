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
    uint32_t tempinfoName_langIndices[16];
    uint32_t tempinfoName_flag;

    if (!SFileReadTyped(file, &this->m_id)
        | !SFileReadTyped(file, &tempinfoName_langIndices[0])
        | !SFileReadTyped(file, &tempinfoName_langIndices[1])
        | !SFileReadTyped(file, &tempinfoName_langIndices[2])
        | !SFileReadTyped(file, &tempinfoName_langIndices[3])
        | !SFileReadTyped(file, &tempinfoName_langIndices[4])
        | !SFileReadTyped(file, &tempinfoName_langIndices[5])
        | !SFileReadTyped(file, &tempinfoName_langIndices[6])
        | !SFileReadTyped(file, &tempinfoName_langIndices[7])
        | !SFileReadTyped(file, &tempinfoName_langIndices[8])
        | !SFileReadTyped(file, &tempinfoName_langIndices[9])
        | !SFileReadTyped(file, &tempinfoName_langIndices[10])
        | !SFileReadTyped(file, &tempinfoName_langIndices[11])
        | !SFileReadTyped(file, &tempinfoName_langIndices[12])
        | !SFileReadTyped(file, &tempinfoName_langIndices[13])
        | !SFileReadTyped(file, &tempinfoName_langIndices[14])
        | !SFileReadTyped(file, &tempinfoName_langIndices[15])
        | !SFileReadTyped(file, &tempinfoName_flag)) {
        return false;
    }

    if (stringBuffer) {
        this->m_infoName = &stringBuffer[tempinfoName_langIndices[s_locale]];
    } else {
        this->m_infoName = "";
    }

    return true;
}
