#include "WoW/Source/DB/Rec/DurabilityCostsRec.h"
#include "Engine/Source/BlizzardCore/SFile2-Core.h"

DurabilityCostsRec::DurabilityCostsRec() {
}

DurabilityCostsRec::~DurabilityCostsRec() {
}

// VERIFY: 4a0f999a auto
// OFFSET: 0x008AED30
const char* DurabilityCostsRec::GetFilename() {
    return "DBFilesClient\\DurabilityCosts.dbc";
}

// VERIFY: 35693317 manual
// OFFSET: 0x008AED40
bool DurabilityCostsRec::Read(SFileImpl* file, const char* stringBuffer) {
    if (!SFileReadTyped(file, &this->m_id)
        | !SFileReadTyped(file, &this->m_weaponSubClassCost)
        | !SFileReadTyped(file, &this->m_armorSubClassCost)) {
        return false;
    }

    return true;
}
