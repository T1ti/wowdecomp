#include "StdAfx.h"
#include "DbEnumNames.h"
#include "WoW/Source/Magic/MagicClient/SpellEnums.h"
#include "WoW/Source/Object/GameObjectDef.h"
#include "WoW/Source/Object/Types.h"

// See DbEnumNames.h. One line per enumerator of the code's enum: when one is renamed or added there, do the same here
// (a renamed one no longer compiles).

#define COUNT(array) static_cast<int32_t>(sizeof(array) / sizeof(array[0]))

// ---- SPELL_EFFECT. "B": Blizzard's own name, from the SpellEffectNames table of an earlier client (EnumID ->
// Name_enUS), where the effect still means the same; the others are made from the code's name.

static const DbEnumValue s_spellEffects[] = {
    { SPELL_EFFECT_NONE, "None" }, // B
    { SPELL_EFFECT_INSTAKILL, "Instakill" }, // B
    { SPELL_EFFECT_SCHOOL_DAMAGE, "School Damage" }, // B
    { SPELL_EFFECT_DUMMY, "Dummy" }, // B
    { SPELL_EFFECT_PORTAL_TELEPORT, "Portal Teleport" }, // B
    { SPELL_EFFECT_TELEPORT_UNITS, "Teleport Units" }, // B
    { SPELL_EFFECT_APPLY_AURA, "Apply Aura" }, // B
    { SPELL_EFFECT_ENVIRONMENTAL_DAMAGE, "Environmental Damage" }, // B
    { SPELL_EFFECT_POWER_DRAIN, "Power Drain" }, // B
    { SPELL_EFFECT_HEALTH_LEECH, "Health Leech" }, // B
    { SPELL_EFFECT_HEAL, "Heal" }, // B
    { SPELL_EFFECT_BIND, "Bind" }, // B
    { SPELL_EFFECT_PORTAL, "Portal" }, // B
    { SPELL_EFFECT_RITUAL_BASE, "Ritual Base" }, // B
    { SPELL_EFFECT_RITUAL_SPECIALIZE, "Ritual Specialize" }, // B
    { SPELL_EFFECT_RITUAL_ACTIVATE_PORTAL, "Ritual Activate Portal" }, // B
    { SPELL_EFFECT_QUEST_COMPLETE, "Quest Complete" }, // B
    { SPELL_EFFECT_WEAPON_DAMAGE_NOSCHOOL, "Weapon Damage + (noschool)" }, // B
    { SPELL_EFFECT_RESURRECT, "Resurrect" }, // B
    { SPELL_EFFECT_ADD_EXTRA_ATTACKS, "Extra Attacks" }, // B
    { SPELL_EFFECT_DODGE, "Dodge" }, // B
    { SPELL_EFFECT_EVADE, "Evade" }, // B
    { SPELL_EFFECT_PARRY, "Parry" }, // B
    { SPELL_EFFECT_BLOCK, "Block" }, // B
    { SPELL_EFFECT_CREATE_ITEM, "Create Item" }, // B
    { SPELL_EFFECT_WEAPON, "Weapon" }, // B
    { SPELL_EFFECT_DEFENSE, "Defense" }, // B
    { SPELL_EFFECT_PERSISTENT_AREA_AURA, "Persistent Area Aura" }, // B
    { SPELL_EFFECT_SUMMON, "Summon" }, // B
    { SPELL_EFFECT_LEAP, "Leap" }, // B
    { SPELL_EFFECT_ENERGIZE, "Energize" }, // B
    { SPELL_EFFECT_WEAPON_PERCENT_DAMAGE, "Weapon % Dmg" }, // B
    { SPELL_EFFECT_TRIGGER_MISSILE, "Trigger Missile" }, // B
    { SPELL_EFFECT_OPEN_LOCK, "Open Lock" }, // B
    { SPELL_EFFECT_SUMMON_CHANGE_ITEM, "Summon Change Item" },
    { SPELL_EFFECT_APPLY_AREA_AURA_PARTY, "Apply Area Aura (Party)" }, // B, renamed
    { SPELL_EFFECT_LEARN_SPELL, "Learn Spell" }, // B
    { SPELL_EFFECT_SPELL_DEFENSE, "Spell Defense" }, // B
    { SPELL_EFFECT_DISPEL, "Dispel" }, // B
    { SPELL_EFFECT_LANGUAGE, "Language" }, // B
    { SPELL_EFFECT_DUAL_WIELD, "Dual Wield" }, // B
    { SPELL_EFFECT_JUMP, "Jump" },
    { SPELL_EFFECT_JUMP_DEST, "Jump Dest" },
    { SPELL_EFFECT_TELEPORT_UNITS_FACE_CASTER, "Teleport Units Face Caster" },
    { SPELL_EFFECT_SKILL_STEP, "Skill Step" }, // B
    { SPELL_EFFECT_ADD_HONOR, "Add Honor" },
    { SPELL_EFFECT_SPAWN, "Spawn" }, // B
    { SPELL_EFFECT_TRADE_SKILL, "Trade Skill" },
    { SPELL_EFFECT_STEALTH, "Stealth" }, // B
    { SPELL_EFFECT_DETECT, "Detect" }, // B
    { SPELL_EFFECT_TRANS_DOOR, "Trans Door" },
    { SPELL_EFFECT_FORCE_CRITICAL_HIT, "Force Critical Hit" }, // B
    { SPELL_EFFECT_GUARANTEE_HIT, "Guarantee Hit" }, // B
    { SPELL_EFFECT_ENCHANT_ITEM, "Enchant Item Permanent" }, // B
    { SPELL_EFFECT_ENCHANT_ITEM_TEMPORARY, "Enchant Item Temporary" }, // B
    { SPELL_EFFECT_TAMECREATURE, "Tame Creature" }, // B
    { SPELL_EFFECT_SUMMON_PET, "Summon Pet" }, // B
    { SPELL_EFFECT_LEARN_PET_SPELL, "Learn Pet Spell" }, // B
    { SPELL_EFFECT_WEAPON_DAMAGE, "Weapon Damage +" }, // B
    { SPELL_EFFECT_CREATE_RANDOM_ITEM, "Create Random Item" },
    { SPELL_EFFECT_PROFICIENCY, "Proficiency" }, // B
    { SPELL_EFFECT_SEND_EVENT, "Send Event" }, // B
    { SPELL_EFFECT_POWER_BURN, "Power Burn" }, // B
    { SPELL_EFFECT_THREAT, "Threat" }, // B
    { SPELL_EFFECT_TRIGGER_SPELL, "Trigger Spell" }, // B
    { SPELL_EFFECT_APPLY_AREA_AURA_RAID, "Apply Area Aura Raid" },
    { SPELL_EFFECT_CREATE_MANA_GEM, "Create Mana Gem" },
    { SPELL_EFFECT_HEAL_MAX_HEALTH, "Heal Max Health" }, // B
    { SPELL_EFFECT_INTERRUPT_CAST, "Interrupt Cast" }, // B
    { SPELL_EFFECT_DISTRACT, "Distract" }, // B
    { SPELL_EFFECT_PULL, "Pull" }, // B
    { SPELL_EFFECT_PICKPOCKET, "Pickpocket" }, // B
    { SPELL_EFFECT_ADD_FARSIGHT, "Add Farsight" }, // B
    { SPELL_EFFECT_UNTRAIN_TALENTS, "Untrain Talents" },
    { SPELL_EFFECT_APPLY_GLYPH, "Apply Glyph" },
    { SPELL_EFFECT_HEAL_MECHANICAL, "Heal Mechanical" }, // B
    { SPELL_EFFECT_SUMMON_OBJECT_WILD, "Summon Object (Wild)" }, // B
    { SPELL_EFFECT_SCRIPT_EFFECT, "Script Effect" }, // B
    { SPELL_EFFECT_ATTACK, "Attack" }, // B
    { SPELL_EFFECT_SANCTUARY, "Sanctuary" }, // B
    { SPELL_EFFECT_ADD_COMBO_POINTS, "Add Combo Points" }, // B
    { SPELL_EFFECT_CREATE_HOUSE, "Create House" }, // B
    { SPELL_EFFECT_BIND_SIGHT, "Bind Sight" }, // B
    { SPELL_EFFECT_DUEL, "Duel" }, // B
    { SPELL_EFFECT_STUCK, "Stuck" }, // B
    { SPELL_EFFECT_SUMMON_PLAYER, "Summon Player" }, // B
    { SPELL_EFFECT_ACTIVATE_OBJECT, "Activate Object" }, // B
    { SPELL_EFFECT_GAMEOBJECT_DAMAGE, "Game Object Damage" },
    { SPELL_EFFECT_GAMEOBJECT_REPAIR, "Game Object Repair" },
    { SPELL_EFFECT_GAMEOBJECT_SET_DESTRUCTION_STATE, "Game Object Set Destruction State" },
    { SPELL_EFFECT_KILL_CREDIT, "Kill Credit" },
    { SPELL_EFFECT_THREAT_ALL, "Threat (All)" }, // B
    { SPELL_EFFECT_ENCHANT_HELD_ITEM, "Enchant Held Item" }, // B
    { SPELL_EFFECT_FORCE_DESELECT, "Force Deselect" },
    { SPELL_EFFECT_SELF_RESURRECT, "Self Resurrect" }, // B
    { SPELL_EFFECT_SKINNING, "Skinning" }, // B
    { SPELL_EFFECT_CHARGE, "Charge" }, // B
    { SPELL_EFFECT_CAST_BUTTON, "Cast Button" },
    { SPELL_EFFECT_KNOCK_BACK, "Knock Back" }, // B
    { SPELL_EFFECT_DISENCHANT, "Disenchant" }, // B
    { SPELL_EFFECT_INEBRIATE, "Inebriate" }, // B
    { SPELL_EFFECT_FEED_PET, "Feed Pet" }, // B
    { SPELL_EFFECT_DISMISS_PET, "Dismiss Pet" }, // B
    { SPELL_EFFECT_REPUTATION, "Reputation" }, // B
    { SPELL_EFFECT_SUMMON_OBJECT_SLOT1, "Summon Object (slot 1)" }, // B
    { SPELL_EFFECT_SUMMON_OBJECT_SLOT2, "Summon Object (slot 2)" }, // B
    { SPELL_EFFECT_SUMMON_OBJECT_SLOT3, "Summon Object (slot 3)" }, // B
    { SPELL_EFFECT_SUMMON_OBJECT_SLOT4, "Summon Object (slot 4)" }, // B
    { SPELL_EFFECT_DISPEL_MECHANIC, "Dispel Mechanic" }, // B
    { SPELL_EFFECT_RESURRECT_PET, "Summon Dead Pet" }, // B
    { SPELL_EFFECT_DESTROY_ALL_TOTEMS, "Destroy All Totems" }, // B
    { SPELL_EFFECT_DURABILITY_DAMAGE, "Durability Damage" }, // B
    { SPELL_EFFECT_112, "Effect 112" },
    { SPELL_EFFECT_RESURRECT_NEW, "Resurrect (Flat)" }, // B
    { SPELL_EFFECT_ATTACK_ME, "Attack Me" }, // B
    { SPELL_EFFECT_DURABILITY_DAMAGE_PCT, "Durability Damage Pct(%)" }, // B
    { SPELL_EFFECT_SKIN_PLAYER_CORPSE, "Skin Player Corpse" },
    { SPELL_EFFECT_SPIRIT_HEAL, "Spirit Heal" },
    { SPELL_EFFECT_SKILL, "Skill" },
    { SPELL_EFFECT_APPLY_AREA_AURA_PET, "Apply Area Aura Pet" },
    { SPELL_EFFECT_TELEPORT_GRAVEYARD, "Teleport Graveyard" },
    { SPELL_EFFECT_NORMALIZED_WEAPON_DMG, "Normalized Weapon Damage" },
    { SPELL_EFFECT_122, "Effect 122" },
    { SPELL_EFFECT_SEND_TAXI, "Send Taxi" },
    { SPELL_EFFECT_PULL_TOWARDS, "Pull Towards" },
    { SPELL_EFFECT_MODIFY_THREAT_PERCENT, "Modify Threat %" },
    { SPELL_EFFECT_STEAL_BENEFICIAL_BUFF, "Steal Beneficial Buff" },
    { SPELL_EFFECT_PROSPECTING, "Prospecting" },
    { SPELL_EFFECT_APPLY_AREA_AURA_FRIEND, "Apply Area Aura Friend" },
    { SPELL_EFFECT_APPLY_AREA_AURA_ENEMY, "Apply Area Aura Enemy" },
    { SPELL_EFFECT_REDIRECT_THREAT, "Redirect Threat" },
    { SPELL_EFFECT_PLAY_SOUND, "Play Sound" },
    { SPELL_EFFECT_PLAY_MUSIC, "Play Music" },
    { SPELL_EFFECT_UNLEARN_SPECIALIZATION, "Unlearn Specialization" },
    { SPELL_EFFECT_KILL_CREDIT2, "Kill Credit 2" },
    { SPELL_EFFECT_CALL_PET, "Call Pet" },
    { SPELL_EFFECT_HEAL_PCT, "Heal %" },
    { SPELL_EFFECT_ENERGIZE_PCT, "Energize %" },
    { SPELL_EFFECT_LEAP_BACK, "Leap Back" },
    { SPELL_EFFECT_CLEAR_QUEST, "Clear Quest" },
    { SPELL_EFFECT_FORCE_CAST, "Force Cast" },
    { SPELL_EFFECT_FORCE_CAST_WITH_VALUE, "Force Cast with Value" },
    { SPELL_EFFECT_TRIGGER_SPELL_WITH_VALUE, "Trigger Spell with Value" },
    { SPELL_EFFECT_APPLY_AREA_AURA_OWNER, "Apply Area Aura Owner" },
    { SPELL_EFFECT_KNOCK_BACK_DEST, "Knock Back Dest" },
    { SPELL_EFFECT_PULL_TOWARDS_DEST, "Pull Towards Dest" },
    { SPELL_EFFECT_ACTIVATE_RUNE, "Activate Rune" },
    { SPELL_EFFECT_QUEST_FAIL, "Quest Fail" },
    { SPELL_EFFECT_TRIGGER_MISSILE_SPELL_WITH_VALUE, "Trigger Missile Spell with Value" },
    { SPELL_EFFECT_CHARGE_DEST, "Charge Dest" },
    { SPELL_EFFECT_QUEST_START, "Quest Start" },
    { SPELL_EFFECT_TRIGGER_SPELL_2, "Trigger Spell 2" },
    { SPELL_EFFECT_SUMMON_RAF_FRIEND, "Summon RAF Friend" },
    { SPELL_EFFECT_CREATE_TAMED_PET, "Create Tamed Pet" },
    { SPELL_EFFECT_DISCOVER_TAXI, "Discover Taxi" },
    { SPELL_EFFECT_TITAN_GRIP, "Titan Grip" },
    { SPELL_EFFECT_ENCHANT_ITEM_PRISMATIC, "Enchant Item Prismatic" },
    { SPELL_EFFECT_CREATE_ITEM_2, "Create Item 2" },
    { SPELL_EFFECT_MILLING, "Milling" },
    { SPELL_EFFECT_ALLOW_RENAME_PET, "Allow Rename Pet" },
    { SPELL_EFFECT_FORCE_CAST_2, "Force Cast 2" },
    { SPELL_EFFECT_TALENT_SPEC_COUNT, "Talent Spec Count" },
    { SPELL_EFFECT_TALENT_SPEC_SELECT, "Talent Spec Select" },
    { SPELL_EFFECT_163, "Effect 163" },
    { SPELL_EFFECT_REMOVE_AURA, "Remove Aura" },
};

