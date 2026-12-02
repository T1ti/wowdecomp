#ifndef TOOLS_WOWEDITAPP_SPELLENUMNAMES_H
#define TOOLS_WOWEDITAPP_SPELLENUMNAMES_H

// WowEdit application: the names of the spell effects and auras (SPELL_EFFECT, SPELL_AURA:
// WoW/Source/Magic/MagicClient/SpellEnums.h), for the Spell list's Effect and Aura filters. They are the decomp's
// reference names (TrinityCore's, as SpellEnums.h says), not the client's: the client has no strings for them.

#include <cstdint>

struct SpellEnumName {
    int32_t value;
    const char* name; // the enumerator, "SPELL_EFFECT_SCHOOL_DAMAGE"
};

extern const SpellEnumName g_spellEffectNames[];
extern const int32_t NUM_SPELL_EFFECT_NAMES;
extern const SpellEnumName g_spellAuraNames[];
extern const int32_t NUM_SPELL_AURA_NAMES;

#endif
