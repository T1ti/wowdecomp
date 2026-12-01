#include "WoW/Source/DB/Rec/SpellItemEnchantmentConditionRec.h"
#include "Engine/Source/BlizzardCore/SFile2-Core.h"

SpellItemEnchantmentConditionRec::SpellItemEnchantmentConditionRec() {
}

SpellItemEnchantmentConditionRec::~SpellItemEnchantmentConditionRec() {
}

// VERIFY: b4e0c08d auto
// OFFSET: 0x008B81F0
const char* SpellItemEnchantmentConditionRec::GetFilename() {
    return "DBFilesClient\\SpellItemEnchantmentCondition.dbc";
}

// VERIFY: 24cb0b75 manual
// OFFSET: 0x008B8200
bool SpellItemEnchantmentConditionRec::Read(SFileImpl* file, const char* stringBuffer) {
    if (!SFileReadTyped(file, &this->m_id)
        | !SFileReadTyped(file, &this->m_ltOperandType)
        | !SFileReadTyped(file, &this->m_ltOperand)
        | !SFileReadTyped(file, &this->m_operator)
        | !SFileReadTyped(file, &this->m_rtOperandType)
        | !SFileReadTyped(file, &this->m_rtOperand)
        | !SFileReadTyped(file, &this->m_logic)) {
        return false;
    }

    return true;
}
