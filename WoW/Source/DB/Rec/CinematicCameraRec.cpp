#include "WoW/Source/DB/Rec/CinematicCameraRec.h"
#include "Engine/Source/BlizzardCore/SFile2-Core.h"

CinematicCameraRec::CinematicCameraRec() {
}

CinematicCameraRec::~CinematicCameraRec() {
}

// VERIFY: dd2eea75 auto
// OFFSET: 0x008ACE60
const char* CinematicCameraRec::GetFilename() {
    return "DBFilesClient\\CinematicCamera.dbc";
}

// VERIFY: 1270de90 manual
// OFFSET: 0x008ACE70
bool CinematicCameraRec::Read(SFileImpl* file, const char* stringBuffer) {
    uint32_t tempmodelIndices[1];

    if (!SFileReadTyped(file, &this->m_id)
        | !SFileReadTyped(file, &tempmodelIndices[0])
        | !SFileReadTyped(file, &this->m_soundID)
        | !SFileReadTyped(file, &this->m_origin[0])
        | !SFileReadTyped(file, &this->m_origin[1])
        | !SFileReadTyped(file, &this->m_origin[2])
        | !SFileReadTyped(file, &this->m_originFacing)) {
        return false;
    }

    if (stringBuffer) {
        this->m_model = &stringBuffer[tempmodelIndices[0]];
    } else {
        this->m_model = "";
    }

    return true;
}
