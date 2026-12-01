#include "WoW/Source/DB/Rec/LockRec.h"
#include "Engine/Source/BlizzardCore/SFile2-Core.h"

LockRec::LockRec() {
}

LockRec::~LockRec() {
}

// VERIFY: 8487bb5c auto
// OFFSET: 0x008B2CB0
const char* LockRec::GetFilename() {
    return "DBFilesClient\\Lock.dbc";
}

// VERIFY: d57a1635 manual
// OFFSET: 0x008B2CC0
bool LockRec::Read(SFileImpl* file, const char* stringBuffer) {
    if (!SFileReadTyped(file, &this->m_id)
        | !SFileReadTyped(file, &this->m_type)
        | !SFileReadTyped(file, &this->m_index)
        | !SFileReadTyped(file, &this->m_skill)
        | !SFileReadTyped(file, &this->m_action)) {
        return false;
    }

    return true;
}
