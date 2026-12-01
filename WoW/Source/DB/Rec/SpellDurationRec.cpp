#include "WoW/Source/DB/Rec/SpellDurationRec.h"
#include "Engine/Source/BlizzardCore/SFile2-Core.h"

SpellDurationRec::SpellDurationRec() {
}

SpellDurationRec::~SpellDurationRec() {
}

// VERIFY: 953ff3e4 auto
// OFFSET: 0x008B7D80
const char* SpellDurationRec::GetFilename() {
    return "DBFilesClient\\SpellDuration.dbc";
}

bool SpellDurationRec::Read(SFileImpl* file, const char* stringBuffer) {
    if (!SFileReadTyped(file, &this->m_ID)
        | !SFileReadTyped(file, &this->m_duration)
        | !SFileReadTyped(file, &this->m_durationPerLevel)
        | !SFileReadTyped(file, &this->m_maxDuration)) {
        return false;
    }

    return true;
}