const DbEnum g_spellEffectNames = { "SPELL_EFFECT", s_spellEffects, COUNT(s_spellEffects) };

// ---- SPELL_AURA: no Blizzard table survives for 3.3.5; made from the code's names.

static const DbEnumValue s_spellAuras[] = {
    { SPELL_AURA_NONE, "None" },
    { SPELL_AURA_BIND_SIGHT, "Bind Sight" },
    { SPELL_AURA_MOD_POSSESS, "Mod Possess" },
    { SPELL_AURA_PERIODIC_DAMAGE, "Periodic Damage" },
    { SPELL_AURA_DUMMY, "Dummy" },
    { SPELL_AURA_MOD_CONFUSE, "Mod Confuse" },
    { SPELL_AURA_MOD_CHARM, "Mod Charm" },
    { SPELL_AURA_MOD_FEAR, "Mod Fear" },
    { SPELL_AURA_PERIODIC_HEAL, "Periodic Heal" },
    { SPELL_AURA_MOD_ATTACKSPEED, "Mod Attackspeed" },
    { SPELL_AURA_MOD_THREAT, "Mod Threat" },
    { SPELL_AURA_MOD_TAUNT, "Mod Taunt" },
    { SPELL_AURA_MOD_STUN, "Mod Stun" },
    { SPELL_AURA_MOD_DAMAGE_DONE, "Mod Damage Done" },
    { SPELL_AURA_MOD_DAMAGE_TAKEN, "Mod Damage Taken" },
    { SPELL_AURA_DAMAGE_SHIELD, "Damage Shield" },
    { SPELL_AURA_MOD_STEALTH, "Mod Stealth" },
    { SPELL_AURA_MOD_STEALTH_DETECT, "Mod Stealth Detect" },
    { SPELL_AURA_MOD_INVISIBILITY, "Mod Invisibility" },
    { SPELL_AURA_MOD_INVISIBILITY_DETECT, "Mod Invisibility Detect" },
    { SPELL_AURA_OBS_MOD_HEALTH, "OBS Mod Health" },
    { SPELL_AURA_OBS_MOD_POWER, "OBS Mod Power" },
    { SPELL_AURA_MOD_RESISTANCE, "Mod Resistance" },
    { SPELL_AURA_PERIODIC_TRIGGER_SPELL, "Periodic Trigger Spell" },
    { SPELL_AURA_PERIODIC_ENERGIZE, "Periodic Energize" },
    { SPELL_AURA_MOD_PACIFY, "Mod Pacify" },
    { SPELL_AURA_MOD_ROOT, "Mod Root" },
    { SPELL_AURA_MOD_SILENCE, "Mod Silence" },
    { SPELL_AURA_REFLECT_SPELLS, "Reflect Spells" },
    { SPELL_AURA_MOD_STAT, "Mod Stat" },
    { SPELL_AURA_MOD_SKILL, "Mod Skill" },
    { SPELL_AURA_MOD_INCREASE_SPEED, "Mod Increase Speed" },
    { SPELL_AURA_MOD_INCREASE_MOUNTED_SPEED, "Mod Increase Mounted Speed" },
    { SPELL_AURA_MOD_DECREASE_SPEED, "Mod Decrease Speed" },
    { SPELL_AURA_MOD_INCREASE_HEALTH, "Mod Increase Health" },
    { SPELL_AURA_MOD_INCREASE_ENERGY, "Mod Increase Energy" },
    { SPELL_AURA_MOD_SHAPESHIFT, "Mod Shapeshift" },
    { SPELL_AURA_EFFECT_IMMUNITY, "Effect Immunity" },
    { SPELL_AURA_STATE_IMMUNITY, "State Immunity" },
    { SPELL_AURA_SCHOOL_IMMUNITY, "School Immunity" },
    { SPELL_AURA_DAMAGE_IMMUNITY, "Damage Immunity" },
    { SPELL_AURA_DISPEL_IMMUNITY, "Dispel Immunity" },
    { SPELL_AURA_PROC_TRIGGER_SPELL, "Proc Trigger Spell" },
    { SPELL_AURA_PROC_TRIGGER_DAMAGE, "Proc Trigger Damage" },
    { SPELL_AURA_TRACK_CREATURES, "Track Creatures" },
    { SPELL_AURA_TRACK_RESOURCES, "Track Resources" },
    { SPELL_AURA_46, "Aura 46" },
    { SPELL_AURA_MOD_PARRY_PERCENT, "Mod Parry %" },
    { SPELL_AURA_PERIODIC_TRIGGER_SPELL_FROM_CLIENT, "Periodic Trigger Spell from Client" },
    { SPELL_AURA_MOD_DODGE_PERCENT, "Mod Dodge %" },
    { SPELL_AURA_MOD_CRITICAL_HEALING_AMOUNT, "Mod Critical Healing Amount" },
    { SPELL_AURA_MOD_BLOCK_PERCENT, "Mod Block %" },
    { SPELL_AURA_MOD_WEAPON_CRIT_PERCENT, "Mod Weapon Crit %" },
    { SPELL_AURA_PERIODIC_LEECH, "Periodic Leech" },
    { SPELL_AURA_MOD_HIT_CHANCE, "Mod Hit Chance" },
    { SPELL_AURA_MOD_SPELL_HIT_CHANCE, "Mod Spell Hit Chance" },
    { SPELL_AURA_TRANSFORM, "Transform" },
    { SPELL_AURA_MOD_SPELL_CRIT_CHANCE, "Mod Spell Crit Chance" },
    { SPELL_AURA_MOD_INCREASE_SWIM_SPEED, "Mod Increase Swim Speed" },
    { SPELL_AURA_MOD_DAMAGE_DONE_CREATURE, "Mod Damage Done Creature" },
    { SPELL_AURA_MOD_PACIFY_SILENCE, "Mod Pacify Silence" },
    { SPELL_AURA_MOD_SCALE, "Mod Scale" },
    { SPELL_AURA_PERIODIC_HEALTH_FUNNEL, "Periodic Health Funnel" },
    { SPELL_AURA_63, "Aura 63" },
    { SPELL_AURA_PERIODIC_MANA_LEECH, "Periodic Mana Leech" },
    { SPELL_AURA_MOD_CASTING_SPEED_NOT_STACK, "Mod Casting Speed Not Stack" },
    { SPELL_AURA_FEIGN_DEATH, "Feign Death" },
    { SPELL_AURA_MOD_DISARM, "Mod Disarm" },
    { SPELL_AURA_MOD_STALKED, "Mod Stalked" },
    { SPELL_AURA_SCHOOL_ABSORB, "School Absorb" },
    { SPELL_AURA_EXTRA_ATTACKS, "Extra Attacks" },
    { SPELL_AURA_MOD_SPELL_CRIT_CHANCE_SCHOOL, "Mod Spell Crit Chance School" },
    { SPELL_AURA_MOD_POWER_COST_SCHOOL_PCT, "Mod Power Cost School %" },
    { SPELL_AURA_MOD_POWER_COST_SCHOOL, "Mod Power Cost School" },
    { SPELL_AURA_REFLECT_SPELLS_SCHOOL, "Reflect Spells School" },
    { SPELL_AURA_MOD_LANGUAGE, "Mod Language" },
    { SPELL_AURA_FAR_SIGHT, "Far Sight" },
    { SPELL_AURA_MECHANIC_IMMUNITY, "Mechanic Immunity" },
    { SPELL_AURA_MOUNTED, "Mounted" },
    { SPELL_AURA_MOD_DAMAGE_PERCENT_DONE, "Mod Damage % Done" },
    { SPELL_AURA_MOD_PERCENT_STAT, "Mod % Stat" },
    { SPELL_AURA_SPLIT_DAMAGE_PCT, "Split Damage %" },
    { SPELL_AURA_WATER_BREATHING, "Water Breathing" },
    { SPELL_AURA_MOD_BASE_RESISTANCE, "Mod Base Resistance" },
    { SPELL_AURA_MOD_REGEN, "Mod Regen" },
    { SPELL_AURA_MOD_POWER_REGEN, "Mod Power Regen" },
    { SPELL_AURA_CHANNEL_DEATH_ITEM, "Channel Death Item" },
    { SPELL_AURA_MOD_DAMAGE_PERCENT_TAKEN, "Mod Damage % Taken" },
    { SPELL_AURA_MOD_HEALTH_REGEN_PERCENT, "Mod Health Regen %" },
    { SPELL_AURA_PERIODIC_DAMAGE_PERCENT, "Periodic Damage %" },
    { SPELL_AURA_90, "Aura 90" },
    { SPELL_AURA_MOD_DETECT_RANGE, "Mod Detect Range" },
    { SPELL_AURA_PREVENTS_FLEEING, "Prevents Fleeing" },
    { SPELL_AURA_MOD_UNATTACKABLE, "Mod Unattackable" },
    { SPELL_AURA_INTERRUPT_REGEN, "Interrupt Regen" },
    { SPELL_AURA_GHOST, "Ghost" },
    { SPELL_AURA_SPELL_MAGNET, "Spell Magnet" },
    { SPELL_AURA_MANA_SHIELD, "Mana Shield" },
    { SPELL_AURA_MOD_SKILL_TALENT, "Mod Skill Talent" },
    { SPELL_AURA_MOD_ATTACK_POWER, "Mod Attack Power" },
    { SPELL_AURA_AURAS_VISIBLE, "Auras Visible" },
    { SPELL_AURA_MOD_RESISTANCE_PCT, "Mod Resistance %" },
    { SPELL_AURA_MOD_MELEE_ATTACK_POWER_VERSUS, "Mod Melee Attack Power Versus" },
    { SPELL_AURA_MOD_TOTAL_THREAT, "Mod Total Threat" },
    { SPELL_AURA_WATER_WALK, "Water Walk" },
    { SPELL_AURA_FEATHER_FALL, "Feather Fall" },
    { SPELL_AURA_HOVER, "Hover" },
    { SPELL_AURA_ADD_FLAT_MODIFIER, "Add Flat Modifier" },
    { SPELL_AURA_ADD_PCT_MODIFIER, "Add % Modifier" },
    { SPELL_AURA_ADD_TARGET_TRIGGER, "Add Target Trigger" },
    { SPELL_AURA_MOD_POWER_REGEN_PERCENT, "Mod Power Regen %" },
    { SPELL_AURA_ADD_CASTER_HIT_TRIGGER, "Add Caster Hit Trigger" },
    { SPELL_AURA_OVERRIDE_CLASS_SCRIPTS, "Override Class Scripts" },
    { SPELL_AURA_MOD_RANGED_DAMAGE_TAKEN, "Mod Ranged Damage Taken" },
    { SPELL_AURA_MOD_RANGED_DAMAGE_TAKEN_PCT, "Mod Ranged Damage Taken %" },
    { SPELL_AURA_MOD_HEALING, "Mod Healing" },
    { SPELL_AURA_MOD_REGEN_DURING_COMBAT, "Mod Regen During Combat" },
    { SPELL_AURA_MOD_MECHANIC_RESISTANCE, "Mod Mechanic Resistance" },
    { SPELL_AURA_MOD_HEALING_PCT, "Mod Healing %" },
    { SPELL_AURA_119, "Aura 119" },
    { SPELL_AURA_UNTRACKABLE, "Untrackable" },
    { SPELL_AURA_EMPATHY, "Empathy" },
    { SPELL_AURA_MOD_OFFHAND_DAMAGE_PCT, "Mod Offhand Damage %" },
    { SPELL_AURA_MOD_TARGET_RESISTANCE, "Mod Target Resistance" },
    { SPELL_AURA_MOD_RANGED_ATTACK_POWER, "Mod Ranged Attack Power" },
    { SPELL_AURA_MOD_MELEE_DAMAGE_TAKEN, "Mod Melee Damage Taken" },
    { SPELL_AURA_MOD_MELEE_DAMAGE_TAKEN_PCT, "Mod Melee Damage Taken %" },
    { SPELL_AURA_RANGED_ATTACK_POWER_ATTACKER_BONUS, "Ranged Attack Power Attacker Bonus" },
    { SPELL_AURA_MOD_POSSESS_PET, "Mod Possess Pet" },
    { SPELL_AURA_MOD_SPEED_ALWAYS, "Mod Speed Always" },
    { SPELL_AURA_MOD_MOUNTED_SPEED_ALWAYS, "Mod Mounted Speed Always" },
    { SPELL_AURA_MOD_RANGED_ATTACK_POWER_VERSUS, "Mod Ranged Attack Power Versus" },
    { SPELL_AURA_MOD_INCREASE_ENERGY_PERCENT, "Mod Increase Energy %" },
    { SPELL_AURA_MOD_INCREASE_HEALTH_PERCENT, "Mod Increase Health %" },
    { SPELL_AURA_MOD_MANA_REGEN_INTERRUPT, "Mod Mana Regen Interrupt" },
    { SPELL_AURA_MOD_HEALING_DONE, "Mod Healing Done" },
    { SPELL_AURA_MOD_HEALING_DONE_PERCENT, "Mod Healing Done %" },
    { SPELL_AURA_MOD_TOTAL_STAT_PERCENTAGE, "Mod Total Stat Percentage" },
    { SPELL_AURA_MOD_MELEE_HASTE, "Mod Melee Haste" },
    { SPELL_AURA_FORCE_REACTION, "Force Reaction" },
    { SPELL_AURA_MOD_RANGED_HASTE, "Mod Ranged Haste" },
    { SPELL_AURA_MOD_RANGED_AMMO_HASTE, "Mod Ranged Ammo Haste" },
    { SPELL_AURA_MOD_BASE_RESISTANCE_PCT, "Mod Base Resistance %" },
    { SPELL_AURA_MOD_RESISTANCE_EXCLUSIVE, "Mod Resistance Exclusive" },
    { SPELL_AURA_SAFE_FALL, "Safe Fall" },
    { SPELL_AURA_MOD_PET_TALENT_POINTS, "Mod Pet Talent Points" },
    { SPELL_AURA_ALLOW_TAME_PET_TYPE, "Allow Tame Pet Type" },
    { SPELL_AURA_MECHANIC_IMMUNITY_MASK, "Mechanic Immunity Mask" },
    { SPELL_AURA_RETAIN_COMBO_POINTS, "Retain Combo Points" },
    { SPELL_AURA_REDUCE_PUSHBACK, "Reduce Pushback" },
    { SPELL_AURA_MOD_SHIELD_BLOCKVALUE_PCT, "Mod Shield Blockvalue %" },
    { SPELL_AURA_TRACK_STEALTHED, "Track Stealthed" },
    { SPELL_AURA_MOD_DETECTED_RANGE, "Mod Detected Range" },
    { SPELL_AURA_SPLIT_DAMAGE_FLAT, "Split Damage Flat" },
    { SPELL_AURA_MOD_STEALTH_LEVEL, "Mod Stealth Level" },
    { SPELL_AURA_MOD_WATER_BREATHING, "Mod Water Breathing" },
    { SPELL_AURA_MOD_REPUTATION_GAIN, "Mod Reputation Gain" },
    { SPELL_AURA_PET_DAMAGE_MULTI, "Pet Damage Multi" },
    { SPELL_AURA_MOD_SHIELD_BLOCKVALUE, "Mod Shield Blockvalue" },
    { SPELL_AURA_NO_PVP_CREDIT, "No PvP Credit" },
    { SPELL_AURA_MOD_AOE_AVOIDANCE, "Mod AoE Avoidance" },
    { SPELL_AURA_MOD_HEALTH_REGEN_IN_COMBAT, "Mod Health Regen in Combat" },
    { SPELL_AURA_POWER_BURN, "Power Burn" },
    { SPELL_AURA_MOD_CRIT_DAMAGE_BONUS, "Mod Crit Damage Bonus" },
    { SPELL_AURA_164, "Aura 164" },
    { SPELL_AURA_MELEE_ATTACK_POWER_ATTACKER_BONUS, "Melee Attack Power Attacker Bonus" },
    { SPELL_AURA_MOD_ATTACK_POWER_PCT, "Mod Attack Power %" },
    { SPELL_AURA_MOD_RANGED_ATTACK_POWER_PCT, "Mod Ranged Attack Power %" },
    { SPELL_AURA_MOD_DAMAGE_DONE_VERSUS, "Mod Damage Done Versus" },
    { SPELL_AURA_MOD_CRIT_PERCENT_VERSUS, "Mod Crit % Versus" },
    { SPELL_AURA_DETECT_AMORE, "Detect Amore" },
    { SPELL_AURA_MOD_SPEED_NOT_STACK, "Mod Speed Not Stack" },
    { SPELL_AURA_MOD_MOUNTED_SPEED_NOT_STACK, "Mod Mounted Speed Not Stack" },
    { SPELL_AURA_173, "Aura 173" },
    { SPELL_AURA_MOD_SPELL_DAMAGE_OF_STAT_PERCENT, "Mod Spell Damage of Stat %" },
    { SPELL_AURA_MOD_SPELL_HEALING_OF_STAT_PERCENT, "Mod Spell Healing of Stat %" },
    { SPELL_AURA_SPIRIT_OF_REDEMPTION, "Spirit of Redemption" },
    { SPELL_AURA_AOE_CHARM, "AoE Charm" },
    { SPELL_AURA_MOD_DEBUFF_RESISTANCE, "Mod Debuff Resistance" },
    { SPELL_AURA_MOD_ATTACKER_SPELL_CRIT_CHANCE, "Mod Attacker Spell Crit Chance" },
    { SPELL_AURA_MOD_FLAT_SPELL_DAMAGE_VERSUS, "Mod Flat Spell Damage Versus" },
    { SPELL_AURA_181, "Aura 181" },
    { SPELL_AURA_MOD_RESISTANCE_OF_STAT_PERCENT, "Mod Resistance of Stat %" },
    { SPELL_AURA_MOD_CRITICAL_THREAT, "Mod Critical Threat" },
    { SPELL_AURA_MOD_ATTACKER_MELEE_HIT_CHANCE, "Mod Attacker Melee Hit Chance" },
    { SPELL_AURA_MOD_ATTACKER_RANGED_HIT_CHANCE, "Mod Attacker Ranged Hit Chance" },
    { SPELL_AURA_MOD_ATTACKER_SPELL_HIT_CHANCE, "Mod Attacker Spell Hit Chance" },
    { SPELL_AURA_MOD_ATTACKER_MELEE_CRIT_CHANCE, "Mod Attacker Melee Crit Chance" },
    { SPELL_AURA_MOD_ATTACKER_RANGED_CRIT_CHANCE, "Mod Attacker Ranged Crit Chance" },
    { SPELL_AURA_MOD_RATING, "Mod Rating" },
    { SPELL_AURA_MOD_FACTION_REPUTATION_GAIN, "Mod Faction Reputation Gain" },
    { SPELL_AURA_USE_NORMAL_MOVEMENT_SPEED, "Use Normal Movement Speed" },
    { SPELL_AURA_MOD_MELEE_RANGED_HASTE, "Mod Melee Ranged Haste" },
    { SPELL_AURA_MELEE_SLOW, "Melee Slow" },
    { SPELL_AURA_MOD_TARGET_ABSORB_SCHOOL, "Mod Target Absorb School" },
    { SPELL_AURA_MOD_TARGET_ABILITY_ABSORB_SCHOOL, "Mod Target Ability Absorb School" },
    { SPELL_AURA_MOD_COOLDOWN, "Mod Cooldown" },
    { SPELL_AURA_MOD_ATTACKER_SPELL_AND_WEAPON_CRIT_CHANCE, "Mod Attacker Spell and Weapon Crit Chance" },
    { SPELL_AURA_198, "Aura 198" },
    { SPELL_AURA_MOD_INCREASES_SPELL_PCT_TO_HIT, "Mod Increases Spell % to Hit" },
    { SPELL_AURA_MOD_XP_PCT, "Mod XP %" },
    { SPELL_AURA_FLY, "Fly" },
    { SPELL_AURA_IGNORE_COMBAT_RESULT, "Ignore Combat Result" },
    { SPELL_AURA_MOD_ATTACKER_MELEE_CRIT_DAMAGE, "Mod Attacker Melee Crit Damage" },
    { SPELL_AURA_MOD_ATTACKER_RANGED_CRIT_DAMAGE, "Mod Attacker Ranged Crit Damage" },
    { SPELL_AURA_MOD_SCHOOL_CRIT_DMG_TAKEN, "Mod School Crit Damage Taken" },
    { SPELL_AURA_MOD_INCREASE_VEHICLE_FLIGHT_SPEED, "Mod Increase Vehicle Flight Speed" },
    { SPELL_AURA_MOD_INCREASE_MOUNTED_FLIGHT_SPEED, "Mod Increase Mounted Flight Speed" },
    { SPELL_AURA_MOD_INCREASE_FLIGHT_SPEED, "Mod Increase Flight Speed" },
    { SPELL_AURA_MOD_MOUNTED_FLIGHT_SPEED_ALWAYS, "Mod Mounted Flight Speed Always" },
    { SPELL_AURA_MOD_VEHICLE_SPEED_ALWAYS, "Mod Vehicle Speed Always" },
    { SPELL_AURA_MOD_FLIGHT_SPEED_NOT_STACK, "Mod Flight Speed Not Stack" },
    { SPELL_AURA_MOD_RANGED_ATTACK_POWER_OF_STAT_PERCENT, "Mod Ranged Attack Power of Stat %" },
    { SPELL_AURA_MOD_RAGE_FROM_DAMAGE_DEALT, "Mod Rage from Damage Dealt" },
    { SPELL_AURA_214, "Aura 214" },
    { SPELL_AURA_ARENA_PREPARATION, "Arena Preparation" },
    { SPELL_AURA_HASTE_SPELLS, "Haste Spells" },
    { SPELL_AURA_MOD_MELEE_HASTE_2, "Mod Melee Haste 2" },
    { SPELL_AURA_HASTE_RANGED, "Haste Ranged" },
    { SPELL_AURA_MOD_MANA_REGEN_FROM_STAT, "Mod Mana Regen from Stat" },
    { SPELL_AURA_MOD_RATING_FROM_STAT, "Mod Rating from Stat" },
    { SPELL_AURA_MOD_DETAUNT, "Mod Detaunt" },
    { SPELL_AURA_222, "Aura 222" },
    { SPELL_AURA_RAID_PROC_FROM_CHARGE, "Raid Proc from Charge" },
    { SPELL_AURA_224, "Aura 224" },
    { SPELL_AURA_RAID_PROC_FROM_CHARGE_WITH_VALUE, "Raid Proc from Charge with Value" },
    { SPELL_AURA_PERIODIC_DUMMY, "Periodic Dummy" },
    { SPELL_AURA_PERIODIC_TRIGGER_SPELL_WITH_VALUE, "Periodic Trigger Spell with Value" },
    { SPELL_AURA_DETECT_STEALTH, "Detect Stealth" },
    { SPELL_AURA_MOD_AOE_DAMAGE_AVOIDANCE, "Mod AoE Damage Avoidance" },
    { SPELL_AURA_230, "Aura 230" },
    { SPELL_AURA_PROC_TRIGGER_SPELL_WITH_VALUE, "Proc Trigger Spell with Value" },
    { SPELL_AURA_MECHANIC_DURATION_MOD, "Mechanic Duration Mod" },
    { SPELL_AURA_CHANGE_MODEL_FOR_ALL_HUMANOIDS, "Change Model for All Humanoids" },
    { SPELL_AURA_MECHANIC_DURATION_MOD_NOT_STACK, "Mechanic Duration Mod Not Stack" },
    { SPELL_AURA_MOD_DISPEL_RESIST, "Mod Dispel Resist" },
    { SPELL_AURA_CONTROL_VEHICLE, "Control Vehicle" },
    { SPELL_AURA_MOD_SPELL_DAMAGE_OF_ATTACK_POWER, "Mod Spell Damage of Attack Power" },
    { SPELL_AURA_MOD_SPELL_HEALING_OF_ATTACK_POWER, "Mod Spell Healing of Attack Power" },
    { SPELL_AURA_MOD_SCALE_2, "Mod Scale 2" },
    { SPELL_AURA_MOD_EXPERTISE, "Mod Expertise" },
    { SPELL_AURA_FORCE_MOVE_FORWARD, "Force Move Forward" },
    { SPELL_AURA_MOD_SPELL_DAMAGE_FROM_HEALING, "Mod Spell Damage from Healing" },
    { SPELL_AURA_MOD_FACTION, "Mod Faction" },
    { SPELL_AURA_COMPREHEND_LANGUAGE, "Comprehend Language" },
    { SPELL_AURA_MOD_AURA_DURATION_BY_DISPEL, "Mod Aura Duration by Dispel" },
    { SPELL_AURA_MOD_AURA_DURATION_BY_DISPEL_NOT_STACK, "Mod Aura Duration by Dispel Not Stack" },
    { SPELL_AURA_CLONE_CASTER, "Clone Caster" },
    { SPELL_AURA_MOD_COMBAT_RESULT_CHANCE, "Mod Combat Result Chance" },
    { SPELL_AURA_CONVERT_RUNE, "Convert Rune" },
    { SPELL_AURA_MOD_INCREASE_HEALTH_2, "Mod Increase Health 2" },
    { SPELL_AURA_MOD_ENEMY_DODGE, "Mod Enemy Dodge" },
    { SPELL_AURA_MOD_SPEED_SLOW_ALL, "Mod Speed Slow All" },
    { SPELL_AURA_MOD_BLOCK_CRIT_CHANCE, "Mod Block Crit Chance" },
    { SPELL_AURA_MOD_DISARM_OFFHAND, "Mod Disarm Offhand" },
    { SPELL_AURA_MOD_MECHANIC_DAMAGE_TAKEN_PERCENT, "Mod Mechanic Damage Taken %" },
    { SPELL_AURA_NO_REAGENT_USE, "No Reagent Use" },
    { SPELL_AURA_MOD_TARGET_RESIST_BY_SPELL_CLASS, "Mod Target Resist by Spell Class" },
    { SPELL_AURA_258, "Aura 258" },
    { SPELL_AURA_MOD_HOT_PCT, "Mod Hot %" },
    { SPELL_AURA_SCREEN_EFFECT, "Screen Effect" },
    { SPELL_AURA_PHASE, "Phase" },
    { SPELL_AURA_ABILITY_IGNORE_AURASTATE, "Ability Ignore Aurastate" },
    { SPELL_AURA_ALLOW_ONLY_ABILITY, "Allow Only Ability" },
    { SPELL_AURA_264, "Aura 264" },
    { SPELL_AURA_265, "Aura 265" },
    { SPELL_AURA_266, "Aura 266" },
    { SPELL_AURA_MOD_IMMUNE_AURA_APPLY_SCHOOL, "Mod Immune Aura Apply School" },
    { SPELL_AURA_MOD_ATTACK_POWER_OF_STAT_PERCENT, "Mod Attack Power of Stat %" },
    { SPELL_AURA_MOD_IGNORE_TARGET_RESIST, "Mod Ignore Target Resist" },
    { SPELL_AURA_MOD_ABILITY_IGNORE_TARGET_RESIST, "Mod Ability Ignore Target Resist" },
    { SPELL_AURA_MOD_DAMAGE_FROM_CASTER, "Mod Damage from Caster" },
    { SPELL_AURA_IGNORE_MELEE_RESET, "Ignore Melee Reset" },
    { SPELL_AURA_X_RAY, "X Ray" },
    { SPELL_AURA_ABILITY_CONSUME_NO_AMMO, "Ability Consume No Ammo" },
    { SPELL_AURA_MOD_IGNORE_SHAPESHIFT, "Mod Ignore Shapeshift" },
    { SPELL_AURA_MOD_DAMAGE_DONE_FOR_MECHANIC, "Mod Damage Done for Mechanic" },
    { SPELL_AURA_MOD_MAX_AFFECTED_TARGETS, "Mod Max Affected Targets" },
    { SPELL_AURA_MOD_DISARM_RANGED, "Mod Disarm Ranged" },
    { SPELL_AURA_INITIALIZE_IMAGES, "Initialize Images" },
    { SPELL_AURA_MOD_ARMOR_PENETRATION_PCT, "Mod Armor Penetration %" },
    { SPELL_AURA_MOD_HONOR_GAIN_PCT, "Mod Honor Gain %" },
    { SPELL_AURA_MOD_BASE_HEALTH_PCT, "Mod Base Health %" },
    { SPELL_AURA_MOD_HEALING_RECEIVED, "Mod Healing Received" },
    { SPELL_AURA_LINKED, "Linked" },
    { SPELL_AURA_MOD_ATTACK_POWER_OF_ARMOR, "Mod Attack Power of Armor" },
    { SPELL_AURA_ABILITY_PERIODIC_CRIT, "Ability Periodic Crit" },
    { SPELL_AURA_DEFLECT_SPELLS, "Deflect Spells" },
    { SPELL_AURA_IGNORE_HIT_DIRECTION, "Ignore Hit Direction" },
    { SPELL_AURA_PREVENT_DURABILITY_LOSS, "Prevent Durability Loss" },
    { SPELL_AURA_MOD_CRIT_PCT, "Mod Crit %" },
    { SPELL_AURA_MOD_XP_QUEST_PCT, "Mod XP Quest %" },
    { SPELL_AURA_OPEN_STABLE, "Open Stable" },
    { SPELL_AURA_OVERRIDE_SPELLS, "Override Spells" },
    { SPELL_AURA_PREVENT_REGENERATE_POWER, "Prevent Regenerate Power" },
    { SPELL_AURA_295, "Aura 295" },
    { SPELL_AURA_SET_VEHICLE_ID, "Set Vehicle Id" },
    { SPELL_AURA_BLOCK_SPELL_FAMILY, "Block Spell Family" },
    { SPELL_AURA_STRANGULATE, "Strangulate" },
    { SPELL_AURA_299, "Aura 299" },
    { SPELL_AURA_SHARE_DAMAGE_PCT, "Share Damage %" },
    { SPELL_AURA_SCHOOL_HEAL_ABSORB, "School Heal Absorb" },
    { SPELL_AURA_302, "Aura 302" },
    { SPELL_AURA_MOD_DAMAGE_DONE_VERSUS_AURASTATE, "Mod Damage Done Versus Aurastate" },
    { SPELL_AURA_MOD_FAKE_INEBRIATE, "Mod Fake Inebriate" },
    { SPELL_AURA_MOD_MINIMUM_SPEED, "Mod Minimum Speed" },
    { SPELL_AURA_306, "Aura 306" },
    { SPELL_AURA_HEAL_ABSORB_TEST, "Heal Absorb Test" },
    { SPELL_AURA_MOD_CRIT_CHANCE_FOR_CASTER, "Mod Crit Chance for Caster" },
    { SPELL_AURA_309, "Aura 309" },
    { SPELL_AURA_MOD_CREATURE_AOE_DAMAGE_AVOIDANCE, "Mod Creature AoE Damage Avoidance" },
    { SPELL_AURA_311, "Aura 311" },
    { SPELL_AURA_312, "Aura 312" },
    { SPELL_AURA_313, "Aura 313" },
    { SPELL_AURA_PREVENT_RESURRECTION, "Prevent Resurrection" },
    { SPELL_AURA_UNDERWATER_WALKING, "Underwater Walking" },
    { SPELL_AURA_PERIODIC_HASTE, "Periodic Haste" },
};

