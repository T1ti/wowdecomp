#include "WoW/Source/DB/Rec/CreatureMovementInfoRec.h"
#include "Engine/Source/BlizzardCore/SFile2-Core.h"

CreatureMovementInfoRec::CreatureMovementInfoRec() {
}

CreatureMovementInfoRec::~CreatureMovementInfoRec() {
}

// VERIFY: 841623ee auto
// OFFSET: 0x008ADBA0
const char* CreatureMovementInfoRec::GetFilename() {
    return "DBFilesClient\\CreatureMovementInfo.dbc";
}

bool CreatureMovementInfoRec::Read(SFileImpl* file, const char* stringBuffer) {
    if (!SFileReadTyped(file, &this->m_id)
        | !SFileReadTyped(file, &this->m_smoothFacingChaseRate)) {
        return false;
    }

    return true;
}
