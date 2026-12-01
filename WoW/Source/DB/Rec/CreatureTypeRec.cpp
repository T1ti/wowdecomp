#include "WoW/Source/DB/Rec/CreatureTypeRec.h"
#include "Engine/Source/BlizzardCore/SFile2-Core.h"
#include "WoW/Source/Client.h"

CreatureTypeRec::CreatureTypeRec() {
}

CreatureTypeRec::~CreatureTypeRec() {
}

// VERIFY: ed16d44b auto
// OFFSET: 0x008AE030
const char* CreatureTypeRec::GetFilename() {
    return "DBFilesClient\\CreatureType.dbc";
}

// VERIFY: 196c25a6 auto
// OFFSET: 0x008AE040
bool CreatureTypeRec::Read(SFileImpl* file, const char* stringBuffer) {
    uint32_t tempname_langIndices[16];
    uint32_t tempname_flag;

    if (!SFileReadTyped(file, &this->m_ID)
        | !SFileReadTyped(file, &tempname_langIndices[0])
        | !SFileReadTyped(file, &tempname_langIndices[1])
        | !SFileReadTyped(file, &tempname_langIndices[2])
        | !SFileReadTyped(file, &tempname_langIndices[3])
        | !SFileReadTyped(file, &tempname_langIndices[4])
        | !SFileReadTyped(file, &tempname_langIndices[5])
        | !SFileReadTyped(file, &tempname_langIndices[6])
        | !SFileReadTyped(file, &tempname_langIndices[7])
        | !SFileReadTyped(file, &tempname_langIndices[8])
        | !SFileReadTyped(file, &tempname_langIndices[9])
        | !SFileReadTyped(file, &tempname_langIndices[10])
        | !SFileReadTyped(file, &tempname_langIndices[11])
        | !SFileReadTyped(file, &tempname_langIndices[12])
        | !SFileReadTyped(file, &tempname_langIndices[13])
        | !SFileReadTyped(file, &tempname_langIndices[14])
        | !SFileReadTyped(file, &tempname_langIndices[15])
        | !SFileReadTyped(file, &tempname_flag)
        | !SFileReadTyped(file, &this->m_flags)) {
        return false;
    }

    if (stringBuffer) {
        this->m_name_lang = &stringBuffer[tempname_langIndices[s_locale]];
    } else {
        this->m_name_lang = "";
    }

    return true;
}
