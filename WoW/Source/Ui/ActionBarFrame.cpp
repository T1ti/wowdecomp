#include "ActionBarFrame.h"
#include "Engine/Source/Base/CDataStore.h"
#include "WoW/Source/Console/ConsoleVar.h"
#include "Engine/Source/FrameScript/FrameScript.h"
#include "Engine/Source/Storm/H/storm.h"
#include "Engine/Source/lua-5.1/src/lauxlib.h"
#include "Engine/Source/lua-5.1/src/lua.h"
#include "WoW/Source/DB/DBClient/DBCacheInstances.h"
#include "WoW/Source/DB/DBClient/DBClient.h"
#include "WoW/Source/DB/Rec/ItemRec.h"
#include "WoW/Source/DB/Rec/MapRec.h"
#include "WoW/Source/DB/Rec/OverrideSpellDataRec.h"
#include "WoW/Source/DB/Rec/SpellRec.h"
#include "WoW/Source/Magic/MagicClient/Spell_C.h"
#include "WoW/Source/Magic/MagicClient/SpellEnums.h"
#include "WoW/Source/Object/ItemStats.h"
#include "WoW/Source/Object/ObjectClient/Item_C.h"
#include "WoW/Source/Object/ObjectClient/Player_C.h"
#include "WoW/Source/ObjectMgrClient/ObjectMgrClient.h"
#include "WoW/Source/SoundInterface/SoundInterface2.h"
#include "WoW/Source/Ui/EquipmentManager.h"
#include "WoW/Source/Ui/GameUI.h"
#include "WoW/Source/Ui/PetInfo.h"
#include "Engine/Source/Tempest/cmath.h"
#include "WoW/Source/Ui/ScriptEvents.h"
#include "WoW/Source/Ui/SpellBookFrame.h"
#include "WoW/Source/DB/Rec/TotemCategoryRec.h"
#include "WoW/Source/Ui/Types.h"
#include "WoW/Source/Ui/UIBindings.h"
#include "WoW/Source/Ui/UIMacros.h"
#include "WoW/Source/WowSvcs/WowSvcsClient/ClientServices.h"
#include "WoW/Source/DB/Rec/SummonPropertiesRec.h"
#include <cstdint>
#include "Engine/Source/FrameScript/FrameScript_Object.h"
#include "WoW/Source/Net/Types.h"
#include "Engine/Source/FrameXML/LoadXML.h"

// STATIC: 0x00C1DC98
int32_t CGActionBar::m_slotNoMana[CGActionBar::NUM_ACTION_SLOTS];

// STATIC: 0x00C1DED8
int32_t CGActionBar::m_slotUsable[CGActionBar::NUM_ACTION_SLOTS];

// STATIC: 0x00C1E118
int32_t CGActionBar::m_slotItemCount[CGActionBar::NUM_ACTION_SLOTS];

// STATIC: 0x00C1E358
uint32_t CGActionBar::m_slotActions[CGActionBar::NUM_ACTION_SLOTS];

// STATIC: 0x00C1E59C
int32_t CGActionBar::m_bonusBarOffset;

// STATIC: 0x00C1E5A0
uint32_t CGActionBar::m_tempPageActiveFlags;

// STATIC: 0x00C1E598
uint32_t CGActionBar::m_currentPage;

// VERIFY: b0c0fee1 auto
// OFFSET: 0x005A7A80
void CGActionBar::HideGrid() {
    FrameScript_SignalEvent(SCRIPT_EVENT_ACTIONBAR_HIDEGRID, nullptr);
}

// VERIFY: a8f31305 auto
// OFFSET: 0x005648A0
BOOL CGActionBar::IsMacro(uint32_t slot) {
    uint32_t action = CGActionBar::m_slotActions[slot];
    return action && (action & ACTION_MASK::ACTION_MASK_TAG) == ACTION_TAG::ACTION_TAG_MACRO;
}

// VERIFY: 4dbd4b01 manual
// OFFSET: 0x005648D0
uint32_t CGActionBar::GetMacroID(uint32_t slot) {
    uint32_t action = CGActionBar::m_slotActions[slot];

    if (action && (action & ACTION_MASK::ACTION_MASK_TAG) == ACTION_TAG::ACTION_TAG_MACRO) {
        return action & ACTION_MASK::ACTION_MASK_MACRO_ID;
    }

    return 0;
}

// VERIFY: 0d7360f9 auto
// OFFSET: 0x005A7890
BOOL CGActionBar::IsItem(uint32_t slot) {
    uint32_t action = CGActionBar::m_slotActions[slot];
    return action && (action & ACTION_MASK::ACTION_MASK_TAG) == ACTION_TAG::ACTION_TAG_ITEM;
}

// VERIFY: 2927bc93 auto
// OFFSET: 0x005A78C0
BOOL CGActionBar::IsPetAction(uint32_t slot) {
    uint32_t action = CGActionBar::m_slotActions[slot];
    return action && (action & ACTION_MASK::ACTION_MASK_TAG) == ACTION_TAG::ACTION_TAG_PET_ACTION;
}

// VERIFY: ac5a6409 auto
// OFFSET: 0x005A78F0
BOOL CGActionBar::IsEquipmentSet(uint32_t slot) {
    uint32_t action = CGActionBar::m_slotActions[slot];
    return action && (action & ACTION_MASK::ACTION_MASK_TAG) == ACTION_TAG::ACTION_TAG_EQUIPMENT_SET;
}

// VERIFY: b18cab5c auto
// OFFSET: 0x005A7950
int32_t CGActionBar::GetEquipmentSetID(uint32_t slot) {
    uint32_t action = CGActionBar::m_slotActions[slot];

    if (action && (action & ACTION_MASK::ACTION_MASK_TAG) == ACTION_TAG::ACTION_TAG_EQUIPMENT_SET) {
        return action & ACTION_MASK::ACTION_MASK_EQUIPMENT_SET_ID;
    }

    return -1;
}

// VERIFY: e56c7d55 auto
// OFFSET: 0x005A7A40
BOOL CGActionBar::HasMacro(uint32_t slot) {
    return CGUIMacros::GetMacroIndexByID(CGActionBar::m_slotActions[slot] & ACTION_MASK::ACTION_MASK_MACRO_ID) != -1;
}

// VERIFY: 6f49ff29 auto
// OFFSET: 0x005A8070
int32_t CGActionBar::GetItem(uint32_t slot) {
    if (slot >= sizeof(CGActionBar::m_slotActions) / sizeof(CGActionBar::m_slotActions[0])) {
        return 0;
    }

    uint32_t action = CGActionBar::m_slotActions[slot];

    if (action && (action & ACTION_MASK::ACTION_MASK_TAG) == ACTION_TAG::ACTION_TAG_MACRO && CGActionBar::HasMacro(slot)) {
        return CGActionBar::GetMacroItem(slot);
    }

    action = CGActionBar::m_slotActions[slot];

    if (action && (action & ACTION_MASK::ACTION_MASK_TAG) == ACTION_TAG::ACTION_TAG_ITEM) {
        return action & ACTION_MASK::ACTION_MASK_ITEM_ID;
    }

    return 0;
}

// VERIFY: 272afc23 manual
// OFFSET: 0x005A86B0
CGItem_C* CGActionBar::FindUseEnchantItemPtr(int32_t itemId) {
    if (CGItem_C::GetUseSpell(itemId)) {
        return nullptr;
    }

    CGPlayer_C* player = static_cast<CGPlayer_C*>(ClntObjMgrObjectPtr(ClntObjMgrGetActivePlayer(), TYPE_PLAYER, __FILE__, __LINE__));

    if (!player) {
        return nullptr;
    }

    CGItem_C* item = player->m_bag.FindItemOfType(itemId, BAG_SEARCH_IGNORE_ITEM_STATE | BAG_SEARCH_REQUIRE_CHARGES | BAG_SEARCH_EQUIPMENT);

    if (!item) {
        return player->m_bag.FindItemOfType(itemId, BAG_SEARCH_IGNORE_ITEM_STATE | BAG_SEARCH_EQUIPMENT);
    }

    return item;
}

// VERIFY: 1114cca9 auto
// OFFSET: 0x005A8C30
int32_t CGActionBar::GetSpell(uint32_t slot, int32_t& petSpell) {
    petSpell = 0;

    if (slot >= sizeof(CGActionBar::m_slotActions) / sizeof(CGActionBar::m_slotActions[0])) {
        return 0;
    }

    uint32_t action = CGActionBar::m_slotActions[slot];

    if (action && (action & ACTION_MASK::ACTION_MASK_TAG) == ACTION_TAG::ACTION_TAG_MACRO && CGActionBar::HasMacro(slot)) {
        return CGActionBar::GetMacroSpell(slot, petSpell);
    }

    action = CGActionBar::m_slotActions[slot];

    if (action && !(action & ACTION_MASK::ACTION_MASK_TAG)) {
        return action;
    }

    if (CGActionBar::IsItem(slot)) {
        return CGActionBar::GetItemSpell(slot);
    }

    if (CGActionBar::IsPetAction(slot)) {
        int32_t spellId = CGActionBar::GetPetActionSpell(slot);
        SpellRec spell;

        if (!g_spellDB.GetRecord(spellId, &spell) || !(spell.m_attributesExB & SPELL_ATTR2::SPELL_ATTR2_REQ_DEAD_PET)) {
            petSpell = 1;
        }

        return spellId;
    }

    return 0;
}

// VERIFY: 356cf1ff manual
// OFFSET: 0x005A95E0
int32_t CGActionBar::ActionHasRange(uint32_t slot) {
    if (slot > (CGActionBar::NUM_ACTION_SLOTS - 1)) {
        return 0;
    }

    SpellRec spell;
    int32_t petSpell;
    int32_t spellId = CGActionBar::GetSpell(slot, petSpell);

    if (!g_spellDB.GetRecord(spellId, &spell)) {
        return 0;
    }

    CGUnit_C* caster = petSpell ? static_cast<CGUnit_C*>(ClntObjMgrObjectPtr(CGPetInfo::GetPet(0), TYPE_UNIT, __FILE__, __LINE__)) : ClntObjMgrGetActivePlayerObj();

    if (!caster) {
        return 0;
    }

    float minRange;
    float maxRange;
    Spell_C_GetMinMaxRange(caster, &spell, &minRange, &maxRange, nullptr);

    if (fequal(minRange, 0.0f) && fequal(maxRange, 0.0f)) {
        return 0;
    }

    return 1;
}

// VERIFY: c3489cdd auto
// OFFSET: 0x005A96D0
BOOL CGActionBar::IsAttackAction(uint32_t slot) {
    if (slot >= sizeof(CGActionBar::m_slotActions) / sizeof(CGActionBar::m_slotActions[0])) {
        return 0;
    }

    SpellRec spell;
    int32_t petSpell;

    if (g_spellDB.GetRecord(CGActionBar::GetSpell(slot, petSpell), &spell) && spell.m_effect[0] == SPELL_EFFECT_ATTACK) {
        return 1;
    }

    return 0;
}

// VERIFY: 67ae0d31 auto
// OFFSET: 0x005A9760
BOOL CGActionBar::IsRangedAttackAction(uint32_t slot) {
    if (slot >= sizeof(CGActionBar::m_slotActions) / sizeof(CGActionBar::m_slotActions[0])) {
        return 0;
    }

    SpellRec spell;
    int32_t petSpell;

    if (g_spellDB.GetRecord(CGActionBar::GetSpell(slot, petSpell), &spell) && (spell.m_attributes & SPELL_ATTR0::SPELL_ATTR0_USES_RANGED_SLOT) && (spell.m_attributesExB & SPELL_ATTR2::SPELL_ATTR2_AUTO_REPEAT)) {
        return 1;
    }

    return 0;
}

