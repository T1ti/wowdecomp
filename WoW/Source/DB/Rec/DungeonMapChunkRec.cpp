#include "WoW/Source/DB/Rec/DungeonMapChunkRec.h"
#include "Engine/Source/BlizzardCore/SFile2-Core.h"

DungeonMapChunkRec::DungeonMapChunkRec() {
}

DungeonMapChunkRec::~DungeonMapChunkRec() {
}

// VERIFY: 70f0f040 auto
// OFFSET: 0x008AED20
const char* DungeonMapChunkRec::GetFilename() {
    return "DBFilesClient\\DungeonMapChunk.dbc";
}

bool DungeonMapChunkRec::Read(SFileImpl* file, const char* stringBuffer) {
    if (!SFileReadTyped(file, &this->m_id)
        | !SFileReadTyped(file, &this->m_mapID)
        | !SFileReadTyped(file, &this->m_wmogroupID)
        | !SFileReadTyped(file, &this->m_dungeonMapID)
        | !SFileReadTyped(file, &this->m_minZ)) {
        return false;
    }

    return true;
}
