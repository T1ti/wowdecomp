#include "WoW/Source/DB/Rec/ChrClassesRec.h"
#include "Engine/Source/BlizzardCore/SFile2-Core.h"
#include "WoW/Source/Client.h"

ChrClassesRec::ChrClassesRec() {
}

ChrClassesRec::~ChrClassesRec() {
}

// VERIFY: a849b38c auto
// OFFSET: 0x008ABAA0
const char* ChrClassesRec::GetFilename() {
    return "DBFilesClient\\ChrClasses.dbc";
}

// VERIFY: 73ba26d1 auto
// OFFSET: 0x008ABAB0
bool ChrClassesRec::Read(SFileImpl* file, const char* stringBuffer) {
    uint32_t temppetNameTokenIndices[1];
    uint32_t tempname_langIndices[16];
    uint32_t tempname_flag;
    uint32_t tempnameFemale_langIndices[16];
    uint32_t tempnameFemale_flag;
    uint32_t tempnameMale_langIndices[16];
    uint32_t tempnameMale_flag;
    uint32_t tempfilenameIndices[1];

    if (!SFileReadTyped(file, &this->m_ID)
        | !SFileReadTyped(file, &this->m_DamageBonusStat)
        | !SFileReadTyped(file, &this->m_DisplayPower)
        | !SFileReadTyped(file, &temppetNameTokenIndices[0])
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
        | !SFileReadTyped(file, &tempnameFemale_langIndices[0])
        | !SFileReadTyped(file, &tempnameFemale_langIndices[1])
        | !SFileReadTyped(file, &tempnameFemale_langIndices[2])
        | !SFileReadTyped(file, &tempnameFemale_langIndices[3])
        | !SFileReadTyped(file, &tempnameFemale_langIndices[4])
        | !SFileReadTyped(file, &tempnameFemale_langIndices[5])
        | !SFileReadTyped(file, &tempnameFemale_langIndices[6])
        | !SFileReadTyped(file, &tempnameFemale_langIndices[7])
        | !SFileReadTyped(file, &tempnameFemale_langIndices[8])
        | !SFileReadTyped(file, &tempnameFemale_langIndices[9])
        | !SFileReadTyped(file, &tempnameFemale_langIndices[10])
        | !SFileReadTyped(file, &tempnameFemale_langIndices[11])
        | !SFileReadTyped(file, &tempnameFemale_langIndices[12])
        | !SFileReadTyped(file, &tempnameFemale_langIndices[13])
        | !SFileReadTyped(file, &tempnameFemale_langIndices[14])
        | !SFileReadTyped(file, &tempnameFemale_langIndices[15])
        | !SFileReadTyped(file, &tempnameFemale_flag)
        | !SFileReadTyped(file, &tempnameMale_langIndices[0])
        | !SFileReadTyped(file, &tempnameMale_langIndices[1])
        | !SFileReadTyped(file, &tempnameMale_langIndices[2])
        | !SFileReadTyped(file, &tempnameMale_langIndices[3])
        | !SFileReadTyped(file, &tempnameMale_langIndices[4])
        | !SFileReadTyped(file, &tempnameMale_langIndices[5])
        | !SFileReadTyped(file, &tempnameMale_langIndices[6])
        | !SFileReadTyped(file, &tempnameMale_langIndices[7])
        | !SFileReadTyped(file, &tempnameMale_langIndices[8])
        | !SFileReadTyped(file, &tempnameMale_langIndices[9])
        | !SFileReadTyped(file, &tempnameMale_langIndices[10])
        | !SFileReadTyped(file, &tempnameMale_langIndices[11])
        | !SFileReadTyped(file, &tempnameMale_langIndices[12])
        | !SFileReadTyped(file, &tempnameMale_langIndices[13])
        | !SFileReadTyped(file, &tempnameMale_langIndices[14])
        | !SFileReadTyped(file, &tempnameMale_langIndices[15])
        | !SFileReadTyped(file, &tempnameMale_flag)
        | !SFileReadTyped(file, &tempfilenameIndices[0])
        | !SFileReadTyped(file, &this->m_spellClassSet)
        | !SFileReadTyped(file, &this->m_flags)
        | !SFileReadTyped(file, &this->m_cinematicSequenceID)
        | !SFileReadTyped(file, &this->m_requiredExpansion)) {
        return false;
    }

    if (stringBuffer) {
        this->m_petNameToken = &stringBuffer[temppetNameTokenIndices[0]];
        this->m_name_lang = &stringBuffer[tempname_langIndices[s_locale]];
        this->m_nameFemale = &stringBuffer[tempnameFemale_langIndices[s_locale]];
        this->m_nameMale = &stringBuffer[tempnameMale_langIndices[s_locale]];
        this->m_filename = &stringBuffer[tempfilenameIndices[0]];
    } else {
        this->m_petNameToken = "";
        this->m_name_lang = "";
        this->m_nameFemale = "";
        this->m_nameMale = "";
        this->m_filename = "";
    }

    return true;
}
