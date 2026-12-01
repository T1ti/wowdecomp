#include "WoW/Source/DB/Rec/EmotesTextSoundRec.h"
#include "Engine/Source/BlizzardCore/SFile2-Core.h"

EmotesTextSoundRec::EmotesTextSoundRec() {
}

EmotesTextSoundRec::~EmotesTextSoundRec() {
}

// VERIFY: 4ddeeb20 auto
// OFFSET: 0x008AEDE0
const char* EmotesTextSoundRec::GetFilename() {
    return "DBFilesClient\\EmotesTextSound.dbc";
}

bool EmotesTextSoundRec::Read(SFileImpl* file, const char* stringBuffer) {
    if (!SFileReadTyped(file, &this->m_id)
        | !SFileReadTyped(file, &this->m_emotesTextID)
        | !SFileReadTyped(file, &this->m_raceID)
        | !SFileReadTyped(file, &this->m_sexID)
        | !SFileReadTyped(file, &this->m_soundID)) {
        return false;
    }

    return true;
}