// VERIFY: 22df6d59 manual
// OFFSET: 0x005A9E20
int32_t CGActionBar::UpdateUsableAction(uint32_t slot, int32_t& noMana) {
    noMana = 0;
    CGPlayer_C* player = static_cast<CGPlayer_C*>(ClntObjMgrObjectPtr(ClntObjMgrGetActivePlayer(), TYPE_PLAYER, __FILE__, __LINE__));

    if (!player) {
        return 0;
    }

    int16_t overrideId = static_cast<int16_t>(player->m_player->m_overrideSpellsID);
    OverrideSpellDataRec* overrideRec = nullptr;

    if (overrideId) {
        overrideRec = g_overrideSpellDataDB.GetRecord(overrideId);
    }

    int32_t itemId = CGActionBar::GetItem(slot);

    if (itemId) {
        if (!CGActionBar::m_slotItemCount[slot] || Spell_C_NeedsCooldownEvent(itemId) || (overrideRec && !(overrideRec->m_flags & OVERRIDE_SPELL_DATA_FLAG_ALLOW_ITEMS))) {
            return 0;
        }

        WOWGUID none = { 0 };
        ItemStats_C* stats = g_itemDBCache.GetRecord(itemId, none, nullptr, nullptr, false);

        if (stats) {
            MapRec* map = g_mapDB.GetRecord(CGGameUI::m_iCurrentMapID);

            if (map && map->m_instanceType == MAP_INSTANCE_TYPE::MAP_INSTANCE_TYPE_ARENA_BATTLEFIELD && !(stats->m_flags[0] & ITEM_STATIC_FLAGS::ITEM_FLAG_IGNORE_DEFAULT_ARENA_RESTRICTIONS)) {
                CGItem_C* item = CGActionBar::FindUseEnchantItemPtr(itemId);
                int32_t charges;
                uint32_t cooldown;
                uint32_t categoryCooldown;
                uint32_t category;

                if (item) {
                    charges = item->GetUsableSpellCharges();
                    item->GetSpellCooldownInfo(cooldown, categoryCooldown, category);
                } else {
                    charges = CGItem_C::NumBaseCharges(itemId);
                    CGItem_C::GetCooldowns(itemId, cooldown, categoryCooldown, category);
                }

                if (charges < 0 || cooldown > SPELL_ARENA_COOLDOWN_LIMIT_MS || categoryCooldown > SPELL_ARENA_COOLDOWN_LIMIT_MS) {
                    return 0;
                }
            }
        }
    }

    int32_t attack;

    if (CGActionBar::IsAttackAction(slot) || CGActionBar::IsRangedAttackAction(slot)) {
        attack = 1;

        if (overrideRec && !(overrideRec->m_flags & OVERRIDE_SPELL_DATA_FLAG_ALLOW_ATTACKS)) {
            return 0;
        }
    } else {
        attack = 0;
    }

    uint32_t action = CGActionBar::m_slotActions[slot];

    if (action && (action & ACTION_MASK::ACTION_MASK_TAG) == ACTION_TAG::ACTION_TAG_EQUIPMENT_SET) {
        if (!CGEquipmentManager::CanUseEquipmentSets(false)) {
            return 0;
        }

        const EQUIPMENT_SET* set = CGEquipmentManager::GetSetByID(CGActionBar::GetEquipmentSetID(slot));

        if (!set || CGEquipmentManager::SetContainsLockedItems(set) || CGEquipmentManager::SetUsesLockedSlots(set)) {
            return 0;
        }

        if (player->GetUnitFlags() & UNIT_FLAGS::UNIT_FLAG_ON_TAXI) {
            return 1;
        }
    }

    int32_t petSpell;
    int32_t spellId = CGActionBar::GetSpell(slot, petSpell);

    if (spellId) {
        if (!itemId && !attack && overrideRec && !(overrideRec->m_flags & OVERRIDE_SPELL_DATA_FLAG_ALLOW_NON_OVERRIDE_SPELLS) && !Spell_C_IsOverride(spellId, overrideRec)) {
            return 0;
        }

        CGUnit_C* caster;

        if (petSpell) {
            caster = static_cast<CGUnit_C*>(ClntObjMgrObjectPtr(CGPetInfo::GetPet(0), TYPE_UNIT, __FILE__, __LINE__));
        } else {
            caster = player;
        }

        if (!caster) {
            return 0;
        }

        SpellRec spell;

        if (!g_spellDB.GetRecord(spellId, &spell)) {
            return 0;
        }

        WOWGUID target = { 0 };

        if (CGActionBar::IsMacro(slot)) {
            MACRONODE* macro = CGUIMacros::GetMacroByID(CGActionBar::GetMacroID(slot));

            if (macro) {
                target = macro->target;
            }
        }

        ItemStats_C* stats = nullptr;

        if (itemId) {
            WOWGUID none = { 0 };
            stats = g_itemDBCache.GetRecord(itemId, none, nullptr, nullptr, false);
        }

        if (!Spell_C_IsUsableAction(caster, &spell, target, stats, false)) {
            return 0;
        }

        noMana = !Spell_C_HaveSpellPower(caster, &spell);
        return 1;
    }

    if (!CGGameUI::m_hasControl) {
        return 0;
    }

    if (attack) {
        return !(player->GetUnitFlags() & UNIT_FLAGS::UNIT_FLAG_PACIFIED) && !(player->m_player->playerFlags & PLAYER_FLAGS::PLAYER_FLAG_DISABLE_ATTACKS);
    }

    if (CGActionBar::IsItem(slot) || (CGActionBar::IsMacro(slot) && CGActionBar::HasMacro(slot))) {
        return 1;
    }

    if (CGActionBar::IsPetAction(slot)) {
        return 1;
    }

    if (CGActionBar::IsEquipmentSet(slot)) {
        return 1;
    }

    return 0;
}

// VERIFY: dc4895e6 auto
// OFFSET: 0x005AA470
void CGActionBar::UpdateUsable() {
    BOOL changed = 0;

    for (uint32_t i = 0; i < sizeof(CGActionBar::m_slotActions) / sizeof(CGActionBar::m_slotActions[0]); i++) {
        int32_t noMana;
        int32_t usable = CGActionBar::UpdateUsableAction(i, noMana);

        if (usable != CGActionBar::m_slotUsable[i] || noMana != CGActionBar::m_slotNoMana[i]) {
            CGActionBar::m_slotUsable[i] = usable;
            CGActionBar::m_slotNoMana[i] = noMana;
            changed = 1;
        }
    }

    if (changed) {
        FrameScript_SignalEvent(SCRIPT_EVENT_ACTIONBAR_UPDATE_USABLE, nullptr);
    }
}

// VERIFY: 321887df auto
// OFFSET: 0x005A80E0
int32_t CGActionBar::GetPetActionSpell(uint32_t slot) {
    uint32_t action = CGActionBar::m_slotActions[slot];
    uint32_t index = action && (action & ACTION_MASK::ACTION_MASK_TAG) == ACTION_TAG::ACTION_TAG_PET_ACTION ? action & ACTION_MASK::ACTION_MASK_PET_ACTION_INDEX : 0;

    const PetAction* pet = GetPetAction(index);

    if (!pet) {
        return 0;
    }

    uint32_t petAction = pet->m_action;

    if (!petAction) {
        return 0;
    }

    uint32_t kind = (petAction >> 24) & PetAction::PackingMasks::KIND_VALUE_MASK;

    if (kind != PetAction::Kind::SPELL && kind - PetAction::Kind::UNKNOWN_8 > (PetAction::Kind::UNKNOWN_17 - PetAction::Kind::UNKNOWN_8)) {
        return 0;
    }

    return petAction & PetAction::PackingMasks::ID_MASK;
}

// VERIFY: 1b3f1725 auto
// OFFSET: 0x005A89B0
int32_t CGActionBar::GetItemSpell(uint32_t slot) {
    int32_t itemId = CGActionBar::GetItem(slot);
    int32_t spell = CGItem_C::GetUseSpell(itemId);

    if (spell) {
        return spell;
    }

    CGItem_C* item = CGActionBar::FindUseEnchantItemPtr(itemId);

    if (!item) {
        return 0;
    }

    return item->GetEnchantmentSpell(SPELL_EFFECT_NONE);
}

// VERIFY: f09a82bf auto
// OFFSET: 0x005A89F0
int32_t CGActionBar::GetMacroSpell(uint32_t slot, int32_t& petSpell) {
    uint32_t action = CGActionBar::m_slotActions[slot];
    uint32_t id = action && (action & ACTION_MASK::ACTION_MASK_TAG) == ACTION_TAG::ACTION_TAG_MACRO ? action & ACTION_MASK::ACTION_MASK_MACRO_ID : 0;
    MACRONODE* macro = CGUIMacros::GetMacroByID(id);

    if (!macro) {
        return 0;
    }

    if (macro->itemID) {
        return CGActionBar::GetItemSpell(slot);
    }

    petSpell = macro->spellFlags;
    return macro->spellID;
}

// VERIFY: 3cf4ef31 auto
// OFFSET: 0x005A7860
BOOL CGActionBar::IsSpell(uint32_t slot) {
    uint32_t action = CGActionBar::m_slotActions[slot];
    return action && !(action & ACTION_MASK::ACTION_MASK_TAG);
}

// VERIFY: 9a0d1665 auto
// OFFSET: 0x005A7980
uint32_t CGPetInfo::GetPetMode() {
    if (CGPetInfo::m_petMode & CGPetInfo::PET_MODE_FLAG_UNKNOWN_27) {
        return 0;
    }

    return static_cast<uint8_t>(CGPetInfo::m_petMode);
}

// VERIFY: 385d5d88 auto
// OFFSET: 0x005A79A0
PetAction* GetPetAction(uint32_t index) {
    if (CGPetInfo::GetPet(0) && index < sizeof(CGPetInfo::m_actions) / sizeof(CGPetInfo::m_actions[0])) {
        return &CGPetInfo::m_actions[index];
    }

    return nullptr;
}

// VERIFY: f0baee3c auto
// OFFSET: 0x005A7A70
void CGActionBar::ShowGrid() {
    FrameScript_SignalEvent(SCRIPT_EVENT_ACTIONBAR_SHOWGRID, nullptr);
}

// VERIFY: efb36ab0 auto
// OFFSET: 0x005A7AE0
static int32_t GetMultiCastTotemCategory(int32_t slot) {
    if (slot < CGActionBar::MULTICAST_ACTION_FIRST || slot >= sizeof(CGActionBar::m_slotActions) / sizeof(CGActionBar::m_slotActions[0])) {
        return 0;
    }

    switch ((slot - CGActionBar::MULTICAST_ACTION_FIRST) % MAX_TOTEMS) {
        case TOTEM_SLOT_FIRE:
            return TOTEM_CATEGORY_FIRE_TOTEM;
        case TOTEM_SLOT_EARTH:
            return TOTEM_CATEGORY_EARTH_TOTEM;
        case TOTEM_SLOT_WATER:
            return TOTEM_CATEGORY_WATER_TOTEM;
        case TOTEM_SLOT_AIR:
            return TOTEM_CATEGORY_AIR_TOTEM;
    }

    return 0;
}

// VERIFY: 6d9ca407 auto
// OFFSET: 0x005A7B50
uint32_t CGActionBar::GetMultiCastSlotMaskForTotemCategory(int32_t category) {
    switch (category) {
        case TOTEM_CATEGORY_EARTH_TOTEM:
            return 1 << TOTEM_SLOT_EARTH;
        case TOTEM_CATEGORY_AIR_TOTEM:
            return 1 << TOTEM_SLOT_AIR;
        case TOTEM_CATEGORY_FIRE_TOTEM:
            return 1 << TOTEM_SLOT_FIRE;
        case TOTEM_CATEGORY_WATER_TOTEM:
            return 1 << TOTEM_SLOT_WATER;
        case TOTEM_CATEGORY_MASTER_TOTEM:
            return (1 << MAX_TOTEMS) - 1;
    }

    return 0;
}

// VERIFY: 48490470 manual
// OFFSET: 0x005A7BC0
BOOL IsMultiCastSpellForSlot(int32_t slot, const SpellRec* spell, int32_t* category) {
    int32_t totem = (spell->m_attributesExG & SPELL_ATTR7::SPELL_ATTR7_CAN_BE_MULTI_CAST) ? 1 : 0;
    *category = GetMultiCastTotemCategory(slot);

    if (!totem || !*category) {
        return totem;
    }

    for (uint32_t i = 0; i < sizeof(spell->m_requiredTotemCategoryID) / sizeof(spell->m_requiredTotemCategoryID[0]); i++) {
        if (spell->m_requiredTotemCategoryID[i] == *category) {
            return 1;
        }
    }

    return 0;
}

// VERIFY: 84bcf960 auto
// OFFSET: 0x005A7CB0
void CGActionBar::UpdateSelection() {
    FrameScript_SignalEvent(SCRIPT_EVENT_ACTIONBAR_UPDATE_STATE, nullptr);
}

// VERIFY: 437cce19 auto
// OFFSET: 0x005A8160
BOOL CGActionBar::HasAction(uint32_t slot) {
    uint32_t action = CGActionBar::m_slotActions[slot];

    if (action && (action & ACTION_MASK::ACTION_MASK_TAG) == ACTION_TAG::ACTION_TAG_MACRO && CGUIMacros::GetMacroIndexByID(action & ACTION_MASK::ACTION_MASK_MACRO_ID) == -1) {
        return 0;
    }

    action = CGActionBar::m_slotActions[slot];

    if (!action || (action & ACTION_MASK::ACTION_MASK_TAG) != ACTION_TAG::ACTION_TAG_PET_ACTION) {
        return action != 0;
    }

    PetAction* petAction = GetPetAction((slot - CGActionBar::TEMP_ACTION_FIRST) & ACTION_MASK::ACTION_MASK_PET_ACTION_INDEX);

    if (!petAction || !petAction->m_action) {
        return 0;
    }

    if (((petAction->m_action >> 24) & PetAction::PackingMasks::KIND_VALUE_MASK) - PetAction::Kind::MODE <= (PetAction::Kind::ORDER - PetAction::Kind::MODE)) { // Kinds 6 and 7: pet mode or command.
        return 1;
    }

    return CGActionBar::GetPetActionSpell(slot) != 0;
}

// VERIFY: 08b2d00e manual
// OFFSET: 0x005A84D0
const char* CGActionBar::GetAttackTexture() {
    CGPlayer_C* player = static_cast<CGPlayer_C*>(ClntObjMgrObjectPtr(ClntObjMgrGetActivePlayer(), TYPE_PLAYER, __FILE__, __LINE__));

    if (!player) {
        return nullptr;
    }

    uint32_t form = player->GetShapeshiftForm();

    if (form) {
        SpellShapeshiftFormRec* formRec = g_spellShapeshiftFormDB.GetRecord(form);

        if (formRec && formRec->m_attackIconID) {
            SpellIconRec* icon = g_spellIconDB.GetRecord(formRec->m_attackIconID);

            if (icon) {
                return icon->m_textureFilename;
            }
        }
    }

    if (player->IsDisarmed(COMBAT_MAINHAND)) {
        return "Interface\\Buttons\\Spell-Reset";
    }

    CGBag_C* bag = player->GetBag();
    WOWGUID guid = WOWGUID{ bag->GetItemGuid(15) };
    CGItem_C* item = static_cast<CGItem_C*>(ClntObjMgrObjectPtr(guid, TYPE_ITEM, __FILE__, __LINE__));

    if (!item) {
        return "Interface\\Buttons\\Spell-Reset";
    }

    // STATIC: 0x00C1E5A8
    static char s_texture[260];
    item->GetInventoryArtPath(s_texture, sizeof(s_texture));
    return s_texture;
}

