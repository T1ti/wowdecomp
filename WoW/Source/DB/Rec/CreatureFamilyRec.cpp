#include "WoW/Source/DB/Rec/CreatureFamilyRec.h"
#include "Engine/Source/BlizzardCore/SFile2-Core.h"
#include "WoW/Source/Client.h"

CreatureFamilyRec::CreatureFamilyRec() {
}

CreatureFamilyRec::~CreatureFamilyRec() {
}

// VERIFY: ce46b941 auto
// OFFSET: 0x008AD420
const char* CreatureFamilyRec::GetFilename() {
    return "DBFilesClient\\CreatureFamily.dbc";
}

// VERIFY: d61c294d auto
// OFFSET: 0x008AD430
bool CreatureFamilyRec::Read(SFileImpl* file, const char* stringBuffer) {
    uint32_t tempname_langIndices[16];
    uint32_t tempname_flag;
    uint32_t tempiconFileIndices[1];

    if (!SFileReadTyped(file, &this->m_ID)
        | !SFileReadTyped(file, &this->m_minScale)
        | !SFileReadTyped(file, &this->m_minScaleLevel)
        | !SFileReadTyped(file, &this->m_maxScale)
        | !SFileReadTyped(file, &this->m_maxScaleLevel)
        | !SFileReadTyped(file, &this->m_skillLine)
        | !SFileReadTyped(file, &this->m_petFoodMask)
        | !SFileReadTyped(file, &this->m_petTalentType)
        | !SFileReadTyped(file, &this->m_categoryEnumID)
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
        | !SFileReadTyped(file, &tempiconFileIndices[0])) {
        return false;
    }

    if (stringBuffer) {
        this->m_name = &stringBuffer[tempname_langIndices[s_locale]];
        this->m_iconFile = &stringBuffer[tempiconFileIndices[0]];
    } else {
        this->m_name = "";
        this->m_iconFile = "";
    }

    return true;
}
