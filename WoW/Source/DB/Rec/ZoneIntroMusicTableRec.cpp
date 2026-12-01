#include "WoW/Source/DB/Rec/ZoneIntroMusicTableRec.h"
#include "Engine/Source/BlizzardCore/SFile2-Core.h"

ZoneIntroMusicTableRec::ZoneIntroMusicTableRec() {
}

ZoneIntroMusicTableRec::~ZoneIntroMusicTableRec() {
}

// VERIFY: 2690f50c auto
// OFFSET: 0x008BCDB0
const char* ZoneIntroMusicTableRec::GetFilename() {
    return "DBFilesClient\\ZoneIntroMusicTable.dbc";
}

// VERIFY: 765af9d6 manual
// OFFSET: 0x008BCDC0
bool ZoneIntroMusicTableRec::Read(SFileImpl* file, const char* stringBuffer) {
    uint32_t tempnameIndices[1];

    if (!SFileReadTyped(file, &this->m_id)
        | !SFileReadTyped(file, &tempnameIndices[0])
        | !SFileReadTyped(file, &this->m_soundID)
        | !SFileReadTyped(file, &this->m_priority)
        | !SFileReadTyped(file, &this->m_minDelayMinutes)) {
        return false;
    }

    if (stringBuffer) {
        this->m_name = &stringBuffer[tempnameIndices[0]];
    } else {
        this->m_name = "";
    }

    return true;
}
