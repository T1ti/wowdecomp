#include "WoW/Source/DB/Rec/SpellRuneCostRec.h"
#include "Engine/Source/BlizzardCore/SFile2-Core.h"

SpellRuneCostRec::SpellRuneCostRec() {
}

SpellRuneCostRec::~SpellRuneCostRec() {
}

// VERIFY: 7949af86 auto
// OFFSET: 0x008B8B90
const char* SpellRuneCostRec::GetFilename() {
    return "DBFilesClient\\SpellRuneCost.dbc";
}

bool SpellRuneCostRec::Read(SFileImpl* file, const char* stringBuffer) {
    if (!SFileReadTyped(file, &this->m_id)
        | !SFileReadTyped(file, &this->m_blood)
        | !SFileReadTyped(file, &this->m_unholy)
        | !SFileReadTyped(file, &this->m_frost)
        | !SFileReadTyped(file, &this->m_runicPower)) {
        return false;
    }

    return true;
}
