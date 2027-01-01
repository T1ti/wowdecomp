#ifndef WOW_SOURCE_OBJECT_UNIT_H
#define WOW_SOURCE_OBJECT_UNIT_H

#include <cstddef>
#include <cstdint>
#include <windows.h>
#include "WoW/Source/Object/Types.h"
#include "WoW/Source/Object/Object.h"
#include "WoW/Source/Object/WGUID.h"
#include "Engine/Source/Tempest/C3Vector.h"

class CGUnitData;
enum EMOTE_FLAGS : int32_t;
class CMovement_C;

class CGUnit {
    public:
    int32_t GetQuestGreenRange() const;
    static const int32_t NUM_MIRROR_FIELDS = 123;
    static const uint32_t MIRROR_INDEX_NOT_FOUND = 142;
    static const uint32_t s_mirrorFieldIndices[NUM_MIRROR_FIELDS];

    static uint32_t GetSavedIndexFromDataIndex(uint32_t fieldIndex, uint32_t count, uint32_t unused_local);
    static uint32_t DescriptorToMirrorOffset(uint32_t offset, uint32_t size, uint32_t local, uint32_t base);
    static int32_t TotalFieldsSaved();
    static uint32_t GetDataSize();
    static uint32_t TotalFields() {
        return GetDataSize() / sizeof(uint32_t);
    }
    static float __stdcall GetPowerRegenBase(POWER_TYPE powerType, uint8_t inCombat);

    /* 0000 */ CGUnitData* m_unit;
    /* 0004 */ void* m_unitMirror;
    /* 0008 */ CMovement_C* m_movement;

    C3Vector GetVelocity() const;

    bool CanSwim() const;
    BOOL CanPlayEmote(EMOTE_FLAGS emoteFlags, int32_t targeted, int32_t* standUp) const;
    void GetResistanceAndBuffs(int32_t school, int32_t* baseValue, int32_t* total, int32_t* effective, int32_t* positive, int32_t* negative) const;
    const WOWGUID* GetOwnerGUID() const;
    uint32_t GetMaxHealth() const;
    UNIT_FLAGS GetUnitFlags() const;
    const WOWGUID& GetCharm() const;
    const WOWGUID& GetSummon() const;
    const WOWGUID& GetCharmedBy() const;
    const WOWGUID& GetCreatedBy() const;
    const WOWGUID& GetSummonedBy() const;
    const WOWGUID& GetCharmOrSummon() const;
    const WOWGUID& GetCharmerOrSummoner() const;
    bool HasCreator() const;
    bool HasSummoner() const;
    bool IsPossessedBy(const WOWGUID& guid) const;
    bool IsPossessed() const;
    bool IsClientLocked() const;
    bool IsDisconnected() const;
    bool IsSpawning() const;
    bool IsTaxiNode() const;
    bool IsCharmed() const;
    bool IsSitting() const;
    bool IsGuildMaster() const;
    int32_t GetSpellCostModifier(int32_t schoolMask) const;
    float GetSpellCostMultiplier(int32_t schoolMask) const;
    float GetMeleeRange(const CGUnit* target) const;
    int32_t GetCurrentStat(uint32_t statNumber) const;
    uint32_t GetRace() const;
    uint32_t GetClass() const;
    int32_t GetHealth() const;
    int32_t GetLevel() const;
    uint32_t GetPetNumber() const;
    float GetCombatReach() const;
    int32_t GetDisplayID() const;
    int32_t GetMountDisplayID() const;
    int32_t GetChannelSpell() const;
    const WOWGUID& GetTarget() const;
    int32_t GetCreatedBySpell() const;
    uint32_t GetStandState() const;
    uint32_t GetPetNameTimestamp() const;
    UNIT_SEX GetSex() const;
    POWER_TYPE GetDisplayPower() const;
    int32_t GetPower(POWER_TYPE powerType) const;
    int32_t GetResistance(uint32_t school) const;
    bool IsOnTaxi() const;
    bool IsPlayerControlled() const;
    bool IsImmunePC() const;
    bool IsImmuneNPC() const;
    bool IsConfused() const;
    bool IsFleeing() const;
    bool IsFeignDeath() const;
    int32_t GetEffectiveStat(int32_t statNumber) const;
    BOOL HasAuraState(int32_t state) const;
    BOOL IsOnFlyingSpline() const;
    BOOL IsOnSpline() const;
    BOOL IsSplineMover() const;
    bool IsStunned() const;
    BOOL IsJumping() const;
    BOOL CanMove() const;
    float GetFacing(float facing) const;
    float GetPowerRegen(POWER_TYPE powerType, bool inCombat) const;
};