// VERIFY: 26633ab9 manual
// OFFSET: 0x005A85E0
const char* CGActionBar::GetRangedTexture() {
    CGPlayer_C* player = static_cast<CGPlayer_C*>(ClntObjMgrObjectPtr(ClntObjMgrGetActivePlayer(), TYPE_PLAYER, __FILE__, __LINE__));

    if (!player) {
        return nullptr;
    }

    if (player->m_unit->unitFieldFlags2 & UNIT_FLAGS2::UNIT_FLAG2_DISARM_RANGED) {
        return nullptr;
    }

    CGBag_C* bag = player->GetBag();
    WOWGUID guid = WOWGUID{ bag->GetItemGuid(17) };
    CGItem_C* item = static_cast<CGItem_C*>(ClntObjMgrObjectPtr(guid, TYPE_ITEM, __FILE__, __LINE__));

    if (!item || item->GetSubtypeID() == ITEM_SUBCLASS_WEAPON::ITEM_SUBCLASS_WEAPON_THROWN) {
        return nullptr;
    }

    // STATIC: 0x00C1E6B0
    static char s_texture[260];
    item->GetInventoryArtPath(s_texture, sizeof(s_texture));
    return s_texture;
}

// VERIFY: 36690456 manual
// OFFSET: 0x005A8A60
int32_t CGActionBar::CalculateItemCount(int32_t itemId) {
    CGPlayer_C* player = static_cast<CGPlayer_C*>(ClntObjMgrObjectPtr(ClntObjMgrGetActivePlayer(), TYPE_PLAYER, __FILE__, __LINE__));

    if (!player) {
        return 0;
    }

    int32_t count = player->GetBag()->GetItemTypeCount(itemId, BAG_SEARCH_IGNORE_ITEM_STATE);

    if (!count) {
        return 0;
    }

    WOWGUID none = { 0 };
    ItemStats_C* stats = g_itemDBCache.GetRecord(itemId, none, nullptr, nullptr, false);

    if (!stats || static_cast<int32_t>(stats->m_stackable) > 1) {
        return count;
    }

    CGItem_C* item = CGActionBar::FindUseEnchantItemPtr(itemId);
    int32_t charges = item ? item->GetUsableSpellCharges() : CGItem_C::NumBaseCharges(itemId);

    if (charges < 0) {
        return player->GetBag()->GetItemTypeCharges(itemId, BAG_SEARCH_NONE);
    }

    int32_t spellId = item ? item->GetEnchantmentSpell(SPELL_EFFECT_NONE) : CGItem_C::GetUseSpell(itemId);
    SpellRec spell;

    if (!g_spellDB.GetRecord(spellId, &spell)) {
        return count;
    }

    for (uint32_t i = 0; i < sizeof(spell.m_reagent) / sizeof(spell.m_reagent[0]); i++) {
        if (spell.m_reagent[i] && spell.m_reagentCount[i] > 0) {
            return Spell_C_GetSpellReagentUses(&spell);
        }
    }

    return count;
}

// VERIFY: 2be59043 manual
// OFFSET: 0x005A8E40
void CGActionBar::GetCooldown(int32_t slot, uint32_t& start, uint32_t& duration, uint32_t& enable) {
    start = 0;
    duration = 0;

    if (slot < 0 || slot >= sizeof(CGActionBar::m_slotActions) / sizeof(CGActionBar::m_slotActions[0])) {
        return;
    }

    int32_t itemId = CGActionBar::GetItem(slot);

    if (itemId) {
        WOWGUID none = { 0 };

        if (g_itemDBCache.GetRecord(itemId, none, nullptr, nullptr, false)) {
            CGItem_C* item = CGActionBar::FindUseEnchantItemPtr(itemId);

            if (item) {
                Spell_C_GetItemCooldown(item, &duration, &start, &enable);
            } else {
                Spell_C_GetItemCooldown(itemId, &duration, &start, &enable);
            }
        }
    } else {
        int32_t petSpell;
        int32_t spellId = CGActionBar::GetSpell(slot, petSpell);

        if (spellId) {
            Spell_C_GetSpellCooldown(spellId, petSpell, &duration, &start, &enable);
        }
    }
}

// VERIFY: 109f816f auto
// OFFSET: 0x005A97F0
const char* CGActionBar::GetTexture(int32_t slot) {
    if (slot < 0 || slot >= sizeof(CGActionBar::m_slotActions) / sizeof(CGActionBar::m_slotActions[0])) {
        return nullptr;
    }

    // STATIC: 0x00C1E8BC
    static const char* s_iconPath = ClientDBStringLookup(SLOOKUP_INVENTORYICONPATH);

    // STATIC: 0x00C1E7B8
    static char s_texture[260];

    if (!CGActionBar::m_slotActions[slot]) {
        return nullptr;
    }

    if (CGActionBar::IsAttackAction(slot)) {
        return CGActionBar::GetAttackTexture();
    }

    if (CGActionBar::IsRangedAttackAction(slot)) {
        const char* texture = CGActionBar::GetRangedTexture();

        if (texture && *texture) {
            return texture;
        }
    }

    if (CGActionBar::IsItem(slot)) {
        ItemRec* item = g_itemDB.GetRecord(CGActionBar::GetItem(slot));
        int32_t displayId = item ? item->m_displayInfoID : 0;
        SStrPrintf(s_texture, sizeof(s_texture), "%s%s%s", s_iconPath, *s_iconPath ? "\\" : "", CGItem_C::GetInventoryArt(displayId));
        return s_texture;
    }

    if (CGActionBar::IsSpell(slot)) {
        SpellRec spell;
        int32_t petSpell;

        if (g_spellDB.GetRecord(CGActionBar::GetSpell(slot, petSpell), &spell)) {
            CGUnit_C* unit = static_cast<CGUnit_C*>(ClntObjMgrObjectPtr(petSpell ? CGPetInfo::GetPet(0) : ClntObjMgrGetActivePlayer(), TYPE_UNIT, __FILE__, __LINE__));
            SpellIconRec* icon = g_spellIconDB.GetRecord(Spell_C_IsActiveSpell(&spell, unit) && spell.m_activeIconID ? spell.m_activeIconID : spell.m_spellIconID);

            if (icon) {
                return icon->m_textureFilename;
            }
        }

        return nullptr;
    }

    if (CGActionBar::IsMacro(slot) && CGActionBar::HasMacro(slot)) {
        CGUIMacros::GetFullIconPath(CGActionBar::GetMacroID(slot), s_texture, sizeof(s_texture));
        return s_texture;
    }

    if (CGActionBar::IsEquipmentSet(slot)) {
        CGEquipmentManager::GetFullIconPath(CGActionBar::GetEquipmentSetID(slot), s_texture, sizeof(s_texture));
        return s_texture;
    }

    if (!CGActionBar::IsPetAction(slot)) {
        return nullptr;
    }

    PetAction* action = GetPetAction((slot - CGActionBar::TEMP_ACTION_FIRST) & ACTION_MASK::ACTION_MASK_PET_ACTION_INDEX);

    if (!action || !action->m_action) {
        return nullptr;
    }

    switch ((action->m_action >> 24) & PetAction::PackingMasks::KIND_VALUE_MASK) {
        case PetAction::Kind::SPELL:
        case PetAction::Kind::UNKNOWN_8:
        case PetAction::Kind::UNKNOWN_9:
        case PetAction::Kind::UNKNOWN_10:
        case PetAction::Kind::UNKNOWN_11:
        case PetAction::Kind::UNKNOWN_12:
        case PetAction::Kind::UNKNOWN_13:
        case PetAction::Kind::UNKNOWN_14:
        case PetAction::Kind::UNKNOWN_15:
        case PetAction::Kind::UNKNOWN_16:
        case PetAction::Kind::UNKNOWN_17: {
            SpellRec spell;

            if (g_spellDB.GetRecord(action->m_action & PetAction::PackingMasks::ID_MASK, &spell)) {
                CGUnit_C* unit = static_cast<CGUnit_C*>(ClntObjMgrObjectPtr(CGPetInfo::GetPet(0), TYPE_UNIT, __FILE__, __LINE__));
                SpellIconRec* icon = g_spellIconDB.GetRecord(Spell_C_IsActiveSpell(&spell, unit) && spell.m_activeIconID ? spell.m_activeIconID : spell.m_spellIconID);

                if (icon) {
                    return icon->m_textureFilename;
                }
            }

            return nullptr;
        }
        case PetAction::Kind::MODE:
            SStrPrintf(s_texture, sizeof(s_texture), "PET_%s_TEXTURE", CGPetInfo::GetModeToken(action->m_action & PetAction::PackingMasks::ID_MASK));
            return FrameScript_GetText(s_texture, -1, GENDER_NOT_APPLICABLE);
        case PetAction::Kind::ORDER:
            SStrPrintf(s_texture, sizeof(s_texture), "PET_%s_TEXTURE", CGPetInfo::GetOrdersToken(action->m_action & PetAction::PackingMasks::ID_MASK));
            return FrameScript_GetText(s_texture, -1, GENDER_NOT_APPLICABLE);
    }

    return nullptr;
}

// VERIFY: 8513f070 auto
// OFFSET: 0x005AA240
BOOL CGActionBar::IsCurrentAction(int32_t slot) {
    if (slot < 0 || slot >= sizeof(CGActionBar::m_slotActions) / sizeof(CGActionBar::m_slotActions[0]) || !CGActionBar::m_slotActions[slot]) {
        return 0;
    }

    int32_t itemId = CGActionBar::GetItem(slot);

    if (itemId) {
        return Spell_C_IsCurrentItem(itemId);
    }

    if (CGActionBar::IsAttackAction(slot)) {
        CGPlayer_C* player = ClntObjMgrGetActivePlayerObj();
        return player && player->m_combat.m_attacking.m_guid;
    }

    int32_t petSpell;

    if (CGActionBar::IsPetAction(slot)) {
        PetAction* action = GetPetAction((slot - CGActionBar::TEMP_ACTION_FIRST) & ACTION_MASK::ACTION_MASK_PET_ACTION_INDEX);

        if (!action || !action->m_action) {
            return 0;
        }

        uint32_t id = action->m_action & PetAction::PackingMasks::ID_MASK;

        switch ((action->m_action >> 24) & PetAction::PackingMasks::KIND_VALUE_MASK) {
            case PetAction::Kind::MODE:
                return CGPetInfo::GetPetMode() == id;
            case PetAction::Kind::ORDER:
                if ((CGPetInfo::m_petMode >> CGPetInfo::PET_ORDERS_SHIFT) == id || (id == PET_ORDER_ATTACK && CGPetInfo::m_attackingTarget)) {
                    return 1;
                }
            case PetAction::Kind::UNKNOWN_8:
            case PetAction::Kind::UNKNOWN_9:
            case PetAction::Kind::UNKNOWN_10:
            case PetAction::Kind::UNKNOWN_11:
            case PetAction::Kind::UNKNOWN_12:
            case PetAction::Kind::UNKNOWN_13:
            case PetAction::Kind::UNKNOWN_14:
            case PetAction::Kind::UNKNOWN_15:
            case PetAction::Kind::UNKNOWN_16:
            case PetAction::Kind::UNKNOWN_17:
                return Spell_C_IsCurrentSpell(CGActionBar::GetSpell(slot, petSpell));
        }

        return 0;
    }

    return Spell_C_IsCurrentSpell(CGActionBar::GetSpell(slot, petSpell));
}

// VERIFY: b884f81a manual
// OFFSET: 0x005AA390
void CGActionBar::SlotChanged(int32_t slot, int32_t sendToServer, BOOL silent) {
    if (slot < 0 || slot >= sizeof(CGActionBar::m_slotActions) / sizeof(CGActionBar::m_slotActions[0])) {
        return;
    }

    int32_t noMana;
    CGActionBar::m_slotUsable[slot] = CGActionBar::UpdateUsableAction(slot, noMana);
    CGActionBar::m_slotNoMana[slot] = noMana;

    if (sendToServer) {
        CDataStore msg;
        msg.Put(static_cast<uint32_t>(CMSG_SET_ACTION_BUTTON));
        msg.Put(static_cast<uint8_t>(slot));
        msg.Put(CGActionBar::m_slotActions[slot]);
        msg.Finalize();
        ClientServices::Send2(&msg);
    }

    if (!silent) {
        FrameScript_SignalEvent(SCRIPT_EVENT_ACTIONBAR_SLOT_CHANGED, "%d", slot + 1);
    }
}

// VERIFY: 87a7805d auto
// OFFSET: 0x005AADB0
void ItemStatsCallback(int32_t id, const WOWGUID& guid, void* param, bool success) {
    if (success) {
        CGActionBar::UpdateItem(id);
    }
}

// VERIFY: b0ac32c1 auto
// OFFSET: 0x005AADD0
void CGActionBar::RemoveMacroActions(uint32_t macroId) {
    if (!macroId) {
        return;
    }

    for (uint32_t slot = 0; slot < CGActionBar::NUM_ACTION_SLOTS; slot++) {
        uint32_t action = CGActionBar::m_slotActions[slot];
        uint32_t id = action && (action & ACTION_MASK::ACTION_MASK_TAG) == ACTION_TAG::ACTION_TAG_MACRO ? action & ACTION_MASK::ACTION_MASK_MACRO_ID : 0;

        if (id == macroId) {
            CGActionBar::RemoveAction(slot);
        }
    }
}

// VERIFY: bd659b06 manual
// OFFSET: 0x005AAE20
void CGActionBar::RemoveEquipmentSet(uint32_t id) {
    if (id >= static_cast<uint32_t>(MAX_EQUIPMENT_SETS_PER_PLAYER)) {
        return;
    }

    for (uint32_t i = 0; i < CGActionBar::NUM_ACTION_SLOTS; i++) {
        uint32_t action = CGActionBar::m_slotActions[i];
        uint32_t set = action && (action & ACTION_MASK::ACTION_MASK_TAG) == ACTION_TAG::ACTION_TAG_EQUIPMENT_SET ? action & ACTION_MASK::ACTION_MASK_EQUIPMENT_SET_ID : static_cast<uint32_t>(-1);

        if (set == id) {
            CGActionBar::RemoveAction(i);
        }
    }
}

