#include "WoW/Source/DB/Rec/TerrainTypeRec.h"
#include "Engine/Source/BlizzardCore/SFile2-Core.h"

TerrainTypeRec::TerrainTypeRec() {
}

TerrainTypeRec::~TerrainTypeRec() {
}

// VERIFY: 0f543dc1 auto
// OFFSET: 0x008BA1A0
const char* TerrainTypeRec::GetFilename() {
    return "DBFilesClient\\TerrainType.dbc";
}

// VERIFY: c0318443 manual
// OFFSET: 0x008BA1B0
bool TerrainTypeRec::Read(SFileImpl* file, const char* stringBuffer) {
    uint32_t tempterrainDescIndices[1];

    if (!SFileReadTyped(file, &this->m_terrainID)
        | !SFileReadTyped(file, &tempterrainDescIndices[0])
        | !SFileReadTyped(file, &this->m_footstepSprayRun)
        | !SFileReadTyped(file, &this->m_footstepSprayWalk)
        | !SFileReadTyped(file, &this->m_soundID)
        | !SFileReadTyped(file, &this->m_flags)) {
        return false;
    }

    if (stringBuffer) {
        this->m_terrainDesc = &stringBuffer[tempterrainDescIndices[0]];
    } else {
        this->m_terrainDesc = "";
    }

    return true;
}
