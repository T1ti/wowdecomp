#include "WoW/Source/DB/Rec/SoundWaterTypeRec.h"
#include "Engine/Source/BlizzardCore/SFile2-Core.h"

SoundWaterTypeRec::SoundWaterTypeRec() {
}

SoundWaterTypeRec::~SoundWaterTypeRec() {
}

// VERIFY: 2e16a9ad auto
// OFFSET: 0x008B7280
const char* SoundWaterTypeRec::GetFilename() {
    return "DBFilesClient\\SoundWaterType.dbc";
}

bool SoundWaterTypeRec::Read(SFileImpl* file, const char* stringBuffer) {
    if (!SFileReadTyped(file, &this->m_ID)
        | !SFileReadTyped(file, &this->m_soundType)
        | !SFileReadTyped(file, &this->m_soundSubtype)
        | !SFileReadTyped(file, &this->m_SoundID)) {
        return false;
    }

    return true;
}