class CGUnitData {
    public:
    // DWORD indices relative to this data block, not absolute network-field indices.
    enum FIELD_ID : uint32_t {
        UNIT_FIELD_CHARM = 0,
        UNIT_FIELD_SUMMON = 2,
        UNIT_FIELD_CRITTER = 4,
        UNIT_FIELD_CHARMEDBY = 6,
        UNIT_FIELD_SUMMONEDBY = 8,
        UNIT_FIELD_CREATEDBY = 10,
        UNIT_FIELD_TARGET = 12,
        UNIT_FIELD_CHANNEL_OBJECT = 14,
        UNIT_CHANNEL_SPELL = 16,
        UNIT_FIELD_BYTES_0 = 17,
        UNIT_FIELD_HEALTH = 18,
        UNIT_FIELD_POWER1 = 19,
        UNIT_FIELD_POWER2 = 20,
        UNIT_FIELD_POWER3 = 21,
        UNIT_FIELD_POWER4 = 22,
        UNIT_FIELD_POWER5 = 23,
        UNIT_FIELD_POWER6 = 24,
        UNIT_FIELD_POWER7 = 25,
        UNIT_FIELD_MAXHEALTH = 26,
        UNIT_FIELD_MAXPOWER1 = 27,
        UNIT_FIELD_MAXPOWER2 = 28,
        UNIT_FIELD_MAXPOWER3 = 29,
        UNIT_FIELD_MAXPOWER4 = 30,
        UNIT_FIELD_MAXPOWER5 = 31,
        UNIT_FIELD_MAXPOWER6 = 32,
        UNIT_FIELD_MAXPOWER7 = 33,
        UNIT_FIELD_POWER_REGEN_FLAT_MODIFIER = 34,
        UNIT_FIELD_POWER_REGEN_INTERRUPTED_FLAT_MODIFIER = 41,
        UNIT_FIELD_LEVEL = 48,
        UNIT_FIELD_FACTIONTEMPLATE = 49,
        UNIT_VIRTUAL_ITEM_SLOT_ID = 50,
        UNIT_FIELD_FLAGS = 53,
        UNIT_FIELD_FLAGS_2 = 54,
        UNIT_FIELD_AURASTATE = 55,
        UNIT_FIELD_BASEATTACKTIME = 56,
        UNIT_FIELD_RANGEDATTACKTIME = 58,
        UNIT_FIELD_BOUNDINGRADIUS = 59,
        UNIT_FIELD_COMBATREACH = 60,
        UNIT_FIELD_DISPLAYID = 61,
        UNIT_FIELD_NATIVEDISPLAYID = 62,
        UNIT_FIELD_MOUNTDISPLAYID = 63,
        UNIT_FIELD_MINDAMAGE = 64,
        UNIT_FIELD_MAXDAMAGE = 65,
        UNIT_FIELD_MINOFFHANDDAMAGE = 66,
        UNIT_FIELD_MAXOFFHANDDAMAGE = 67,
        UNIT_FIELD_BYTES_1 = 68,
        UNIT_FIELD_PETNUMBER = 69,
        UNIT_FIELD_PET_NAME_TIMESTAMP = 70,
        UNIT_FIELD_PETEXPERIENCE = 71,
        UNIT_FIELD_PETNEXTLEVELEXP = 72,
        UNIT_DYNAMIC_FLAGS = 73,
        UNIT_MOD_CAST_SPEED = 74,
        UNIT_CREATED_BY_SPELL = 75,
        UNIT_NPC_FLAGS = 76,
        UNIT_NPC_EMOTESTATE = 77,
        UNIT_FIELD_STAT0 = 78,
        UNIT_FIELD_STAT1 = 79,
        UNIT_FIELD_STAT2 = 80,
        UNIT_FIELD_STAT3 = 81,
        UNIT_FIELD_STAT4 = 82,
        UNIT_FIELD_POSSTAT0 = 83,
        UNIT_FIELD_POSSTAT1 = 84,
        UNIT_FIELD_POSSTAT2 = 85,
        UNIT_FIELD_POSSTAT3 = 86,
        UNIT_FIELD_POSSTAT4 = 87,
        UNIT_FIELD_NEGSTAT0 = 88,
        UNIT_FIELD_NEGSTAT1 = 89,
        UNIT_FIELD_NEGSTAT2 = 90,
        UNIT_FIELD_NEGSTAT3 = 91,
        UNIT_FIELD_NEGSTAT4 = 92,
        UNIT_FIELD_RESISTANCES = 93,
        UNIT_FIELD_RESISTANCEBUFFMODSPOSITIVE = 100,
        UNIT_FIELD_RESISTANCEBUFFMODSNEGATIVE = 107,
        UNIT_FIELD_BASE_MANA = 114,
        UNIT_FIELD_BASE_HEALTH = 115,
        UNIT_FIELD_BYTES_2 = 116,
        UNIT_FIELD_ATTACK_POWER = 117,
        UNIT_FIELD_ATTACK_POWER_MODS = 118,
        UNIT_FIELD_ATTACK_POWER_MULTIPLIER = 119,
        UNIT_FIELD_RANGED_ATTACK_POWER = 120,
        UNIT_FIELD_RANGED_ATTACK_POWER_MODS = 121,
        UNIT_FIELD_RANGED_ATTACK_POWER_MULTIPLIER = 122,
        UNIT_FIELD_MINRANGEDDAMAGE = 123,
        UNIT_FIELD_MAXRANGEDDAMAGE = 124,
        UNIT_FIELD_POWER_COST_MODIFIER = 125,
        UNIT_FIELD_POWER_COST_MULTIPLIER = 132,
        UNIT_FIELD_MAXHEALTHMODIFIER = 139,
        UNIT_FIELD_HOVERHEIGHT = 140,
        UNIT_FIELD_PADDING = 141,
        UNIT_END = 142,
    };

