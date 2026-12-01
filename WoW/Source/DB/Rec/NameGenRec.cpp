#include "WoW/Source/DB/Rec/NameGenRec.h"
#include "Engine/Source/BlizzardCore/SFile2-Core.h"

NameGenRec::NameGenRec() {
}

NameGenRec::~NameGenRec() {
}

// VERIFY: fb9f5723 auto
// OFFSET: 0x008B4810
const char* NameGenRec::GetFilename() {
    return "DBFilesClient\\NameGen.dbc";
}

// VERIFY: 2ec8bb08 manual
// OFFSET: 0x008B4820
bool NameGenRec::Read(SFileImpl* file, const char* stringBuffer) {
    uint32_t tempnameIndices[1];

    if (!SFileReadTyped(file, &this->m_id)
        | !SFileReadTyped(file, &tempnameIndices[0])
        | !SFileReadTyped(file, &this->m_raceID)
        | !SFileReadTyped(file, &this->m_sex)) {
        return false;
    }

    if (stringBuffer) {
        this->m_name = &stringBuffer[tempnameIndices[0]];
    } else {
        this->m_name = "";
    }

    return true;
}
