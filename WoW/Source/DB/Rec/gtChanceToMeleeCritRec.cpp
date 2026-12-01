#include "WoW/Source/DB/Rec/gtChanceToMeleeCritRec.h"
#include "Engine/Source/BlizzardCore/SFile2-Core.h"

gtChanceToMeleeCritRec::gtChanceToMeleeCritRec() {
}

gtChanceToMeleeCritRec::~gtChanceToMeleeCritRec() {
}

// VERIFY: 3b160a25 auto
// OFFSET: 0x008AFFA0
const char* gtChanceToMeleeCritRec::GetFilename() {
    return "DBFilesClient\\gtChanceToMeleeCrit.dbc";
}

bool gtChanceToMeleeCritRec::Read(SFileImpl* file, const char* stringBuffer) {
    if (!SFileReadTyped(file, &this->m_data)) {
        return false;
    }

    return true;
}
