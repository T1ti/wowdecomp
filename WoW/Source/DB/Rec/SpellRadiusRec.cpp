#include "WoW/Source/DB/Rec/SpellRadiusRec.h"
#include "Engine/Source/BlizzardCore/SFile2-Core.h"

SpellRadiusRec::SpellRadiusRec() {
}

SpellRadiusRec::~SpellRadiusRec() {
}

// VERIFY: b498825f auto
// OFFSET: 0x008B85F0
const char* SpellRadiusRec::GetFilename() {
    return "DBFilesClient\\SpellRadius.dbc";
}

bool SpellRadiusRec::Read(SFileImpl* file, const char* stringBuffer) {
    if (!SFileReadTyped(file, &this->m_id)
        | !SFileReadTyped(file, &this->m_radius)
        | !SFileReadTyped(file, &this->m_radiusPerLevel)
        | !SFileReadTyped(file, &this->m_radiusMax)) {
        return false;
    }

    return true;
}