    // Descriptor spans are measured in DWORDs.
    enum FIELD_SIZE : uint32_t {
        UNIT_FIELD_CHARM_SIZE = 2,
        UNIT_FIELD_SUMMON_SIZE = 2,
        UNIT_FIELD_CRITTER_SIZE = 2,
        UNIT_FIELD_CHARMEDBY_SIZE = 2,
        UNIT_FIELD_SUMMONEDBY_SIZE = 2,
        UNIT_FIELD_CREATEDBY_SIZE = 2,
        UNIT_FIELD_TARGET_SIZE = 2,
        UNIT_FIELD_CHANNEL_OBJECT_SIZE = 2,
        UNIT_FIELD_POWER_REGEN_FLAT_MODIFIER_SIZE = 7,
        UNIT_FIELD_POWER_REGEN_INTERRUPTED_FLAT_MODIFIER_SIZE = 7,
        UNIT_VIRTUAL_ITEM_SLOT_ID_SIZE = 3,
        UNIT_FIELD_BASEATTACKTIME_SIZE = 2,
        UNIT_FIELD_RESISTANCES_SIZE = 7,
        UNIT_FIELD_RESISTANCEBUFFMODSPOSITIVE_SIZE = 7,
        UNIT_FIELD_RESISTANCEBUFFMODSNEGATIVE_SIZE = 7,
        UNIT_FIELD_POWER_COST_MODIFIER_SIZE = 7,
        UNIT_FIELD_POWER_COST_MULTIPLIER_SIZE = 7,
    };


