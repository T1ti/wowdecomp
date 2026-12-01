#include "WoW/Source/DB/Rec/MaterialRec.h"
#include "Engine/Source/BlizzardCore/SFile2-Core.h"

MaterialRec::MaterialRec() {
}

MaterialRec::~MaterialRec() {
}

// VERIFY: 75774c25 auto
// OFFSET: 0x008B47D0
const char* MaterialRec::GetFilename() {
    return "DBFilesClient\\Material.dbc";
}

bool MaterialRec::Read(SFileImpl* file, const char* stringBuffer) {
    if (!SFileReadTyped(file, &this->m_id)
        | !SFileReadTyped(file, &this->m_flags)
        | !SFileReadTyped(file, &this->m_foleySoundID)
        | !SFileReadTyped(file, &this->m_sheatheSoundID)
        | !SFileReadTyped(file, &this->m_unsheatheSoundID)) {
        return false;
    }

    return true;
}
