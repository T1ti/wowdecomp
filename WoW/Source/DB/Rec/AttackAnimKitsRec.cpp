#include "WoW/Source/DB/Rec/AttackAnimKitsRec.h"
#include "Engine/Source/BlizzardCore/SFile2-Core.h"

AttackAnimKitsRec::AttackAnimKitsRec() {
}

AttackAnimKitsRec::~AttackAnimKitsRec() {
}

// VERIFY: 8fad52a4 auto
// OFFSET: 0x008AA0F0
const char* AttackAnimKitsRec::GetFilename() {
    return "DBFilesClient\\AttackAnimKits.dbc";
}

// VERIFY: 72abedab manual
// OFFSET: 0x008B8BA0
bool AttackAnimKitsRec::Read(SFileImpl* file, const char* stringBuffer) {
    if (!SFileReadTyped(file, &this->m_id)
        | !SFileReadTyped(file, &this->m_itemSubclassID)
        | !SFileReadTyped(file, &this->m_animTypeID)
        | !SFileReadTyped(file, &this->m_animFrequency)
        | !SFileReadTyped(file, &this->m_whichHand)) {
        return false;
    }

    return true;
}
