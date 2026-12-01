#include "WoW/Source/DB/Rec/ItemVisualEffectsRec.h"
#include "Engine/Source/BlizzardCore/SFile2-Core.h"

ItemVisualEffectsRec::ItemVisualEffectsRec() {
}

ItemVisualEffectsRec::~ItemVisualEffectsRec() {
}

// VERIFY: dd60d961 auto
// OFFSET: 0x008B1930
const char* ItemVisualEffectsRec::GetFilename() {
    return "DBFilesClient\\ItemVisualEffects.dbc";
}

bool ItemVisualEffectsRec::Read(SFileImpl* file, const char* stringBuffer) {
    uint32_t tempmodelIndices[1];

    if (!SFileReadTyped(file, &this->m_id)
        | !SFileReadTyped(file, &tempmodelIndices[0])) {
        return false;
    }

    if (stringBuffer) {
        this->m_model = &stringBuffer[tempmodelIndices[0]];
    } else {
        this->m_model = "";
    }

    return true;
}
