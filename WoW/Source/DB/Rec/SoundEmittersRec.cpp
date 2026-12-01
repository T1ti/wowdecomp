#include "WoW/Source/DB/Rec/SoundEmittersRec.h"
#include "Engine/Source/BlizzardCore/SFile2-Core.h"

SoundEmittersRec::SoundEmittersRec() {
}

SoundEmittersRec::~SoundEmittersRec() {
}

// VERIFY: 079de937 auto
// OFFSET: 0x008B6820
const char* SoundEmittersRec::GetFilename() {
    return "DBFilesClient\\SoundEmitters.dbc";
}

// VERIFY: db701d78 auto
// OFFSET: 0x008B6830
bool SoundEmittersRec::Read(SFileImpl* file, const char* stringBuffer) {
    uint32_t tempnameIndices[1];

    if (!SFileReadTyped(file, &this->m_id)
        | !SFileReadTyped(file, &this->m_position[0])
        | !SFileReadTyped(file, &this->m_position[1])
        | !SFileReadTyped(file, &this->m_position[2])
        | !SFileReadTyped(file, &this->m_direction[0])
        | !SFileReadTyped(file, &this->m_direction[1])
        | !SFileReadTyped(file, &this->m_direction[2])
        | !SFileReadTyped(file, &this->m_soundEntryAdvancedID)
        | !SFileReadTyped(file, &this->m_mapID)
        | !SFileReadTyped(file, &tempnameIndices[0])) {
        return false;
    }

    if (stringBuffer) {
        this->m_name = &stringBuffer[tempnameIndices[0]];
    } else {
        this->m_name = "";
    }

    return true;
}
