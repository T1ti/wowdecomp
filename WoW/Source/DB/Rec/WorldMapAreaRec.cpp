#include "WoW/Source/DB/Rec/WorldMapAreaRec.h"
#include "Engine/Source/BlizzardCore/SFile2-Core.h"

WorldMapAreaRec::WorldMapAreaRec() {
}

WorldMapAreaRec::~WorldMapAreaRec() {
}

// VERIFY: a38996c2 auto
// OFFSET: 0x008BB800
const char* WorldMapAreaRec::GetFilename() {
    return "DBFilesClient\\WorldMapArea.dbc";
}

// VERIFY: b517c9b5 auto
// OFFSET: 0x008BB810
bool WorldMapAreaRec::Read(SFileImpl* file, const char* stringBuffer) {
    uint32_t tempareaNameIndices[1];

    if (!SFileReadTyped(file, &this->m_ID)
        | !SFileReadTyped(file, &this->m_mapID)
        | !SFileReadTyped(file, &this->m_areaID)
        | !SFileReadTyped(file, &tempareaNameIndices[0])
        | !SFileReadTyped(file, &this->m_locLeft)
        | !SFileReadTyped(file, &this->m_locRight)
        | !SFileReadTyped(file, &this->m_locTop)
        | !SFileReadTyped(file, &this->m_locBottom)
        | !SFileReadTyped(file, &this->m_displayMapID)
        | !SFileReadTyped(file, &this->m_defaultDungeonFloor)
        | !SFileReadTyped(file, &this->m_parentWorldMapID)) {
        return false;
    }

    if (stringBuffer) {
        this->m_areaName = &stringBuffer[tempareaNameIndices[0]];
    } else {
        this->m_areaName = "";
    }

    return true;
}
