#include "WoW/Source/DB/Rec/CameraShakesRec.h"
#include "Engine/Source/BlizzardCore/SFile2-Core.h"

CameraShakesRec::CameraShakesRec() {
}

CameraShakesRec::~CameraShakesRec() {
}

// VERIFY: fa1845b9 auto
// OFFSET: 0x008AAA90
const char* CameraShakesRec::GetFilename() {
    return "DBFilesClient\\CameraShakes.dbc";
}

// VERIFY: 6380c6e7 manual
// OFFSET: 0x008BCFA0
bool CameraShakesRec::Read(SFileImpl* file, const char* stringBuffer) {
    if (!SFileReadTyped(file, &this->m_id)
        | !SFileReadTyped(file, &this->m_shakeType)
        | !SFileReadTyped(file, &this->m_direction)
        | !SFileReadTyped(file, &this->m_amplitude)
        | !SFileReadTyped(file, &this->m_frequency)
        | !SFileReadTyped(file, &this->m_duration)
        | !SFileReadTyped(file, &this->m_phase)
        | !SFileReadTyped(file, &this->m_coefficient)) {
        return false;
    }

    return true;
}
