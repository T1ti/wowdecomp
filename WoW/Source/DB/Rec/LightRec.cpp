#include "WoW/Source/DB/Rec/LightRec.h"
#include "Engine/Source/BlizzardCore/SFile2-Core.h"

LightRec::LightRec() {
}

LightRec::~LightRec() {
}

// VERIFY: 873bd1a8 auto
// OFFSET: 0x008BDFE0
const char* LightRec::GetFilename() {
    return "DBFilesClient\\Light.dbc";
}

// VERIFY: 65edd4a3 manual
// OFFSET: 0x008BDFF0
bool LightRec::Read(SFileImpl* file, const char* stringBuffer) {
    if (!SFileReadTyped(file, &this->m_id)
        | !SFileReadTyped(file, &this->m_continentID)
        | !SFileReadTyped(file, &this->m_gameCoords[0])
        | !SFileReadTyped(file, &this->m_gameCoords[1])
        | !SFileReadTyped(file, &this->m_gameCoords[2])
        | !SFileReadTyped(file, &this->m_gameFalloff.l)
        | !SFileReadTyped(file, &this->m_gameFalloff.h)
        | !SFileReadTyped(file, &this->m_lightParamsID)) {
        return false;
    }

    return true;
}
