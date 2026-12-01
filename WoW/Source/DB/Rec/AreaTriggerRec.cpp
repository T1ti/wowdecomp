#include "WoW/Source/DB/Rec/AreaTriggerRec.h"
#include "Engine/Source/BlizzardCore/SFile2-Core.h"

AreaTriggerRec::AreaTriggerRec() {
}

AreaTriggerRec::~AreaTriggerRec() {
}

// VERIFY: 5c27e72a auto
// OFFSET: 0x008AA0E0
const char* AreaTriggerRec::GetFilename() {
    return "DBFilesClient\\AreaTrigger.dbc";
}

// VERIFY: b80c185a auto
// OFFSET: 0x008BBDA0
bool AreaTriggerRec::Read(SFileImpl* file, const char* stringBuffer) {
    if (!SFileReadTyped(file, &this->m_id)
        | !SFileReadTyped(file, &this->m_continentID)
        | !SFileReadTyped(file, &this->m_pos[0])
        | !SFileReadTyped(file, &this->m_pos[1])
        | !SFileReadTyped(file, &this->m_pos[2])
        | !SFileReadTyped(file, &this->m_radius)
        | !SFileReadTyped(file, &this->m_boxLength)
        | !SFileReadTyped(file, &this->m_boxWidth)
        | !SFileReadTyped(file, &this->m_boxHeight)
        | !SFileReadTyped(file, &this->m_boxYaw)) {
        return false;
    }

    return true;
}
