#include "WoW/Source/DB/Rec/MovieRec.h"
#include "Engine/Source/BlizzardCore/SFile2-Core.h"

MovieRec::MovieRec() {
}

MovieRec::~MovieRec() {
}

// VERIFY: f4116784 auto
// OFFSET: 0x008B47E0
const char* MovieRec::GetFilename() {
    return "DBFilesClient\\Movie.dbc";
}

bool MovieRec::Read(SFileImpl* file, const char* stringBuffer) {
    uint32_t tempfilenameIndices[1];

    if (!SFileReadTyped(file, &this->m_id)
        | !SFileReadTyped(file, &tempfilenameIndices[0])
        | !SFileReadTyped(file, &this->m_volume)) {
        return false;
    }

    if (stringBuffer) {
        this->m_filename = &stringBuffer[tempfilenameIndices[0]];
    } else {
        this->m_filename = "";
    }

    return true;
}
