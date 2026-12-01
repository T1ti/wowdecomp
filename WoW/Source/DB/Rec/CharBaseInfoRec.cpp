#include "WoW/Source/DB/Rec/CharBaseInfoRec.h"
#include "Engine/Source/BlizzardCore/SFile2-Core.h"

CharBaseInfoRec::CharBaseInfoRec() {
}

CharBaseInfoRec::~CharBaseInfoRec() {
}

// VERIFY: 40b133d7 auto
// OFFSET: 0x008AADA0
const char* CharBaseInfoRec::GetFilename() {
    return "DBFilesClient\\CharBaseInfo.dbc";
}

// VERIFY: 0ddc5b20 auto
// OFFSET: 0x008AADB0
bool CharBaseInfoRec::Read(SFileImpl* file, const char* stringBuffer) {
    if (!SFileReadTyped(file, &this->m_raceID)
        | !SFileReadTyped(file, &this->m_classID)) {
        return false;
    }

    return true;
}
