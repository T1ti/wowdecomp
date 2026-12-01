#include "WoW/Source/DB/Rec/CreatureSpellDataRec.h"
#include "Engine/Source/BlizzardCore/SFile2-Core.h"

CreatureSpellDataRec::CreatureSpellDataRec() {
}

CreatureSpellDataRec::~CreatureSpellDataRec() {
}

// VERIFY: 6cb1e51c auto
// OFFSET: 0x008ADFB0
const char* CreatureSpellDataRec::GetFilename() {
    return "DBFilesClient\\CreatureSpellData.dbc";
}

// VERIFY: e5f04188 manual
// OFFSET: 0x008ADFC0
bool CreatureSpellDataRec::Read(SFileImpl* file, const char* stringBuffer) {
    if (!SFileReadTyped(file, &this->m_id)
        | !SFileReadTyped(file, &this->m_spells)
        | !SFileReadTyped(file, &this->m_availability)) {
        return false;
    }

    return true;
}
