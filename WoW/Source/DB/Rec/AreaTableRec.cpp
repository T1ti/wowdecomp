#include "WoW/Source/DB/Rec/AreaTableRec.h"
#include "Engine/Source/BlizzardCore/SFile2-Core.h"
#include "WoW/Source/Client.h"

AreaTableRec::AreaTableRec() {
}

AreaTableRec::~AreaTableRec() {
}

// VERIFY: 60cda0ae auto
// OFFSET: 0x008A9C50
const char* AreaTableRec::GetFilename() {
    return "DBFilesClient\\AreaTable.dbc";
}

// VERIFY: 87184e13 auto
// OFFSET: 0x008A9C60
bool AreaTableRec::Read(SFileImpl* file, const char* stringBuffer) {
    uint32_t tempAreaName_langIndices[16];
    uint32_t tempAreaName_flag;

    // Generated code: every column is read even after a failure ('|', not '||'), relying on MSVC's
    // left-to-right evaluation to keep the file order.
    if (!SFileReadTyped(file, &this->m_ID)
        | !SFileReadTyped(file, &this->m_ContinentID)
        | !SFileReadTyped(file, &this->m_parentAreaID)
        | !SFileReadTyped(file, &this->m_AreaBit)
        | !SFileReadTyped(file, &this->m_flags)
        | !SFileReadTyped(file, &this->m_SoundProviderPref)
        | !SFileReadTyped(file, &this->m_SoundProviderPrefUnderwater)
        | !SFileReadTyped(file, &this->m_ambienceID)
        | !SFileReadTyped(file, &this->m_ZoneMusic)
        | !SFileReadTyped(file, &this->m_IntroSound)
        | !SFileReadTyped(file, &this->m_explorationLevel)
        | !SFileReadTyped(file, &tempAreaName_langIndices[0])
        | !SFileReadTyped(file, &tempAreaName_langIndices[1])
        | !SFileReadTyped(file, &tempAreaName_langIndices[2])
        | !SFileReadTyped(file, &tempAreaName_langIndices[3])
        | !SFileReadTyped(file, &tempAreaName_langIndices[4])
        | !SFileReadTyped(file, &tempAreaName_langIndices[5])
        | !SFileReadTyped(file, &tempAreaName_langIndices[6])
        | !SFileReadTyped(file, &tempAreaName_langIndices[7])
        | !SFileReadTyped(file, &tempAreaName_langIndices[8])
        | !SFileReadTyped(file, &tempAreaName_langIndices[9])
        | !SFileReadTyped(file, &tempAreaName_langIndices[10])
        | !SFileReadTyped(file, &tempAreaName_langIndices[11])
        | !SFileReadTyped(file, &tempAreaName_langIndices[12])
        | !SFileReadTyped(file, &tempAreaName_langIndices[13])
        | !SFileReadTyped(file, &tempAreaName_langIndices[14])
        | !SFileReadTyped(file, &tempAreaName_langIndices[15])
        | !SFileReadTyped(file, &tempAreaName_flag)
        | !SFileReadTyped(file, &this->m_factionGroupMask)
        | !SFileReadTyped(file, &this->m_liquidTypeID)
        | !SFileReadTyped(file, &this->m_minElevation)
        | !SFileReadTyped(file, &this->m_ambientMultiplier)
        | !SFileReadTyped(file, &this->m_lightID)) {
        return false;
    }

    if (stringBuffer) {
        this->m_AreaName_lang = &stringBuffer[tempAreaName_langIndices[s_locale]];
    } else {
        this->m_AreaName_lang = "";
    }

    return true;
}
