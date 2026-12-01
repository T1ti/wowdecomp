#include "WoW/Source/DB/Rec/SpellShapeshiftFormRec.h"
#include "Engine/Source/BlizzardCore/SFile2-Core.h"
#include "WoW/Source/Client.h"

SpellShapeshiftFormRec::SpellShapeshiftFormRec() {
}

SpellShapeshiftFormRec::~SpellShapeshiftFormRec() {
}

// VERIFY: 7b442026 auto
// OFFSET: 0x008B8C50
const char* SpellShapeshiftFormRec::GetFilename() {
    return "DBFilesClient\\SpellShapeshiftForm.dbc";
}

// VERIFY: 709c268e auto
// OFFSET: 0x008B8C60
bool SpellShapeshiftFormRec::Read(SFileImpl* file, const char* stringBuffer) {
    uint32_t tempname_langIndices[16];
    uint32_t tempname_flag;

    if (!SFileReadTyped(file, &this->m_ID)
        | !SFileReadTyped(file, &this->m_bonusActionBar)
        | !SFileReadTyped(file, &tempname_langIndices[0])
        | !SFileReadTyped(file, &tempname_langIndices[1])
        | !SFileReadTyped(file, &tempname_langIndices[2])
        | !SFileReadTyped(file, &tempname_langIndices[3])
        | !SFileReadTyped(file, &tempname_langIndices[4])
        | !SFileReadTyped(file, &tempname_langIndices[5])
        | !SFileReadTyped(file, &tempname_langIndices[6])
        | !SFileReadTyped(file, &tempname_langIndices[7])
        | !SFileReadTyped(file, &tempname_langIndices[8])
        | !SFileReadTyped(file, &tempname_langIndices[9])
        | !SFileReadTyped(file, &tempname_langIndices[10])
        | !SFileReadTyped(file, &tempname_langIndices[11])
        | !SFileReadTyped(file, &tempname_langIndices[12])
        | !SFileReadTyped(file, &tempname_langIndices[13])
        | !SFileReadTyped(file, &tempname_langIndices[14])
        | !SFileReadTyped(file, &tempname_langIndices[15])
        | !SFileReadTyped(file, &tempname_flag)
        | !SFileReadTyped(file, &this->m_flags)
        | !SFileReadTyped(file, &this->m_creatureType)
        | !SFileReadTyped(file, &this->m_attackIconID)
        | !SFileReadTyped(file, &this->m_combatRoundTime)
        | !SFileReadTyped(file, &this->m_creatureDisplayID)
        | !SFileReadTyped(file, &this->m_presetSpellID)) {
        return false;
    }

    if (stringBuffer) {
        this->m_name_lang = &stringBuffer[tempname_langIndices[s_locale]];
    } else {
        this->m_name_lang = "";
    }

    return true;
}
