#include "WoW/Source/DB/Rec/BannedAddOnsRec.h"
#include "Engine/Source/BlizzardCore/SFile2-Core.h"

BannedAddOnsRec::BannedAddOnsRec() {
}

BannedAddOnsRec::~BannedAddOnsRec() {
}

// VERIFY: 1dfaf6d7 auto
// OFFSET: 0x008AA130
const char* BannedAddOnsRec::GetFilename() {
    return "DBFilesClient\\BannedAddOns.dbc";
}

// VERIFY: 7176f2af manual
// OFFSET: 0x008AFED0
bool BannedAddOnsRec::Read(SFileImpl* file, const char* stringBuffer) {
    if (!SFileReadTyped(file, &this->m_id)
        | !SFileReadTyped(file, &this->m_nameMd5)
        | !SFileReadTyped(file, &this->m_versionMd5)
        | !SFileReadTyped(file, &this->m_lastModified)
        | !SFileReadTyped(file, &this->m_flags)) {
        return false;
    }

    return true;
}
