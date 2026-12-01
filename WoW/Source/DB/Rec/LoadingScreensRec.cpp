#include "WoW/Source/DB/Rec/LoadingScreensRec.h"
#include "Engine/Source/BlizzardCore/SFile2-Core.h"

LoadingScreensRec::LoadingScreensRec() {
}

LoadingScreensRec::~LoadingScreensRec() {
}

// VERIFY: c61accdb auto
// OFFSET: 0x008B2B10
const char* LoadingScreensRec::GetFilename() {
    return "DBFilesClient\\LoadingScreens.dbc";
}

// VERIFY: d86dd03f manual
// OFFSET: 0x008B2B20
bool LoadingScreensRec::Read(SFileImpl* file, const char* stringBuffer) {
    uint32_t tempnameIndices[1];
    uint32_t tempfileNameIndices[1];

    if (!SFileReadTyped(file, &this->m_id)
        | !SFileReadTyped(file, &tempnameIndices[0])
        | !SFileReadTyped(file, &tempfileNameIndices[0])
        | !SFileReadTyped(file, &this->m_hasWideScreen)) {
        return false;
    }

    if (stringBuffer) {
        this->m_name = &stringBuffer[tempnameIndices[0]];
        this->m_fileName = &stringBuffer[tempfileNameIndices[0]];
    } else {
        this->m_name = "";
        this->m_fileName = "";
    }

    return true;
}
