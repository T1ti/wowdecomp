#include "WoW/Source/DB/Rec/WeaponImpactSoundsRec.h"
#include "Engine/Source/BlizzardCore/SFile2-Core.h"

WeaponImpactSoundsRec::WeaponImpactSoundsRec() {
}

WeaponImpactSoundsRec::~WeaponImpactSoundsRec() {
}

// VERIFY: c3998070 auto
// OFFSET: 0x008BB620
const char* WeaponImpactSoundsRec::GetFilename() {
    return "DBFilesClient\\WeaponImpactSounds.dbc";
}

// VERIFY: c4a4da4c manual
// OFFSET: 0x008BB630
bool WeaponImpactSoundsRec::Read(SFileImpl* file, const char* stringBuffer) {
    if (!SFileReadTyped(file, &this->m_ID)
        | !SFileReadTyped(file, &this->m_WeaponSubClassID)
        | !SFileReadTyped(file, &this->m_ParrySoundType)
        | !SFileReadTyped(file, &this->m_impactSoundID)
        | !SFileReadTyped(file, &this->m_critImpactSoundID)) {
        return false;
    }

    return true;
}