// VERIFY: 8e72a9c5 manual
// OFFSET: 0x005AAE80
void CGActionBar::SetAction(int32_t slot, uint32_t action, int32_t sendToServer, BOOL silent) {
    if (slot < 0 || slot >= sizeof(CGActionBar::m_slotActions) / sizeof(CGActionBar::m_slotActions[0])) {
        return;
    }

    CGPlayer_C* player = static_cast<CGPlayer_C*>(ClntObjMgrObjectPtr(ClntObjMgrGetActivePlayer(), TYPE_PLAYER, __FILE__, __LINE__));

    if (!player || player->m_actionButtonsPending) {
        return;
    }

    if (silent && (action & ACTION_MASK::ACTION_MASK_TAG) == ACTION_TAG::ACTION_TAG_ITEM) {
        WOWGUID none = { 0 };
        g_itemDBCache.GetRecord(action & ACTION_MASK::ACTION_MASK_ITEM_ID, none, ItemStatsCallback, nullptr, true);
    }

    if (CGActionBar::IsMacro(slot)) {
        MACRONODE* macro = CGUIMacros::GetMacroByID(CGActionBar::GetMacroID(slot));

        if (macro) {
            macro->DecrementActionBarCount();
        }
    }

    if ((action & ACTION_MASK::ACTION_MASK_TAG) == ACTION_TAG::ACTION_TAG_MACRO) {
        MACRONODE* macro = CGUIMacros::GetMacroByID(action & ACTION_MASK::ACTION_MASK_MACRO_ID);

        if (macro) {
            macro->IncrementActionBarCount();
        }
    }

    CGActionBar::m_slotActions[slot] = action;
    int32_t count = 0;

    if (CGActionBar::GetItem(slot)) {
        count = CGActionBar::CalculateItemCount(CGActionBar::GetItem(slot));
    } else {
        int32_t petSpell;
        int32_t spellId = CGActionBar::GetSpell(slot, petSpell);

        if (spellId && !petSpell) {
            count = Spell_C_GetSpellReagentUses(spellId);
        }
    }

    CGActionBar::m_slotItemCount[slot] = count;
    CGActionBar::SlotChanged(slot, sendToServer, silent);
}

// VERIFY: 5c508967 manual
// OFFSET: 0x005AB120
void CGActionBar::PutActionInSlot(int32_t slot) {
    if (slot < 0 || slot >= sizeof(CGActionBar::m_slotActions) / sizeof(CGActionBar::m_slotActions[0])) {
        return;
    }

    if (!CGGameUI::CanPerformAction(UI_ACTION::UI_ACTION_ACTION_MANIPULATION)) {
        CGGameUI::ClearCursor(1, 1);
        return;
    }

    int32_t cursorSpell = CGGameUI::GetCursorSpell();
    int32_t itemId = CGGameUI::m_cursorItemType == UICURSOR_ACTIONBAR ? CGGameUI::GetCursorVirtualItem() : 0;
    CGItem_C* item = nullptr;
    int32_t cursorMacro = CGGameUI::m_cursorMacro;

    if (!itemId && CGGameUI::GetCursorItem()) {
        item = static_cast<CGItem_C*>(ClntObjMgrObjectPtr(CGGameUI::GetCursorItem(), TYPE_ITEM, __FILE__, __LINE__));

        if (item) {
            itemId = item->m_obj->m_entryID;
        }
    }

    int32_t cursorSet = CGGameUI::m_cursorEquipmentSet;
    SpellRec spell;
    int32_t haveSpell = 0;

    if (slot >= CGActionBar::MULTICAST_ACTION_FIRST) {
        if (cursorSpell) {
            haveSpell = g_spellDB.GetRecord(cursorSpell, &spell);

            if (!haveSpell) {
                return;
            }
        }

        int32_t category = GetMultiCastTotemCategory(slot);

        if (!cursorSpell || !IsMultiCastSpellForSlot(slot, &spell, &category)) {
            TotemCategoryRec* totem = g_totemCategoryDB.GetRecord(category);

            if (totem) {
                CGGameUI::DisplayError(ERR_MULTI_CAST_ACTION_TOTEM_S, totem->m_name);
            }

            return;
        }
    }

    int32_t petSpell;
    uint32_t action;

    if (cursorSpell > 0) {
        if (!haveSpell && !g_spellDB.GetRecord(cursorSpell, &spell)) {
            return;
        }

        if (spell.m_attributes & SPELL_ATTR0::SPELL_ATTR0_PASSIVE) {
            CGGameUI::DisplayError(ERR_PASSIVE_ABILITY);
            return;
        }

        if (CGActionBar::IsItem(slot)) {
            ItemRec* rec = g_itemDB.GetRecord(CGActionBar::GetItem(slot));
            CGGameUI::SetCursorVirtualItem(CGActionBar::GetItem(slot), rec ? rec->m_displayInfoID : 0, slot, UICURSOR_ACTIONBAR, 0);
        } else if (CGActionBar::IsSpell(slot)) {
            int32_t spellId = CGActionBar::GetSpell(slot, petSpell);

            if (spellId == cursorSpell) {
                CGGameUI::DropCursorSpell();
                return;
            }

            CGGameUI::SetCursorSpell(spellId);
        } else if (CGActionBar::IsMacro(slot) && CGActionBar::HasMacro(slot)) {
            CGGameUI::SetCursorMacro(CGActionBar::GetMacroID(slot));
        } else if (CGActionBar::IsEquipmentSet(slot) && CGActionBar::IsEquipmentSetValid(CGActionBar::GetEquipmentSetID(slot))) {
            int32_t setId = CGActionBar::GetEquipmentSetID(slot);

            if (cursorSet == setId) {
                CGGameUI::ClearCursor(1, 1);
                return;
            }

            CGGameUI::SetCursorEquipmentSet(setId);
        } else {
            CGGameUI::ClearCursor(1, 1);
        }

        action = cursorSpell;
    } else if (itemId > 0) {
        if (!ClntObjMgrGetActivePlayerObj()) {
            return;
        }

        ItemRec* itemRec = g_itemDB.GetRecord(itemId);

        if (!itemRec) {
            return;
        }

        if (!CGItem_C::GetUseSpell(itemId) && ((!item && !(item = CGActionBar::FindUseEnchantItemPtr(itemId))) || !item->GetEnchantmentSpell(SPELL_EFFECT_NONE))) {
            if ((itemRec->m_inventoryType == INVTYPE_NON_EQUIP) || itemRec->m_inventoryType == INVTYPE_BAG) {
                return;
            }
        }

        if (CGActionBar::IsItem(slot)) {
            int32_t slotItem = CGActionBar::GetItem(slot);

            if (itemId == slotItem) {
                CGGameUI::ClearCursor(1, 1);
                return;
            }

            ItemRec* rec = g_itemDB.GetRecord(slotItem);
            CGGameUI::SetCursorVirtualItem(slotItem, rec ? rec->m_displayInfoID : 0, slot, UICURSOR_ACTIONBAR, 0);
        } else if (CGActionBar::IsSpell(slot)) {
            CGGameUI::SetCursorSpell(CGActionBar::GetSpell(slot, petSpell));
        } else if (CGActionBar::IsMacro(slot) && CGActionBar::HasMacro(slot)) {
            CGGameUI::SetCursorMacro(CGActionBar::GetMacroID(slot));
        } else if (CGActionBar::IsEquipmentSet(slot) && CGActionBar::IsEquipmentSetValid(CGActionBar::GetEquipmentSetID(slot))) {
            int32_t setId = CGActionBar::GetEquipmentSetID(slot);

            if (cursorSet == setId) {
                CGGameUI::ClearCursor(1, 1);
                return;
            }

            CGGameUI::SetCursorEquipmentSet(setId);
        } else {
            CGGameUI::ClearCursor(1, 1);
        }

        action = itemId | ACTION_TAG::ACTION_TAG_ITEM;
    } else if (cursorMacro) {
        if (CGActionBar::IsItem(slot)) {
            ItemRec* rec = g_itemDB.GetRecord(CGActionBar::GetItem(slot));
            CGGameUI::SetCursorVirtualItem(CGActionBar::GetItem(slot), rec ? rec->m_displayInfoID : 0, slot, UICURSOR_ACTIONBAR, 0);
        } else if (CGActionBar::IsSpell(slot)) {
            CGGameUI::SetCursorSpell(CGActionBar::GetSpell(slot, petSpell));
        } else if (CGActionBar::IsMacro(slot) && CGActionBar::HasMacro(slot)) {
            int32_t macroId = CGActionBar::GetMacroID(slot);

            if (cursorMacro == macroId) {
                CGGameUI::ClearCursor(1, 1);
                return;
            }

            CGGameUI::SetCursorMacro(macroId);
        } else if (CGActionBar::IsEquipmentSet(slot) && CGActionBar::IsEquipmentSetValid(CGActionBar::GetEquipmentSetID(slot))) {
            int32_t setId = CGActionBar::GetEquipmentSetID(slot);

            if (cursorSet == setId) {
                CGGameUI::ClearCursor(1, 1);
                return;
            }

            CGGameUI::SetCursorEquipmentSet(setId);
        } else {
            CGGameUI::ClearCursor(1, 1);
        }

        action = cursorMacro | ACTION_TAG::ACTION_TAG_MACRO;
    } else {
        if (cursorSet < 0) {
            return;
        }

        if (CGActionBar::IsItem(slot)) {
            ItemRec* rec = g_itemDB.GetRecord(CGActionBar::GetItem(slot));
            CGGameUI::SetCursorVirtualItem(CGActionBar::GetItem(slot), rec ? rec->m_displayInfoID : 0, slot, UICURSOR_ACTIONBAR, 0);
        } else if (CGActionBar::IsSpell(slot)) {
            CGGameUI::SetCursorSpell(CGActionBar::GetSpell(slot, petSpell));
        } else if (CGActionBar::IsMacro(slot) && CGActionBar::HasMacro(slot)) {
            int32_t macroId = CGActionBar::GetMacroID(slot);

            if (cursorMacro == macroId) {
                CGGameUI::ClearCursor(1, 1);
                return;
            }

            CGGameUI::SetCursorMacro(macroId);
        } else if (CGActionBar::IsEquipmentSet(slot) && CGActionBar::IsEquipmentSetValid(CGActionBar::GetEquipmentSetID(slot))) {
            int32_t setId = CGActionBar::GetEquipmentSetID(slot);

            if (cursorSet == setId) {
                CGGameUI::ClearCursor(1, 1);
                return;
            }

            CGGameUI::SetCursorEquipmentSet(setId);
        } else {
            CGGameUI::ClearCursor(1, 1);
        }

        action = cursorSet | ACTION_TAG::ACTION_TAG_EQUIPMENT_SET;
    }

    CGActionBar::SetAction(slot, action, 1, 0);
}

// VERIFY: 2e4eae48 manual
// OFFSET: 0x005AB9D0
void CGActionBar::UpdateMultiCastBar() {
    if (s_cvAutoFilledMultiCastSlots) {
        int32_t filled = s_cvAutoFilledMultiCastSlots->m_intValue;
        int32_t newFilled = filled;

        for (uint32_t i = 0; i < sizeof(CGSpellBook::m_totemSpells) / sizeof(CGSpellBook::m_totemSpells[0]); i++) {
            int32_t bit = 1 << i;
            TSGrowableArray<int32_t>* totems = i < sizeof(CGSpellBook::m_totemSpells) / sizeof(CGSpellBook::m_totemSpells[0]) ? &CGSpellBook::m_totemSpells[i] : nullptr;

            if (filled & bit) {
                if (!totems || !totems->m_count) {
                    newFilled &= ~bit;
                }
            } else if (totems && totems->m_count) {
                int32_t spellId = totems->m_data[0];

                for (int32_t slot = i + CGActionBar::MULTICAST_ACTION_FIRST; slot < static_cast<int32_t>(sizeof(CGActionBar::m_slotActions) / sizeof(CGActionBar::m_slotActions[0])); slot += MAX_TOTEMS) {
                    if (!CGActionBar::HasAction(slot)) {
                        CGActionBar::SetAction(slot, spellId, 1, 1);
                    }
                }

                newFilled |= bit;
            }
        }

        if (newFilled != filled) {
            s_cvAutoFilledMultiCastSlots->Set(newFilled, true, false, false, true);
        }
    }

    Script_SendUniqueSignal(SCRIPT_EVENT_UPDATE_MULTI_CAST_ACTIONBAR);
}

