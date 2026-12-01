#include "WoW/Source/DB/Rec/gtChanceToMeleeCritBaseRec.h"
#include "Engine/Source/BlizzardCore/SFile2-Core.h"

gtChanceToMeleeCritBaseRec::gtChanceToMeleeCritBaseRec() {
}

gtChanceToMeleeCritBaseRec::~gtChanceToMeleeCritBaseRec() {
}

// VERIFY: 6fe36c0e auto
// OFFSET: 0x008AFFB0
const char* gtChanceToMeleeCritBaseRec::GetFilename() {
    return "DBFilesClient\\gtChanceToMeleeCritBase.dbc";
}

bool gtChanceToMeleeCritBaseRec::Read(SFileImpl* file, const char* stringBuffer) {
    if (!SFileReadTyped(file, &this->m_data)) {
        return false;
    }

    return true;
}
