#include "WoW/Source/DB/Rec/ZoneMusicRec.h"
#include "Engine/Source/BlizzardCore/SFile2-Core.h"

ZoneMusicRec::ZoneMusicRec() {
}

ZoneMusicRec::~ZoneMusicRec() {
}

// VERIFY: 2aba63b3 auto
// OFFSET: 0x008BCEA0
const char* ZoneMusicRec::GetFilename() {
    return "DBFilesClient\\ZoneMusic.dbc";
}

// VERIFY: 9c300d4b manual
// OFFSET: 0x008BCEB0
bool ZoneMusicRec::Read(SFileImpl* file, const char* stringBuffer) {
    uint32_t tempsetNameIndices[1];

    if (!SFileReadTyped(file, &this->m_ID)
        | !SFileReadTyped(file, &tempsetNameIndices[0])
        | !SFileReadTyped(file, &this->m_SilenceIntervalMin)
        | !SFileReadTyped(file, &this->m_SilenceIntervalMax)
        | !SFileReadTyped(file, &this->m_Sounds)) {
        return false;
    }

    if (stringBuffer) {
        this->m_setName = &stringBuffer[tempsetNameIndices[0]];
    } else {
        this->m_setName = "";
    }

    return true;
}