    /* 0000 */ WOWGUID unitFieldCharm;
    /* 0008 */ WOWGUID unitFieldSummon;
    /* 0010 */ WOWGUID unitFieldCritter;
    /* 0018 */ WOWGUID unitFieldCharmedby;
    /* 0020 */ WOWGUID unitFieldSummonedby;
    /* 0028 */ WOWGUID unitFieldCreatedby;
    /* 0030 */ WOWGUID unitFieldTarget;
    /* 0038 */ WOWGUID unitFieldChannelObject;
    /* 0040 */ uint32_t unitChannelSpell;
    /* 0044 */ uint8_t raceID;       // UNIT_FIELD_BYTES_0 byte 0: CHARACTER_RACE / ChrRacesRec ID.
    /* 0045 */ uint8_t classId;      // UNIT_FIELD_BYTES_0 byte 1: CHARACTER_CLASS / ChrClassesRec ID.
    /* 0046 */ uint8_t sex;          // UNIT_FIELD_BYTES_0 byte 2: UNIT_SEX.
    /* 0047 */ uint8_t displayPower; // UNIT_FIELD_BYTES_0 byte 3: POWER_TYPE.
    /* 0048 */ int32_t unitFieldHealth;
    /* 004C */ uint32_t unitFieldPower [POWER_TYPE::NUM_POWER_TYPES];
    /* 0068 */ uint32_t unitFieldMaxhealth;
    /* 006C */ uint32_t unitFieldMaxpower [POWER_TYPE::NUM_POWER_TYPES];
    /* 0088 */ float unitFieldPowerRegenFlatModifier [POWER_TYPE::NUM_POWER_TYPES];
    /* 00A4 */ float unitFieldPowerRegenInterruptedFlatModifier [POWER_TYPE::NUM_POWER_TYPES];
    /* 00C0 */ uint32_t unitFieldLevel;
    /* 00C4 */ uint32_t unitFieldFactiontemplate;
    /* 00C8 */ uint32_t unitVirtualItemSlotId [NUM_VIRTUAL_MONSTER_SLOTS];
    /* 00D4 */ UNIT_FLAGS unitFieldFlags;
    /* 00D8 */ UNIT_FLAGS2 unitFieldFlags2;
    /* 00DC */ uint32_t unitFieldAurastate;
    /* 00E0 */ uint32_t unitFieldBaseattacktime [2];
    /* 00E8 */ uint32_t unitFieldRangedattacktime;
    /* 00EC */ float unitFieldBoundingradius;
    /* 00F0 */ float unitFieldCombatreach;
    /* 00F4 */ uint32_t unitFieldDisplayid;
    /* 00F8 */ uint32_t unitFieldNativedisplayid;
    /* 00FC */ uint32_t unitFieldMountdisplayid;
    /* 0100 */ float unitFieldMindamage;
    /* 0104 */ float unitFieldMaxdamage;
    /* 0108 */ float unitFieldMinoffhanddamage;
    /* 010C */ float unitFieldMaxoffhanddamage;
    /* 0110 */ uint8_t standState;        // UNIT_FIELD_BYTES_1 byte 0: UNITSTANDSTATE.
    /* 0111 */ uint8_t unitBytes1Unknown; // UNIT_FIELD_BYTES_1 byte 1: Trinity PET_TALENTS label; no target consumer established.
    /* 0112 */ uint8_t visFlags;          // UNIT_FIELD_BYTES_1 byte 2: UNIT_VIS_FLAGS.
    /* 0113 */ uint8_t animTier;          // UNIT_FIELD_BYTES_1 byte 3: ANIMATION_TIER.
    /* 0114 */ uint32_t unitFieldPetnumber;
    /* 0118 */ uint32_t unitFieldPetNameTimestamp;
    /* 011C */ uint32_t unitFieldPetexperience;
    /* 0120 */ uint32_t unitFieldPetnextlevelexp;
    /* 0124 */ uint32_t unitDynamicFlags; // UNIT_DYNAMIC_FLAGS; raw mirror word.
    /* 0128 */ float unitModCastSpeed;
    /* 012C */ uint32_t unitCreatedBySpell;
    /* 0130 */ uint32_t unitNpcFlags; // UNIT_NPC_FLAGS; raw mirror word.
    /* 0134 */ uint32_t unitNpcEmotestate;
    /* 0138 */ int32_t unitFieldStat [UNIT_STAT::NUM_UNIT_STATS];
    /* 014C */ int32_t unitFieldPosstat [UNIT_STAT::NUM_UNIT_STATS];
    /* 0160 */ int32_t unitFieldNegstat [UNIT_STAT::NUM_UNIT_STATS];
    /* 0174 */ int32_t unitFieldResistances [SPELL_SCHOOL::NUM_SPELL_SCHOOLS];
    /* 0190 */ int32_t unitFieldResistancebuffmodspositive [SPELL_SCHOOL::NUM_SPELL_SCHOOLS];
    /* 01AC */ int32_t unitFieldResistancebuffmodsnegative [SPELL_SCHOOL::NUM_SPELL_SCHOOLS];
    /* 01C8 */ uint32_t unitFieldBaseMana;
    /* 01CC */ uint32_t unitFieldBaseHealth;
    /* 01D0 */ uint8_t sheatheState;   // UNIT_FIELD_BYTES_2 byte 0: WEAPONMODE.
    /* 01D1 */ uint8_t pvpFlags;       // UNIT_FIELD_BYTES_2 byte 1: UNIT_PVP_FLAGS.
    /* 01D2 */ uint8_t petFlags;       // UNIT_FIELD_BYTES_2 byte 2: UNIT_PET_FLAGS.
    /* 01D3 */ uint8_t shapeshiftForm; // UNIT_FIELD_BYTES_2 byte 3: SpellShapeshiftFormRec ID; zero means no form.
    /* 01D4 */ int32_t unitFieldAttackPower;
    /* 01D8 */ int16_t unitFieldAttackPowerMods [2];
    /* 01DC */ float unitFieldAttackPowerMultiplier;
    /* 01E0 */ int32_t unitFieldRangedAttackPower;
    /* 01E4 */ int16_t unitFieldRangedAttackPowerMods [2];
    /* 01E8 */ float unitFieldRangedAttackPowerMultiplier;
    /* 01EC */ float unitFieldMinrangeddamage;
    /* 01F0 */ float unitFieldMaxrangeddamage;
    /* 01F4 */ int32_t unitFieldPowerCostModifier [SPELL_SCHOOL::NUM_SPELL_SCHOOLS];
    /* 0210 */ float unitFieldPowerCostMultiplier [SPELL_SCHOOL::NUM_SPELL_SCHOOLS];
    /* 022C */ float unitFieldMaxhealthmodifier;
    /* 0230 */ float unitFieldHoverheight;
    /* 0234 */ uint32_t unitFieldPadding;
};

