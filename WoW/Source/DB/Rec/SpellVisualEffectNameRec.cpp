#include "WoW/Source/DB/Rec/SpellVisualEffectNameRec.h"
#include "Engine/Source/BlizzardCore/SFile2-Core.h"

SpellVisualEffectNameRec::SpellVisualEffectNameRec() {
}

SpellVisualEffectNameRec::~SpellVisualEffectNameRec() {
}

// VERIFY: 3abfa02d auto
// OFFSET: 0x008B8FD0
const char* SpellVisualEffectNameRec::GetFilename() {
    return "DBFilesClient\\SpellVisualEffectName.dbc";
}

// VERIFY: dd043376 manual
// OFFSET: 0x008B8FE0
bool SpellVisualEffectNameRec::Read(SFileImpl* file, const char* stringBuffer) {
    uint32_t tempnameIndices[1];
    uint32_t tempfileNameIndices[1];

    if (!SFileReadTyped(file, &this->m_id)
        | !SFileReadTyped(file, &tempnameIndices[0])
        | !SFileReadTyped(file, &tempfileNameIndices[0])
        | !SFileReadTyped(file, &this->m_areaEffectSize)
        | !SFileReadTyped(file, &this->m_scale)
        | !SFileReadTyped(file, &this->m_minAllowedScale)
        | !SFileReadTyped(file, &this->m_maxAllowedScale)) {
        return false;
    }

    if (stringBuffer) {
        this->m_name = &stringBuffer[tempnameIndices[0]];
        this->m_fileName = &stringBuffer[tempfileNameIndices[0]];
    } else {
        this->m_name = "";
        this->m_fileName = "";
    }

    return true;
}
