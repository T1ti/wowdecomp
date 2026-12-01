#include "WoW/Source/DB/Rec/MapRec.h"
#include "Engine/Source/BlizzardCore/SFile2-Core.h"
#include "WoW/Source/Client.h"

MapRec::MapRec() {
}

MapRec::~MapRec() {
}

// VERIFY: ed5b3b7c auto
// OFFSET: 0x008B3AA0
const char* MapRec::GetFilename() {
    return "DBFilesClient\\Map.dbc";
}

// VERIFY: 33a8392a auto
// OFFSET: 0x008B3AB0
bool MapRec::Read(SFileImpl* file, const char* stringBuffer) {
    uint32_t tempDirectoryIndices[1];
    uint32_t tempMapName_langIndices[16];
    uint32_t tempMapName_flag;
    uint32_t tempmapDescription0_langIndices[16];
    uint32_t tempmapDescription0_flag;
    uint32_t tempmapDescription1_langIndices[16];
    uint32_t tempmapDescription1_flag;

    if (!SFileReadTyped(file, &this->m_ID)
        | !SFileReadTyped(file, &tempDirectoryIndices[0])
        | !SFileReadTyped(file, &this->m_instanceType)
        | !SFileReadTyped(file, &this->m_flags)
        | !SFileReadTyped(file, &this->m_PVP)
        | !SFileReadTyped(file, &tempMapName_langIndices[0])
        | !SFileReadTyped(file, &tempMapName_langIndices[1])
        | !SFileReadTyped(file, &tempMapName_langIndices[2])
        | !SFileReadTyped(file, &tempMapName_langIndices[3])
        | !SFileReadTyped(file, &tempMapName_langIndices[4])
        | !SFileReadTyped(file, &tempMapName_langIndices[5])
        | !SFileReadTyped(file, &tempMapName_langIndices[6])
        | !SFileReadTyped(file, &tempMapName_langIndices[7])
        | !SFileReadTyped(file, &tempMapName_langIndices[8])
        | !SFileReadTyped(file, &tempMapName_langIndices[9])
        | !SFileReadTyped(file, &tempMapName_langIndices[10])
        | !SFileReadTyped(file, &tempMapName_langIndices[11])
        | !SFileReadTyped(file, &tempMapName_langIndices[12])
        | !SFileReadTyped(file, &tempMapName_langIndices[13])
        | !SFileReadTyped(file, &tempMapName_langIndices[14])
        | !SFileReadTyped(file, &tempMapName_langIndices[15])
        | !SFileReadTyped(file, &tempMapName_flag)
        | !SFileReadTyped(file, &this->m_areaTableID)
        | !SFileReadTyped(file, &tempmapDescription0_langIndices[0])
        | !SFileReadTyped(file, &tempmapDescription0_langIndices[1])
        | !SFileReadTyped(file, &tempmapDescription0_langIndices[2])
        | !SFileReadTyped(file, &tempmapDescription0_langIndices[3])
        | !SFileReadTyped(file, &tempmapDescription0_langIndices[4])
        | !SFileReadTyped(file, &tempmapDescription0_langIndices[5])
        | !SFileReadTyped(file, &tempmapDescription0_langIndices[6])
        | !SFileReadTyped(file, &tempmapDescription0_langIndices[7])
        | !SFileReadTyped(file, &tempmapDescription0_langIndices[8])
        | !SFileReadTyped(file, &tempmapDescription0_langIndices[9])
        | !SFileReadTyped(file, &tempmapDescription0_langIndices[10])
        | !SFileReadTyped(file, &tempmapDescription0_langIndices[11])
        | !SFileReadTyped(file, &tempmapDescription0_langIndices[12])
        | !SFileReadTyped(file, &tempmapDescription0_langIndices[13])
        | !SFileReadTyped(file, &tempmapDescription0_langIndices[14])
        | !SFileReadTyped(file, &tempmapDescription0_langIndices[15])
        | !SFileReadTyped(file, &tempmapDescription0_flag)
        | !SFileReadTyped(file, &tempmapDescription1_langIndices[0])
        | !SFileReadTyped(file, &tempmapDescription1_langIndices[1])
        | !SFileReadTyped(file, &tempmapDescription1_langIndices[2])
        | !SFileReadTyped(file, &tempmapDescription1_langIndices[3])
        | !SFileReadTyped(file, &tempmapDescription1_langIndices[4])
        | !SFileReadTyped(file, &tempmapDescription1_langIndices[5])
        | !SFileReadTyped(file, &tempmapDescription1_langIndices[6])
        | !SFileReadTyped(file, &tempmapDescription1_langIndices[7])
        | !SFileReadTyped(file, &tempmapDescription1_langIndices[8])
        | !SFileReadTyped(file, &tempmapDescription1_langIndices[9])
        | !SFileReadTyped(file, &tempmapDescription1_langIndices[10])
        | !SFileReadTyped(file, &tempmapDescription1_langIndices[11])
        | !SFileReadTyped(file, &tempmapDescription1_langIndices[12])
        | !SFileReadTyped(file, &tempmapDescription1_langIndices[13])
        | !SFileReadTyped(file, &tempmapDescription1_langIndices[14])
        | !SFileReadTyped(file, &tempmapDescription1_langIndices[15])
        | !SFileReadTyped(file, &tempmapDescription1_flag)
        | !SFileReadTyped(file, &this->m_loadingScreenID)
        | !SFileReadTyped(file, &this->m_minimapIconScale)
        | !SFileReadTyped(file, &this->m_corpseMapID)
        | !SFileReadTyped(file, &this->m_corpse[0])
        | !SFileReadTyped(file, &this->m_corpse[1])
        | !SFileReadTyped(file, &this->m_timeOfDayOverride)
        | !SFileReadTyped(file, &this->m_expansionID)
        | !SFileReadTyped(file, &this->m_raidOffset)
        | !SFileReadTyped(file, &this->m_maxPlayers)) {
        return false;
    }

    if (stringBuffer) {
        this->m_Directory = &stringBuffer[tempDirectoryIndices[0]];
        this->m_MapName_lang = &stringBuffer[tempMapName_langIndices[s_locale]];
        this->m_mapDescription0 = &stringBuffer[tempmapDescription0_langIndices[s_locale]];
        this->m_mapDescription1 = &stringBuffer[tempmapDescription1_langIndices[s_locale]];
    } else {
        this->m_Directory = "";
        this->m_MapName_lang = "";
        this->m_mapDescription0 = "";
        this->m_mapDescription1 = "";
    }

    return true;
}
