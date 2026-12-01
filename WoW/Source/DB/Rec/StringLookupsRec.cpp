#include "WoW/Source/DB/Rec/StringLookupsRec.h"
#include "Engine/Source/BlizzardCore/SFile2-Core.h"

StringLookupsRec::StringLookupsRec() {
}

StringLookupsRec::~StringLookupsRec() {
}

// VERIFY: 4d309d1b auto
// OFFSET: 0x008B98C0
const char* StringLookupsRec::GetFilename() {
    return "DBFilesClient\\StringLookups.dbc";
}

bool StringLookupsRec::Read(SFileImpl* file, const char* stringBuffer) {
    uint32_t tempstringIndices[1];

    if (!SFileReadTyped(file, &this->m_id)
        | !SFileReadTyped(file, &tempstringIndices[0])) {
        return false;
    }

    if (stringBuffer) {
        this->m_string = &stringBuffer[tempstringIndices[0]];
    } else {
        this->m_string = "";
    }

    return true;
}
