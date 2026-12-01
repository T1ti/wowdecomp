#include "WoW/Source/DB/Rec/SpellCastTimesRec.h"
#include "Engine/Source/BlizzardCore/SFile2-Core.h"

SpellCastTimesRec::SpellCastTimesRec() {
}

SpellCastTimesRec::~SpellCastTimesRec() {
}

// VERIFY: 6a927c5b auto
// OFFSET: 0x008B72A0
const char* SpellCastTimesRec::GetFilename() {
    return "DBFilesClient\\SpellCastTimes.dbc";
}

bool SpellCastTimesRec::Read(SFileImpl* file, const char* stringBuffer) {
    if (!SFileReadTyped(file, &this->m_id)
        | !SFileReadTyped(file, &this->m_base)
        | !SFileReadTyped(file, &this->m_perLevel)
        | !SFileReadTyped(file, &this->m_minimum)) {
        return false;
    }

    return true;
}
