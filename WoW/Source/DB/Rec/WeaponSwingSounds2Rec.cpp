#include "WoW/Source/DB/Rec/WeaponSwingSounds2Rec.h"
#include "Engine/Source/BlizzardCore/SFile2-Core.h"

WeaponSwingSounds2Rec::WeaponSwingSounds2Rec() {
}

WeaponSwingSounds2Rec::~WeaponSwingSounds2Rec() {
}

// VERIFY: 2c179fc0 auto
// OFFSET: 0x008BB6E0
const char* WeaponSwingSounds2Rec::GetFilename() {
    return "DBFilesClient\\WeaponSwingSounds2.dbc";
}

bool WeaponSwingSounds2Rec::Read(SFileImpl* file, const char* stringBuffer) {
    if (!SFileReadTyped(file, &this->m_ID)
        | !SFileReadTyped(file, &this->m_SwingType)
        | !SFileReadTyped(file, &this->m_Crit)
        | !SFileReadTyped(file, &this->m_SoundID)) {
        return false;
    }

    return true;
}
