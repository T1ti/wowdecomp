#include "WoW/Source/DB/Rec/MovieFileDataRec.h"
#include "Engine/Source/BlizzardCore/SFile2-Core.h"

MovieFileDataRec::MovieFileDataRec() {
}

MovieFileDataRec::~MovieFileDataRec() {
}

// VERIFY: 56b5a5dd auto
// OFFSET: 0x008B47F0
const char* MovieFileDataRec::GetFilename() {
    return "DBFilesClient\\MovieFileData.dbc";
}

bool MovieFileDataRec::Read(SFileImpl* file, const char* stringBuffer) {
    if (!SFileReadTyped(file, &this->m_id)
        | !SFileReadTyped(file, &this->m_resolution)) {
        return false;
    }

    return true;
}
