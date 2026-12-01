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
    uint32_t tempModelIndices[1];

    if (!SFileReadTyped(file, &this->m_ID)
        | !SFileReadTyped(file, &tempModelIndices[0])) {
        return false;
    }

    if (stringBuffer) {
        this->m_Model = &stringBuffer[tempModelIndices[0]];
    } else {
        this->m_Model = "";
    }

    return true;
}
