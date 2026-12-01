#include "WoW/Source/DB/Rec/WorldMapTransformsRec.h"
#include "Engine/Source/BlizzardCore/SFile2-Core.h"

WorldMapTransformsRec::WorldMapTransformsRec() {
}

WorldMapTransformsRec::~WorldMapTransformsRec() {
}

// VERIFY: 9d3c1a2c auto
// OFFSET: 0x008BBD90
const char* WorldMapTransformsRec::GetFilename() {
    return "DBFilesClient\\WorldMapTransforms.dbc";
}

bool WorldMapTransformsRec::Read(SFileImpl* file, const char* stringBuffer) {
    if (!SFileReadTyped(file, &this->m_id)
        | !SFileReadTyped(file, &this->m_mapID)
        | !SFileReadTyped(file, &this->m_regionMin[0])
        | !SFileReadTyped(file, &this->m_regionMin[1])
        | !SFileReadTyped(file, &this->m_regionMax[0])
        | !SFileReadTyped(file, &this->m_regionMax[1])
        | !SFileReadTyped(file, &this->m_newMapID)
        | !SFileReadTyped(file, &this->m_regionOffset[0])
        | !SFileReadTyped(file, &this->m_regionOffset[1])
        | !SFileReadTyped(file, &this->m_newDungeonMapID)) {
        return false;
    }

    return true;
}
