#include "WoW/Source/DB/Rec/WeatherRec.h"
#include "Engine/Source/BlizzardCore/SFile2-Core.h"

WeatherRec::WeatherRec() {
}

WeatherRec::~WeatherRec() {
}

// VERIFY: 9a849373 auto
// OFFSET: 0x008BB6F0
const char* WeatherRec::GetFilename() {
    return "DBFilesClient\\Weather.dbc";
}

// VERIFY: fea22a4f manual
// OFFSET: 0x008BB700
bool WeatherRec::Read(SFileImpl* file, const char* stringBuffer) {
    uint32_t tempeffectTextureIndices[1];

    if (!SFileReadTyped(file, &this->m_id)
        | !SFileReadTyped(file, &this->m_ambienceID)
        | !SFileReadTyped(file, &this->m_effectType)
        | !SFileReadTyped(file, &this->m_transitionSkyBox)
        | !SFileReadTyped(file, &this->m_effectColor)
        | !SFileReadTyped(file, &tempeffectTextureIndices[0])) {
        return false;
    }

    if (stringBuffer) {
        this->m_effectTexture = &stringBuffer[tempeffectTextureIndices[0]];
    } else {
        this->m_effectTexture = "";
    }

    return true;
}
