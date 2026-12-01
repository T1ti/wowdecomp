#include "WoW/Source/DB/Rec/LiquidTypeRec.h"
#include "Engine/Source/BlizzardCore/SFile2-Core.h"

LiquidTypeRec::LiquidTypeRec() {
}

LiquidTypeRec::~LiquidTypeRec() {
}

// VERIFY: 43e47a4a auto
// OFFSET: 0x008B2710
const char* LiquidTypeRec::GetFilename() {
    return "DBFilesClient\\LiquidType.dbc";
}

// VERIFY: 19bc1530 auto
// OFFSET: 0x008B2720
bool LiquidTypeRec::Read(SFileImpl* file, const char* stringBuffer) {
    uint32_t tempnameIndices[1];
    uint32_t temptextureIndices[6];

    if (!SFileReadTyped(file, &this->m_id)
        | !SFileReadTyped(file, &tempnameIndices[0])
        | !SFileReadTyped(file, &this->m_flags)
        | !SFileReadTyped(file, &this->m_basicType)
        | !SFileReadTyped(file, &this->m_soundID)
        | !SFileReadTyped(file, &this->m_spellID)
        | !SFileReadTyped(file, &this->m_maxDarkenDepth)
        | !SFileReadTyped(file, &this->m_fogDarkenIntensity)
        | !SFileReadTyped(file, &this->m_ambDarkenIntensity)
        | !SFileReadTyped(file, &this->m_dirDarkenIntensity)
        | !SFileReadTyped(file, &this->m_lightID)
        | !SFileReadTyped(file, &this->m_particleScale)
        | !SFileReadTyped(file, &this->m_particleMovement)
        | !SFileReadTyped(file, &this->m_particleTexSlots)
        | !SFileReadTyped(file, &this->m_materialID)
        | !SFileReadTyped(file, &temptextureIndices[0])
        | !SFileReadTyped(file, &temptextureIndices[1])
        | !SFileReadTyped(file, &temptextureIndices[2])
        | !SFileReadTyped(file, &temptextureIndices[3])
        | !SFileReadTyped(file, &temptextureIndices[4])
        | !SFileReadTyped(file, &temptextureIndices[5])
        | !SFileReadTyped(file, &this->m_color)
        | !SFileReadTyped(file, &this->m_float)
        | !SFileReadTyped(file, &this->m_int)) {
        return false;
    }

    if (stringBuffer) {
        this->m_name = &stringBuffer[tempnameIndices[0]];
        this->m_texture[0] = &stringBuffer[temptextureIndices[0]];
        this->m_texture[1] = &stringBuffer[temptextureIndices[1]];
        this->m_texture[2] = &stringBuffer[temptextureIndices[2]];
        this->m_texture[3] = &stringBuffer[temptextureIndices[3]];
        this->m_texture[4] = &stringBuffer[temptextureIndices[4]];
        this->m_texture[5] = &stringBuffer[temptextureIndices[5]];
    } else {
        this->m_name = "";
        this->m_texture[0] = "";
        this->m_texture[1] = "";
        this->m_texture[2] = "";
        this->m_texture[3] = "";
        this->m_texture[4] = "";
        this->m_texture[5] = "";
    }

    return true;
}
