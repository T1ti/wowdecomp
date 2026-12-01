#include "WoW/Source/DB/Rec/DungeonMapRec.h"
#include "Engine/Source/BlizzardCore/SFile2-Core.h"

DungeonMapRec::DungeonMapRec() {
}

DungeonMapRec::~DungeonMapRec() {
}

// VERIFY: 6e4c6357 auto
// OFFSET: 0x008AED10
const char* DungeonMapRec::GetFilename() {
    return "DBFilesClient\\DungeonMap.dbc";
}

bool DungeonMapRec::Read(SFileImpl* file, const char* stringBuffer) {
    if (!SFileReadTyped(file, &this->m_id)
        | !SFileReadTyped(file, &this->m_mapID)
        | !SFileReadTyped(file, &this->m_floorIndex)
        | !SFileReadTyped(file, &this->m_boundsX.l)
        | !SFileReadTyped(file, &this->m_boundsX.h)
        | !SFileReadTyped(file, &this->m_boundsY.l)
        | !SFileReadTyped(file, &this->m_boundsY.h)
        | !SFileReadTyped(file, &this->m_parentWorldMapID)) {
        return false;
    }

    return true;
}
