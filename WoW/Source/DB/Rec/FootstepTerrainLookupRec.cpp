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
    if (!SFileReadTyped(file, &this->m_ID)
        | !SFileReadTyped(file, &this->m_CreatureFootstepID)
        | !SFileReadTyped(file, &this->m_TerrainSoundID)
        | !SFileReadTyped(file, &this->m_SoundID)
        | !SFileReadTyped(file, &this->m_SoundIDSplash)) {
        return false;
    }

    return true;
}
