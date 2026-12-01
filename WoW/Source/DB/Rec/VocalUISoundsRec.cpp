#include "WoW/Source/DB/Rec/VocalUISoundsRec.h"
#include "Engine/Source/BlizzardCore/SFile2-Core.h"

VocalUISoundsRec::VocalUISoundsRec() {
}

VocalUISoundsRec::~VocalUISoundsRec() {
}

// VERIFY: 7b858b7b auto
// OFFSET: 0x008BB560
const char* VocalUISoundsRec::GetFilename() {
    return "DBFilesClient\\VocalUISounds.dbc";
}

// VERIFY: bb1de7f2 manual
// OFFSET: 0x008BB570
bool VocalUISoundsRec::Read(SFileImpl* file, const char* stringBuffer) {
    if (!SFileReadTyped(file, &this->m_ID)
        | !SFileReadTyped(file, &this->m_vocalUIEnum)
        | !SFileReadTyped(file, &this->m_raceID)
        | !SFileReadTyped(file, &this->m_NormalSoundID)
        | !SFileReadTyped(file, &this->m_PissedSoundID)) {
        return false;
    }

    return true;
}
