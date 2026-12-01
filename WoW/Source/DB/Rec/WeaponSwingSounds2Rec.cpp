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
    if (!SFileReadTyped(file, &this->m_id)
        | !SFileReadTyped(file, &this->m_swingType)
        | !SFileReadTyped(file, &this->m_crit)
        | !SFileReadTyped(file, &this->m_soundID)) {
        return false;
    }

    return true;
}
