#ifndef TOOLS_WOWEDITAPP_DBENUMNAMES_H
#define TOOLS_WOWEDITAPP_DBENUMNAMES_H

// WowEdit application: the readable names of the enums the editor shows (DbEnums.h), each value written with the
// code's enumerator. Where each name comes from:
//   - spell effects: Blizzard's own SpellEffectNames table (an earlier client's DBC: EnumID, Name_enUS) for the effects
//     that still mean the same in 3.3.5; the others (added since, or reassigned) made from the code's names
//     (SPELL_EFFECT_TITAN_GRIP: "Titan Grip")
//   - spell auras: made from the code's names; no Blizzard table survives for them
//   - schools: the client's SPELL_SCHOOL<n>_CAP strings
//   - spell class sets: the classes as ChrClasses names them, the rest inferred (DbEnumNames.cpp)
//   - creature types: the client's CreatureType.dbc names; game object types: made from the code's names
// The code's effect and aura names are the decomp's reference names (WoW/Source/Magic/MagicClient/SpellEnums.h).
// DbEnumNames.cpp's effect and aura lists were generated from SpellEnums.h and the SpellEffectNames table; keep them
// in step with SpellEnums.h.

#include "DbEnums.h"

extern const DbEnum g_spellEffectNames; // SPELL_EFFECT: Spell.effect_0..2
extern const DbEnum g_spellAuraNames; // SPELL_AURA: Spell.effectAura_0..2
extern const DbEnum g_spellSchoolNames; // SPELL_SCHOOL: a bit each in Spell.schoolMask
extern const DbEnum g_spellClassSetNames; // Spell.spellClassSet, ChrClasses.spellClassSet
extern const DbEnum g_creatureTypeNames; // CREATURE_TYPE: creature_template.type
extern const DbEnum g_gameObjectTypeNames; // GAMEOBJECT_TYPE (GameObjectDef.h): gameobject_template.type

#endif