const DbEnum g_spellAuraNames = { "SPELL_AURA", s_spellAuras, COUNT(s_spellAuras) };

// ---- SPELL_SCHOOL, the client's SPELL_SCHOOL<n>_CAP strings.
static const DbEnumValue s_spellSchools[] = {
    { SPELL_SCHOOL_PHYSICAL, "Physical" },
    { SPELL_SCHOOL_HOLY, "Holy" },
    { SPELL_SCHOOL_FIRE, "Fire" },
    { SPELL_SCHOOL_NATURE, "Nature" },
    { SPELL_SCHOOL_FROST, "Frost" },
    { SPELL_SCHOOL_SHADOW, "Shadow" },
    { SPELL_SCHOOL_ARCANE, "Arcane" },
};

const DbEnum g_spellSchoolNames = { "SPELL_SCHOOL", s_spellSchools, COUNT(s_spellSchools) };

// ---- Spell.spellClassSet (no code enum: the client only compares it with ChrClasses.spellClassSet). The classes'
// sets are named after them as ChrClasses names them; the others are inferred from the spells using them (generic
// spells, potions and the pets' own spells); 12 is used by a few spells and not named.
static const DbEnumValue s_spellClassSets[] = {
    { 0, "Generic" },
    { 3, "Mage" },
    { 4, "Warrior" },
    { 5, "Warlock" },
    { 6, "Priest" },
    { 7, "Druid" },
    { 8, "Rogue" },
    { 9, "Hunter" },
    { 10, "Paladin" },
    { 11, "Shaman" },
    { 12, "Unknown 12" },
    { 13, "Potion" },
    { 15, "Death Knight" },
    { 17, "Pet" },
};

