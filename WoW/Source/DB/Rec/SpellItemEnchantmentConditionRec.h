#ifndef WOW_SOURCE_DB_REC_SPELLITEMENCHANTMENTCONDITIONREC_H
#define WOW_SOURCE_DB_REC_SPELLITEMENCHANTMENTCONDITIONREC_H

#include <cstddef>
#include <cstdint>
#include "Engine/Source/Storm/H/storm.h"

class SFileImpl;

// Inferred name: conditions of a SpellItemEnchantmentCondition.dbc record.
constexpr int32_t NUM_ENCHANTMENT_CONDITIONS = 5;

class SpellItemEnchantmentConditionRec {
    public:
    /* 0000 */ int32_t m_id;
    /* 0004 */ int8_t m_ltOperandType [NUM_ENCHANTMENT_CONDITIONS];
    /* 000C */ int32_t m_ltOperand [NUM_ENCHANTMENT_CONDITIONS];
    /* 0020 */ int8_t m_operator [NUM_ENCHANTMENT_CONDITIONS];
    /* 0025 */ int8_t m_rtOperandType [NUM_ENCHANTMENT_CONDITIONS];
    /* 002C */ int32_t m_rtOperand [NUM_ENCHANTMENT_CONDITIONS];
    /* 0040 */ int8_t m_logic [NUM_ENCHANTMENT_CONDITIONS];

    SpellItemEnchantmentConditionRec();
    ~SpellItemEnchantmentConditionRec();
    static const char* GetFilename();
    bool Read(SFileImpl* file, const char* stringBuffer);

    static int32_t GetNumColumns() {
        return 31;
    }

    static int32_t GetRowSize() {
        return 64;
    }

    static bool NeedIDAssigned() {
        return false;
    }

    int32_t GetID() const {
        return this->m_id;
    }

    void SetID(int32_t id) {
        STORM_ASSERT(0);
    }

    // The packed file stores five signed bytes; these constants name their
    // comparison meaning without widening the raw m_operator array.
    enum COMPARISON_OPERATOR : int32_t {
        OPERATOR_EQUAL = 0,
        OPERATOR_NOT_EQUAL = 1,
        OPERATOR_LESS_THAN = 2,
        OPERATOR_GREATER_THAN = 3,
        OPERATOR_LESS_OR_EQUAL = 4,
        OPERATOR_GREATER_OR_EQUAL = 5,
    };
};

#endif
