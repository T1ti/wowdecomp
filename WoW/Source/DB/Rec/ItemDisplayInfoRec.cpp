#include "WoW/Source/DB/Rec/ItemDisplayInfoRec.h"
#include "Engine/Source/BlizzardCore/SFile2-Core.h"

// VERIFY: 0ee255b8 auto
// OFFSET: 0x008B7DA0
ItemDisplayInfoRec::ItemDisplayInfoRec() {
}

ItemDisplayInfoRec::~ItemDisplayInfoRec() {
}

// VERIFY: cb832f53 auto
// OFFSET: 0x008A7FC0
const char* ItemDisplayInfoRec::GetFilename() {
    return "DBFilesClient\\ItemDisplayInfo.dbc";
}

// VERIFY: 2d331053 manual
// OFFSET: 0x008A7FD0
bool ItemDisplayInfoRec::Read(SFileImpl* file, const char* stringBuffer) {
    uint32_t tempmodelNameIndices[2];
    uint32_t tempmodelTextureIndices[2];
    uint32_t tempinventoryIconIndices[2];
    uint32_t temptextureIndices[8];

    if (!SFileReadTyped(file, &this->m_ID)
        | !SFileReadTyped(file, &tempmodelNameIndices[0])
        | !SFileReadTyped(file, &tempmodelNameIndices[1])
        | !SFileReadTyped(file, &tempmodelTextureIndices[0])
        | !SFileReadTyped(file, &tempmodelTextureIndices[1])
        | !SFileReadTyped(file, &tempinventoryIconIndices[0])
        | !SFileReadTyped(file, &tempinventoryIconIndices[1])
        | !SFileReadTyped(file, &this->m_geosetGroup)
        | !SFileReadTyped(file, &this->m_flags)
        | !SFileReadTyped(file, &this->m_spellVisualID)
        | !SFileReadTyped(file, &this->m_groupSoundIndex)
        | !SFileReadTyped(file, &this->m_helmetGeosetVisID)
        | !SFileReadTyped(file, &temptextureIndices[0])
        | !SFileReadTyped(file, &temptextureIndices[1])
        | !SFileReadTyped(file, &temptextureIndices[2])
        | !SFileReadTyped(file, &temptextureIndices[3])
        | !SFileReadTyped(file, &temptextureIndices[4])
        | !SFileReadTyped(file, &temptextureIndices[5])
        | !SFileReadTyped(file, &temptextureIndices[6])
        | !SFileReadTyped(file, &temptextureIndices[7])
        | !SFileReadTyped(file, &this->m_itemVisual)
        | !SFileReadTyped(file, &this->m_particleColorID)) {
        return false;
    }

    if (stringBuffer) {
        this->m_modelName[0] = &stringBuffer[tempmodelNameIndices[0]];
        this->m_modelName[1] = &stringBuffer[tempmodelNameIndices[1]];
        this->m_modelTexture[0] = &stringBuffer[tempmodelTextureIndices[0]];
        this->m_modelTexture[1] = &stringBuffer[tempmodelTextureIndices[1]];
        this->m_inventoryIcon[0] = &stringBuffer[tempinventoryIconIndices[0]];
        this->m_inventoryIcon[1] = &stringBuffer[tempinventoryIconIndices[1]];
        this->m_texture[0] = &stringBuffer[temptextureIndices[0]];
        this->m_texture[1] = &stringBuffer[temptextureIndices[1]];
        this->m_texture[2] = &stringBuffer[temptextureIndices[2]];
        this->m_texture[3] = &stringBuffer[temptextureIndices[3]];
        this->m_texture[4] = &stringBuffer[temptextureIndices[4]];
        this->m_texture[5] = &stringBuffer[temptextureIndices[5]];
        this->m_texture[6] = &stringBuffer[temptextureIndices[6]];
        this->m_texture[7] = &stringBuffer[temptextureIndices[7]];
    } else {
        this->m_modelName[0] = "";
        this->m_modelName[1] = "";
        this->m_modelTexture[0] = "";
        this->m_modelTexture[1] = "";
        this->m_inventoryIcon[0] = "";
        this->m_inventoryIcon[1] = "";
        this->m_texture[0] = "";
        this->m_texture[1] = "";
        this->m_texture[2] = "";
        this->m_texture[3] = "";
        this->m_texture[4] = "";
        this->m_texture[5] = "";
        this->m_texture[6] = "";
        this->m_texture[7] = "";
    }

    return true;
}
