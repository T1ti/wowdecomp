#include "WoW/Source/DB/Rec/CreatureModelDataRec.h"
#include "Engine/Source/BlizzardCore/SFile2-Core.h"

CreatureModelDataRec::CreatureModelDataRec() {
}

CreatureModelDataRec::~CreatureModelDataRec() {
}

// VERIFY: 5ebcc290 auto
// OFFSET: 0x008AD7F0
const char* CreatureModelDataRec::GetFilename() {
    return "DBFilesClient\\CreatureModelData.dbc";
}

// VERIFY: e3868028 auto
// OFFSET: 0x008AD800
bool CreatureModelDataRec::Read(SFileImpl* file, const char* stringBuffer) {
    uint32_t tempModelNameIndices[1];

    if (!SFileReadTyped(file, &this->m_ID)
        | !SFileReadTyped(file, &this->m_flags)
        | !SFileReadTyped(file, &tempModelNameIndices[0])
        | !SFileReadTyped(file, &this->m_sizeClass)
        | !SFileReadTyped(file, &this->m_modelScale)
        | !SFileReadTyped(file, &this->m_bloodID)
        | !SFileReadTyped(file, &this->m_footprintTextureID)
        | !SFileReadTyped(file, &this->m_footprintTextureLength)
        | !SFileReadTyped(file, &this->m_footprintTextureWidth)
        | !SFileReadTyped(file, &this->m_footprintParticleScale)
        | !SFileReadTyped(file, &this->m_foleyMaterialID)
        | !SFileReadTyped(file, &this->m_footstepShakeSize)
        | !SFileReadTyped(file, &this->m_deathThudShakeSize)
        | !SFileReadTyped(file, &this->m_soundID)
        | !SFileReadTyped(file, &this->m_collisionWidth)
        | !SFileReadTyped(file, &this->m_collisionHeight)
        | !SFileReadTyped(file, &this->m_mountHeight)
        | !SFileReadTyped(file, &this->m_geoBoxMinX)
        | !SFileReadTyped(file, &this->m_geoBoxMinY)
        | !SFileReadTyped(file, &this->m_geoBoxMinZ)
        | !SFileReadTyped(file, &this->m_geoBoxMaxX)
        | !SFileReadTyped(file, &this->m_geoBoxMaxY)
        | !SFileReadTyped(file, &this->m_geoBoxMaxZ)
        | !SFileReadTyped(file, &this->m_worldEffectScale)
        | !SFileReadTyped(file, &this->m_attachedEffectScale)
        | !SFileReadTyped(file, &this->m_missileCollisionRadius)
        | !SFileReadTyped(file, &this->m_missileCollisionPush)
        | !SFileReadTyped(file, &this->m_missileCollisionRaise)) {
        return false;
    }

    if (stringBuffer) {
        this->m_ModelName = &stringBuffer[tempModelNameIndices[0]];
    } else {
        this->m_ModelName = "";
    }

    return true;
}