// INLINED
inline uint32_t CGUnit::GetDataSize() {
    return sizeof(CGObjectData) + sizeof(CGUnitData);
}

// INLINED
inline BOOL CGUnit::IsSplineMover() const {
    return this->IsOnSpline();
}

// INLINED
inline bool CGUnit::IsStunned() const {
    return (this->m_unit->unitFieldFlags & UNIT_FLAGS::UNIT_FLAG_STUNNED) != 0;
}

// INLINED
inline uint32_t CGUnit::GetMaxHealth() const {
    return this->m_unit->unitFieldMaxhealth;
}

// The accessors below are in place at their callers in 3.3.5; 0.9.1 has them as functions, with these names.
// INLINED
inline UNIT_FLAGS CGUnit::GetUnitFlags() const {
    return this->m_unit->unitFieldFlags;
}

// INLINED
inline const WOWGUID& CGUnit::GetCharm() const {
    return this->m_unit->unitFieldCharm;
}

// INLINED
inline const WOWGUID& CGUnit::GetSummon() const {
    return this->m_unit->unitFieldSummon;
}

// INLINED
inline const WOWGUID& CGUnit::GetCharmedBy() const {
    return this->m_unit->unitFieldCharmedby;
}

// INLINED
inline const WOWGUID& CGUnit::GetCreatedBy() const {
    return this->m_unit->unitFieldCreatedby;
}

// INLINED (name inferred from its siblings)
inline const WOWGUID& CGUnit::GetSummonedBy() const {
    return this->m_unit->unitFieldSummonedby;
}

// INLINED (name inferred): the unit this one controls, "pet" in the unit tokens.
inline const WOWGUID& CGUnit::GetCharmOrSummon() const {
    return this->GetCharm() ? this->GetCharm() : this->GetSummon();
}

// INLINED (name inferred): the unit controlling this one. GetOwnerGUID falls back to the creator instead.
inline const WOWGUID& CGUnit::GetCharmerOrSummoner() const {
    return this->GetCharmedBy() ? this->GetCharmedBy() : this->GetSummonedBy();
}

// INLINED
inline bool CGUnit::IsPossessed() const {
    return (this->GetUnitFlags() & UNIT_FLAGS::UNIT_FLAG_POSSESSED) != 0;
}

// INLINED
inline bool CGUnit::IsSpawning() const {
    return (this->GetUnitFlags() & UNIT_FLAGS::UNIT_FLAG_SPAWNING) != 0;
}

// INLINED: 3.0.2 asserts "!unit->IsEnemy(this) && unit->IsTaxiNode()" in Player_C.cpp.
inline bool CGUnit::IsTaxiNode() const {
    return (this->m_unit->unitNpcFlags & UNIT_NPC_FLAGS::UNIT_NPC_FLAG_FLIGHT_MASTER) != 0;
}

// UNIT_FLAG_SERVER_CONTROLLED is the same bit as in 0.9.1.
// INLINED
inline bool CGUnit::IsDisconnected() const {
    return (this->GetUnitFlags() & UNIT_FLAGS::UNIT_FLAG_SERVER_CONTROLLED) != 0;
}

