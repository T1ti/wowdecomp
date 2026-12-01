#include "WoW/Source/DB/Rec/SoundFilterElemRec.h"
#include "Engine/Source/BlizzardCore/SFile2-Core.h"

SoundFilterElemRec::SoundFilterElemRec() {
}

SoundFilterElemRec::~SoundFilterElemRec() {
}

// VERIFY: d8e57a84 auto
// OFFSET: 0x008BD7F0
const char* SoundFilterElemRec::GetFilename() {
    return "DBFilesClient\\SoundFilterElem.dbc";
}

// VERIFY: 6839f692 manual
// OFFSET: 0x008BD800
bool SoundFilterElemRec::Read(SFileImpl* file, const char* stringBuffer) {
    if (!SFileReadTyped(file, &this->m_id)
        | !SFileReadTyped(file, &this->m_soundFilterID)
        | !SFileReadTyped(file, &this->m_orderIndex)
        | !SFileReadTyped(file, &this->m_filterType)
        | !SFileReadTyped(file, &this->m_params)) {
        return false;
    }

    return true;
}
