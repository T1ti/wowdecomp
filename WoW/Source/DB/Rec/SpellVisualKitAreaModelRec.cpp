#include "WoW/Source/DB/Rec/SpellVisualKitAreaModelRec.h"
#include "Engine/Source/BlizzardCore/SFile2-Core.h"

SpellVisualKitAreaModelRec::SpellVisualKitAreaModelRec() {
}

SpellVisualKitAreaModelRec::~SpellVisualKitAreaModelRec() {
}

// VERIFY: 29e2b380 auto
// OFFSET: 0x008B93C0
const char* SpellVisualKitAreaModelRec::GetFilename() {
    return "DBFilesClient\\SpellVisualKitAreaModel.dbc";
}

bool SpellVisualKitAreaModelRec::Read(SFileImpl* file, const char* stringBuffer) {
    uint32_t tempnameIndices[1];

    if (!SFileReadTyped(file, &this->m_id)
        | !SFileReadTyped(file, &tempnameIndices[0])
        | !SFileReadTyped(file, &this->m_enumID)) {
        return false;
    }

    if (stringBuffer) {
        this->m_name = &stringBuffer[tempnameIndices[0]];
    } else {
        this->m_name = "";
    }

    return true;
}
