#include "WoW/Source/DB/Rec/SummonPropertiesRec.h"
#include "Engine/Source/BlizzardCore/SFile2-Core.h"

SummonPropertiesRec::SummonPropertiesRec() {
}

SummonPropertiesRec::~SummonPropertiesRec() {
}

// VERIFY: e7470c1d auto
// OFFSET: 0x008B9950
const char* SummonPropertiesRec::GetFilename() {
    return "DBFilesClient\\SummonProperties.dbc";
}

bool SummonPropertiesRec::Read(SFileImpl* file, const char* stringBuffer) {
    if (!SFileReadTyped(file, &this->m_id)
        | !SFileReadTyped(file, &this->m_control)
        | !SFileReadTyped(file, &this->m_faction)
        | !SFileReadTyped(file, &this->m_title)
        | !SFileReadTyped(file, &this->m_slot)
        | !SFileReadTyped(file, &this->m_flags)) {
        return false;
    }

    return true;
}
