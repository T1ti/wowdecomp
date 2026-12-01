#include "WoW/Source/DB/Rec/TransportRotationRec.h"
#include "Engine/Source/BlizzardCore/SFile2-Core.h"

TransportRotationRec::TransportRotationRec() {
}

TransportRotationRec::~TransportRotationRec() {
}

// VERIFY: 42085d5b auto
// OFFSET: 0x008BA720
const char* TransportRotationRec::GetFilename() {
    return "DBFilesClient\\TransportRotation.dbc";
}

bool TransportRotationRec::Read(SFileImpl* file, const char* stringBuffer) {
    if (!SFileReadTyped(file, &this->m_id)
        | !SFileReadTyped(file, &this->m_gameObjectsID)
        | !SFileReadTyped(file, &this->m_TimeIndex)
        | !SFileReadTyped(file, &this->m_rot[0])
        | !SFileReadTyped(file, &this->m_rot[1])
        | !SFileReadTyped(file, &this->m_rot[2])
        | !SFileReadTyped(file, &this->m_rot[3])) {
        return false;
    }

    return true;
}
