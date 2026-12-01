#include "WoW/Source/DB/Rec/WorldMapOverlayRec.h"
#include "Engine/Source/BlizzardCore/SFile2-Core.h"

WorldMapOverlayRec::WorldMapOverlayRec() {
}

WorldMapOverlayRec::~WorldMapOverlayRec() {
}

// VERIFY: 563e0689 auto
// OFFSET: 0x008BBB90
const char* WorldMapOverlayRec::GetFilename() {
    return "DBFilesClient\\WorldMapOverlay.dbc";
}

// VERIFY: 4b486167 auto
// OFFSET: 0x008BBBA0
bool WorldMapOverlayRec::Read(SFileImpl* file, const char* stringBuffer) {
    uint32_t temptextureNameIndices[1];

    if (!SFileReadTyped(file, &this->m_id)
        | !SFileReadTyped(file, &this->m_mapAreaID)
        | !SFileReadTyped(file, &this->m_areaID)
        | !SFileReadTyped(file, &this->m_mapPointX)
        | !SFileReadTyped(file, &this->m_mapPointY)
        | !SFileReadTyped(file, &temptextureNameIndices[0])
        | !SFileReadTyped(file, &this->m_textureWidth)
        | !SFileReadTyped(file, &this->m_textureHeight)
        | !SFileReadTyped(file, &this->m_offsetX)
        | !SFileReadTyped(file, &this->m_offsetY)
        | !SFileReadTyped(file, &this->m_hitRectTop)
        | !SFileReadTyped(file, &this->m_hitRectLeft)
        | !SFileReadTyped(file, &this->m_hitRectBottom)
        | !SFileReadTyped(file, &this->m_hitRectRight)) {
        return false;
    }

    if (stringBuffer) {
        this->m_textureName = &stringBuffer[temptextureNameIndices[0]];
    } else {
        this->m_textureName = "";
    }

    return true;
}
