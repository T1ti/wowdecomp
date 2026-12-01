#include "WoW/Source/DB/Rec/QuestSortRec.h"
#include "Engine/Source/BlizzardCore/SFile2-Core.h"
#include "WoW/Source/Client.h"

QuestSortRec::QuestSortRec() {
}

QuestSortRec::~QuestSortRec() {
}

// VERIFY: 087755af auto
// OFFSET: 0x008B52F0
const char* QuestSortRec::GetFilename() {
    return "DBFilesClient\\QuestSort.dbc";
}

bool QuestSortRec::Read(SFileImpl* file, const char* stringBuffer) {
    uint32_t tempSortName_langIndices[16];
    uint32_t tempSortName_flag;

    if (!SFileReadTyped(file, &this->m_ID)
        | !SFileReadTyped(file, &tempSortName_langIndices[0])
        | !SFileReadTyped(file, &tempSortName_langIndices[1])
        | !SFileReadTyped(file, &tempSortName_langIndices[2])
        | !SFileReadTyped(file, &tempSortName_langIndices[3])
        | !SFileReadTyped(file, &tempSortName_langIndices[4])
        | !SFileReadTyped(file, &tempSortName_langIndices[5])
        | !SFileReadTyped(file, &tempSortName_langIndices[6])
        | !SFileReadTyped(file, &tempSortName_langIndices[7])
        | !SFileReadTyped(file, &tempSortName_langIndices[8])
        | !SFileReadTyped(file, &tempSortName_langIndices[9])
        | !SFileReadTyped(file, &tempSortName_langIndices[10])
        | !SFileReadTyped(file, &tempSortName_langIndices[11])
        | !SFileReadTyped(file, &tempSortName_langIndices[12])
        | !SFileReadTyped(file, &tempSortName_langIndices[13])
        | !SFileReadTyped(file, &tempSortName_langIndices[14])
        | !SFileReadTyped(file, &tempSortName_langIndices[15])
        | !SFileReadTyped(file, &tempSortName_flag)) {
        return false;
    }

    if (stringBuffer) {
        this->m_SortName_lang = &stringBuffer[tempSortName_langIndices[s_locale]];
    } else {
        this->m_SortName_lang = "";
    }

    return true;
}
