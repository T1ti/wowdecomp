#include "WoW/Source/DB/Rec/SoundSamplePreferencesRec.h"
#include "Engine/Source/BlizzardCore/SFile2-Core.h"

SoundSamplePreferencesRec::SoundSamplePreferencesRec() {
}

SoundSamplePreferencesRec::~SoundSamplePreferencesRec() {
}

// VERIFY: 2f967a0e auto
// OFFSET: 0x008B7050
const char* SoundSamplePreferencesRec::GetFilename() {
    return "DBFilesClient\\SoundSamplePreferences.dbc";
}

// VERIFY: df02054d auto
// OFFSET: 0x008B7060
bool SoundSamplePreferencesRec::Read(SFileImpl* file, const char* stringBuffer) {
    if (!SFileReadTyped(file, &this->m_id)
        | !SFileReadTyped(file, &this->m_field0603592001)
        | !SFileReadTyped(file, &this->m_field0603592002)
        | !SFileReadTyped(file, &this->m_eax2SampleRoom)
        | !SFileReadTyped(file, &this->m_field0603592004)
        | !SFileReadTyped(file, &this->m_field0603592005)
        | !SFileReadTyped(file, &this->m_field0603592006)
        | !SFileReadTyped(file, &this->m_field0603592007)
        | !SFileReadTyped(file, &this->m_eax2SampleOcclusionLfratio)
        | !SFileReadTyped(file, &this->m_eax2SampleOcclusionRoomRatio)
        | !SFileReadTyped(file, &this->m_field0603592010)
        | !SFileReadTyped(file, &this->m_eax1EffectLevel)
        | !SFileReadTyped(file, &this->m_field0603592012)
        | !SFileReadTyped(file, &this->m_field0603592013)
        | !SFileReadTyped(file, &this->m_eax3SampleExclusion)
        | !SFileReadTyped(file, &this->m_field0603592015)
        | !SFileReadTyped(file, &this->m_field0603592016)) {
        return false;
    }

    return true;
}
