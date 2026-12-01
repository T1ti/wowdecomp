#include "WoW/Source/DB/Rec/LightParamsRec.h"
#include "Engine/Source/BlizzardCore/SFile2-Core.h"

LightParamsRec::LightParamsRec() {
}

LightParamsRec::~LightParamsRec() {
}

// VERIFY: 4c6cf0ab auto
// OFFSET: 0x008BDFD0
const char* LightParamsRec::GetFilename() {
    return "DBFilesClient\\LightParams.dbc";
}

// VERIFY: 4ceb7b5a manual
// OFFSET: 0x008BD0C0
bool LightParamsRec::Read(SFileImpl* file, const char* stringBuffer) {
    if (!SFileReadTyped(file, &this->m_id)
        | !SFileReadTyped(file, &this->m_highlightSky)
        | !SFileReadTyped(file, &this->m_lightSkyboxID)
        | !SFileReadTyped(file, &this->m_cloudTypeID)
        | !SFileReadTyped(file, &this->m_glow)
        | !SFileReadTyped(file, &this->m_waterShallowAlpha)
        | !SFileReadTyped(file, &this->m_waterDeepAlpha)
        | !SFileReadTyped(file, &this->m_oceanShallowAlpha)
        | !SFileReadTyped(file, &this->m_oceanDeepAlpha)) {
        return false;
    }

    return true;
}
