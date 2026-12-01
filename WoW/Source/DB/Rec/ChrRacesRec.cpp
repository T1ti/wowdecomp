#include "WoW/Source/DB/Rec/ChrRacesRec.h"
#include "Engine/Source/BlizzardCore/SFile2-Core.h"
#include "WoW/Source/Client.h"

ChrRacesRec::ChrRacesRec() {
}

ChrRacesRec::~ChrRacesRec() {
}

// VERIFY: 51a19d4e auto
// OFFSET: 0x008AC3C0
const char* ChrRacesRec::GetFilename() {
    return "DBFilesClient\\ChrRaces.dbc";
}

// VERIFY: 6b0033d2 auto
// OFFSET: 0x008AC3D0
bool ChrRacesRec::Read(SFileImpl* file, const char* stringBuffer) {
    uint32_t tempClientPrefixIndices[1];
    uint32_t tempclientFileStringIndices[1];
    uint32_t tempname_langIndices[16];
    uint32_t tempname_flag;
    uint32_t tempnameFemale_langIndices[16];
    uint32_t tempnameFemale_flag;
    uint32_t tempnameMale_langIndices[16];
    uint32_t tempnameMale_flag;
    uint32_t tempfacialHairCustomizationIndices[2];
    uint32_t temphairCustomizationIndices[1];

    if (!SFileReadTyped(file, &this->m_ID)
        | !SFileReadTyped(file, &this->m_flags)
        | !SFileReadTyped(file, &this->m_factionID)
        | !SFileReadTyped(file, &this->m_explorationSoundID)
        | !SFileReadTyped(file, &this->m_MaleDisplayId)
        | !SFileReadTyped(file, &this->m_FemaleDisplayId)
        | !SFileReadTyped(file, &tempClientPrefixIndices[0])
        | !SFileReadTyped(file, &this->m_BaseLanguage)
        | !SFileReadTyped(file, &this->m_creatureType)
        | !SFileReadTyped(file, &this->m_ResSicknessSpellID)
        | !SFileReadTyped(file, &this->m_SplashSoundID)
        | !SFileReadTyped(file, &tempclientFileStringIndices[0])
        | !SFileReadTyped(file, &this->m_cinematicSequenceID)
        | !SFileReadTyped(file, &this->m_alliance)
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
        | !SFileReadTyped(file, &tempfacialHairCustomizationIndices[0])
        | !SFileReadTyped(file, &tempfacialHairCustomizationIndices[1])
        | !SFileReadTyped(file, &temphairCustomizationIndices[0])
        | !SFileReadTyped(file, &this->m_requiredExpansion)) {
        return false;
    }

    if (stringBuffer) {
        this->m_ClientPrefix = &stringBuffer[tempClientPrefixIndices[0]];
        this->m_clientFileString = &stringBuffer[tempclientFileStringIndices[0]];
        this->m_name_lang = &stringBuffer[tempname_langIndices[s_locale]];
        this->m_nameFemale = &stringBuffer[tempnameFemale_langIndices[s_locale]];
        this->m_nameMale = &stringBuffer[tempnameMale_langIndices[s_locale]];
        this->m_facialHairCustomization[0] = &stringBuffer[tempfacialHairCustomizationIndices[0]];
        this->m_facialHairCustomization[1] = &stringBuffer[tempfacialHairCustomizationIndices[1]];
        this->m_hairCustomization = &stringBuffer[temphairCustomizationIndices[0]];
    } else {
        this->m_ClientPrefix = "";
        this->m_clientFileString = "";
        this->m_name_lang = "";
        this->m_nameFemale = "";
        this->m_nameMale = "";
        this->m_facialHairCustomization[0] = "";
        this->m_facialHairCustomization[1] = "";
        this->m_hairCustomization = "";
    }

    return true;
}
