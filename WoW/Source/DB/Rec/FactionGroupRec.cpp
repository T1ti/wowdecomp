#include "WoW/Source/DB/Rec/FactionGroupRec.h"
#include "Engine/Source/BlizzardCore/SFile2-Core.h"
#include "WoW/Source/Client.h"

FactionGroupRec::FactionGroupRec() {
}

FactionGroupRec::~FactionGroupRec() {
}

// VERIFY: 813912b4 auto
// OFFSET: 0x008AEEE0
const char* FactionGroupRec::GetFilename() {
    return "DBFilesClient\\FactionGroup.dbc";
}

// VERIFY: 1ffeaf4b auto
// OFFSET: 0x008AEEF0
bool FactionGroupRec::Read(SFileImpl* file, const char* stringBuffer) {
    uint32_t tempinternalNameIndices[1];
    uint32_t tempname_langIndices[16];
    uint32_t tempname_flag;

    if (!SFileReadTyped(file, &this->m_ID)
        | !SFileReadTyped(file, &this->m_maskID)
        | !SFileReadTyped(file, &tempinternalNameIndices[0])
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
        | !SFileReadTyped(file, &tempname_flag)) {
        return false;
    }

    if (stringBuffer) {
        this->m_internalName = &stringBuffer[tempinternalNameIndices[0]];
        this->m_name_lang = &stringBuffer[tempname_langIndices[s_locale]];
    } else {
        this->m_internalName = "";
        this->m_name_lang = "";
    }

    return true;
}
