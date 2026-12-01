#include "WoW/Source/DB/Rec/WorldStateZoneSoundsRec.h"
#include "Engine/Source/BlizzardCore/SFile2-Core.h"

WorldStateZoneSoundsRec::WorldStateZoneSoundsRec() {
}

WorldStateZoneSoundsRec::~WorldStateZoneSoundsRec() {
}

// VERIFY: 294489af auto
// OFFSET: 0x008BCF90
const char* WorldStateZoneSoundsRec::GetFilename() {
    return "DBFilesClient\\WorldStateZoneSounds.dbc";
}

bool WorldStateZoneSoundsRec::Read(SFileImpl* file, const char* stringBuffer) {
    if (!SFileReadTyped(file, &this->m_worldStateID)
        | !SFileReadTyped(file, &this->m_worldStateValue)
        | !SFileReadTyped(file, &this->m_areaID)
        | !SFileReadTyped(file, &this->m_wmoareaID)
        | !SFileReadTyped(file, &this->m_zoneIntroMusicID)
        | !SFileReadTyped(file, &this->m_zoneMusicID)
        | !SFileReadTyped(file, &this->m_soundAmbienceID)
        | !SFileReadTyped(file, &this->m_soundProviderPreferencesID)) {
        return false;
    }

    return true;
}
