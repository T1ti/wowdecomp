#include "WoW/Source/DB/Rec/AttackAnimTypesRec.h"
#include "Engine/Source/BlizzardCore/SFile2-Core.h"

AttackAnimTypesRec::AttackAnimTypesRec() {
}

AttackAnimTypesRec::~AttackAnimTypesRec() {
}

// VERIFY: ca38451f auto
// OFFSET: 0x008AA100
const char* AttackAnimTypesRec::GetFilename() {
    return "DBFilesClient\\AttackAnimTypes.dbc";
}

// VERIFY: 1df96a89 auto
// OFFSET: 0x008B98D0
bool AttackAnimTypesRec::Read(SFileImpl* file, const char* stringBuffer) {
    uint32_t tempAnimNameIndices[1];

    if (!SFileReadTyped(file, &this->m_id)
        | !SFileReadTyped(file, &tempAnimNameIndices[0])) {
        return false;
    }

    if (stringBuffer) {
        this->m_AnimName = &stringBuffer[tempAnimNameIndices[0]];
    } else {
        this->m_AnimName = "";
    }

    return true;
}
