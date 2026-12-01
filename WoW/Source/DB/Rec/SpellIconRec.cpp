#include "WoW/Source/DB/Rec/SpellIconRec.h"
#include "Engine/Source/BlizzardCore/SFile2-Core.h"

SpellIconRec::SpellIconRec() {
}

SpellIconRec::~SpellIconRec() {
}

// VERIFY: 54966b95 auto
// OFFSET: 0x008B7DC0
const char* SpellIconRec::GetFilename() {
    return "DBFilesClient\\SpellIcon.dbc";
}

bool SpellIconRec::Read(SFileImpl* file, const char* stringBuffer) {
    uint32_t temptextureFilenameIndices[1];

    if (!SFileReadTyped(file, &this->m_id)
        | !SFileReadTyped(file, &temptextureFilenameIndices[0])) {
        return false;
    }

    if (stringBuffer) {
        this->m_textureFilename = &stringBuffer[temptextureFilenameIndices[0]];
    } else {
        this->m_textureFilename = "";
    }

    return true;
}
