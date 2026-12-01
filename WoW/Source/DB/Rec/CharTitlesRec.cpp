#include "WoW/Source/DB/Rec/CharTitlesRec.h"
#include "Engine/Source/BlizzardCore/SFile2-Core.h"
#include "WoW/Source/Client.h"

CharTitlesRec::CharTitlesRec() {
}

CharTitlesRec::~CharTitlesRec() {
}

// VERIFY: e4946604 auto
// OFFSET: 0x008AAF30
const char* CharTitlesRec::GetFilename() {
    return "DBFilesClient\\CharTitles.dbc";
}

// VERIFY: 470cc4ce auto
// OFFSET: 0x008AAF40
bool CharTitlesRec::Read(SFileImpl* file, const char* stringBuffer) {
    uint32_t tempname_langIndices[16];
    uint32_t tempname_flag;
    uint32_t tempname1_langIndices[16];
    uint32_t tempname1_flag;

    if (!SFileReadTyped(file, &this->m_id)
        | !SFileReadTyped(file, &this->m_conditionID)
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
        | !SFileReadTyped(file, &tempname1_langIndices[0])
        | !SFileReadTyped(file, &tempname1_langIndices[1])
        | !SFileReadTyped(file, &tempname1_langIndices[2])
        | !SFileReadTyped(file, &tempname1_langIndices[3])
        | !SFileReadTyped(file, &tempname1_langIndices[4])
        | !SFileReadTyped(file, &tempname1_langIndices[5])
        | !SFileReadTyped(file, &tempname1_langIndices[6])
        | !SFileReadTyped(file, &tempname1_langIndices[7])
        | !SFileReadTyped(file, &tempname1_langIndices[8])
        | !SFileReadTyped(file, &tempname1_langIndices[9])
        | !SFileReadTyped(file, &tempname1_langIndices[10])
        | !SFileReadTyped(file, &tempname1_langIndices[11])
        | !SFileReadTyped(file, &tempname1_langIndices[12])
        | !SFileReadTyped(file, &tempname1_langIndices[13])
        | !SFileReadTyped(file, &tempname1_langIndices[14])
        | !SFileReadTyped(file, &tempname1_langIndices[15])
        | !SFileReadTyped(file, &tempname1_flag)
        | !SFileReadTyped(file, &this->m_maskID)) {
        return false;
    }

    if (stringBuffer) {
        this->m_name = &stringBuffer[tempname_langIndices[s_locale]];
        this->m_name1 = &stringBuffer[tempname1_langIndices[s_locale]];
    } else {
        this->m_name = "";
        this->m_name1 = "";
    }

    return true;
}
