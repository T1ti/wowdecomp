#include "WoW/Source/DB/Rec/GlyphSlotRec.h"
#include "Engine/Source/BlizzardCore/SFile2-Core.h"

GlyphSlotRec::GlyphSlotRec() {
}

GlyphSlotRec::~GlyphSlotRec() {
}

// VERIFY: 1c374d19 auto
// OFFSET: 0x008AFE00
const char* GlyphSlotRec::GetFilename() {
    return "DBFilesClient\\GlyphSlot.dbc";
}

bool GlyphSlotRec::Read(SFileImpl* file, const char* stringBuffer) {
    if (!SFileReadTyped(file, &this->m_id)
        | !SFileReadTyped(file, &this->m_type)
        | !SFileReadTyped(file, &this->m_tooltip)) {
        return false;
    }

    return true;
}
