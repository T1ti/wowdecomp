#include "WoW/Source/DB/Rec/SpellItemEnchantmentRec.h"
#include "Engine/Source/BlizzardCore/SFile2-Core.h"
#include "WoW/Source/Client.h"

SpellItemEnchantmentRec::SpellItemEnchantmentRec() {
}

SpellItemEnchantmentRec::~SpellItemEnchantmentRec() {
}

// VERIFY: 1078e6d6 auto
// OFFSET: 0x008B7DD0
const char* SpellItemEnchantmentRec::GetFilename() {
    return "DBFilesClient\\SpellItemEnchantment.dbc";
}

// VERIFY: cd45cc42 auto
// OFFSET: 0x008B7DE0
bool SpellItemEnchantmentRec::Read(SFileImpl* file, const char* stringBuffer) {
    uint32_t tempname_langIndices[16];
    uint32_t tempname_flag;

    if (!SFileReadTyped(file, &this->m_ID)
        | !SFileReadTyped(file, &this->m_charges)
        | !SFileReadTyped(file, &this->m_effect)
        | !SFileReadTyped(file, &this->m_effectPointsMin)
        | !SFileReadTyped(file, &this->m_effectPointsMax)
        | !SFileReadTyped(file, &this->m_effectArg)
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
        | !SFileReadTyped(file, &this->m_itemVisual)
        | !SFileReadTyped(file, &this->m_flags)
        | !SFileReadTyped(file, &this->m_srcItemID)
        | !SFileReadTyped(file, &this->m_conditionID)
        | !SFileReadTyped(file, &this->m_requiredSkillID)
        | !SFileReadTyped(file, &this->m_requiredSkillRank)
        | !SFileReadTyped(file, &this->m_minLevel)) {
        return false;
    }

    if (stringBuffer) {
        this->m_name_lang = &stringBuffer[tempname_langIndices[s_locale]];
    } else {
        this->m_name_lang = "";
    }

    return true;
}