// VERIFY: d16e1aa6 manual
// OFFSET: 0x005ABBC0
void CGActionBar::UseAction(int32_t slot, const WOWGUID& target, const char* button) {
    if (slot < 0 || slot >= sizeof(CGActionBar::m_slotActions) / sizeof(CGActionBar::m_slotActions[0])) {
        return;
    }

    if (!CGUIBindings::s_bindings->m_keyStateOverride && (slot < CGActionBar::TEMP_ACTION_FIRST || slot >= CGActionBar::MULTICAST_ACTION_FIRST) && (CGGameUI::GetCursorSpell() || CGGameUI::GetCursorItem() || CGGameUI::m_cursorMacro || CGGameUI::GetCursorVirtualItemOfType(UICURSOR_ACTIONBAR) || CGGameUI::m_cursorEquipmentSet >= 0)) {
        CGActionBar::PutActionInSlot(slot);
        return;
    }

    uint32_t action = CGActionBar::m_slotActions[slot];

    if (!action) {
        return;
    }

    if (CGActionBar::IsItem(slot)) {
        CGPlayer_C* player = ClntObjMgrGetActivePlayerObj();

        if (!player) {
            return;
        }

        int32_t itemId = CGActionBar::GetItem(slot);
        ItemRec* rec = g_itemDB.GetRecord(itemId);

        if (!rec) {
            return;
        }

        CGItem_C* enchantItem = CGActionBar::FindUseEnchantItemPtr(itemId);
        int32_t charges = enchantItem ? enchantItem->GetUsableSpellCharges() : CGItem_C::NumBaseCharges(itemId);
        CGItem_C* item;

        if (rec->m_inventoryType) {
            uint32_t flags = charges != -1 && charges ? 161 : 129;
            item = player->m_bag.FindItemOfType(itemId, flags);

            if (!item) {
                WOWGUID container;
                uint32_t itemSlot = 0;

                if (flags & BAG_SEARCH_REQUIRE_CHARGES) {
                    item = player->m_bag.FindItemOfType(itemId, container, itemSlot, BAG_SEARCH_REQUIRE_CHARGES);
                }

                if (!item) {
                    item = player->m_bag.FindItemOfType(itemId, container, itemSlot, BAG_SEARCH_IGNORE_ITEM_STATE);
                }

                if (item && !(item->m_itemFlags & CGItem_C::ITEM_CLIENT_FLAGS::ITEM_CLIENT_LOCKED)) {
                    player->AutoEquipItem(container, itemSlot, 0);
                }

                return;
            }
        } else {
            uint32_t flags = charges != -1 && charges ? 288 : 256;
            item = player->m_bag.FindItemOfType(itemId, flags);

            if (!item && (flags & BAG_SEARCH_REQUIRE_CHARGES)) {
                item = player->m_bag.FindItemOfType(itemId, flags & ~BAG_SEARCH_REQUIRE_CHARGES);
            }

            if (!item) {
                return;
            }
        }

        item->UseItem(const_cast<WOWGUID*>(&target), 0);
    } else if (CGActionBar::IsMacro(slot)) {
        CGUIMacros::RunMacro(CGActionBar::GetMacroID(slot), button);
    } else if (CGActionBar::IsEquipmentSet(slot)) {
        CGEquipmentManager::EquipSet(CGActionBar::GetEquipmentSetID(slot));
    } else if (CGActionBar::IsPetAction(slot)) {
        PetAction* petAction = GetPetAction(action & ACTION_MASK::ACTION_MASK_PET_ACTION_INDEX);

        if (petAction && petAction->m_action) {
            WOWGUID none = { 0 };
            CGPetInfo::SendPetAction(*petAction, none, 0);
            SI2::PlaySoundKit("GAMEABILITYACTIVATE", nullptr, nullptr, nullptr);
            CGActionBar::UpdateSelection();
        }
    } else {
        int32_t petSpell;
        int32_t spellId = CGActionBar::GetSpell(slot, petSpell);
        STORM_ASSERT(!petSpell);
        Spell_C_ClickSpell(spellId, nullptr, target);
    }
}

// VERIFY: cb09cbdf auto
// OFFSET: 0x005A7C50
static int32_t FormHasActionBar(const SpellShapeshiftFormRec* form) {
    if (!form) {
        return 0;
    }

    for (uint32_t i = 0; i < sizeof(form->m_presetSpellID) / sizeof(form->m_presetSpellID[0]); i++) {
        if (form->m_presetSpellID[i]) {
            return 1;
        }
    }

    return 0;
}

// VERIFY: 1f6e9776 manual
// OFFSET: 0x005A83C0
void CGActionBar::UpdateBonusBar() {
    int32_t offset = 0;
    CGPlayer_C* player = static_cast<CGPlayer_C*>(ClntObjMgrObjectPtr(ClntObjMgrGetActivePlayer(), TYPE_PLAYER, __FILE__, __LINE__));

    if (player) {
        if (CGActionBar::m_tempPageActiveFlags) {
            offset = 5;
        } else {
            SpellShapeshiftFormRec* rec = g_spellShapeshiftFormDB.GetRecord(player->GetShapeshiftForm());

            if (rec) {
                offset = 5;

                if (!FormHasActionBar(rec)) {
                    STORM_ASSERT(rec->m_bonusActionBar >= 0 && rec->m_bonusActionBar <= NUM_BONUS_ACTION_PAGES);
                    offset = rec->m_bonusActionBar;
                }
            }
        }
    }

    if (offset != CGActionBar::m_bonusBarOffset) {
        BOOL wasTemp = CGActionBar::m_bonusBarOffset == 5;
        CGActionBar::m_bonusBarOffset = offset;

        if (wasTemp) {
            FrameScript_SignalEvent(SCRIPT_EVENT_ACTIONBAR_PAGE_CHANGED, nullptr);
        }

        FrameScript_SignalEvent(SCRIPT_EVENT_UPDATE_BONUS_ACTIONBAR, nullptr);
    }
}

// VERIFY: de5be03c auto
// OFFSET: 0x005AC0E0
void CGActionBar::EnterWorld() {
    CGActionBar::UpdateUsable();
    CGActionBar::UpdateShapeShiftBar();
    CGActionBar::UpdateOverrideSpellBar();
    CGActionBar::UpdateBonusBar();
}

// VERIFY: a12b35d4 auto
// OFFSET: 0x005A79D0
void CGActionBar::InitializeGame() {
    memset(CGActionBar::m_slotActions, 0, sizeof(CGActionBar::m_slotActions));
    memset(CGActionBar::m_slotUsable, 0, sizeof(CGActionBar::m_slotUsable));
    memset(CGActionBar::m_slotItemCount, 0, sizeof(CGActionBar::m_slotItemCount));
    memset(CGActionBar::m_slotNoMana, 0, sizeof(CGActionBar::m_slotNoMana));
    CGActionBar::m_currentPage = 0;
    CGActionBar::m_bonusBarOffset = 0;
    CGActionBar::m_tempPageActiveFlags = CGActionBar::TEMP_PAGE_NONE;
}

// VERIFY: 8aaa3eee manual
// OFFSET: 0x005AA4E0
void CGActionBar::UpdateAttackAction() {
    for (uint32_t i = 0; i < CGActionBar::NUM_ACTION_SLOTS; i++) {
        if (CGActionBar::IsAttackAction(i)) {
            int32_t noMana;
            CGActionBar::m_slotUsable[i] = CGActionBar::UpdateUsableAction(i, noMana);
            CGActionBar::m_slotNoMana[i] = noMana;
            FrameScript_SignalEvent(SCRIPT_EVENT_ACTIONBAR_SLOT_CHANGED, "%d", i + 1);
        }
    }
}

// VERIFY: 360c7e77 manual
// OFFSET: 0x005AA550
void CGActionBar::UpdateRangedAttackAction() {
    for (uint32_t i = 0; i < CGActionBar::NUM_ACTION_SLOTS; i++) {
        if (CGActionBar::IsRangedAttackAction(i)) {
            int32_t noMana;
            CGActionBar::m_slotUsable[i] = CGActionBar::UpdateUsableAction(i, noMana);
            CGActionBar::m_slotNoMana[i] = noMana;
            FrameScript_SignalEvent(SCRIPT_EVENT_ACTIONBAR_SLOT_CHANGED, "%d", i + 1);
        }
    }
}

// VERIFY: 7f087db2 manual
// OFFSET: 0x005A8470
BOOL IsStackableAucItem(uint32_t slot) {
    if (slot > (CGActionBar::NUM_ACTION_SLOTS - 1)) {
        return 0;
    }

    WOWGUID requester = WOWGUID();
    ItemStats_C* stats = g_itemDBCache.GetRecord(CGActionBar::GetItem(slot), requester, nullptr, nullptr, false);
    return stats && stats->m_stackable > 1;
}

// VERIFY: e7c2b372 manual
// OFFSET: 0x005A88B0
BOOL CGActionBar::IsEquippedAction(uint32_t slot) {
    if (slot > (CGActionBar::NUM_ACTION_SLOTS - 1)) {
        return 0;
    }

    CGPlayer_C* player = static_cast<CGPlayer_C*>(ClntObjMgrObjectPtr(ClntObjMgrGetActivePlayer(), TYPE_PLAYER, __FILE__, __LINE__));

    if (!player) {
        return 0;
    }

    int32_t itemId = CGActionBar::GetItem(slot);
    ItemRec* item = g_itemDB.GetRecord(itemId);

    if (!item || (item->m_inventoryType == INVTYPE_NON_EQUIP)) {
        return 0;
    }

    CGItem_C* enchantItem = CGActionBar::FindUseEnchantItemPtr(itemId);
    int32_t charges = enchantItem ? enchantItem->GetUsableSpellCharges() : CGItem_C::NumBaseCharges(itemId);
    uint32_t flags = charges != -1 && charges ? 161 : 129;
    CGBag_C* bag = &player->m_bag;
    return bag->FindItemOfType(itemId, flags) || ((flags & BAG_SEARCH_REQUIRE_CHARGES) && !bag->FindItemOfType(itemId, BAG_SEARCH_REQUIRE_CHARGES) && bag->FindItemOfType(itemId, flags & ~BAG_SEARCH_REQUIRE_CHARGES));
}

// VERIFY: 20f78ef5 manual
// OFFSET: 0x005A9360
BOOL CGActionBar::IsConsumableAction(uint32_t slot) {
    if (slot > (CGActionBar::NUM_ACTION_SLOTS - 1)) {
        return 0;
    }

    int32_t itemId = CGActionBar::GetItem(slot);
    WOWGUID requester = WOWGUID();
    ItemStats_C* stats = g_itemDBCache.GetRecord(itemId, requester, nullptr, nullptr, false);

    if (stats) {
        if (stats->m_inventoryType == INVTYPE_AMMO || stats->m_inventoryType == INVTYPE_THROWN) {
            return 1;
        }

        CGItem_C* enchantItem = CGActionBar::FindUseEnchantItemPtr(itemId);
        int32_t charges = enchantItem ? enchantItem->GetUsableSpellCharges() : CGItem_C::NumBaseCharges(itemId);

        if (charges < 0) {
            return 1;
        }
    }

    SpellRec spell;
    int32_t petSpell;

    if (!g_spellDB.GetRecord(CGActionBar::GetSpell(slot, petSpell), &spell) || petSpell) {
        return 0;
    }

    for (int32_t i = 0; i < NUM_SPELL_REAGENTS; i++) {
        if (spell.m_reagent[i] && spell.m_reagentCount[i] > 0) {
            return 1;
        }
    }

    return 0;
}

// VERIFY: 167e06af auto
// OFFSET: 0x005A7CC0
void CGActionBar::SignalUpdateCooldown() {
    FrameScript_SignalEvent(SCRIPT_EVENT_ACTIONBAR_UPDATE_COOLDOWN, nullptr);
}

// VERIFY: 243b49e9 manual
// OFFSET: 0x005AAB10
void CGActionBar::OnAuraChanged(int32_t spellId) {
    if (!spellId) {
        return;
    }

    for (uint32_t i = 0; i < CGActionBar::NUM_ACTION_SLOTS; i++) {
        int32_t petSpell;

        if (CGActionBar::GetSpell(i, petSpell) == spellId && !petSpell) {
            CGActionBar::SlotChanged(i, 0, 0);
        }
    }
}

// VERIFY: 8f9b1721 manual
// OFFSET: 0x005A7920
uint32_t CGActionBar::GetSlotSpellAction(uint32_t slot) {
    uint32_t action = CGActionBar::m_slotActions[slot];

    if (action && (action & ACTION_MASK::ACTION_MASK_TAG) == ACTION_TAG::ACTION_TAG_PET_ACTION) {
        return action & ACTION_MASK::ACTION_MASK_PET_ACTION_INDEX;
    }

    return 0;
}

// VERIFY: eaef0f5d auto
// OFFSET: 0x005A7C80
static BOOL HasOverrideSpellData(const OverrideSpellDataRec* rec) {
    if (!rec) {
        return 0;
    }

    for (uint32_t i = 0; i < MAX_OVERRIDE_SPELLS; i++) {
        if (rec->m_spells[i]) {
            return 1;
        }
    }

    return 0;
}

// VERIFY: 5c0eac99 auto
// OFFSET: 0x005A7CF0
static int32_t GetOverrideSpell(uint32_t index, const void* data) {
    if (data && index < MAX_OVERRIDE_SPELLS) {
        return static_cast<const OverrideSpellDataRec*>(data)->m_spells[index];
    }

    return 0;
}

// VERIFY: 4f453604 manual
// OFFSET: 0x005ABB40
void CGActionBar::UpdateOverrideSpellBar() {
    CGPlayer_C* player = ClntObjMgrGetActivePlayerObj();
    OverrideSpellDataRec* rec;

    if (player && (rec = g_overrideSpellDataDB.GetRecord(static_cast<int16_t>(player->m_player->m_overrideSpellsID))) && HasOverrideSpellData(rec)) {
        CGActionBar::UpdateTemporaryActionBar(&GetOverrideSpell, rec);
        CGActionBar::m_tempPageActiveFlags |= CGActionBar::TEMP_PAGE_OVERRIDE_SPELLS;
    } else {
        CGActionBar::m_tempPageActiveFlags &= ~CGActionBar::TEMP_PAGE_OVERRIDE_SPELLS;
    }
}

// VERIFY: a5c3e3b2 auto
// OFFSET: 0x005AAB90
void CGActionBar::RemoveMacro(int32_t spellId) {
    for (uint32_t i = 0; i < CGActionBar::NUM_ACTION_SLOTS; i++) {
        int32_t petSpell;

        if (CGActionBar::GetSpell(i, petSpell) != spellId) {
            continue;
        }

        STORM_ASSERT(!petSpell);
        uint32_t action = CGActionBar::m_slotActions[i];

        if (action && (action & ACTION_MASK::ACTION_MASK_TAG) == ACTION_TAG::ACTION_TAG_MACRO) {
            CGUIMacros::GetMacroByID(action & ACTION_MASK::ACTION_MASK_MACRO_ID)->FindSpellID();
        }

        CGActionBar::RemoveAction(i);
    }
}

// VERIFY: 751f1f9d manual
// OFFSET: 0x005AAA00
void CGActionBar::UpdateEquipmentSet(uint32_t id) {
    if (id >= static_cast<uint32_t>(MAX_EQUIPMENT_SETS_PER_PLAYER)) {
        return;
    }

    for (uint32_t i = 0; i < CGActionBar::NUM_ACTION_SLOTS; i++) {
        uint32_t action = CGActionBar::m_slotActions[i];
        uint32_t set = action && (action & ACTION_MASK::ACTION_MASK_TAG) == ACTION_TAG::ACTION_TAG_EQUIPMENT_SET ? action & ACTION_MASK::ACTION_MASK_EQUIPMENT_SET_ID : static_cast<uint32_t>(-1);

        if (set == id) {
            int32_t noMana;
            CGActionBar::m_slotUsable[i] = CGActionBar::UpdateUsableAction(i, noMana);
            CGActionBar::m_slotNoMana[i] = noMana;
            FrameScript_SignalEvent(SCRIPT_EVENT_ACTIONBAR_SLOT_CHANGED, "%d", i + 1);
        }
    }
}

