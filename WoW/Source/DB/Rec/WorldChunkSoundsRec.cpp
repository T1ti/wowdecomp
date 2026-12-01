#include "WoW/Source/DB/Rec/WorldChunkSoundsRec.h"
#include "Engine/Source/BlizzardCore/SFile2-Core.h"

WorldChunkSoundsRec::WorldChunkSoundsRec() {
}

WorldChunkSoundsRec::~WorldChunkSoundsRec() {
}

// VERIFY: 5575c9af auto
// OFFSET: 0x008BD0B0
const char* WorldChunkSoundsRec::GetFilename() {
    return "DBFilesClient\\WorldChunkSounds.dbc";
}

bool WorldChunkSoundsRec::Read(SFileImpl* file, const char* stringBuffer) {
    if (!SFileReadTyped(file, &this->m_id)
        | !SFileReadTyped(file, &this->m_chunkX)
        | !SFileReadTyped(file, &this->m_chunkY)
        | !SFileReadTyped(file, &this->m_subchunkX)
        | !SFileReadTyped(file, &this->m_subchunkY)
        | !SFileReadTyped(file, &this->m_zoneIntroMusicID)
        | !SFileReadTyped(file, &this->m_zoneMusicID)
        | !SFileReadTyped(file, &this->m_soundAmbienceID)
        | !SFileReadTyped(file, &this->m_soundProviderPreferencesID)) {
        return false;
    }

    return true;
}
