#include "WoW/Source/DB/Rec/FootstepTerrainLookupRec.h"
#include "Engine/Source/BlizzardCore/SFile2-Core.h"

FootstepTerrainLookupRec::FootstepTerrainLookupRec() {
}

FootstepTerrainLookupRec::~FootstepTerrainLookupRec() {
}

// VERIFY: 26ae3b6e auto
// OFFSET: 0x008AF9F0
const char* FootstepTerrainLookupRec::GetFilename() {
    return "DBFilesClient\\FootstepTerrainLookup.dbc";
}

bool FootstepTerrainLookupRec::Read(SFileImpl* file, const char* stringBuffer) {
    if (!SFileReadTyped(file, &this->m_id)
        | !SFileReadTyped(file, &this->m_creatureFootstepID)
        | !SFileReadTyped(file, &this->m_terrainSoundID)
        | !SFileReadTyped(file, &this->m_soundID)
        | !SFileReadTyped(file, &this->m_soundIdsplash)) {
        return false;
    }

    return true;
}
