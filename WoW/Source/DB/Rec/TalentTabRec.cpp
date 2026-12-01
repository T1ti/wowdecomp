#include "WoW/Source/DB/Rec/TalentTabRec.h"
#include "Engine/Source/BlizzardCore/SFile2-Core.h"
#include "WoW/Source/Client.h"

TalentTabRec::TalentTabRec() {
}

TalentTabRec::~TalentTabRec() {
}

// VERIFY: cc2af630 auto
// OFFSET: 0x008B9AC0
const char* TalentTabRec::GetFilename() {
    return "DBFilesClient\\TalentTab.dbc";
}

// VERIFY: 3e197217 auto
// OFFSET: 0x008B9AD0
bool TalentTabRec::Read(SFileImpl* file, const char* stringBuffer) {
    uint32_t tempname_langIndices[16];
    uint32_t tempname_flag;
    uint32_t tempbackgroundFileIndices[1];

    if (!SFileReadTyped(file, &this->m_id)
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
        | !SFileReadTyped(file, &this->m_spellIconID)
        | !SFileReadTyped(file, &this->m_raceMask)
        | !SFileReadTyped(file, &this->m_classMask)
        | !SFileReadTyped(file, &this->m_categoryEnumID)
        | !SFileReadTyped(file, &this->m_orderIndex)
        | !SFileReadTyped(file, &tempbackgroundFileIndices[0])) {
        return false;
    }

    if (stringBuffer) {
        this->m_name = &stringBuffer[tempname_langIndices[s_locale]];
        this->m_backgroundFile = &stringBuffer[tempbackgroundFileIndices[0]];
    } else {
        this->m_name = "";
        this->m_backgroundFile = "";
    }

    return true;
}
