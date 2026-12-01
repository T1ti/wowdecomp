#include "WoW/Source/DB/Rec/NamesReservedRec.h"
#include "Engine/Source/BlizzardCore/SFile2-Core.h"

NamesReservedRec::NamesReservedRec() {
}

NamesReservedRec::~NamesReservedRec() {
}

// VERIFY: f5e3e3c2 auto
// OFFSET: 0x008BCC00
const char* NamesReservedRec::GetFilename() {
    return "DBFilesClient\\NamesReserved.dbc";
}

bool NamesReservedRec::Read(SFileImpl* file, const char* stringBuffer) {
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
