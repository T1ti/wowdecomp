#include "WoW/Source/DB/Rec/DeathThudLookupsRec.h"
#include "Engine/Source/BlizzardCore/SFile2-Core.h"

DeathThudLookupsRec::DeathThudLookupsRec() {
}

DeathThudLookupsRec::~DeathThudLookupsRec() {
}

// VERIFY: 9abd5533 auto
// OFFSET: 0x008AE670
const char* DeathThudLookupsRec::GetFilename() {
    return "DBFilesClient\\DeathThudLookups.dbc";
}

bool DeathThudLookupsRec::Read(SFileImpl* file, const char* stringBuffer) {
    if (!SFileReadTyped(file, &this->m_id)
        | !SFileReadTyped(file, &this->m_sizeClass)
        | !SFileReadTyped(file, &this->m_terrainTypeSoundID)
        | !SFileReadTyped(file, &this->m_soundEntryID)
        | !SFileReadTyped(file, &this->m_soundEntryIdwater)) {
        return false;
    }

    return true;
}