// VERIFY: d191a5f1 manual
// OFFSET: 0x005AAA90
void CGActionBar::RemoveAction(uint32_t slot) {
    if (static_cast<int32_t>(slot) < 0 || slot >= CGActionBar::NUM_ACTION_SLOTS) {
        return;
    }

    CGPlayer_C* player = ClntObjMgrGetActivePlayerObj();

    if (!player || player->m_actionButtonsPending) {
        return;
    }

    if (CGActionBar::IsMacro(slot)) {
        MACRONODE* macro = CGUIMacros::GetMacroByID(CGActionBar::GetMacroID(slot));

        if (macro) {
            macro->DecrementActionBarCount();
        }
    }

    CGActionBar::m_slotActions[slot] = 0;
    CGActionBar::SlotChanged(slot, 1, 0);
}

// VERIFY: 9df78218 auto
// OFFSET: 0x005AA920
void CGActionBar::UpdateMacro(uint32_t macroId) {
    if (!macroId) {
        return;
    }

    for (uint32_t i = 0; i < CGActionBar::NUM_ACTION_SLOTS; i++) {
        uint32_t action = CGActionBar::m_slotActions[i];
        uint32_t id = action && (action & ACTION_MASK::ACTION_MASK_TAG) == ACTION_TAG::ACTION_TAG_MACRO ? action & ACTION_MASK::ACTION_MASK_MACRO_ID : 0;

        if (id != macroId) {
            continue;
        }

        int32_t count = 0;

        if (CGActionBar::GetItem(i)) {
            count = CGActionBar::CalculateItemCount(CGActionBar::GetItem(i));
        } else {
            int32_t petSpell;
            int32_t spellId = CGActionBar::GetSpell(i, petSpell);

            if (spellId && !petSpell) {
                count = Spell_C_GetSpellReagentUses(spellId);
            }
        }

        CGActionBar::m_slotItemCount[i] = count;
        int32_t noMana;
        CGActionBar::m_slotUsable[i] = CGActionBar::UpdateUsableAction(i, noMana);
        CGActionBar::m_slotNoMana[i] = noMana;
        FrameScript_SignalEvent(SCRIPT_EVENT_ACTIONBAR_SLOT_CHANGED, "%d", i + 1);
    }
}

// VERIFY: c1c240db auto
// OFFSET: 0x005A7C20
void CGActionBar::SetTemporaryActionBarFlags(uint32_t flags, BOOL enable) {
    if (enable) {
        CGActionBar::m_tempPageActiveFlags |= flags;
    } else {
        CGActionBar::m_tempPageActiveFlags &= ~flags;
    }
}

// VERIFY: 990974c3 auto
// OFFSET: 0x005AB800
void CGActionBar::UpdateTemporaryActionBar(int32_t (*getSpell)(uint32_t index, const void* data), const void* data) {
    if (!getSpell) {
        return;
    }

    for (uint32_t i = 0; i < CGActionBar::NUM_TEMP_ACTION_SLOTS; i++) {
        CGActionBar::SetAction(i + CGActionBar::TEMP_ACTION_FIRST, getSpell(i, data), 0, 0);
    }
}

// VERIFY: c3611dc4 manual
// OFFSET: 0x005A8D30
void CGActionBar::UpdateUsablePower() {
    CGUnit_C* player = static_cast<CGUnit_C*>(ClntObjMgrObjectPtr(ClntObjMgrGetActivePlayer(), TYPE_PLAYER, __FILE__, __LINE__));
    SpellRec spell;
    BOOL changed = 0;

    for (uint32_t i = 0; i < CGActionBar::NUM_ACTION_SLOTS; i++) {
        if (!CGActionBar::m_slotUsable[i]) {
            continue;
        }

        int32_t noMana = 0;
        int32_t petSpell;
        int32_t spellId = CGActionBar::GetSpell(i, petSpell);

        if (spellId && g_spellDB.GetRecord(spellId, &spell)) {
            CGUnit_C* caster = petSpell ? static_cast<CGUnit_C*>(ClntObjMgrObjectPtr(CGPetInfo::GetPet(0), TYPE_UNIT, __FILE__, __LINE__)) : player;

            if (caster) {
                noMana = !Spell_C_HaveSpellPower(caster, &spell);
            }
        }

        if (noMana != CGActionBar::m_slotNoMana[i]) {
            CGActionBar::m_slotNoMana[i] = noMana;
            changed = 1;
        }
    }

    if (changed) {
        FrameScript_SignalEvent(SCRIPT_EVENT_ACTIONBAR_UPDATE_USABLE, nullptr);
    }
}

// VERIFY: 6a47ffb3 auto
// OFFSET: 0x005A7CD0
static int32_t GetFormPresetSpell(uint32_t index, const void* data) {
    const SpellShapeshiftFormRec* form = static_cast<const SpellShapeshiftFormRec*>(data);

    if (form && index < 8) {
        return form->m_presetSpellID[index];
    }

    return 0;
}

// VERIFY: 82a1fae7 manual
// OFFSET: 0x005ABAC0
void CGActionBar::UpdateShapeShiftBar() {
    CGUnit_C* player = static_cast<CGUnit_C*>(ClntObjMgrObjectPtr(ClntObjMgrGetActivePlayer(), TYPE_PLAYER, __FILE__, __LINE__));
    SpellShapeshiftFormRec* form;

    if (player && (form = g_spellShapeshiftFormDB.GetRecord(player->GetShapeshiftForm())) && FormHasActionBar(form)) {
        CGActionBar::UpdateTemporaryActionBar(GetFormPresetSpell, form);
        CGActionBar::m_tempPageActiveFlags |= CGActionBar::TEMP_PAGE_SHAPESHIFT;
    } else {
        CGActionBar::m_tempPageActiveFlags &= ~CGActionBar::TEMP_PAGE_SHAPESHIFT;
    }
}

// VERIFY: 3645420e manual
// OFFSET: 0x005A9470
BOOL CGActionBar::IsAutoRepeatAction(uint32_t slot) {
    if (slot > (CGActionBar::NUM_ACTION_SLOTS - 1)) {
        return 0;
    }

    int32_t petSpell;
    int32_t spellId = CGActionBar::GetSpell(slot, petSpell);

    return spellId && !petSpell && (Spell_C_GetAutoRepeatingSpell() == spellId || Spell_C_GetAutoRangedCombatSpell() == spellId);
}

// VERIFY: 7fa85525 manual
// OFFSET: 0x005A94C0
BOOL CGActionBar::HasValidTarget(uint32_t slot, WOWGUID target, int32_t* inRange) {
    if (slot > (CGActionBar::NUM_ACTION_SLOTS - 1)) {
        return 0;
    }

    SpellRec spell;
    int32_t petSpell;

    if (!g_spellDB.GetRecord(CGActionBar::GetSpell(slot, petSpell), &spell)) {
        return 0;
    }

    if (!target && CGActionBar::IsMacro(slot)) {
        MACRONODE* macro = CGUIMacros::GetMacroByID(CGActionBar::GetMacroID(slot));

        if (macro) {
            target = macro->target;
        }
    }

    CGUnit_C* caster = petSpell ? static_cast<CGUnit_C*>(ClntObjMgrObjectPtr(CGPetInfo::GetPet(0), TYPE_UNIT, __FILE__, __LINE__)) : ClntObjMgrGetActivePlayerObj();
    uint8_t result;

    if (caster && Spell_C_RangeCheckSelected(caster, &spell, target, &result, false, nullptr)) {
        *inRange = result;
        return 1;
    }

    return 0;
}

// VERIFY: 5e49e6d0 manual
// OFFSET: 0x005AA5C0
void CGActionBar::UpdateItem(int32_t itemId) {
    if (!itemId) {
        return;
    }

    int32_t count = CGActionBar::CalculateItemCount(itemId);

    for (uint32_t i = 0; i < CGActionBar::NUM_ACTION_SLOTS; i++) {
        uint32_t action = CGActionBar::m_slotActions[i];

        if (action && (action & ACTION_MASK::ACTION_MASK_TAG) == ACTION_TAG::ACTION_TAG_MACRO) {
            MACRONODE* macro = CGUIMacros::GetMacroByID(action & ACTION_MASK::ACTION_MASK_MACRO_ID);

            if (macro && macro->spellID < 0) {
                macro->FindSpellID();
            }
        }

        int32_t item = CGActionBar::GetItem(i);

        if (!item) {
            int32_t petSpell;
            int32_t spellId = CGActionBar::GetSpell(i, petSpell);

            if (!spellId || petSpell) {
                continue;
            }

            SpellRec spell;

            if (g_spellDB.GetRecord(spellId, &spell) && Spell_C_SpellUsesReagent(&spell, itemId)) {
                CGActionBar::m_slotItemCount[i] = Spell_C_GetSpellReagentUses(&spell);
                int32_t noMana;
                CGActionBar::m_slotUsable[i] = CGActionBar::UpdateUsableAction(i, noMana);
                CGActionBar::m_slotNoMana[i] = noMana;
                FrameScript_SignalEvent(SCRIPT_EVENT_ACTIONBAR_SLOT_CHANGED, "%d", i + 1);
            }

            continue;
        }

        if (item == itemId) {
            if (!count) {
                WOWGUID none = WOWGUID();
                ItemStats_C* stats = g_itemDBCache.GetRecord(item, none, nullptr, nullptr, false);

                if (stats) {
                    uint32_t index = 0;

                    while (stats->m_spellTrigger[index] != ITEM_SPELL_TRIGGER::ITEM_SPELL_TRIGGER_LEARN_SPELL) {
                        if (++index >= NUM_ITEM_SPELLS) {
                            break;
                        }
                    }

                    if (index < NUM_ITEM_SPELLS) {
                        uint32_t spellId = stats->m_spellId[index];

                        if (spellId && HasSpell(spellId)) {
                            CGActionBar::SetAction(i, spellId, 1, 0);
                            continue;
                        }
                    }
                }
            }

            CGActionBar::m_slotItemCount[i] = count;
            int32_t noMana;
            CGActionBar::m_slotUsable[i] = CGActionBar::UpdateUsableAction(i, noMana);
            CGActionBar::m_slotNoMana[i] = noMana;
            FrameScript_SignalEvent(SCRIPT_EVENT_ACTIONBAR_SLOT_CHANGED, "%d", i + 1);
            continue;
        }

        WOWGUID none = WOWGUID();
        ItemStats_C* stats = g_itemDBCache.GetRecord(item, none, nullptr, nullptr, false);

        if (!stats || stats->m_stackable > 1) {
            continue;
        }

        CGItem_C* enchantItem = CGActionBar::FindUseEnchantItemPtr(item);
        int32_t charges = enchantItem ? enchantItem->GetUsableSpellCharges() : CGItem_C::NumBaseCharges(item);

        if (charges < 0) {
            continue;
        }

        int32_t spellId = enchantItem ? enchantItem->GetEnchantmentSpell(SPELL_EFFECT_NONE) : CGItem_C::GetUseSpell(item);

        if (!spellId) {
            continue;
        }

        SpellRec spell;

        if (!g_spellDB.GetRecord(spellId, &spell)) {
            continue;
        }

        uint32_t reagent = 0;

        while (!spell.m_reagent[reagent] || spell.m_reagentCount[reagent] <= 0) {
            if (++reagent >= sizeof(spell.m_reagent) / sizeof(spell.m_reagent[0])) {
                break;
            }
        }

        if (reagent < sizeof(spell.m_reagent) / sizeof(spell.m_reagent[0]) && Spell_C_SpellUsesReagent(&spell, itemId)) {
            CGActionBar::m_slotItemCount[i] = Spell_C_GetSpellReagentUses(&spell);
            int32_t noMana;
            CGActionBar::m_slotUsable[i] = CGActionBar::UpdateUsableAction(i, noMana);
            CGActionBar::m_slotNoMana[i] = noMana;
            FrameScript_SignalEvent(SCRIPT_EVENT_ACTIONBAR_SLOT_CHANGED, "%d", i + 1);
        }
    }
}

// VERIFY: b69420a0 manual
// OFFSET: 0x005AE4F0
bool CGActionBar::IsEquipmentSetValid(int32_t setId) {
    for (EQUIPMENT_SET_NODE* node = CGEquipmentManager::s_equipmentSets.Head(); node; node = CGEquipmentManager::s_equipmentSets.Next(node)) {
        if (node->m_set->m_id == setId) {
            return true;
        }
    }

    return false;
}

// VERIFY: 82e513fa manual
// OFFSET: 0x005ABE70
void CGActionBar::PickupAction(uint32_t slot) {
    if (slot > (CGActionBar::NUM_ACTION_SLOTS - 1) || !CGGameUI::CanPerformAction(UI_ACTION::UI_ACTION_ACTION_MANIPULATION) || (slot >= CGActionBar::TEMP_ACTION_FIRST && slot < CGActionBar::MULTICAST_ACTION_FIRST)) {
        return;
    }

    if (CGGameUI::GetCursorSpell() || CGGameUI::GetCursorItem() || CGGameUI::m_cursorMacro || CGGameUI::GetCursorVirtualItemOfType(UICURSOR_ACTIONBAR) || CGGameUI::m_cursorEquipmentSet >= 0) {
        CGActionBar::PutActionInSlot(slot);
        return;
    }

    if (!CGActionBar::m_slotActions[slot]) {
        return;
    }

    if (CGActionBar::IsItem(slot)) {
        ItemRec* rec = g_itemDB.GetRecord(CGActionBar::GetItem(slot));
        int32_t displayId = rec ? rec->m_displayInfoID : 0;
        CGGameUI::SetCursorVirtualItem(CGActionBar::GetItem(slot), displayId, slot, UICURSOR_ACTIONBAR, 0);
        CGActionBar::RemoveAction(slot);
    } else if (CGActionBar::IsSpell(slot)) {
        int32_t petSpell;
        int32_t spell = CGActionBar::GetSpell(slot, petSpell);
        CGGameUI::SetCursorSpell(spell);
        CGActionBar::RemoveAction(slot);
    } else if (CGActionBar::IsMacro(slot) && CGActionBar::HasMacro(slot)) {
        CGGameUI::SetCursorMacro(CGActionBar::GetMacroID(slot));
        CGActionBar::RemoveAction(slot);
    } else {
        if (CGActionBar::IsEquipmentSet(slot) && CGActionBar::IsEquipmentSetValid(CGActionBar::GetEquipmentSetID(slot))) {
            CGGameUI::SetCursorEquipmentSet(CGActionBar::GetEquipmentSetID(slot));
        }

        CGActionBar::RemoveAction(slot);
    }
}

