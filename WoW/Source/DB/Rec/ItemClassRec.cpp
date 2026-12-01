#include "WoW/Source/DB/Rec/ItemClassRec.h"
#include "Engine/Source/BlizzardCore/SFile2-Core.h"
#include "WoW/Source/Client.h"

ItemClassRec::ItemClassRec() {
}

ItemClassRec::~ItemClassRec() {
}

// VERIFY: 3b5cdbbf auto
// OFFSET: 0x008B02E0
const char* ItemClassRec::GetFilename() {
    return "DBFilesClient\\ItemClass.dbc";
}

bool ItemClassRec::Read(SFileImpl* file, const char* stringBuffer) {
    uint32_t tempclassName_langIndices[16];
    uint32_t tempclassName_flag;

    if (!SFileReadTyped(file, &this->m_classID)
        | !SFileReadTyped(file, &this->m_subclassMapID)
        | !SFileReadTyped(file, &this->m_flags)
        | !SFileReadTyped(file, &tempclassName_langIndices[0])
        | !SFileReadTyped(file, &tempclassName_langIndices[1])
        | !SFileReadTyped(file, &tempclassName_langIndices[2])
        | !SFileReadTyped(file, &tempclassName_langIndices[3])
        | !SFileReadTyped(file, &tempclassName_langIndices[4])
        | !SFileReadTyped(file, &tempclassName_langIndices[5])
        | !SFileReadTyped(file, &tempclassName_langIndices[6])
        | !SFileReadTyped(file, &tempclassName_langIndices[7])
        | !SFileReadTyped(file, &tempclassName_langIndices[8])
        | !SFileReadTyped(file, &tempclassName_langIndices[9])
        | !SFileReadTyped(file, &tempclassName_langIndices[10])
        | !SFileReadTyped(file, &tempclassName_langIndices[11])
        | !SFileReadTyped(file, &tempclassName_langIndices[12])
        | !SFileReadTyped(file, &tempclassName_langIndices[13])
        | !SFileReadTyped(file, &tempclassName_langIndices[14])
        | !SFileReadTyped(file, &tempclassName_langIndices[15])
        | !SFileReadTyped(file, &tempclassName_flag)) {
        return false;
    }

    if (stringBuffer) {
        this->m_className_lang = &stringBuffer[tempclassName_langIndices[s_locale]];
    } else {
        this->m_className_lang = "";
    }

    return true;
}
