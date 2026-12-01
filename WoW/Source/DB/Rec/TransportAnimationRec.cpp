#include "WoW/Source/DB/Rec/TransportAnimationRec.h"
#include "Engine/Source/BlizzardCore/SFile2-Core.h"

TransportAnimationRec::TransportAnimationRec() {
}

TransportAnimationRec::~TransportAnimationRec() {
}

// VERIFY: 855c5094 auto
// OFFSET: 0x008BA590
const char* TransportAnimationRec::GetFilename() {
    return "DBFilesClient\\TransportAnimation.dbc";
}

bool TransportAnimationRec::Read(SFileImpl* file, const char* stringBuffer) {
    if (!SFileReadTyped(file, &this->m_id)
        | !SFileReadTyped(file, &this->m_transportID)
        | !SFileReadTyped(file, &this->m_TimeIndex)
        | !SFileReadTyped(file, &this->m_pos[0])
        | !SFileReadTyped(file, &this->m_pos[1])
        | !SFileReadTyped(file, &this->m_pos[2])
        | !SFileReadTyped(file, &this->m_sequenceID)) {
        return false;
    }

    return true;
}