// VERIFY: 01a1fb58 auto
// OFFSET: 0x005EEB70
void CGActionBar::ShutdownGame() {
}

// VERIFY: 58205ae6 auto
// OFFSET: 0x005A7A90
int32_t CGActionBar::GetMacroItem(uint32_t slot) {
    uint32_t action = CGActionBar::m_slotActions[slot];
    uint32_t macroId = (action && (action & ACTION_MASK::ACTION_MASK_TAG) == ACTION_TAG::ACTION_TAG_MACRO) ? action & ACTION_MASK::ACTION_MASK_MACRO_ID : 0;
    MACRONODE* macro = CGUIMacros::GetMacroByID(macroId);

    if (macro) {
        return macro->itemID;
    }

    return 0;
}

// VERIFY: 8c44577f auto
// OFFSET: 0x005AAFD0
void CGActionBar::ReplaceSpell(int32_t oldSpell, int32_t newSpell) {
    SpellRec newRec;
    int32_t found = g_spellDB.GetRecord(newSpell, &newRec);
    int32_t newRank = found ? CGSpellBook::GetSpellProgressionRank(&newRec) : 0;

    for (uint32_t slot = 0; slot < CGActionBar::NUM_ACTION_SLOTS; slot++) {
        int32_t petSpell;
        int32_t spellId = CGActionBar::GetSpell(slot, petSpell);

        if (!spellId) {
            continue;
        }

        if (spellId != oldSpell) {
            bool replace = false;
            SpellRec rec;

            if (found && g_spellDB.GetRecord(spellId, &rec) && !SStrCmp(rec.m_name_lang, newRec.m_name_lang, STORM_MAX_STR) && newRank == CGSpellBook::GetSpellProgressionRank(&rec) + 1) {
                replace = true;
            }

            if (!replace) {
                continue;
            }
        }

        uint32_t action = CGActionBar::m_slotActions[slot];

        if (!action) {
            continue;
        }

        if (!(action & ACTION_MASK::ACTION_MASK_TAG)) {
            STORM_ASSERT(!petSpell);
            CGActionBar::SetAction(slot, newSpell, 1, 0);
        } else if ((action & ACTION_MASK::ACTION_MASK_TAG) == ACTION_TAG::ACTION_TAG_MACRO) {
            CGUIMacros::GetMacroByID(action & ACTION_MASK::ACTION_MASK_MACRO_ID)->spellID = newSpell;
        }
    }
}

// VERIFY: c90d9c09 auto
// OFFSET: 0x005AAC00
void CGActionBar::UpdateCritter(int32_t critter) {
    if (!critter) {
        return;
    }

    SpellRec spell;

    for (uint32_t slot = 0; slot < CGActionBar::NUM_ACTION_SLOTS; slot++) {
        int32_t petSpell;

        if (!g_spellDB.GetRecord(CGActionBar::GetSpell(slot, petSpell), &spell)) {
            continue;
        }

        for (uint32_t i = 0; i < NUM_SPELL_EFFECTS; i++) {
            if (spell.m_effect[i] == SPELL_EFFECT_SUMMON && g_summonPropertiesDB.GetRecord(spell.m_effectMiscValueB[0]) && spell.m_effectMiscValue[i] == critter) {
                int32_t noMana;
                CGActionBar::m_slotUsable[slot] = CGActionBar::UpdateUsableAction(slot, noMana);
                CGActionBar::m_slotNoMana[slot] = noMana;
                FrameScript_SignalEvent(SCRIPT_EVENT_ACTIONBAR_SLOT_CHANGED, "%d", slot + 1);
                break;
            }
        }
    }
}

// VERIFY: 8b8940d1 auto
// OFFSET: 0x005EEB70
void CGActionBar::LeaveWorld() {
}

// VERIFY: 67a7662a manual
// OFFSET: 0x005A7E60
static int32_t Script_IsUsableAction(lua_State* L) {
    if (!lua_isnumber(L, 1)) {
        luaL_error(L, "Usage: IsUsableAction(slot)");
        return 0;
    }

    int32_t slot = static_cast<int32_t>(lua_tonumber(L, 1)) - 1;

    if (slot >= 0 && slot < sizeof(CGActionBar::m_slotActions) / sizeof(CGActionBar::m_slotActions[0]) && CGActionBar::m_slotUsable[slot]) {
        if (CGActionBar::m_slotNoMana[slot]) {
            lua_pushnil(L);
            lua_pushnumber(L, 1.0);
        } else {
            lua_pushnumber(L, 1.0);
            lua_pushnil(L);
        }

        return 2;
    }

    lua_pushnil(L);
    lua_pushnil(L);
    return 2;
}

// VERIFY: 4790f532 manual
// OFFSET: 0x005A8220
static int32_t Script_HasAction(lua_State* L) {
    if (!lua_isnumber(L, 1)) {
        luaL_error(L, "Usage: HasAction(slot)");
        return 0;
    }

    int32_t slot = static_cast<int32_t>(lua_tonumber(L, 1));

    if (CGActionBar::HasAction(slot - 1)) {
        lua_pushnumber(L, 1.0);
    } else {
        lua_pushnil(L);
    }

    return 1;
}

// VERIFY: 5b1d9a76 manual
// OFFSET: 0x005A8F10
static int32_t Script_GetActionInfo(lua_State* L) {
    if (!lua_isnumber(L, 1)) {
        luaL_error(L, "Usage: GetActionInfo(slot)");
        return 0;
    }

    int32_t slot = static_cast<int32_t>(lua_tonumber(L, 1));
#if defined(WOWDECOMP_ARCH_64)
    if (slot < 1 || static_cast<uint32_t>(slot) > CGActionBar::NUM_ACTION_SLOTS) {
        return 0;
    }
#endif
    uint32_t action = CGActionBar::m_slotActions[slot - 1];

    if (action && !(action & CGActionBar::ACTION_MASK::ACTION_MASK_TAG)) {
        int32_t petSpell = 0;
        int32_t spellId = CGActionBar::GetSpell(slot - 1, petSpell);
        SpellRec spell;
        g_spellDB.GetRecord(spellId, &spell);

        if (SpellIsCallCompanion(&spell)) {
            int32_t type = CGSpellBook::GetCompanionType(&spell);
            lua_pushstring(L, "companion");
            lua_pushnumber(L, CGSpellBook::FindCompanionSlotByID(spellId, type) + 1);

            if (type == COMPANION_TYPE_CRITTER) {
                lua_pushstring(L, "CRITTER");
            } else if (type == COMPANION_TYPE_MOUNT) {
                lua_pushstring(L, "MOUNT");
            } else {
                lua_pushstring(L, "UNKNOWN");
            }
        } else {
            lua_pushstring(L, "spell");
            lua_pushnumber(L, GetSpellSlot(spellId, petSpell) + 1);
            lua_pushstring(L, petSpell ? "pet" : "spell");
        }

        lua_pushnumber(L, spellId);
        return 4;
    }

    if (action && (action & CGActionBar::ACTION_MASK::ACTION_MASK_TAG) == CGActionBar::ACTION_TAG::ACTION_TAG_PET_ACTION) {
        int32_t spellId = CGActionBar::GetPetActionSpell(slot - 1);
        lua_pushstring(L, "spell");
        lua_pushnumber(L, GetSpellSlot(spellId, 1) + 1);
        lua_pushstring(L, "pet");
        lua_pushnumber(L, spellId);
        return 4;
    }

    if (CGActionBar::IsItem(slot - 1)) {
        lua_pushstring(L, "item");
        lua_pushnumber(L, CGActionBar::GetItem(slot - 1));
        return 2;
    }

    if (CGActionBar::IsMacro(slot - 1)) {
        lua_pushstring(L, "macro");
        lua_pushnumber(L, CGUIMacros::GetMacroIndexByID(CGActionBar::GetMacroID(slot - 1)) + 1);
        return 2;
    }

    if (!CGActionBar::IsEquipmentSet(slot - 1)) {
        return 0;
    }

    const EQUIPMENT_SET* set = CGEquipmentManager::GetSetByID(CGActionBar::GetEquipmentSetID(slot - 1));

    if (!set) {
        return 0;
    }

    lua_pushstring(L, "equipmentset");
    lua_pushstring(L, set->m_name);
    return 2;
}

// VERIFY: 850abda9 auto
// OFFSET: 0x005A91C0
static int32_t Script_GetActionCooldown(lua_State* L) {
    if (!lua_isnumber(L, 1)) {
        luaL_error(L, "Usage: GetActionCooldown(slot)");
        return 0;
    }

    int32_t slot = static_cast<int32_t>(lua_tonumber(L, 1));
    uint32_t start;
    uint32_t duration;
    uint32_t enable = 0;
    CGActionBar::GetCooldown(slot - 1, start, duration, enable);
    lua_pushnumber(L, start * 0.001);
    lua_pushnumber(L, duration * 0.001);
    lua_pushnumber(L, enable);
    return 3;
}

// VERIFY: bfeed94d manual
// OFFSET: 0x005A9B30
static int32_t Script_GetActionTexture(lua_State* L) {
    if (!lua_isnumber(L, 1)) {
        luaL_error(L, "Usage: GetActionTexture(slot)");
        return 0;
    }

    int32_t slot = static_cast<int32_t>(lua_tonumber(L, 1));
    const char* texture = CGActionBar::GetTexture(slot - 1);

    if (texture) {
        lua_pushstring(L, texture);
    } else {
        lua_pushnil(L);
    }

    return 1;
}

// VERIFY: f8a66885 manual
// OFFSET: 0x005AAD40
static int32_t Script_IsCurrentAction(lua_State* L) {
    if (!lua_isnumber(L, 1)) {
        luaL_error(L, "Usage: IsCurrentAction(slot)");
        return 0;
    }

    int32_t slot = static_cast<int32_t>(lua_tonumber(L, 1));

    if (CGActionBar::IsCurrentAction(slot - 1)) {
        lua_pushnumber(L, 1.0);
    } else {
        lua_pushnil(L);
    }

    return 1;
}

// VERIFY: 8e7de78a manual
// OFFSET: 0x005AC090
static int32_t Script_PickupAction(lua_State* L) {
    if (!lua_isnumber(L, 1)) {
        luaL_error(L, "Usage: PickupAction(slot)");
        return 0;
    }

    CGActionBar::PickupAction(static_cast<int32_t>(lua_tonumber(L, 1)) - 1);
    return 0;
}

// VERIFY: 215bdca3 manual
// OFFSET: 0x005AC000
static int32_t Script_UseAction(lua_State* L) {
    if (!lua_isnumber(L, 1)) {
        luaL_error(L, "Usage: UseAction(slot, [, target] [, button])");
        return 0;
    }

    int32_t slot = static_cast<int32_t>(lua_tonumber(L, 1));
    WOWGUID target;

    if (Script_GetGUIDFromToken(lua_tolstring(L, 2, nullptr), target, true)) {
        CGActionBar::UseAction(slot - 1, target, lua_tolstring(L, 3, nullptr));
    }

    return 0;
}

// VERIFY: 9530d833 auto
// OFFSET: 0x005A7D90
static int32_t Script_GetActionText(lua_State* L) {
    if (!lua_isnumber(L, 1)) {
        luaL_error(L, "Usage: GetActionText(slot)");
        return 0;
    }

    int32_t slot = static_cast<int32_t>(lua_tonumber(L, 1));
#if defined(WOWDECOMP_ARCH_64)
    if (slot < 1 || static_cast<uint32_t>(slot) > CGActionBar::NUM_ACTION_SLOTS) {
        lua_pushnil(L);
        return 1;
    }
#endif
    uint32_t action = CGActionBar::m_slotActions[slot - 1];

    if (action) {
        if ((action & CGActionBar::ACTION_MASK::ACTION_MASK_TAG) == CGActionBar::ACTION_TAG::ACTION_TAG_MACRO) {
            MACRONODE* macro = CGUIMacros::GetMacroByID(action & CGActionBar::ACTION_MASK::ACTION_MASK_MACRO_ID);

            if (macro) {
                lua_pushstring(L, macro->name);
                return 1;
            }
        } else if ((action & CGActionBar::ACTION_MASK::ACTION_MASK_TAG) == CGActionBar::ACTION_TAG::ACTION_TAG_EQUIPMENT_SET) {
            const EQUIPMENT_SET* set = CGEquipmentManager::GetSetByID(CGActionBar::GetEquipmentSetID(slot - 1));

            if (set) {
                lua_pushstring(L, set->m_name);
                return 1;
            }
        }
    }

    lua_pushnil(L);
    return 1;
}

// VERIFY: b41a956b manual
// OFFSET: 0x005A7F20
static int32_t Script_GetBonusBarOffset(lua_State* L) {
    lua_pushnumber(L, CGActionBar::GetBonusBarOffset());
    return 1;
}

// VERIFY: ce8c7e12 auto
// OFFSET: 0x005A7FD0
static int32_t Script_GetActionBarPage(lua_State* L) {
    if (CGActionBar::GetTemporaryActionBarFlags()) {
        lua_pushinteger(L, 1);
    } else {
        lua_pushinteger(L, CGActionBar::m_currentPage + 1);
    }

    return 1;
}

