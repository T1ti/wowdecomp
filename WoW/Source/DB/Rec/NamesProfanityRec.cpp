#include "WoW/Source/DB/Rec/NamesProfanityRec.h"
#include "Engine/Source/BlizzardCore/SFile2-Core.h"

NamesProfanityRec::NamesProfanityRec() {
}

NamesProfanityRec::~NamesProfanityRec() {
}

// VERIFY: ebf8a040 auto
// OFFSET: 0x008BCB50
const char* NamesProfanityRec::GetFilename() {
    return "DBFilesClient\\NamesProfanity.dbc";
}

bool NamesProfanityRec::Read(SFileImpl* file, const char* stringBuffer) {
    uint32_t tempnameIndices[1];

    if (!SFileReadTyped(file, &this->m_id)
        | !SFileReadTyped(file, &tempnameIndices[0])
        | !SFileReadTyped(file, &this->m_language)) {
        return false;
    }

    if (stringBuffer) {
        this->m_name = &stringBuffer[tempnameIndices[0]];
    } else {
        this->m_name = "";
    }

    return true;
}