const DbEnum g_spellClassSetNames = { "spellClassSet", s_spellClassSets, COUNT(s_spellClassSets) };

// ---- creature_template.type: the client's CreatureType.dbc names. 0 (no type) has no enumerator.
static const DbEnumValue s_creatureTypes[] = {
    { 0, "None" },
    { CREATURE_TYPE_BEAST, "Beast" },
    { CREATURE_TYPE_DRAGONKIN, "Dragonkin" },
    { CREATURE_TYPE_DEMON, "Demon" },
    { CREATURE_TYPE_ELEMENTAL, "Elemental" },
    { CREATURE_TYPE_GIANT, "Giant" },
    { CREATURE_TYPE_UNDEAD, "Undead" },
    { CREATURE_TYPE_HUMANOID, "Humanoid" },
    { CREATURE_TYPE_CRITTER, "Critter" },
    { CREATURE_TYPE_MECHANICAL, "Mechanical" },
    { CREATURE_TYPE_NOT_SPECIFIED, "Not specified" },
    { CREATURE_TYPE_TOTEM, "Totem" },
    { CREATURE_TYPE_NON_COMBAT_PET, "Non-combat Pet" },
    { CREATURE_TYPE_GAS_CLOUD, "Gas Cloud" },
};

const DbEnum g_creatureTypeNames = { "CREATURE_TYPE", s_creatureTypes, COUNT(s_creatureTypes) };

