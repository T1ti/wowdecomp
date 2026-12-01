#include "WoW/Source/DB/Rec/GameObjectArtKitRec.h"
#include "Engine/Source/BlizzardCore/SFile2-Core.h"

GameObjectArtKitRec::GameObjectArtKitRec() {
}

GameObjectArtKitRec::~GameObjectArtKitRec() {
}

// VERIFY: 36883ae2 auto
// OFFSET: 0x008AFA00
const char* GameObjectArtKitRec::GetFilename() {
    return "DBFilesClient\\GameObjectArtKit.dbc";
}

// VERIFY: a11db924 manual
// OFFSET: 0x008AFA10
bool GameObjectArtKitRec::Read(SFileImpl* file, const char* stringBuffer) {
    uint32_t temptextureVariationIndices[3];
    uint32_t tempattachModelIndices[4];

    if (!SFileReadTyped(file, &this->m_id)
        | !SFileReadTyped(file, &temptextureVariationIndices[0])
        | !SFileReadTyped(file, &temptextureVariationIndices[1])
        | !SFileReadTyped(file, &temptextureVariationIndices[2])
        | !SFileReadTyped(file, &tempattachModelIndices[0])
        | !SFileReadTyped(file, &tempattachModelIndices[1])
        | !SFileReadTyped(file, &tempattachModelIndices[2])
        | !SFileReadTyped(file, &tempattachModelIndices[3])) {
        return false;
    }

    if (stringBuffer) {
        this->m_textureVariation[0] = &stringBuffer[temptextureVariationIndices[0]];
        this->m_textureVariation[1] = &stringBuffer[temptextureVariationIndices[1]];
        this->m_textureVariation[2] = &stringBuffer[temptextureVariationIndices[2]];
        this->m_attachModel[0] = &stringBuffer[tempattachModelIndices[0]];
        this->m_attachModel[1] = &stringBuffer[tempattachModelIndices[1]];
        this->m_attachModel[2] = &stringBuffer[tempattachModelIndices[2]];
        this->m_attachModel[3] = &stringBuffer[tempattachModelIndices[3]];
    } else {
        this->m_textureVariation[0] = "";
        this->m_textureVariation[1] = "";
        this->m_textureVariation[2] = "";
        this->m_attachModel[0] = "";
        this->m_attachModel[1] = "";
        this->m_attachModel[2] = "";
        this->m_attachModel[3] = "";
    }

    return true;
}
