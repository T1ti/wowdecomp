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
    uint32_t tempsortName_langIndices[16];
    uint32_t tempsortName_flag;

    if (!SFileReadTyped(file, &this->m_id)
        | !SFileReadTyped(file, &tempsortName_langIndices[0])
        | !SFileReadTyped(file, &tempsortName_langIndices[1])
        | !SFileReadTyped(file, &tempsortName_langIndices[2])
        | !SFileReadTyped(file, &tempsortName_langIndices[3])
        | !SFileReadTyped(file, &tempsortName_langIndices[4])
        | !SFileReadTyped(file, &tempsortName_langIndices[5])
        | !SFileReadTyped(file, &tempsortName_langIndices[6])
        | !SFileReadTyped(file, &tempsortName_langIndices[7])
        | !SFileReadTyped(file, &tempsortName_langIndices[8])
        | !SFileReadTyped(file, &tempsortName_langIndices[9])
        | !SFileReadTyped(file, &tempsortName_langIndices[10])
        | !SFileReadTyped(file, &tempsortName_langIndices[11])
        | !SFileReadTyped(file, &tempsortName_langIndices[12])
        | !SFileReadTyped(file, &tempsortName_langIndices[13])
        | !SFileReadTyped(file, &tempsortName_langIndices[14])
        | !SFileReadTyped(file, &tempsortName_langIndices[15])
        | !SFileReadTyped(file, &tempsortName_flag)) {
        return false;
    }

    if (stringBuffer) {
        this->m_sortName = &stringBuffer[tempsortName_langIndices[s_locale]];
    } else {
        this->m_sortName = "";
    }

    return true;
}
