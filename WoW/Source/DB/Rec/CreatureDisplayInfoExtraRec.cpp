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
    uint32_t tempBakeNameIndices[1];

    if (!SFileReadTyped(file, &this->m_ID)
        | !SFileReadTyped(file, &this->m_DisplayRaceID)
        | !SFileReadTyped(file, &this->m_DisplaySexID)
        | !SFileReadTyped(file, &this->m_SkinID)
        | !SFileReadTyped(file, &this->m_FaceID)
        | !SFileReadTyped(file, &this->m_HairStyleID)
        | !SFileReadTyped(file, &this->m_HairColorID)
        | !SFileReadTyped(file, &this->m_FacialHairID)
        | !SFileReadTyped(file, &this->m_NPCItemDisplay)
        | !SFileReadTyped(file, &this->m_flags)
        | !SFileReadTyped(file, &tempBakeNameIndices[0])) {
        return false;
    }

    if (stringBuffer) {
        this->m_BakeName = &stringBuffer[tempBakeNameIndices[0]];
    } else {
        this->m_BakeName = "";
    }

    return true;
}
