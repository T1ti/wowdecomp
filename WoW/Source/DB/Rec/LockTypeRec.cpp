#include "WoW/Source/DB/Rec/LockTypeRec.h"
#include "Engine/Source/BlizzardCore/SFile2-Core.h"
#include "WoW/Source/Client.h"

LockTypeRec::LockTypeRec() {
}

LockTypeRec::~LockTypeRec() {
}

// VERIFY: 5d589169 auto
// OFFSET: 0x008B2D70
const char* LockTypeRec::GetFilename() {
    return "DBFilesClient\\LockType.dbc";
}

// VERIFY: edb56d40 auto
// OFFSET: 0x008B2D80
bool LockTypeRec::Read(SFileImpl* file, const char* stringBuffer) {
    uint32_t tempname_langIndices[16];
    uint32_t tempname_flag;
    uint32_t tempresourceName_langIndices[16];
    uint32_t tempresourceName_flag;
    uint32_t tempverb_langIndices[16];
    uint32_t tempverb_flag;
    uint32_t tempcursorNameIndices[1];

    if (!SFileReadTyped(file, &this->m_ID)
        | !SFileReadTyped(file, &tempname_langIndices[0])
        | !SFileReadTyped(file, &tempname_langIndices[1])
        | !SFileReadTyped(file, &tempname_langIndices[2])
        | !SFileReadTyped(file, &tempname_langIndices[3])
        | !SFileReadTyped(file, &tempname_langIndices[4])
        | !SFileReadTyped(file, &tempname_langIndices[5])
        | !SFileReadTyped(file, &tempname_langIndices[6])
        | !SFileReadTyped(file, &tempname_langIndices[7])
        | !SFileReadTyped(file, &tempname_langIndices[8])
        | !SFileReadTyped(file, &tempname_langIndices[9])
        | !SFileReadTyped(file, &tempname_langIndices[10])
        | !SFileReadTyped(file, &tempname_langIndices[11])
        | !SFileReadTyped(file, &tempname_langIndices[12])
        | !SFileReadTyped(file, &tempname_langIndices[13])
        | !SFileReadTyped(file, &tempname_langIndices[14])
        | !SFileReadTyped(file, &tempname_langIndices[15])
        | !SFileReadTyped(file, &tempname_flag)
        | !SFileReadTyped(file, &tempresourceName_langIndices[0])
        | !SFileReadTyped(file, &tempresourceName_langIndices[1])
        | !SFileReadTyped(file, &tempresourceName_langIndices[2])
        | !SFileReadTyped(file, &tempresourceName_langIndices[3])
        | !SFileReadTyped(file, &tempresourceName_langIndices[4])
        | !SFileReadTyped(file, &tempresourceName_langIndices[5])
        | !SFileReadTyped(file, &tempresourceName_langIndices[6])
        | !SFileReadTyped(file, &tempresourceName_langIndices[7])
        | !SFileReadTyped(file, &tempresourceName_langIndices[8])
        | !SFileReadTyped(file, &tempresourceName_langIndices[9])
        | !SFileReadTyped(file, &tempresourceName_langIndices[10])
        | !SFileReadTyped(file, &tempresourceName_langIndices[11])
        | !SFileReadTyped(file, &tempresourceName_langIndices[12])
        | !SFileReadTyped(file, &tempresourceName_langIndices[13])
        | !SFileReadTyped(file, &tempresourceName_langIndices[14])
        | !SFileReadTyped(file, &tempresourceName_langIndices[15])
        | !SFileReadTyped(file, &tempresourceName_flag)
        | !SFileReadTyped(file, &tempverb_langIndices[0])
        | !SFileReadTyped(file, &tempverb_langIndices[1])
        | !SFileReadTyped(file, &tempverb_langIndices[2])
        | !SFileReadTyped(file, &tempverb_langIndices[3])
        | !SFileReadTyped(file, &tempverb_langIndices[4])
        | !SFileReadTyped(file, &tempverb_langIndices[5])
        | !SFileReadTyped(file, &tempverb_langIndices[6])
        | !SFileReadTyped(file, &tempverb_langIndices[7])
        | !SFileReadTyped(file, &tempverb_langIndices[8])
        | !SFileReadTyped(file, &tempverb_langIndices[9])
        | !SFileReadTyped(file, &tempverb_langIndices[10])
        | !SFileReadTyped(file, &tempverb_langIndices[11])
        | !SFileReadTyped(file, &tempverb_langIndices[12])
        | !SFileReadTyped(file, &tempverb_langIndices[13])
        | !SFileReadTyped(file, &tempverb_langIndices[14])
        | !SFileReadTyped(file, &tempverb_langIndices[15])
        | !SFileReadTyped(file, &tempverb_flag)
        | !SFileReadTyped(file, &tempcursorNameIndices[0])) {
        return false;
    }

    if (stringBuffer) {
        this->m_name_lang = &stringBuffer[tempname_langIndices[s_locale]];
        this->m_resourceName_lang = &stringBuffer[tempresourceName_langIndices[s_locale]];
        this->m_verb_lang = &stringBuffer[tempverb_langIndices[s_locale]];
        this->m_cursorName = &stringBuffer[tempcursorNameIndices[0]];
    } else {
        this->m_name_lang = "";
        this->m_resourceName_lang = "";
        this->m_verb_lang = "";
        this->m_cursorName = "";
    }

    return true;
}
