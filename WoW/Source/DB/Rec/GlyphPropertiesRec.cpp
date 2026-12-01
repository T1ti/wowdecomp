#include "WoW/Source/DB/Rec/GlyphPropertiesRec.h"
#include "Engine/Source/BlizzardCore/SFile2-Core.h"

GlyphPropertiesRec::GlyphPropertiesRec() {
}

GlyphPropertiesRec::~GlyphPropertiesRec() {
}

// VERIFY: 5aa8bb62 auto
// OFFSET: 0x008AFDF0
const char* GlyphPropertiesRec::GetFilename() {
    return "DBFilesClient\\GlyphProperties.dbc";
}

bool GlyphPropertiesRec::Read(SFileImpl* file, const char* stringBuffer) {
    if (!SFileReadTyped(file, &this->m_id)
        | !SFileReadTyped(file, &this->m_spellID)
        | !SFileReadTyped(file, &this->m_glyphSlotFlags)
        | !SFileReadTyped(file, &this->m_spellIconID)) {
        return false;
    }

    return true;
}
