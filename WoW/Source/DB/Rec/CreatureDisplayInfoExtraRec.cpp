#include "WoW/Source/DB/Rec/CreatureDisplayInfoExtraRec.h"
#include "Engine/Source/BlizzardCore/SFile2-Core.h"

CreatureDisplayInfoExtraRec::CreatureDisplayInfoExtraRec() {
}

CreatureDisplayInfoExtraRec::~CreatureDisplayInfoExtraRec() {
}

// VERIFY: 9078a98f auto
// OFFSET: 0x008AD010
const char* CreatureDisplayInfoExtraRec::GetFilename() {
    return "DBFilesClient\\CreatureDisplayInfoExtra.dbc";
}

// VERIFY: f714f2d2 auto
// OFFSET: 0x008AD020
bool CreatureDisplayInfoExtraRec::Read(SFileImpl* file, const char* stringBuffer) {
    uint32_t tempbakeNameIndices[1];

    if (!SFileReadTyped(file, &this->m_id)
        | !SFileReadTyped(file, &this->m_displayRaceID)
        | !SFileReadTyped(file, &this->m_displaySexID)
        | !SFileReadTyped(file, &this->m_skinID)
        | !SFileReadTyped(file, &this->m_faceID)
        | !SFileReadTyped(file, &this->m_hairStyleID)
        | !SFileReadTyped(file, &this->m_hairColorID)
        | !SFileReadTyped(file, &this->m_facialHairID)
        | !SFileReadTyped(file, &this->m_npcitemDisplay)
        | !SFileReadTyped(file, &this->m_flags)
        | !SFileReadTyped(file, &tempbakeNameIndices[0])) {
        return false;
    }

    if (stringBuffer) {
        this->m_bakeName = &stringBuffer[tempbakeNameIndices[0]];
    } else {
        this->m_bakeName = "";
    }

    return true;
}
