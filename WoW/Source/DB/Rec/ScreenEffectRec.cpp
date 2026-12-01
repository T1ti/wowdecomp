#include "WoW/Source/DB/Rec/ScreenEffectRec.h"
#include "Engine/Source/BlizzardCore/SFile2-Core.h"

ScreenEffectRec::ScreenEffectRec() {
}

ScreenEffectRec::~ScreenEffectRec() {
}

// VERIFY: 1bc12675 auto
// OFFSET: 0x008B5A30
const char* ScreenEffectRec::GetFilename() {
    return "DBFilesClient\\ScreenEffect.dbc";
}

// VERIFY: 8368d1ea manual
// OFFSET: 0x008B5A40
bool ScreenEffectRec::Read(SFileImpl* file, const char* stringBuffer) {
    uint32_t tempnameIndices[1];

    if (!SFileReadTyped(file, &this->m_id)
        | !SFileReadTyped(file, &tempnameIndices[0])
        | !SFileReadTyped(file, &this->m_effect)
        | !SFileReadTyped(file, &this->m_param)
        | !SFileReadTyped(file, &this->m_lightParamsID)
        | !SFileReadTyped(file, &this->m_soundAmbienceID)
        | !SFileReadTyped(file, &this->m_zoneMusicID)) {
        return false;
    }

    if (stringBuffer) {
        this->m_name = &stringBuffer[tempnameIndices[0]];
    } else {
        this->m_name = "";
    }

    return true;
}
