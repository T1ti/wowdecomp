#include "WoW/Source/DB/Rec/SpellCategoryRec.h"
#include "Engine/Source/BlizzardCore/SFile2-Core.h"

SpellCategoryRec::SpellCategoryRec() {
}

SpellCategoryRec::~SpellCategoryRec() {
}

// VERIFY: 5bcf5223 auto
// OFFSET: 0x008B7340
const char* SpellCategoryRec::GetFilename() {
    return "DBFilesClient\\SpellCategory.dbc";
}

bool SpellCategoryRec::Read(SFileImpl* file, const char* stringBuffer) {
    if (!SFileReadTyped(file, &this->m_id)
        | !SFileReadTyped(file, &this->m_flags)) {
        return false;
    }

    return true;
}