// ---- gameobject_template.type: made from the code's names (GameObjectDef.h); 20 and 28 are unused slots.
static const DbEnumValue s_gameObjectTypes[] = {
    { TYPE_DOOR, "Door" },
    { TYPE_BUTTON, "Button" },
    { TYPE_QUESTGIVER, "Quest Giver" },
    { TYPE_CHEST, "Chest" },
    { TYPE_BINDER, "Binder" },
    { TYPE_GENERIC, "Generic" },
    { TYPE_TRAP, "Trap" },
    { TYPE_CHAIR, "Chair" },
    { TYPE_SPELL_FOCUS, "Spell Focus" },
    { TYPE_TEXT, "Text" },
    { TYPE_GOOBER, "Goober" },
    { TYPE_TRANSPORT, "Transport" },
    { TYPE_AREADAMAGE, "Area Damage" },
    { TYPE_CAMERA, "Camera" },
    { TYPE_MAP_OBJECT, "Map Object" },
    { TYPE_MO_TRANSPORT, "Map Object Transport" },
    { TYPE_DUEL_ARBITER, "Duel Arbiter" },
    { TYPE_FISHINGNODE, "Fishing Node" },
    { TYPE_RITUAL, "Ritual" },
    { TYPE_MAILBOX, "Mailbox" },
    { TYPE_GUARDPOST, "Guard Post" },
    { TYPE_SPELLCASTER, "Spell Caster" },
    { TYPE_MEETINGSTONE, "Meeting Stone" },
    { TYPE_FLAGSTAND, "Flag Stand" },
    { TYPE_FISHINGHOLE, "Fishing Hole" },
    { TYPE_FLAGDROP, "Flag Drop" },
    { TYPE_MINIGAME, "Mini Game" },
    { TYPE_CAPTUREPOINT, "Capture Point" },
    { TYPE_AURAGENERATOR, "Aura Generator" },
    { TYPE_DUNGEON_DIFFICULTY, "Dungeon Difficulty" },
    { TYPE_BARBER_CHAIR, "Barber Chair" },
    { TYPE_DESTRUCTIBLE_BUILDING, "Destructible Building" },
    { TYPE_GUILD_BANK, "Guild Bank" },
    { TYPE_TRAPDOOR, "Trapdoor" },
};

const DbEnum g_gameObjectTypeNames = { "GAMEOBJECT_TYPE", s_gameObjectTypes, COUNT(s_gameObjectTypes) };

#undef COUNT
