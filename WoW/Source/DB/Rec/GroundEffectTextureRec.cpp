#include "WoW/Source/DB/Rec/GroundEffectTextureRec.h"
#include "Engine/Source/BlizzardCore/SFile2-Core.h"

GroundEffectTextureRec::GroundEffectTextureRec() {
}

GroundEffectTextureRec::~GroundEffectTextureRec() {
}

// VERIFY: dbf854a7 auto
// OFFSET: 0x008AFEC0
const char* GroundEffectTextureRec::GetFilename() {
    return "DBFilesClient\\GroundEffectTexture.dbc";
}

bool GroundEffectTextureRec::Read(SFileImpl* file, const char* stringBuffer) {
    if (!SFileReadTyped(file, &this->m_id)
        | !SFileReadTyped(file, &this->m_doodadID)
        | !SFileReadTyped(file, &this->m_doodadWeight)
        | !SFileReadTyped(file, &this->m_density)
        | !SFileReadTyped(file, &this->m_sound)) {
        return false;
    }

    return true;
}
