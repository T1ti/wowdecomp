#include "WoW/Source/DB/Rec/GameObjectDisplayInfoRec.h"
#include "Engine/Source/BlizzardCore/SFile2-Core.h"

GameObjectDisplayInfoRec::GameObjectDisplayInfoRec() {
}

GameObjectDisplayInfoRec::~GameObjectDisplayInfoRec() {
}

// VERIFY: 72ed8f7b auto
// OFFSET: 0x008AFB90
const char* GameObjectDisplayInfoRec::GetFilename() {
    return "DBFilesClient\\GameObjectDisplayInfo.dbc";
}

// VERIFY: 5d917f4b auto
// OFFSET: 0x008AFBA0
bool GameObjectDisplayInfoRec::Read(SFileImpl* file, const char* stringBuffer) {
    uint32_t tempmodelNameIndices[1];

    if (!SFileReadTyped(file, &this->m_id)
        | !SFileReadTyped(file, &tempmodelNameIndices[0])
        | !SFileReadTyped(file, &this->m_sound)
        | !SFileReadTyped(file, &this->m_geoBoxMin[0])
        | !SFileReadTyped(file, &this->m_geoBoxMin[1])
        | !SFileReadTyped(file, &this->m_geoBoxMin[2])
        | !SFileReadTyped(file, &this->m_geoBoxMax[0])
        | !SFileReadTyped(file, &this->m_geoBoxMax[1])
        | !SFileReadTyped(file, &this->m_geoBoxMax[2])
        | !SFileReadTyped(file, &this->m_objectEffectPackageID)) {
        return false;
    }

    if (stringBuffer) {
        this->m_modelName = &stringBuffer[tempmodelNameIndices[0]];
    } else {
        this->m_modelName = "";
    }

    return true;
}
