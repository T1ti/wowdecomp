#include "WoW/Source/DB/Rec/SpellVisualKitModelAttachRec.h"
#include "Engine/Source/BlizzardCore/SFile2-Core.h"

SpellVisualKitModelAttachRec::SpellVisualKitModelAttachRec() {
}

SpellVisualKitModelAttachRec::~SpellVisualKitModelAttachRec() {
}

// VERIFY: 57269c2f auto
// OFFSET: 0x008B93D0
const char* SpellVisualKitModelAttachRec::GetFilename() {
    return "DBFilesClient\\SpellVisualKitModelAttach.dbc";
}

bool SpellVisualKitModelAttachRec::Read(SFileImpl* file, const char* stringBuffer) {
    if (!SFileReadTyped(file, &this->m_id)
        | !SFileReadTyped(file, &this->m_parentSpellVisualKitID)
        | !SFileReadTyped(file, &this->m_spellVisualEffectNameID)
        | !SFileReadTyped(file, &this->m_attachmentID)
        | !SFileReadTyped(file, &this->m_offset[0])
        | !SFileReadTyped(file, &this->m_offset[1])
        | !SFileReadTyped(file, &this->m_offset[2])
        | !SFileReadTyped(file, &this->m_yaw)
        | !SFileReadTyped(file, &this->m_pitch)
        | !SFileReadTyped(file, &this->m_roll)) {
        return false;
    }

    return true;
}
