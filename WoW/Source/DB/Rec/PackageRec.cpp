#include "WoW/Source/DB/Rec/PackageRec.h"
#include "Engine/Source/BlizzardCore/SFile2-Core.h"
#include "WoW/Source/Client.h"

PackageRec::PackageRec() {
}

PackageRec::~PackageRec() {
}

// VERIFY: 4ce63254 auto
// OFFSET: 0x008B49C0
const char* PackageRec::GetFilename() {
    return "DBFilesClient\\Package.dbc";
}

// VERIFY: 70d12763 auto
// OFFSET: 0x008B49D0
bool PackageRec::Read(SFileImpl* file, const char* stringBuffer) {
    uint32_t tempiconIndices[1];
    uint32_t tempname_langIndices[16];
    uint32_t tempname_flag;

    if (!SFileReadTyped(file, &this->m_id)
        | !SFileReadTyped(file, &tempiconIndices[0])
        | !SFileReadTyped(file, &this->m_cost)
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
        this->m_icon = &stringBuffer[tempiconIndices[0]];
        this->m_name = &stringBuffer[tempname_langIndices[s_locale]];
    } else {
        this->m_icon = "";
        this->m_name = "";
    }

    return true;
}
