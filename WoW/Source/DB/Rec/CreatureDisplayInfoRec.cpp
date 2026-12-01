#include "WoW/Source/DB/Rec/CreatureDisplayInfoRec.h"
#include "Engine/Source/BlizzardCore/SFile2-Core.h"

CreatureDisplayInfoRec::CreatureDisplayInfoRec() {
}

CreatureDisplayInfoRec::~CreatureDisplayInfoRec() {
}

// VERIFY: 818e431a auto
// OFFSET: 0x008AD1C0
const char* CreatureDisplayInfoRec::GetFilename() {
    return "DBFilesClient\\CreatureDisplayInfo.dbc";
}

// VERIFY: 2c948a2c auto
// OFFSET: 0x008AD1D0
bool CreatureDisplayInfoRec::Read(SFileImpl* file, const char* stringBuffer) {
    uint32_t temptextureVariationIndices[3];
    uint32_t tempportraitTextureNameIndices[1];

    if (!SFileReadTyped(file, &this->m_ID)
        | !SFileReadTyped(file, &this->m_modelID)
        | !SFileReadTyped(file, &this->m_soundID)
        | !SFileReadTyped(file, &this->m_extendedDisplayInfoID)
        | !SFileReadTyped(file, &this->m_creatureModelScale)
        | !SFileReadTyped(file, &this->m_creatureModelAlpha)
        | !SFileReadTyped(file, &temptextureVariationIndices[0])
        | !SFileReadTyped(file, &temptextureVariationIndices[1])
        | !SFileReadTyped(file, &temptextureVariationIndices[2])
        | !SFileReadTyped(file, &tempportraitTextureNameIndices[0])
        | !SFileReadTyped(file, &this->m_sizeClass)
        | !SFileReadTyped(file, &this->m_bloodID)
        | !SFileReadTyped(file, &this->m_npcsoundID)
        | !SFileReadTyped(file, &this->m_particleColorID)
        | !SFileReadTyped(file, &this->m_creatureGeosetData)
        | !SFileReadTyped(file, &this->m_objectEffectPackageID)) {
        return false;
    }

    if (stringBuffer) {
        this->m_textureVariation[0] = &stringBuffer[temptextureVariationIndices[0]];
        this->m_textureVariation[1] = &stringBuffer[temptextureVariationIndices[1]];
        this->m_textureVariation[2] = &stringBuffer[temptextureVariationIndices[2]];
        this->m_portraitTextureName = &stringBuffer[tempportraitTextureNameIndices[0]];
    } else {
        this->m_textureVariation[0] = "";
        this->m_textureVariation[1] = "";
        this->m_textureVariation[2] = "";
        this->m_portraitTextureName = "";
    }

    return true;
}