// VERIFY: 0c959dd9 manual
// OFFSET: 0x005AB840
static int32_t Script_PlaceAction(lua_State* L) {
    if (!lua_isnumber(L, 1)) {
        luaL_error(L, "Usage: PlaceAction(slot)");
        return 0;
    }

    int32_t slot = static_cast<int32_t>(lua_tonumber(L, 1)) - 1;

    if (slot >= CGActionBar::TEMP_ACTION_FIRST && static_cast<uint32_t>(slot) < CGActionBar::MULTICAST_ACTION_FIRST) {
        return 0;
    }

    CGActionBar::PutActionInSlot(slot);
    return 0;
}

// VERIFY: ce325702 auto
// OFFSET: 0x005A7F60
static int32_t Script_ChangeActionBarPage(lua_State* L) {
    int32_t page = static_cast<int32_t>(lua_tonumber(L, 1)) - 1;

    if (page < 0 || static_cast<uint32_t>(page) >= CGActionBar::NUM_ACTIONBAR_PAGES) {
        luaL_error(L, "ChangeActionBarPage() needs a page in the range 1 to %d", CGActionBar::NUM_ACTIONBAR_PAGES);
        return 0;
    }

    if (!CGGameUI::CanPerformAction(UI_ACTION::UI_ACTION_ACTION_MANIPULATION) || static_cast<uint32_t>(page) == CGActionBar::m_currentPage) {
        return 0;
    }

    CGActionBar::m_currentPage = page;
    FrameScript_SignalEvent(SCRIPT_EVENT_ACTIONBAR_PAGE_CHANGED, nullptr);
    return 0;
}

// VERIFY: ceaea837 manual
// OFFSET: 0x005A7D10
static int32_t Script_GetActionCount(lua_State* L) {
    if (!lua_isnumber(L, 1)) {
        luaL_error(L, "Usage: GetActionCount(slot)");
        return 0;
    }

    uint32_t slot = static_cast<uint32_t>(lua_tonumber(L, 1)) - 1;
    int32_t count = slot > (CGActionBar::NUM_ACTION_SLOTS - 1) ? 0 : CGActionBar::m_slotItemCount[slot];
    lua_pushnumber(L, count);
    return 1;
}

// VERIFY: 040fd28e manual
// OFFSET: 0x005A8790
static int32_t Script_GetActionBarToggles(lua_State* L) {
    uint8_t toggles = 0;
    CGPlayer_C* player = static_cast<CGPlayer_C*>(ClntObjMgrObjectPtr(ClntObjMgrGetActivePlayer(), TYPE_PLAYER, __FILE__, __LINE__));

    if (player) {
        toggles = player->m_player->m_actionBarToggles;
    }

    lua_checkstack(L, 4);

    for (uint32_t i = 0; i < 4; i++) {
        if ((1 << i) & toggles) {
            lua_pushnumber(L, 1.0);
        } else {
            lua_pushnil(L);
        }
    }

    return 4;
}

// VERIFY: 7688b79a manual
// OFFSET: 0x005A8290
static int32_t Script_SetActionBarToggles(lua_State* L) {
    uint8_t toggles = 0;

    for (int32_t i = 0; i < 4; i++) {
        if (StringToBOOL(L, i + 1, 0)) {
            toggles |= 1 << i;
        }
    }

    CDataStore msg;
    msg.Put(static_cast<uint32_t>(CMSG_SET_ACTION_BAR_TOGGLES));
    msg.Put(toggles);
    msg.Finalize();
    ClientServices::Send2(&msg);
    return 0;
}

// VERIFY: 143d6bd7 manual
// OFFSET: 0x005A8BC0
static int32_t Script_IsEquippedAction(lua_State* L) {
    if (!lua_isnumber(L, 1)) {
        luaL_error(L, "Usage: IsEquippedAction(slot)");
        return 0;
    }

    int32_t slot = static_cast<int32_t>(lua_tonumber(L, 1));

    if (CGActionBar::IsEquippedAction(slot - 1)) {
        lua_pushnumber(L, 1.0);
    } else {
        lua_pushnil(L);
    }

    return 1;
}

// VERIFY: b8c643c7 manual
// OFFSET: 0x005A9C80
static int32_t Script_IsConsumableAction(lua_State* L) {
    if (!lua_isnumber(L, 1)) {
        luaL_error(L, "Usage: IsConsumableAction(slot)");
        return 0;
    }

    int32_t slot = static_cast<int32_t>(lua_tonumber(L, 1));

    if (CGActionBar::IsConsumableAction(slot - 1)) {
        lua_pushnumber(L, 1.0);
    } else {
        lua_pushnil(L);
    }

    return 1;
}

// VERIFY: 58dd316d manual
// OFFSET: 0x005A8720
static int32_t Script_IsStackableAction(lua_State* L) {
    if (!lua_isnumber(L, 1)) {
        luaL_error(L, "Usage: IsStackableAction(slot)");
        return 0;
    }

    int32_t slot = static_cast<int32_t>(lua_tonumber(L, 1));

    if (IsStackableAucItem(slot - 1)) {
        lua_pushnumber(L, 1.0);
    } else {
        lua_pushnil(L);
    }

    return 1;
}

// VERIFY: 7b77eb8c auto
// OFFSET: 0x005A8820
static int32_t Script_IsPossessBarVisible(lua_State* L) {
    int32_t spellId = CGPetInfo::m_possessSpell;

    if (!spellId) {
        lua_pushboolean(L, spellId);
        return spellId + 1;
    }

    SpellRec spell;
    g_spellDB.GetRecord(spellId, &spell);
    lua_pushboolean(L, !SpellRec::HasAura(&spell, SPELL_AURA_CONTROL_VEHICLE));
    return 1;
}

// VERIFY: 690fc1a3 auto
// OFFSET: 0x005B71E0
static int32_t Script_GetMultiCastBarOffset(lua_State* L) {
    lua_pushnumber(L, CGActionBar::MULTICAST_PAGE_OFFSET);
    return 1;
}

// VERIFY: 1c1ed01b manual
// OFFSET: 0x005A9BA0
static int32_t Script_IsAttackAction(lua_State* L) {
    if (!lua_isnumber(L, 1)) {
        luaL_error(L, "Usage: IsAttackAction(slot)");
        return 0;
    }

    int32_t slot = static_cast<int32_t>(lua_tonumber(L, 1));

    if (CGActionBar::IsAttackAction(slot - 1)) {
        lua_pushnumber(L, 1.0);
    } else {
        lua_pushnil(L);
    }

    return 1;
}

// VERIFY: 394bbc6f manual
// OFFSET: 0x005A9C10
static int32_t Script_IsAutoRepeatAction(lua_State* L) {
    if (!lua_isnumber(L, 1)) {
        luaL_error(L, "Usage: IsAutorepeatAction(slot)");
        return 0;
    }

    int32_t slot = static_cast<int32_t>(lua_tonumber(L, 1));

    if (CGActionBar::IsAutoRepeatAction(slot - 1)) {
        lua_pushnumber(L, 1.0);
    } else {
        lua_pushnil(L);
    }

    return 1;
}

// VERIFY: a6dadaad manual
// OFFSET: 0x005A9D50
static int32_t Script_IsActionInRange(lua_State* L) {
    if (lua_isnumber(L, 1)) {
        int32_t slot = static_cast<int32_t>(lua_tonumber(L, 1));
        int32_t inRange = 0;
        WOWGUID target = WOWGUID();
        Script_GetGUIDFromToken(lua_tolstring(L, 2, nullptr), target, false);

        if (CGActionBar::HasValidTarget(slot - 1, target, &inRange)) {
            lua_pushnumber(L, inRange ? 1.0 : 0.0);
            return 1;
        }
    }

    lua_pushnil(L);
    return 1;
}

// VERIFY: 795b8c46 manual
// OFFSET: 0x005A8330
static int32_t Script_GetMultiCastTotemSpells(lua_State* L) {
    if (!lua_isnumber(L, 1)) {
        luaL_error(L, "Usage: GetMultiCastTotemSpells(slot)");
        return 0;
    }

    uint32_t slot = (lua_tointeger(L, 1) - 1) & 3;
    uint32_t count = 0;

    if (slot < MAX_TOTEMS) {
        TSGrowableArray<int32_t>* spells = &CGSpellBook::m_totemSpells[slot];

        if (spells) {
            count = spells->m_count;

            for (uint32_t i = 0; i < count; i++) {
                lua_pushinteger(L, spells->m_data[i]);
            }
        }
    }

    return count;
}

// VERIFY: 48073d98 manual
// OFFSET: 0x005A9290
static int32_t Script_GetActionAutocast(lua_State* L) {
    if (!lua_isnumber(L, 1)) {
        luaL_error(L, "Usage: GetActionAutocast(slot)");
        return 0;
    }

    double slot = lua_tonumber(L, 1);
    PetAction* action = nullptr;
    int32_t petSpell;
    int32_t spellId = CGActionBar::GetSpell(static_cast<uint32_t>(slot - 1.0), petSpell);

    if (petSpell && (action = CGPetInfo::GetPetSpellAction(spellId)) && static_cast<int32_t>(action->m_action) < 0) {
        lua_pushnumber(L, 1.0);
    } else {
        lua_pushnil(L);
    }

    if (action && (action->m_action & PetAction::AutocastFlags::AUTOCAST_ENABLED)) {
        lua_pushnumber(L, 1.0);
        return 2;
    }

    lua_pushnil(L);
    return 2;
}

// VERIFY: 3af652b3 auto
// OFFSET: 0x005A9CF0
static int32_t Script_ActionHasRange(lua_State* L) {
    if (lua_isnumber(L, 1) && CGActionBar::ActionHasRange(static_cast<int32_t>(lua_tonumber(L, 1)) - 1)) {
        lua_pushnumber(L, 1.0);
        return 1;
    }

    lua_pushnil(L);
    return 1;
}

// VERIFY: 583a8b5c manual
// OFFSET: 0x005AB8A0
static int32_t Script_SetMultiCastSpell(lua_State* L) {
    if (!lua_isnumber(L, 1) && !lua_isnumber(L, 2)) {
        luaL_error(L, "Usage: SetMultiCastSpell(slot, spellID)");
        return 0;
    }

    if (!CGGameUI::CanPerformAction(UI_ACTION::UI_ACTION_ACTION_MANIPULATION)) {
        return 0;
    }

    int32_t slot = lua_tointeger(L, 1) - 1;

    if (slot < CGActionBar::MULTICAST_ACTION_FIRST || static_cast<uint32_t>(slot) >= CGActionBar::NUM_ACTION_SLOTS) {
        return 0;
    }

    int32_t spellId = lua_tointeger(L, 2);

    if (!spellId) {
        CGActionBar::RemoveAction(slot);
        return 0;
    }

    SpellRec spell;

    if (!g_spellDB.GetRecord(spellId, &spell)) {
        return 0;
    }

    int32_t category;

    if (IsMultiCastSpellForSlot(slot, &spell, &category)) {
        CGActionBar::SetAction(slot, spellId, 1, 0);
        return 0;
    }

    TotemCategoryRec* totem = g_totemCategoryDB.GetRecord(category);

    if (totem) {
        CGGameUI::DisplayError(ERR_MULTI_CAST_ACTION_TOTEM_S, totem->m_name);
    }

    return 0;
}

// STATIC: 0x00ACF9E0
static FrameScript_Method s_ScriptFunctions[] = {
    { "GetActionInfo", &Script_GetActionInfo },
    { "GetActionTexture", &Script_GetActionTexture },
    { "GetActionCount", &Script_GetActionCount },
    { "GetActionCooldown", &Script_GetActionCooldown },
    { "GetActionAutocast", &Script_GetActionAutocast },
    { "GetActionText", &Script_GetActionText },
    { "HasAction", &Script_HasAction },
    { "UseAction", &Script_UseAction },
    { "PickupAction", &Script_PickupAction },
    { "PlaceAction", &Script_PlaceAction },
    { "IsAttackAction", &Script_IsAttackAction },
    { "IsCurrentAction", &Script_IsCurrentAction },
    { "IsAutoRepeatAction", &Script_IsAutoRepeatAction },
    { "IsUsableAction", &Script_IsUsableAction },
    { "IsConsumableAction", &Script_IsConsumableAction },
    { "IsStackableAction", &Script_IsStackableAction },
    { "IsEquippedAction", &Script_IsEquippedAction },
    { "ActionHasRange", &Script_ActionHasRange },
    { "IsActionInRange", &Script_IsActionInRange },
    { "GetBonusBarOffset", &Script_GetBonusBarOffset },
    { "GetMultiCastBarOffset", &Script_GetMultiCastBarOffset },
    { "ChangeActionBarPage", &Script_ChangeActionBarPage },
    { "GetActionBarPage", &Script_GetActionBarPage },
    { "GetActionBarToggles", &Script_GetActionBarToggles },
    { "SetActionBarToggles", &Script_SetActionBarToggles },
    { "IsPossessBarVisible", &Script_IsPossessBarVisible },
    { "GetMultiCastTotemSpells", &Script_GetMultiCastTotemSpells },
    { "SetMultiCastSpell", &Script_SetMultiCastSpell },
};

// VERIFY: 3766f2a3 auto
// OFFSET: 0x005A8020
void ActionBarRegisterScriptFunctions() {
    for (uint32_t i = 0; i < sizeof(s_ScriptFunctions) / sizeof(s_ScriptFunctions[0]); i++) {
        FrameScript_RegisterFunction(s_ScriptFunctions[i].name, s_ScriptFunctions[i].method);
    }
}

// VERIFY: f87c01bd auto
// OFFSET: 0x005A8050
void ActionBarUnregisterScriptFunctions() {
    for (uint32_t i = 0; i < sizeof(s_ScriptFunctions) / sizeof(s_ScriptFunctions[0]); i++) {
        FrameScript_UnregisterFunction(s_ScriptFunctions[i].name);
    }
}