// INLINED
inline bool CGUnit::IsClientLocked() const {
    return !this->IsSpawning() && (this->GetUnitFlags() & (UNIT_FLAGS::UNIT_FLAG_REMOVE_CLIENT_CONTROL | UNIT_FLAGS::UNIT_FLAG_CONFUSED | UNIT_FLAGS::UNIT_FLAG_FLEEING));
}

// INLINED: 12213 asserts from Unit.h, and so does 0.9.1's GetCurrentStat.
inline int32_t CGUnit::GetCurrentStat(uint32_t statNumber) const {
    STORM_ASSERT(statNumber < ARRSIZE(this->m_unit->unitFieldStat)); // 12213: "statNumber < ARRSIZE(m_unit->stats)"
    return this->m_unit->unitFieldStat[statNumber];
}

// INLINED
inline uint32_t CGUnit::GetRace() const {
    return this->m_unit->raceID;
}

// INLINED
inline uint32_t CGUnit::GetClass() const {
    return this->m_unit->classId;
}

// INLINED
inline int32_t CGUnit::GetHealth() const {
    return this->m_unit->unitFieldHealth;
}

// INLINED
inline int32_t CGUnit::GetLevel() const {
    return this->m_unit->unitFieldLevel;
}

// INLINED
inline uint32_t CGUnit::GetPetNumber() const {
    return this->m_unit->unitFieldPetnumber;
}

// INLINED
inline float CGUnit::GetCombatReach() const {
    return this->m_unit->unitFieldCombatreach;
}

// INLINED
inline int32_t CGUnit::GetDisplayID() const {
    return this->m_unit->unitFieldDisplayid;
}

// INLINED
inline int32_t CGUnit::GetMountDisplayID() const {
    return this->m_unit->unitFieldMountdisplayid;
}

// INLINED
inline int32_t CGUnit::GetChannelSpell() const {
    return this->m_unit->unitChannelSpell;
}

// INLINED
inline const WOWGUID& CGUnit::GetTarget() const {
    return this->m_unit->unitFieldTarget;
}

// INLINED
inline int32_t CGUnit::GetCreatedBySpell() const {
    return this->m_unit->unitCreatedBySpell;
}

// INLINED
inline uint32_t CGUnit::GetStandState() const {
    return this->m_unit->standState;
}

// INLINED
inline uint32_t CGUnit::GetPetNameTimestamp() const {
    return this->m_unit->unitFieldPetNameTimestamp;
}

// INLINED
inline UNIT_SEX CGUnit::GetSex() const {
    return static_cast<UNIT_SEX>(this->m_unit->sex);
}

// INLINED
inline POWER_TYPE CGUnit::GetDisplayPower() const {
    return static_cast<POWER_TYPE>(this->m_unit->displayPower);
}

// INLINED
inline int32_t CGUnit::GetPower(POWER_TYPE powerType) const {
    return this->m_unit->unitFieldPower[powerType];
}

// INLINED
inline int32_t CGUnit::GetResistance(uint32_t school) const {
    return this->m_unit->unitFieldResistances[school];
}

// INLINED
inline bool CGUnit::IsOnTaxi() const {
    return (this->GetUnitFlags() & UNIT_FLAGS::UNIT_FLAG_ON_TAXI) != 0;
}

// INLINED
inline bool CGUnit::IsPlayerControlled() const {
    return (this->GetUnitFlags() & UNIT_FLAGS::UNIT_FLAG_PLAYER_CONTROLLED) != 0;
}

// INLINED
inline bool CGUnit::IsImmunePC() const {
    return (this->GetUnitFlags() & UNIT_FLAGS::UNIT_FLAG_IMMUNE_TO_PC) != 0;
}

// INLINED
inline bool CGUnit::IsImmuneNPC() const {
    return (this->GetUnitFlags() & UNIT_FLAGS::UNIT_FLAG_IMMUNE_TO_NPC) != 0;
}

// INLINED
inline bool CGUnit::IsConfused() const {
    return (this->GetUnitFlags() & UNIT_FLAGS::UNIT_FLAG_CONFUSED) != 0;
}

// INLINED
inline bool CGUnit::IsFleeing() const {
    return (this->GetUnitFlags() & UNIT_FLAGS::UNIT_FLAG_FLEEING) != 0;
}

// INLINED
inline bool CGUnit::IsFeignDeath() const {
    return (this->m_unit->unitFieldFlags2 & UNIT_FLAGS2::UNIT_FLAG2_FEIGN_DEATH) != 0;
}

#endif
