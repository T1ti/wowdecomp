#include "TradeSkillFrame.h"
#include "Engine/Source/FrameScript/FrameScript.h"
#include "WoW/Source/Ui/Types.h"
#include "WoW/Source/Magic/MagicClient/Spell_C.h"
#include <cstdlib>
#include <malloc.h>
#include "Engine/Source/Storm/H/storm.h"
#include "WoW/Source/DB/DBClient/DBCacheInstances.h"
#include "WoW/Source/DB/DBClient/DBClient.h"
#include "WoW/Source/DB/Rec/SkillLineAbilityRec.h"
#include "WoW/Source/DB/Rec/SpellRec.h"
#include "WoW/Source/Game/GameClient/NameCache.h"
#include "WoW/Source/Magic/MagicClient/SpellEnums.h"
#include "WoW/Source/Magic/MagicClient/SpellTable.h"
#include "WoW/Source/Object/ItemStats.h"
#include "WoW/Source/Object/ObjectClient/Item_C.h"
#include "WoW/Source/Object/ObjectClient/Player_C.h"
#include "WoW/Source/ObjectMgrClient/ObjectMgrClient.h"
#include "WoW/Source/Ui/ScriptEvents.h"
#include <cstdio>
#include "WoW/Source/Client.h"
#include "WoW/Source/DB/Rec/GemPropertiesRec.h"
#include "WoW/Source/DB/Rec/ItemSubClassRec.h"
#include "WoW/Source/DB/Rec/SkillLineRec.h"
#include "WoW/Source/DB/Rec/SpellFocusObjectRec.h"
#include "WoW/Source/DB/Rec/SpellItemEnchantmentRec.h"
#include "WoW/Source/DB/Rec/TotemCategoryRec.h"
#include "WoW/Source/Game/ValidateName.h"
#include "WoW/Source/Ui/QuestTextParser.h"
#include "WoW/Source/UIUtil/Tooltip.h"
#include <cstdint>
#include "Engine/Source/FrameScript/FrameScript_Object.h"
#include "Engine/Source/FrameXML/LoadXML.h"
#include "Engine/Source/Os/TimeManager.h"
#include "WoW/Source/DB/Rec/AreaGroupRec.h"
#include "WoW/Source/DB/Rec/AreaTableRec.h"
#include "WoW/Source/DB/Rec/ItemRec.h"
#include "WoW/Source/DB/Rec/SpellIconRec.h"

// STATIC: 0x00A1B640
static const char s_base64Encode[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";

// STATIC: 0x00A1B688
static const uint8_t s_base64Decode[128] = {
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 62, 0, 0, 0, 63,
    52, 53, 54, 55, 56, 57, 58, 59, 60, 61, 0, 0, 0, 0, 0, 0,
    0, 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14,
    15, 16, 17, 18, 19, 20, 21, 22, 23, 24, 25, 0, 0, 0, 0, 0,
    0, 26, 27, 28, 29, 30, 31, 32, 33, 34, 35, 36, 37, 38, 39, 40,
    41, 42, 43, 44, 45, 46, 47, 48, 49, 50, 51, 0, 0, 0, 0, 0,
};

// STATIC: 0x00AD0E00
uint32_t CGTradeSkillInfo::m_subClassFilter = 0xFFFFFFFF;

// STATIC: 0x00AD0E04
uint32_t CGTradeSkillInfo::m_subClassFilterIndex = 0xFFFFFFFF;

// STATIC: 0x00AD0E08
uint32_t CGTradeSkillInfo::m_invTypeFilter = INVSLOT_MASK_ALL;

// STATIC: 0x00AD0E0C
uint32_t CGTradeSkillInfo::m_collapseFilter = 0xFFFFFFFF;

// STATIC: 0x00AD0E10
const char* s_invSlotTokens[NUM_TRADESKILL_INVSLOTS] = { "HEADSLOT", "NECKSLOT", "SHOULDERSLOT", "SHIRTSLOT", "CHESTSLOT", "WAISTSLOT", "LEGSSLOT", "FEETSLOT", "WRISTSLOT", "HANDSSLOT", "FINGER0SLOT", "FINGER1SLOT", "TRINKET0SLOT", "TRINKET1SLOT", "BACKSLOT", "MAINHANDSLOT", "SECONDARYHANDSLOT", "RANGEDSLOT", "TABARDSLOT", "BAGSLOT", "BAGSLOT", "BAGSLOT", "BAGSLOT", "ENCHSLOT_WEAPON", "ENCHSLOT_2HWEAPON", "SHIELDSLOT", "NONEQUIPSLOT" };

// STATIC: 0x00C23598
WOWGUID CGTradeSkillInfo::m_playerGuid;

// STATIC: 0x00C235AC
uint32_t CGTradeSkillInfo::m_itemsPending;

// STATIC: 0x00C235B0
uint32_t CGTradeSkillInfo::m_numDisplayEntries;

// STATIC: 0x00C235B4
uint32_t CGTradeSkillInfo::m_numSubClasses;

// STATIC: 0x00C235C8
int32_t CGTradeSkillInfo::m_showOnlyMakeable;

// STATIC: 0x00C235CC
int32_t CGTradeSkillInfo::m_showOnlySkillUps;

// STATIC: 0x00C235D0
uint32_t CGTradeSkillInfo::m_invSlots;

// STATIC: 0x00C235E8
int32_t CGTradeSkillInfo::m_skillRank;

// STATIC: 0x00C235EC
int32_t CGTradeSkillInfo::m_skillMaxRank;

// STATIC: 0x00C235F0
int32_t CGTradeSkillInfo::m_lastSkillLineID;

// STATIC: 0x00C235F4
TSGrowableArray<TradeSkillInfo*> CGTradeSkillInfo::m_displayList;

// STATIC: 0x00C23604
TSGrowableArray<TradeSkillSubClassInfo*> CGTradeSkillInfo::m_subClassList;

// STATIC: 0x00C235B8
int32_t CGTradeSkillInfo::m_filteredSkills;

// STATIC: 0x00C235BC
char* CGTradeSkillInfo::m_itemNameFilter;

// STATIC: 0x00C235D4
int32_t CGTradeSkillInfo::m_recastSpellID;

// STATIC: 0x00C235DC
int32_t CGTradeSkillInfo::m_pendingRecastSpellID;

// STATIC: 0x00C235C0
int32_t CGTradeSkillInfo::m_itemMinLevelFilter;

// STATIC: 0x00C235C4
int32_t CGTradeSkillInfo::m_itemMaxLevelFilter;

// STATIC: 0x00C235A0
int32_t CGTradeSkillInfo::m_spellID;

// STATIC: 0x00C235A4
int32_t CGTradeSkillInfo::m_skillLineID;
// STATIC: 0x00C235A8
int32_t CGTradeSkillInfo::m_selectedSkill;

// STATIC: 0x00C235D8
uint32_t CGTradeSkillInfo::m_recastTimes;

// STATIC: 0x00C235E0
uint32_t CGTradeSkillInfo::m_pendingRecastTimes;

// STATIC: 0x00C235E4
void* CGTradeSkillInfo::m_linkData;

// VERIFY: c0b1eab0 manual
// OFFSET: 0x005D9FF0
void CGTradeSkillInfo::StopRecast() {
    if (CGTradeSkillInfo::m_recastSpellID || CGTradeSkillInfo::m_pendingRecastSpellID) {
        CGTradeSkillInfo::m_recastSpellID = 0;
        CGTradeSkillInfo::m_pendingRecastSpellID = 0;
        FrameScript_SignalEvent(SCRIPT_EVENT_UPDATE_TRADESKILL_RECAST, nullptr);
    }
}

// VERIFY: da469b43 auto
// OFFSET: 0x005DA020
void UpdateTradeSkillRecast(int32_t spellId) {
    if (spellId == CGTradeSkillInfo::m_recastSpellID) {
        CGTradeSkillInfo::m_recastSpellID = 0;
        FrameScript_SignalEvent(SCRIPT_EVENT_UPDATE_TRADESKILL_RECAST, nullptr);
    }

    if (spellId == CGTradeSkillInfo::m_pendingRecastSpellID) {
        CGTradeSkillInfo::m_pendingRecastSpellID = 0;
        FrameScript_SignalEvent(SCRIPT_EVENT_UPDATE_TRADESKILL_RECAST, nullptr);
    }
}

// VERIFY: e58a5a53 manual
// OFFSET: 0x005DA070
void CGTradeSkillInfo::DoRecast(int32_t spellId) {
    if (!CGTradeSkillInfo::m_recastSpellID) {
        if (!CGTradeSkillInfo::m_pendingRecastSpellID) {
            return;
        }

        CGTradeSkillInfo::m_recastSpellID = 0;
        CGTradeSkillInfo::m_pendingRecastSpellID = 0;
        FrameScript_SignalEvent(SCRIPT_EVENT_UPDATE_TRADESKILL_RECAST, nullptr);
        return;
    }

    if (!CGTradeSkillInfo::m_recastTimes || CGTradeSkillInfo::m_recastSpellID != spellId) {
        CGTradeSkillInfo::m_recastSpellID = 0;
        CGTradeSkillInfo::m_pendingRecastSpellID = 0;
        FrameScript_SignalEvent(SCRIPT_EVENT_UPDATE_TRADESKILL_RECAST, nullptr);
        return;
    }

    if (--CGTradeSkillInfo::m_recastTimes) {
        Spell_C::CastSpell(spellId, nullptr, WOWGUID{ 0 }, false);
        FrameScript_SignalEvent(SCRIPT_EVENT_UPDATE_TRADESKILL_RECAST, nullptr);
    } else {
        CGTradeSkillInfo::m_recastSpellID = 0;
    }
}

// VERIFY: 22405cf4 auto
// OFFSET: 0x005DA0F0
void CGTradeSkillInfo::CommitPendingRecast(int32_t spellId) {
    if (spellId == CGTradeSkillInfo::m_pendingRecastSpellID) {
        CGTradeSkillInfo::m_recastSpellID = CGTradeSkillInfo::m_pendingRecastSpellID;
        CGTradeSkillInfo::m_recastTimes = CGTradeSkillInfo::m_pendingRecastTimes;
    }

    CGTradeSkillInfo::m_pendingRecastTimes = 0;
    CGTradeSkillInfo::m_pendingRecastSpellID = 0;
}

// VERIFY: b4e8cb94 auto
// OFFSET: 0x005D9F80
static void TradeSkillListItemCallback(int32_t id, const WOWGUID& guid, void* param, bool success) {
    if (CGTradeSkillInfo::m_itemsPending && !--CGTradeSkillInfo::m_itemsPending) {
        CGTradeSkillInfo::RefreshList(1);
    }
}

// VERIFY: 5bd87f16 manual
// OFFSET: 0x005DA7D0
int32_t CGTradeSkillInfo::GetSubClassIndexFromSkill(uint32_t index) {
    if (index >= CGTradeSkillInfo::m_numDisplayEntries) {
        return -1;
    }

    TradeSkillInfo* info = CGTradeSkillInfo::m_displayList.m_data[index];

    if (info->spellID >= 0) {
        return -1;
    }

    for (uint32_t i = 0; i < CGTradeSkillInfo::m_numSubClasses; i++) {
        TradeSkillSubClassInfo* subClass = CGTradeSkillInfo::m_subClassList.m_data[i];

        if (subClass->itemClass == info->itemClass && subClass->itemSubClass == info->itemSubClass) {
            return i;
        }
    }

    return -1;
}

// VERIFY: f9844be1 manual
// OFFSET: 0x005DAD10
void CGTradeSkillInfo::ClearItemCallbacks() {
    if (!CGTradeSkillInfo::m_itemsPending) {
        return;
    }

    SpellRec spell;

    for (uint32_t i = 0; i < CGTradeSkillInfo::m_numDisplayEntries; i++) {
        if (g_spellDB.GetRecord(CGTradeSkillInfo::m_displayList.m_data[i]->spellID, &spell)) {
            g_itemDBCache.CancelCallback(spell.m_effectItemType[0], TradeSkillListItemCallback, nullptr);
        }
    }

    CGTradeSkillInfo::m_itemsPending = 0;
}

// VERIFY: 4ce9d9f6 manual
// OFFSET: 0x005DCC40
void CGTradeSkillInfo::SetInvTypeFilter(BOOL applySubClassFilter) {
    CGTradeSkillInfo::m_filteredSkills = CGTradeSkillInfo::m_numDisplayEntries;

    if (applySubClassFilter) {
        for (uint32_t i = 0; i < CGTradeSkillInfo::m_numSubClasses; i++) {
            CGTradeSkillInfo::m_subClassList.m_data[i]->shown = (CGTradeSkillInfo::m_subClassFilter & (1 << i)) != 0;
            CGTradeSkillInfo::m_subClassList.m_data[i]->collapsed = (CGTradeSkillInfo::m_collapseFilter & (1 << i)) == 0;
        }
    }

    for (uint32_t i = 0; i < CGTradeSkillInfo::m_numDisplayEntries; i++) {
        TradeSkillInfo* info = CGTradeSkillInfo::m_displayList.m_data[i];
        info->visible = 1;

        if (info->spellID < 0) {
            continue;
        }

        if (CGTradeSkillInfo::m_numSubClasses) {
            uint32_t index = 0;

            for (uint32_t j = 0; j < CGTradeSkillInfo::m_numSubClasses; j++) {
                TradeSkillSubClassInfo* subClass = CGTradeSkillInfo::m_subClassList.m_data[j];

                if (info->itemClass == subClass->itemClass && info->itemSubClass == subClass->itemSubClass) {
                    index = j;
                    break;
                }
            }

            if (!CGTradeSkillInfo::m_subClassList.m_data[index]->shown) {
                info->visible = 0;
                CGTradeSkillInfo::m_filteredSkills--;
                continue;
            }
        }

        if (!(CGTradeSkillInfo::m_invTypeFilter & info->invTypeMask) || (CGTradeSkillInfo::m_showOnlyMakeable && !info->numAvailable) || (CGTradeSkillInfo::m_showOnlySkillUps && info->difficulty > TRADESKILL_EASY)) {
            info->visible = 0;
            CGTradeSkillInfo::m_filteredSkills--;
            continue;
        }

        if ((CGTradeSkillInfo::m_itemNameFilter || CGTradeSkillInfo::m_itemMinLevelFilter || CGTradeSkillInfo::m_itemMaxLevelFilter) && !Profession_FilterSpell(info->spellID, CGTradeSkillInfo::m_itemMinLevelFilter, CGTradeSkillInfo::m_itemMaxLevelFilter, CGTradeSkillInfo::m_itemNameFilter)) {
            info->visible = 0;
            CGTradeSkillInfo::m_filteredSkills--;
        }
    }

    if (CGTradeSkillInfo::m_numSubClasses) {
        for (uint32_t i = 0; i < CGTradeSkillInfo::m_numDisplayEntries; i++) {
            TradeSkillInfo* header = CGTradeSkillInfo::m_displayList.m_data[i];

            if (header->spellID >= 0) {
                continue;
            }

            int32_t subClassIndex = CGTradeSkillInfo::GetSubClassIndexFromSkill(i);
            STORM_ASSERT(subClassIndex >= 0);
            bool any = false;

            for (uint32_t j = 0; j < CGTradeSkillInfo::m_numDisplayEntries; j++) {
                if (i == j) {
                    continue;
                }

                TradeSkillInfo* info = CGTradeSkillInfo::m_displayList.m_data[j];

                if (header->itemClass == info->itemClass && header->itemSubClass == info->itemSubClass && info->visible) {
                    any = true;

                    if (CGTradeSkillInfo::m_subClassList.m_data[subClassIndex]->collapsed) {
                        info->visible = 0;
                        CGTradeSkillInfo::m_filteredSkills--;
                    }
                }
            }

            if (!any) {
                header->visible = 0;
                CGTradeSkillInfo::m_filteredSkills--;
            }
        }
    }

    qsort(CGTradeSkillInfo::m_subClassList.m_data, CGTradeSkillInfo::m_numSubClasses, sizeof(TradeSkillSubClassInfo*), QSortSubClasses);
    qsort(CGTradeSkillInfo::m_displayList.m_data, CGTradeSkillInfo::m_numDisplayEntries, sizeof(TradeSkillInfo*), QSortSkills);
}

// VERIFY: 3f9ff382 manual
// OFFSET: 0x005DD5A0
void CGTradeSkillInfo::RefreshList(int32_t full) {
    CGTradeSkillInfo::ClearItemCallbacks();
    CGTradeSkillInfo::m_numDisplayEntries = 0;

    uint32_t savedCount = CGTradeSkillInfo::m_numSubClasses;
    uint32_t saveSize = CGTradeSkillInfo::m_subClassList.Count();

    if (CGTradeSkillInfo::m_numSubClasses < saveSize) {
        saveSize = CGTradeSkillInfo::m_numSubClasses;
    }

    TradeSkillSubClassInfo* saved = static_cast<TradeSkillSubClassInfo*>(alloca(sizeof(TradeSkillSubClassInfo) * saveSize));

    if (full) {
        for (uint32_t i = 0; i < CGTradeSkillInfo::m_numSubClasses; i++) {
            saved[i].itemClass = CGTradeSkillInfo::m_subClassList.m_data[i]->itemClass;
            saved[i].itemSubClass = CGTradeSkillInfo::m_subClassList.m_data[i]->itemSubClass;
            saved[i].shown = CGTradeSkillInfo::m_subClassList.m_data[i]->shown;
            saved[i].collapsed = CGTradeSkillInfo::m_subClassList.m_data[i]->collapsed;
        }

        CGTradeSkillInfo::m_numSubClasses = 0;
        CGTradeSkillInfo::m_subClassFilter = 0xFFFFFFFF;
        CGTradeSkillInfo::m_collapseFilter = 0xFFFFFFFF;
    }

    if (!CGTradeSkillInfo::m_skillLineID) {
        return;
    }

    CGPlayer_C* player = static_cast<CGPlayer_C*>(ClntObjMgrObjectPtr(ClntObjMgrGetActivePlayer(), TYPE_PLAYER, __FILE__, __LINE__));
    WOWGUID none = WOWGUID();
    NameCache* name = g_nameDBCache.GetRecord(CGTradeSkillInfo::m_playerGuid.m_guid, none, nullptr, nullptr, false);

    if (!name) {
        return;
    }

    TSGrowableArray<int32_t>* spells = nullptr;
    TSGrowableArray<const SkillLineAbilityRec*> abilities;
    uint32_t count = 0;

    if (CGTradeSkillInfo::m_linkData) {
        const SkillLineAbilityRec* ability = nullptr;
        uint32_t linkCount = 0;

        if (!SpellTableGetSkillLineLinkInfo(CGTradeSkillInfo::m_skillLineID, ability, linkCount)) {
            return;
        }

        int32_t offset = 0;
        uint8_t bit = 0;

        for (uint32_t i = 0; i < linkCount; i++) {
            if ((1 << bit) & s_base64Decode[static_cast<const uint8_t*>(CGTradeSkillInfo::m_linkData)[offset]]) {
                SpellRec spell;

                if (g_spellDB.GetRecord(ability->m_spell, &spell) && (spell.m_attributes & SPELL_ATTR0::SPELL_ATTR0_IS_TRADESKILL)) {
                    if (count == abilities.Count()) {
                        abilities.SetCount(count + 32);
                    }

                    abilities.m_data[count] = ability;
                    count++;
                }
            }

            if (++bit >= 6) {
                bit = 0;
                offset++;
            }

            ability++;
        }
    } else {
        if (!player) {
            return;
        }

        spells = player->GetTradeSkillSpells(CGTradeSkillInfo::m_skillLineID);

        if (!spells) {
            return;
        }

        count = spells->Count();
    }

    for (uint32_t i = CGTradeSkillInfo::m_displayList.Count(); i < count; i++) {
        TradeSkillInfo* info = static_cast<TradeSkillInfo*>(SMemAlloc(sizeof(TradeSkillInfo), __FILE__, __LINE__, 0));
        *CGTradeSkillInfo::m_displayList.New() = info;
    }

    CGTradeSkillInfo::m_numDisplayEntries = count;

    CGPlayer_C* activePlayer = static_cast<CGPlayer_C*>(ClntObjMgrObjectPtr(ClntObjMgrGetActivePlayer(), TYPE_PLAYER, __FILE__, __LINE__));
    int32_t skillRank;

    if (activePlayer && CGTradeSkillInfo::m_playerGuid == activePlayer->m_obj->m_guid) {
        skillRank = activePlayer->m_player->m_playerSkillInfo[activePlayer->GetSkillIndex(CGTradeSkillInfo::m_skillLineID)].m_rank;
    } else {
        skillRank = CGTradeSkillInfo::m_skillRank;
    }

    for (uint32_t i = 0; i < CGTradeSkillInfo::m_numDisplayEntries; i++) {
        int32_t spellId;
        const SkillLineAbilityRec* ability;

        if (spells) {
            spellId = spells->m_data[i];
            ability = SpellTableLookupAbility(name->m_race, name->m_class, spellId);
        } else {
            ability = abilities.m_data[i];
            spellId = ability->m_spell;
        }

        TradeSkillInfo* info = CGTradeSkillInfo::m_displayList.m_data[i];
        info->spellID = spellId;
        info->difficulty = TRADESKILL_OPTIMAL;
        info->skillLineRank = ability->m_trivialSkillLineRankHigh;

        int32_t high = ability->m_trivialSkillLineRankHigh;
        int32_t low = ability->m_trivialSkillLineRankLow;

        if (!low) {
            low = high != 25 ? high - 25 : 0;
        }

        if (skillRank < low) {
            info->difficulty = TRADESKILL_OPTIMAL;
        } else if (skillRank < (high + low) / 2) {
            info->difficulty = TRADESKILL_MEDIUM;
        } else if (skillRank < high) {
            info->difficulty = TRADESKILL_EASY;
        } else {
            info->difficulty = TRADESKILL_TRIVIAL;
        }

        int32_t numAvailable = -1;
        SpellRec spell;

        if (g_spellDB.GetRecord(spellId, &spell)) {
            for (uint32_t m = 0; m < 8 && numAvailable; m++) {
                if (!spell.m_reagent[m] || !spell.m_reagentCount[m]) {
                    continue;
                }

                int32_t available = player ? player->m_bag.GetItemTypeCount(spell.m_reagent[m], BAG_SEARCH_NONE) / spell.m_reagentCount[m] : 0;

                if (numAvailable == -1 || numAvailable >= available) {
                    numAvailable = available;
                }
            }

            if ((spell.m_effect[0] == SPELL_EFFECT_CREATE_ITEM || spell.m_effect[0] == SPELL_EFFECT_CREATE_ITEM_2 || spell.m_effect[0] == SPELL_EFFECT_CREATE_RANDOM_ITEM) && spell.m_effectItemType[0]) {
                WOWGUID requester;
                requester.m_guid = static_cast<uint32_t>(spellId) | WOWGUID_SPELL_QUERY_TAG;
                ItemStats_C* stats = g_itemDBCache.GetRecord(spell.m_effectItemType[0], requester, TradeSkillListItemCallback, nullptr, false);

                if (!stats) {
                    CGTradeSkillInfo::m_itemsPending++;
                }

                if (CGTradeSkillInfo::m_itemsPending) {
                    info->numAvailable = numAvailable;
                    continue;
                }

                info->itemClass = stats->m_class;
                info->itemSubClass = stats->m_subClass;
                info->itemLevel = stats->m_itemLevel;
#if defined(WOWDECOMP_ARCH_64)
                info->invTypeMask = stats->m_inventoryType < INVTYPE_COUNT ? s_inventoryTypeSlots[stats->m_inventoryType] : 0;
#else
                info->invTypeMask = s_inventoryTypeSlots[stats->m_inventoryType];
#endif

                if (stats->m_inventoryType == INVTYPE_BAG) {
                    info->invTypeMask = 1u << INVSLOT_BAG0;
                } else if (stats->m_inventoryType == INVTYPE_FINGER) {
                    info->invTypeMask = 1u << INVSLOT_FINGER1;
                } else if (stats->m_inventoryType == INVTYPE_TRINKET) {
                    info->invTypeMask = 1u << INVSLOT_TRINKET1;
                }

                if (!info->invTypeMask) {
                    info->invTypeMask = 1u << TRADESKILL_INVSLOT_NONEQUIP;
                }
            } else {
                info->itemClass = ITEM_CLASS::ITEM_CLASS_NONE;
                info->itemSubClass = -1;
                info->itemLevel = 0;
                info->invTypeMask = 1u << TRADESKILL_INVSLOT_NONEQUIP;

                if (spell.m_equippedItemClass == ITEM_CLASS::ITEM_CLASS_WEAPON) {
                    info->invTypeMask = (spell.m_equippedItemSubclass & (1 << ITEM_SUBCLASS_WEAPON::ITEM_SUBCLASS_WEAPON_AXE)) ? 1u << TRADESKILL_INVSLOT_ENCH_WEAPON : 1u << TRADESKILL_INVSLOT_ENCH_2HWEAPON;
                } else if (spell.m_equippedItemClass == ITEM_CLASS::ITEM_CLASS_ARMOR) {
                    if (spell.m_equippedItemInvTypes) {
                        info->invTypeMask = 0;

                        for (uint32_t j = 0; j < INVTYPE_COUNT; j++) {
                            if ((1 << j) & spell.m_equippedItemInvTypes) {
                                info->invTypeMask = s_inventoryTypeSlots[j];

                                if (info->invTypeMask & (1u << INVSLOT_BAG0)) {
                                    info->invTypeMask &= ~((1u << INVSLOT_BAG1) | (1u << INVSLOT_BAG2) | (1u << INVSLOT_BAG3));
                                } else if (info->invTypeMask & (1u << INVSLOT_FINGER1)) {
                                    info->invTypeMask &= ~(1u << INVSLOT_FINGER2);
                                } else if (info->invTypeMask & (1u << INVSLOT_TRINKET1)) {
                                    info->invTypeMask &= ~(1u << INVSLOT_TRINKET2);
                                }

                                break;
                            }
                        }

                        if (!info->invTypeMask) {
                            info->invTypeMask = 1u << TRADESKILL_INVSLOT_NONEQUIP;
                        }
                    } else if (spell.m_equippedItemSubclass & (1 << ITEM_SUBCLASS_ARMOR::ITEM_SUBCLASS_ARMOR_SHIELD)) {
                        info->invTypeMask = 1u << TRADESKILL_INVSLOT_SHIELD;
                    }
                }
            }

            CGTradeSkillInfo::m_invSlots |= info->invTypeMask;

            if (!CGTradeSkillInfo::m_itemsPending && full) {
                uint32_t index;

                for (index = 0; index < CGTradeSkillInfo::m_numSubClasses; index++) {
                    TradeSkillSubClassInfo* subClass = CGTradeSkillInfo::m_subClassList.m_data[index];

                    if (subClass->itemClass == info->itemClass && subClass->itemSubClass == info->itemSubClass) {
                        break;
                    }
                }

                if (index == CGTradeSkillInfo::m_numSubClasses) {
                    if (CGTradeSkillInfo::m_numSubClasses >= CGTradeSkillInfo::m_subClassList.Count()) {
                        TradeSkillSubClassInfo* subClass = static_cast<TradeSkillSubClassInfo*>(SMemAlloc(sizeof(TradeSkillSubClassInfo), __FILE__, __LINE__, 0));
                        *CGTradeSkillInfo::m_subClassList.New() = subClass;
                    }

                    TradeSkillSubClassInfo* subClass = CGTradeSkillInfo::m_subClassList.m_data[index];
                    subClass->itemClass = info->itemClass;
                    subClass->itemSubClass = info->itemSubClass;
                    subClass->shown = 1;
                    subClass->collapsed = 0;
                    subClass->invTypeMask = 0;
                    CGTradeSkillInfo::m_numSubClasses++;
                }

                CGTradeSkillInfo::m_subClassList.m_data[index]->invTypeMask |= info->invTypeMask;
            }
        }

        info->numAvailable = numAvailable;
    }

    if (CGTradeSkillInfo::m_itemsPending) {
        return;
    }

    if (full) {
        for (uint32_t k = 0; k < savedCount; k++) {
            for (uint32_t j = 0; j < CGTradeSkillInfo::m_numSubClasses; j++) {
                TradeSkillSubClassInfo* subClass = CGTradeSkillInfo::m_subClassList.m_data[j];

                if (subClass->itemClass == saved[k].itemClass && subClass->itemSubClass == saved[k].itemSubClass) {
                    subClass->shown = saved[k].shown;
                    subClass->collapsed = saved[k].collapsed;
                    break;
                }
            }
        }
    }

    for (uint32_t i = CGTradeSkillInfo::m_displayList.Count(); i < CGTradeSkillInfo::m_numSubClasses + CGTradeSkillInfo::m_numDisplayEntries; i++) {
        TradeSkillInfo* info = static_cast<TradeSkillInfo*>(SMemAlloc(sizeof(TradeSkillInfo), __FILE__, __LINE__, 0));
        *CGTradeSkillInfo::m_displayList.New() = info;
    }

    for (uint32_t i = 0; i < CGTradeSkillInfo::m_numSubClasses; i++) {
        TradeSkillInfo* header = CGTradeSkillInfo::m_displayList.m_data[CGTradeSkillInfo::m_numDisplayEntries + i];
        header->spellID = -1;
        header->itemClass = CGTradeSkillInfo::m_subClassList.m_data[i]->itemClass;
        header->itemSubClass = CGTradeSkillInfo::m_subClassList.m_data[i]->itemSubClass;
    }

    CGTradeSkillInfo::m_numDisplayEntries += CGTradeSkillInfo::m_numSubClasses;
    CGTradeSkillInfo::SetInvTypeFilter(0);

    if (full) {
        for (uint32_t i = 0; i < CGTradeSkillInfo::m_numSubClasses; i++) {
            if (!CGTradeSkillInfo::m_subClassList.m_data[i]->shown) {
                CGTradeSkillInfo::m_subClassFilter &= ~(1 << i);
            }

            if (CGTradeSkillInfo::m_subClassList.m_data[i]->collapsed) {
                CGTradeSkillInfo::m_collapseFilter &= ~(1 << i);
            }
        }
    }

    FrameScript_SignalEvent(SCRIPT_EVENT_TRADE_SKILL_UPDATE, nullptr);
}

// VERIFY: 9f22c8a7 manual
// OFFSET: 0x005DCAF0
void CGTradeSkillInfo::ShutdownGame() {
    for (uint32_t i = 0; i < CGTradeSkillInfo::m_displayList.m_count; i++) {
        delete CGTradeSkillInfo::m_displayList.m_data[i];
    }

    for (uint32_t i = 0; i < CGTradeSkillInfo::m_subClassList.m_count; i++) {
        delete CGTradeSkillInfo::m_subClassList.m_data[i];
    }

    CGTradeSkillInfo::m_playerGuid = WOWGUID();
    CGTradeSkillInfo::m_spellID = 0;
    CGTradeSkillInfo::m_skillLineID = 0;
    CGTradeSkillInfo::m_displayList.Clear();
    CGTradeSkillInfo::m_subClassList.Clear();
    CGTradeSkillInfo::m_numDisplayEntries = 0;
    CGTradeSkillInfo::m_filteredSkills = 0;
    CGTradeSkillInfo::m_numSubClasses = 0;

    if (CGTradeSkillInfo::m_itemNameFilter) {
        SMemFree(CGTradeSkillInfo::m_itemNameFilter, __FILE__, __LINE__, 0);
    }

    CGTradeSkillInfo::m_itemNameFilter = nullptr;
    CGTradeSkillInfo::m_lastSkillLineID = 0;
    CGTradeSkillInfo::m_recastSpellID = 0;
    CGTradeSkillInfo::m_pendingRecastSpellID = 0;

    if (CGTradeSkillInfo::m_linkData) {
        SMemFree(CGTradeSkillInfo::m_linkData, __FILE__, __LINE__, 0);
    }

    CGTradeSkillInfo::m_linkData = nullptr;
    CGTradeSkillInfo::m_skillRank = 0;
    CGTradeSkillInfo::m_skillMaxRank = 0;
}

// VERIFY: 9c6c8940 manual
// OFFSET: 0x005DA5A0
void CGTradeSkillInfo::Close() {
    CGTradeSkillInfo::m_spellID = 0;
    CGTradeSkillInfo::m_skillLineID = 0;

    if (CGTradeSkillInfo::m_recastSpellID || CGTradeSkillInfo::m_pendingRecastSpellID) {
        CGTradeSkillInfo::m_recastSpellID = 0;
        CGTradeSkillInfo::m_pendingRecastSpellID = 0;
        FrameScript_SignalEvent(SCRIPT_EVENT_UPDATE_TRADESKILL_RECAST, nullptr);
    }

    FrameScript_SignalEvent(SCRIPT_EVENT_TRADE_SKILL_CLOSE, nullptr);
}

// VERIFY: 1ba498d5 auto
// OFFSET: 0x005D9F00
const char* GetInventorySlotToken(int32_t slot) {
    switch (slot) {
        case INVSLOT_FINGER1:
            return "FINGER0SLOT_UNIQUE";
        case INVSLOT_FINGER2:
            return "FINGER1SLOT_UNIQUE";
        case INVSLOT_TRINKET1:
            return "TRINKET0SLOT_UNIQUE";
        case INVSLOT_TRINKET2:
            return "TRINKET1SLOT_UNIQUE";
        default:
            return s_invSlotTokens[slot];
    }
}

// VERIFY: 3b6d91ea manual
// OFFSET: 0x005D9F50
static void TradeSkillLinkNameCallback(int32_t id, const WOWGUID& guid, void* param, bool success) {
    if (success) {
        CGTradeSkillInfo::SetLink(static_cast<const char*>(param));
    }

    SMemFree(param, __FILE__, __LINE__, 0);
}

// VERIFY: da75f0ab manual
// OFFSET: 0x005D9FA0
void CGTradeSkillInfo::DoTradeSkill(int32_t spellId, uint32_t times) {
    if (spellId == CGTradeSkillInfo::m_recastSpellID) {
        CGTradeSkillInfo::m_recastTimes = times;
    } else {
        CGTradeSkillInfo::m_pendingRecastSpellID = spellId;
        CGTradeSkillInfo::m_pendingRecastTimes = times;
    }

    FrameScript_SignalEvent(SCRIPT_EVENT_UPDATE_TRADESKILL_RECAST, nullptr);
}

// VERIFY: 4ff75582 auto
// OFFSET: 0x005DA5F0
SkillLineRec* CGTradeSkillInfo::GetSkillLineRec(int32_t spellId, const WOWGUID& guid) {
    WOWGUID none = WOWGUID();
    NameCache* name = g_nameDBCache.GetRecord(guid.m_guid, none, nullptr, nullptr, false);

    if (!name) {
        return nullptr;
    }

    SkillLineAbilityRec* ability = SpellTableLookupAbility(name->m_race, name->m_class, spellId);

    if (!ability) {
        return nullptr;
    }

    return g_skillLineDB.GetRecord(ability->m_skillLine);
}

// VERIFY: 51645b21 auto
// OFFSET: 0x005DA670
int32_t CGTradeSkillInfo::GetSelectionIndex() {
    if (!CGTradeSkillInfo::m_selectedSkill) {
        return -1;
    }

    uint32_t i;

    for (i = 0; i < CGTradeSkillInfo::m_numDisplayEntries; i++) {
        if (CGTradeSkillInfo::m_displayList.m_data[i]->spellID == CGTradeSkillInfo::m_selectedSkill) {
            break;
        }
    }

    if (i == CGTradeSkillInfo::m_numDisplayEntries) {
        return -1;
    }

    return i;
}

// VERIFY: 734704f2 manual
// OFFSET: 0x005DA6B0
int32_t QSortSubClasses(const void* a, const void* b) {
    const TradeSkillSubClassInfo* subClassA = *static_cast<TradeSkillSubClassInfo* const*>(a);
    const TradeSkillSubClassInfo* subClassB = *static_cast<TradeSkillSubClassInfo* const*>(b);

    if (subClassA->itemClass != subClassB->itemClass) {
        return subClassA->itemClass > subClassB->itemClass ? 1 : -1;
    }

    ItemSubClassRec* recA = nullptr;
    ItemSubClassRec* recB = nullptr;

    for (int32_t i = 0; i < g_itemSubClassDB.GetNumRecords(); i++) {
        ItemSubClassRec* rec = g_itemSubClassDB.GetRecordByIndex(i);

        if (rec->m_classID == subClassA->itemClass && rec->m_subClassID == subClassA->itemSubClass) {
            recA = rec;

            if (recB) {
                break;
            }
        }

        if (rec->m_classID == subClassB->itemClass && rec->m_subClassID == subClassB->itemSubClass) {
            recB = rec;

            if (recA) {
                break;
            }
        }
    }

    if (recA && recB) {
        const char* nameA = recA->m_verboseName_lang && *recA->m_verboseName_lang ? recA->m_verboseName_lang : recA->m_displayName_lang;
        const char* nameB = recB->m_verboseName_lang && *recB->m_verboseName_lang ? recB->m_verboseName_lang : recB->m_displayName_lang;

        if (nameA && nameB) {
            return SStrSortUTF8I(nameA, nameB, STORM_MAX_STR);
        }

        return 0;
    }

    if (!recA && !recB) {
        return 0;
    }

    return recA ? 1 : -1;
}

// VERIFY: e2741a4a manual
// OFFSET: 0x005DA830
bool CGTradeSkillInfo::IsCollapsedHeader(uint32_t index) {
    if (index >= CGTradeSkillInfo::m_numDisplayEntries) {
        return false;
    }

    TradeSkillInfo* info = CGTradeSkillInfo::m_displayList.m_data[index];

    if (info->spellID >= 0) {
        return false;
    }

    for (uint32_t i = 0; i < CGTradeSkillInfo::m_numSubClasses; i++) {
        TradeSkillSubClassInfo* subClass = CGTradeSkillInfo::m_subClassList.m_data[i];

        if (subClass->itemClass == info->itemClass && subClass->itemSubClass == info->itemSubClass) {
            return !(CGTradeSkillInfo::m_collapseFilter & (1 << i));
        }
    }

    return false;
}

// VERIFY: c19145e7 manual
// OFFSET: 0x005DACE0
uint32_t CGTradeSkillInfo::GetInvSlotFilter() {
    TradeSkillSubClassInfo* subClass;

    if (CGTradeSkillInfo::m_subClassFilterIndex < CGTradeSkillInfo::m_numSubClasses && (subClass = CGTradeSkillInfo::m_subClassList.m_data[CGTradeSkillInfo::m_subClassFilterIndex])) {
        return subClass->invTypeMask & CGTradeSkillInfo::m_invSlots;
    }

    return CGTradeSkillInfo::m_invSlots;
}

// VERIFY: ed9c0233 manual
// OFFSET: 0x005DAE00
int32_t CGTradeSkillInfo::GetSkillMaxRank() {
    CGPlayer_C* player = ClntObjMgrGetActivePlayerObj();

    if (!player || CGTradeSkillInfo::m_playerGuid != player->m_obj->m_guid) {
        return CGTradeSkillInfo::m_skillMaxRank;
    }

    return player->GetSkillMaxRank(player->GetSkillIndex(CGTradeSkillInfo::m_skillLineID));
}

// VERIFY: adda32be manual
// OFFSET: 0x005DAE60
int32_t QSortSkills(const void* a, const void* b) {
    const TradeSkillInfo* infoA = *static_cast<TradeSkillInfo* const*>(a);
    const TradeSkillInfo* infoB = *static_cast<TradeSkillInfo* const*>(b);

    if (CGTradeSkillInfo::m_numSubClasses) {
        int32_t shownA = 1;
        int32_t shownB = 1;
        uint32_t indexA = 0;
        uint32_t indexB = 0;

        for (uint32_t i = 0; i < CGTradeSkillInfo::m_numSubClasses; i++) {
            TradeSkillSubClassInfo* subClass = CGTradeSkillInfo::m_subClassList.m_data[i];

            if (subClass->itemClass == infoA->itemClass && subClass->itemSubClass == infoA->itemSubClass) {
                indexA = i;
                shownA = infoA->visible && subClass->shown;
            }

            if (subClass->itemClass == infoB->itemClass && subClass->itemSubClass == infoB->itemSubClass) {
                indexB = i;
                shownB = infoB->visible && subClass->shown;
            }
        }

        if (!shownA) {
            return shownB ? 1 : 0;
        }

        if (!shownB) {
            return -1;
        }

        if (indexB != indexA) {
            return indexB < indexA ? 1 : -1;
        }
    }

    if (infoA->spellID == -1 || infoB->spellID == -1) {
        return infoB->spellID == -1 ? 1 : -1;
    }

    SpellRec spellA;
    SpellRec spellB;

    if (!g_spellDB.GetRecord(infoA->spellID, &spellA) || !g_spellDB.GetRecord(infoB->spellID, &spellB)) {
        return 0;
    }

    if (infoA->difficulty != infoB->difficulty) {
        return infoA->difficulty > infoB->difficulty ? 1 : -1;
    }

    if (infoA->skillLineRank != infoB->skillLineRank) {
        return infoA->skillLineRank < infoB->skillLineRank ? 1 : -1;
    }

    if (infoA->itemLevel != infoB->itemLevel) {
        return infoA->itemLevel < infoB->itemLevel ? 1 : -1;
    }

    return SStrSortUTF8I(spellA.m_name_lang, spellB.m_name_lang, STORM_MAX_STR);
}

// VERIFY: 414f239b manual
// OFFSET: 0x005DB060
bool CGTradeSkillInfo::GetTradeSkillListLink(int32_t spellId, char* buffer, uint32_t bufferSize) {
    CGPlayer_C* player = ClntObjMgrGetActivePlayerObj();

    if (!player) {
        return false;
    }

    SpellRec spell;

    if (!g_spellDB.GetRecord(spellId, &spell) || spell.m_effect[0] != SPELL_EFFECT_TRADE_SKILL) {
        return false;
    }

    WOWGUID guid = player->m_obj->m_guid;
    SkillLineRec* skillLine = CGTradeSkillInfo::GetSkillLineRec(spellId, guid);

    if (!skillLine || !skillLine->m_canLink) {
        return false;
    }

    const SkillLineAbilityRec* ability = nullptr;
    uint32_t count = 0;

    if (!SpellTableGetSkillLineLinkInfo(skillLine->m_ID, ability, count)) {
        return false;
    }

    int32_t index = player->GetSkillIndex(skillLine->m_ID);
    uint32_t value = player->GetSkillValue(index);
    uint32_t maxRank = player->GetSkillMaxRank(index);
    SStrPrintf(buffer, bufferSize, "|cffffd000|Htrade:%d:%d:%d:%I64X:", spellId, value, maxRank, player->m_obj->m_guid.m_guid);

    uint32_t chars = count / 6;

    if (6 * chars != count) {
        chars++;
    }

    if (SStrLen(buffer) + chars + 1 >= bufferSize) {
        return false;
    }

    int32_t race = player->m_unit->raceID;
    int32_t classId = player->m_unit->classId;
    uint8_t bits = 0;
    uint8_t bit = 0;
    char* out = &buffer[SStrLen(buffer)];

    for (uint32_t i = 0; i < count; i++) {
        if (player->IsSpellKnown(ability->m_spell) && SpellTableMatchRaceClass(race, classId, ability->m_raceMask, ability->m_classMask, 0, 0)) {
            bits |= 1 << bit;
        }

        if (++bit >= 6) {
            *out++ = s_base64Encode[bits];
            bit = 0;
            bits = 0;
        }

        ability++;
    }

    if (bit) {
        *out++ = s_base64Encode[bits];
    }

    *out = 0;
    SStrPrintf(out, buffer + bufferSize - out, "|h[%s]|h|r", spell.m_name_lang);
    return true;
}

// VERIFY: fd75f39d manual
// OFFSET: 0x005DC110
bool Profession_FilterSpell(int32_t spellId, int32_t minLevel, int32_t maxLevel, const char* name) {
    SpellRec spell;

    if (!g_spellDB.GetRecord(spellId, &spell)) {
        return false;
    }

    WOWGUID none = WOWGUID();
    ItemStats_C* stats = g_itemDBCache.GetRecord(spell.m_effectItemType[0], none, nullptr, nullptr, false);

    if (stats && ((minLevel && static_cast<int32_t>(stats->m_requiredLevel) < minLevel) || (maxLevel && static_cast<int32_t>(stats->m_requiredLevel) > maxLevel))) {
        return false;
    }

    if (!name) {
        return true;
    }

    char text[1024];
    char format[1024];

    if (stats) {
        for (uint32_t i = 0; i < NUM_ITEM_STATS; i++) {
            int32_t value = stats->m_statValue[i];

            if (value <= 0 || static_cast<int32_t>(stats->m_statType[i]) < 0) {
                continue;
            }

#if defined(WOWDECOMP_ARCH_64)
            if (stats->m_statType[i] >= sizeof(s_itemModTokens) / sizeof(s_itemModTokens[0])) {
                continue;
            }
#endif

            SStrCopy(format, FrameScript_GetText(s_itemModTokens[stats->m_statType[i]], -1, GENDER_NOT_APPLICABLE), sizeof(format));
            SStrPrintf(text, sizeof(text), format, value > 0 ? '+' : '-', abs(value));
            CaseAccentInsensitiveParse(text, sizeof(text), s_locale);

            if (SStrStr(text, name)) {
                return true;
            }
        }

        int32_t all = stats->m_resistances[SPELL_SCHOOL::SPELL_SCHOOL_HOLY];
        uint32_t school;

        for (school = SPELL_SCHOOL::SPELL_SCHOOL_FIRE; school <= SPELL_SCHOOL::SPELL_SCHOOL_ARCANE; school++) {
            if (static_cast<int32_t>(stats->m_resistances[school]) != all) {
                break;
            }
        }

        if (school <= SPELL_SCHOOL::SPELL_SCHOOL_ARCANE) {
            for (school = SPELL_SCHOOL::SPELL_SCHOOL_FIRE; school <= SPELL_SCHOOL::SPELL_SCHOOL_ARCANE; school++) {
                int32_t value = stats->m_resistances[school];

                if (!value) {
                    continue;
                }

                char token[64];
                char schoolName[1024];
                SStrPrintf(token, sizeof(token), "SPELL_SCHOOL%d_CAP", school);
                SStrCopy(schoolName, FrameScript_GetText(token, -1, GENDER_NOT_APPLICABLE), sizeof(schoolName));
                SStrCopy(format, FrameScript_GetText("ITEM_RESIST_SINGLE", -1, GENDER_NOT_APPLICABLE), sizeof(format));
                SStrPrintf(text, sizeof(text), format, value > 0 ? '+' : '-', abs(value), schoolName);
                CaseAccentInsensitiveParse(text, sizeof(text), s_locale);

                if (SStrStr(text, name)) {
                    return true;
                }
            }
        } else if (all) {
            SStrCopy(format, FrameScript_GetText("ITEM_RESIST_ALL", -1, GENDER_NOT_APPLICABLE), sizeof(format));
            SStrPrintf(text, sizeof(text), format, all > 0 ? '+' : '-', abs(all));
            CaseAccentInsensitiveParse(text, sizeof(text), s_locale);

            if (SStrStr(text, name)) {
                return true;
            }
        }

        SpellRec itemSpell;

        for (uint32_t i = 0; i < NUM_ITEM_SPELLS; i++) {
            if (!g_spellDB.GetRecord(stats->m_spellId[i], &itemSpell)) {
                continue;
            }

            SpellParserParseText(&itemSpell, format, sizeof(format), 0, 0, 0, 0, 1, 0);

            switch (stats->m_spellTrigger[i]) {
                case ITEM_SPELL_TRIGGER::ITEM_SPELL_TRIGGER_ON_USE:
                    SStrPrintf(text, sizeof(text), "%s %s", FrameScript_GetText("ITEM_SPELL_TRIGGER_ONUSE", -1, GENDER_NOT_APPLICABLE), format);
                    break;
                case ITEM_SPELL_TRIGGER::ITEM_SPELL_TRIGGER_ON_EQUIP:
                    SStrPrintf(text, sizeof(text), "%s %s", FrameScript_GetText("ITEM_SPELL_TRIGGER_ONEQUIP", -1, GENDER_NOT_APPLICABLE), format);
                    break;
                case ITEM_SPELL_TRIGGER::ITEM_SPELL_TRIGGER_ON_PROC:
                    SStrPrintf(text, sizeof(text), "%s %s", FrameScript_GetText("ITEM_SPELL_TRIGGER_ONPROC", -1, GENDER_NOT_APPLICABLE), format);
                    break;
                default:
                    SStrCopy(text, format, sizeof(text));
                    break;
            }

            CaseAccentInsensitiveParse(text, sizeof(text), s_locale);

            if (SStrStr(text, name)) {
                return true;
            }
        }

        for (uint32_t i = 0; i < MAX_NUM_SOCKETS; i++) {
            uint32_t color = stats->m_socketColor[i];

            if (!color) {
                continue;
            }

            for (uint32_t j = 0; j < NUM_SOCKET_COLORS; j++) {
                if (!((1 << j) & color)) {
                    continue;
                }

                char colorName[32];
                SStrCopy(colorName, s_socketColorNames[j], STORM_MAX_STR);
                SStrUpper(colorName);
                SStrPrintf(format, sizeof(format), "%s%s", "EMPTY_SOCKET_", colorName);
                SStrPrintf(text, sizeof(text), FrameScript_GetText(format, -1, GENDER_NOT_APPLICABLE));
                CaseAccentInsensitiveParse(text, sizeof(text), s_locale);

                if (SStrStr(text, name)) {
                    return true;
                }
            }
        }

        GemPropertiesRec* gem;
        SpellItemEnchantmentRec* enchant;

        if (stats->m_gemProperties && (gem = g_gemPropertiesDB.GetRecord(stats->m_gemProperties)) && (enchant = g_spellItemEnchantmentDB.GetRecord(abs(gem->m_enchantID)))) {
            SStrCopy(text, enchant->m_name_lang, sizeof(text));
            CaseAccentInsensitiveParse(text, sizeof(text), s_locale);

            if (SStrStr(text, name)) {
                return true;
            }
        }

        if (stats->m_description && *stats->m_description) {
            SStrCopy(text, stats->m_description, STORM_MAX_STR);
            CaseAccentInsensitiveParse(text, sizeof(text), s_locale);

            if (SStrStr(text, name)) {
                return true;
            }
        }
    }

    SStrCopy(text, spell.m_name_lang, STORM_MAX_STR);
    CaseAccentInsensitiveParse(text, sizeof(text), s_locale);

    if (SStrStr(text, name)) {
        return true;
    }

    for (uint32_t i = 0; i < NUM_SPELL_REAGENTS; i++) {
        if (!spell.m_reagent[i] || !spell.m_reagentCount[i]) {
            continue;
        }

        ItemStats_C* reagent = g_itemDBCache.GetRecord(spell.m_reagent[i], none, nullptr, nullptr, false);

        if (reagent) {
            SStrCopy(text, reagent->m_name[0], STORM_MAX_STR);
            CaseAccentInsensitiveParse(text, sizeof(text), s_locale);

            if (SStrStr(text, name)) {
                return true;
            }
        }
    }

    for (uint32_t i = 0; i < 2; i++) {
        if (!spell.m_totem[i]) {
            continue;
        }

        ItemStats_C* totem = g_itemDBCache.GetRecord(spell.m_totem[i], none, nullptr, nullptr, false);

        if (totem) {
            SStrCopy(text, totem->m_name[0], STORM_MAX_STR);
            CaseAccentInsensitiveParse(text, sizeof(text), s_locale);

            if (SStrStr(text, name)) {
                return true;
            }
        }
    }

    for (uint32_t i = 0; i < 2; i++) {
        TotemCategoryRec* category;

        if (spell.m_requiredTotemCategoryID[i] && (category = g_totemCategoryDB.GetRecord(spell.m_requiredTotemCategoryID[i]))) {
            SStrCopy(text, category->m_name, STORM_MAX_STR);
            CaseAccentInsensitiveParse(text, sizeof(text), s_locale);

            if (SStrStr(text, name)) {
                return true;
            }
        }
    }

    SpellFocusObjectRec* focus;

    if (spell.m_requiresSpellFocus && (focus = g_spellFocusObjectDB.GetRecord(spell.m_requiresSpellFocus))) {
        SStrCopy(text, focus->m_name_lang, STORM_MAX_STR);
        CaseAccentInsensitiveParse(text, sizeof(text), s_locale);

        if (SStrStr(text, name)) {
            return true;
        }
    }

    if (spell.m_description_lang && *spell.m_description_lang) {
        SpellParserParseText(&spell, text, sizeof(text), 0, 0, 0, 0, 1, 0);
        CaseAccentInsensitiveParse(text, sizeof(text), s_locale);

        if (SStrStr(text, name)) {
            return true;
        }
    }

    return false;
}

// VERIFY: fa78f097 manual
// OFFSET: 0x005DCF00
void CGTradeSkillInfo::SetSubClassFilter(uint32_t filter, uint32_t index) {
    CGTradeSkillInfo::m_subClassFilter = filter;
    CGTradeSkillInfo::m_subClassFilterIndex = index;
    CGTradeSkillInfo::SetInvTypeFilter(1);
    FrameScript_SignalEvent(SCRIPT_EVENT_TRADE_SKILL_UPDATE, nullptr);
}

// VERIFY: 232e3cb9 auto
// OFFSET: 0x005DCF30
void CGTradeSkillInfo::SetInvSlotFilter(uint32_t filter) {
    CGTradeSkillInfo::m_invTypeFilter = filter;
    CGTradeSkillInfo::SetInvTypeFilter(1);
    FrameScript_SignalEvent(SCRIPT_EVENT_TRADE_SKILL_UPDATE, nullptr);
}

// VERIFY: af7343c8 manual
// OFFSET: 0x005DCF60
void CGTradeSkillInfo::SetItemNameFilter(const char* filter) {
    if (filter && !*filter) {
        filter = nullptr;
    }

    if (filter) {
        if (CGTradeSkillInfo::m_itemNameFilter) {
            if (!SStrCmpUTF8I(filter, CGTradeSkillInfo::m_itemNameFilter, STORM_MAX_STR)) {
                return;
            }

            SMemFree(CGTradeSkillInfo::m_itemNameFilter, __FILE__, __LINE__, 0);
        }
    } else {
        if (!CGTradeSkillInfo::m_itemNameFilter) {
            return;
        }

        SMemFree(CGTradeSkillInfo::m_itemNameFilter, __FILE__, __LINE__, 0);
    }

    if (filter) {
        char buffer[1024];
        SStrCopy(buffer, filter, sizeof(buffer));
        CaseAccentInsensitiveParse(buffer, sizeof(buffer), s_locale);
        CGTradeSkillInfo::m_itemNameFilter = SStrDupA(buffer, __FILE__, __LINE__);
    } else {
        CGTradeSkillInfo::m_itemNameFilter = nullptr;
    }

    CGTradeSkillInfo::SetInvTypeFilter(1);
    FrameScript_SignalEvent(SCRIPT_EVENT_TRADE_SKILL_FILTER_UPDATE, nullptr);
}

// VERIFY: 7971dd57 auto
// OFFSET: 0x005DD030
void CGTradeSkillInfo::SetItemLevelFilter(int32_t minLevel, int32_t maxLevel) {
    if (minLevel != CGTradeSkillInfo::m_itemMinLevelFilter || maxLevel != CGTradeSkillInfo::m_itemMaxLevelFilter) {
        CGTradeSkillInfo::m_itemMinLevelFilter = minLevel;
        CGTradeSkillInfo::m_itemMaxLevelFilter = maxLevel;
        CGTradeSkillInfo::SetInvTypeFilter(1);
        FrameScript_SignalEvent(SCRIPT_EVENT_TRADE_SKILL_UPDATE, nullptr);
    }
}

// VERIFY: 51532fda manual
// OFFSET: 0x005DE120
void CGTradeSkillInfo::SetTradeSkill(int32_t spellId, const WOWGUID& guid, const char* link, int32_t skillRank, int32_t skillMaxRank) {
    SkillLineRec* skillLine = CGTradeSkillInfo::GetSkillLineRec(spellId, guid);

    if (!skillLine) {
        return;
    }

    if (link) {
        if (!skillLine->m_canLink) {
            return;
        }

        const SkillLineAbilityRec* ability = nullptr;
        uint32_t count = 0;

        if (!SpellTableGetSkillLineLinkInfo(skillLine->m_ID, ability, count)) {
            return;
        }

        uint32_t chars = count / 6;

        if (6 * chars != count) {
            chars++;
        }

        if (chars != SStrLen(link)) {
            return;
        }
    }

    if (CGTradeSkillInfo::m_recastSpellID || CGTradeSkillInfo::m_pendingRecastSpellID) {
        CGTradeSkillInfo::m_recastSpellID = 0;
        CGTradeSkillInfo::m_pendingRecastSpellID = 0;
        FrameScript_SignalEvent(SCRIPT_EVENT_UPDATE_TRADESKILL_RECAST, nullptr);
    }

    CGTradeSkillInfo::ClearItemCallbacks();

    if (!link && !CGTradeSkillInfo::m_linkData && skillLine->m_ID == CGTradeSkillInfo::m_skillLineID) {
        CGTradeSkillInfo::Close();
        return;
    }

    CGTradeSkillInfo::m_playerGuid = guid;
    CGTradeSkillInfo::m_spellID = spellId;
    CGTradeSkillInfo::m_skillLineID = skillLine->m_ID;
    CGTradeSkillInfo::m_skillRank = skillRank;
    CGTradeSkillInfo::m_skillMaxRank = skillMaxRank;

    if (CGTradeSkillInfo::m_linkData) {
        SMemFree(CGTradeSkillInfo::m_linkData, __FILE__, __LINE__, 0);
    }

    CGTradeSkillInfo::m_linkData = link ? SStrDupA(link, __FILE__, __LINE__) : nullptr;

    if (CGTradeSkillInfo::m_lastSkillLineID != CGTradeSkillInfo::m_skillLineID) {
        if (CGTradeSkillInfo::m_itemNameFilter) {
            SMemFree(CGTradeSkillInfo::m_itemNameFilter, __FILE__, __LINE__, 0);
        }

        CGTradeSkillInfo::m_itemNameFilter = nullptr;
        CGTradeSkillInfo::m_itemMinLevelFilter = 0;
        CGTradeSkillInfo::m_itemMaxLevelFilter = 0;
        CGTradeSkillInfo::m_showOnlyMakeable = 0;
        CGTradeSkillInfo::m_subClassFilter = 0xFFFFFFFF;
        CGTradeSkillInfo::m_invTypeFilter = INVSLOT_MASK_ALL;
        CGTradeSkillInfo::m_collapseFilter = 0xFFFFFFFF;
        CGTradeSkillInfo::m_invSlots = 0;
        CGTradeSkillInfo::m_selectedSkill = 0;
    }

    CGTradeSkillInfo::RefreshList(1);
    CGTradeSkillInfo::m_lastSkillLineID = CGTradeSkillInfo::m_skillLineID;

    if (CGTradeSkillInfo::m_numDisplayEntries) {
        FrameScript_SignalEvent(SCRIPT_EVENT_TRADE_SKILL_SHOW, nullptr);
    }
}

// VERIFY: 9ca14fae manual
// OFFSET: 0x005DE300
void CGTradeSkillInfo::SetLink(const char* link) {
    if (!link || !*link) {
        return;
    }

    int32_t spellId = SStrToInt(link);

    if (!spellId) {
        return;
    }

    const char* colon = SStrChr(link, ':');

    if (!colon) {
        return;
    }

    const char* data = colon + 1;
    int32_t skillRank = 0;
    int32_t skillMaxRank = 0;
    WOWGUID guid = WOWGUID();
    sscanf(data, "%d:%d:%I64X:", &skillRank, &skillMaxRank, &guid.m_guid);

    if (!guid.m_guid) {
        return;
    }

    char* copy = SStrDupA(link, __FILE__, __LINE__);
    WOWGUID none = WOWGUID();

    if (g_nameDBCache.GetRecord(guid.m_guid, none, TradeSkillLinkNameCallback, copy, true)) {
        SMemFree(copy, __FILE__, __LINE__, 0);
        const char* bits = SStrChrR(data, ':');

        if (bits) {
            CGTradeSkillInfo::SetTradeSkill(spellId, guid, bits + 1, skillRank, skillMaxRank);
        }
    }
}

// VERIFY: 580553ac auto
// OFFSET: 0x005DA120
static int32_t Script_GetNumTradeSkills(lua_State* L) {
    lua_pushnumber(L, CGTradeSkillInfo::m_filteredSkills);
    return 1;
}

// VERIFY: e6343d59 auto
// OFFSET: 0x005DA150
static int32_t Script_GetTradeSkillItemNameFilter(lua_State* L) {
    lua_pushstring(L, CGTradeSkillInfo::m_itemNameFilter);
    return 1;
}

// VERIFY: 992ebdfa manual
// OFFSET: 0x005DA2E0
static int32_t Script_StopTradeSkillRepeat(lua_State* L) {
    if (CGTradeSkillInfo::m_recastSpellID || CGTradeSkillInfo::m_pendingRecastSpellID) {
        CGTradeSkillInfo::m_recastSpellID = 0;
        CGTradeSkillInfo::m_pendingRecastSpellID = 0;
        FrameScript_SignalEvent(SCRIPT_EVENT_UPDATE_TRADESKILL_RECAST, nullptr);
    }

    return 0;
}

// VERIFY: 1299596b auto
// OFFSET: 0x005DA170
static int32_t Script_GetTradeSkillItemLevelFilter(lua_State* L) {
    int32_t maxLevel = CGTradeSkillInfo::m_itemMaxLevelFilter;
    lua_pushnumber(L, CGTradeSkillInfo::m_itemMinLevelFilter);
    lua_pushnumber(L, maxLevel);
    return 2;
}

// VERIFY: edab51c5 manual
// OFFSET: 0x005DA8B0
static int32_t Script_CloseTradeSkill(lua_State* L) {
    CGTradeSkillInfo::m_spellID = 0;
    CGTradeSkillInfo::m_skillLineID = 0;

    if (CGTradeSkillInfo::m_recastSpellID || CGTradeSkillInfo::m_pendingRecastSpellID) {
        CGTradeSkillInfo::m_recastSpellID = 0;
        CGTradeSkillInfo::m_pendingRecastSpellID = 0;
        FrameScript_SignalEvent(SCRIPT_EVENT_UPDATE_TRADESKILL_RECAST, nullptr);
    }

    FrameScript_SignalEvent(SCRIPT_EVENT_TRADE_SKILL_CLOSE, nullptr);
    return 0;
}

// VERIFY: 1d8d0d2f manual
// OFFSET: 0x005DA270
static int32_t Script_GetTradeskillRepeatCount(lua_State* L) {
    uint32_t count;

    if (CGTradeSkillInfo::m_recastSpellID && CGTradeSkillInfo::m_recastSpellID == CGTradeSkillInfo::m_selectedSkill) {
        count = CGTradeSkillInfo::m_recastTimes;
    } else if (CGTradeSkillInfo::m_pendingRecastSpellID && CGTradeSkillInfo::m_pendingRecastSpellID == CGTradeSkillInfo::m_selectedSkill) {
        count = CGTradeSkillInfo::m_pendingRecastTimes;
    } else {
        count = 1;
    }

    if (count <= 1) {
        count = 1;
    }

    lua_pushnumber(L, count);
    return 1;
}

// STATIC: 0x00A1B788
static const char s_difficultyNames[NUM_TRADESKILL_CATEGORIES][32] = { "optimal", "medium", "easy", "trivial" };

// VERIFY: 70374745 auto
// OFFSET: 0x005DA1B0
static int32_t Script_GetTradeSkillSubClassFilter(lua_State* L) {
    if (!lua_isnumber(L, 1)) {
        luaL_error(L, "Usage: GetTradeSkillSubClassFilter(index)");
        return 0;
    }

    uint32_t filter = CGTradeSkillInfo::m_subClassFilter;
    int32_t index = static_cast<int32_t>(lua_tonumber(L, 1)) - 1;

    if (index < 0) {
        for (uint32_t i = 0; i < CGTradeSkillInfo::m_numSubClasses; i++) {
            if (!((1 << i) & filter)) {
                lua_pushnil(L);
                return 1;
            }
        }

        lua_pushnumber(L, 1.0);
        return 1;
    }

    if (static_cast<uint32_t>(index) >= CGTradeSkillInfo::m_numSubClasses) {
        luaL_error(L, "Bad sub class in GetTradeSkillSubClassFilter");
        return 0;
    }

    if ((1 << index) & filter) {
        lua_pushnumber(L, 1.0);
    } else {
        lua_pushnil(L);
    }

    return 1;
}

// VERIFY: 7d97f342 auto
// OFFSET: 0x005DA310
static int32_t Script_IsTradeSkillLinked(lua_State* L) {
    if (CGTradeSkillInfo::m_linkData) {
        lua_pushnumber(L, 1.0);
        WOWGUID none = WOWGUID();
        NameCache* name = g_nameDBCache.GetRecord(CGTradeSkillInfo::m_playerGuid.m_guid, none, nullptr, nullptr, false);
        lua_pushstring(L, name ? name->m_name : nullptr);
    } else {
        lua_pushnil(L);
        lua_pushnil(L);
    }

    return 2;
}

// VERIFY: 1b04086e auto
// OFFSET: 0x005DA900
static int32_t Script_SelectTradeSkill(lua_State* L) {
    if (!lua_isnumber(L, 1)) {
        luaL_error(L, "Usage: SelectTradeSkill(index)");
        return 0;
    }

    uint32_t index = static_cast<uint32_t>(lua_tonumber(L, 1)) - 1;

    if (index < CGTradeSkillInfo::m_numDisplayEntries) {
        CGTradeSkillInfo::m_selectedSkill = CGTradeSkillInfo::m_displayList.m_data[index]->spellID;

        if (CGTradeSkillInfo::m_selectedSkill > 0) {
            return 0;
        }
    }

    CGTradeSkillInfo::m_selectedSkill = 0;
    return 0;
}

// VERIFY: 01f23c2c auto
// OFFSET: 0x005DA970
static int32_t Script_GetTradeSkillSelectionIndex(lua_State* L) {
    lua_pushnumber(L, CGTradeSkillInfo::GetSelectionIndex() + 1);
    return 1;
}

// VERIFY: 15ddefb1 auto
// OFFSET: 0x005DA9A0
static int32_t Script_GetTradeSkillCooldown(lua_State* L) {
    if (!lua_isnumber(L, 1)) {
        luaL_error(L, "Usage: GetTradeSkillCooldown(index)");
        return 0;
    }

    uint32_t index = static_cast<uint32_t>(lua_tonumber(L, 1)) - 1;
    TradeSkillInfo* info;
    uint32_t duration;
    uint32_t start;
    uint32_t enable;

    if (index < CGTradeSkillInfo::m_numDisplayEntries && (info = CGTradeSkillInfo::m_displayList.m_data[index]) && info->spellID > 0 && Spell_C_GetSpellCooldown(info->spellID, 0, &duration, &start, &enable)) {
        uint32_t remaining = start + duration - OsGetAsyncTimeMs();
        lua_pushnumber(L, remaining * 0.001);
        return 1;
    }

    lua_pushnil(L);
    return 1;
}

// VERIFY: 3ff43b67 manual
// OFFSET: 0x005DAA70
static int32_t Script_GetTradeSkillSubClasses(lua_State* L) {
    uint32_t count = CGTradeSkillInfo::m_numSubClasses;

    for (uint32_t i = 0; i < count; i++) {
        TradeSkillSubClassInfo* subClass = i < CGTradeSkillInfo::m_numSubClasses ? CGTradeSkillInfo::m_subClassList.m_data[i] : nullptr;

        if (subClass->itemClass == ITEM_CLASS::ITEM_CLASS_NONE && subClass->itemSubClass == -1) {
            SkillLineRec* skillLine = g_skillLineDB.GetRecord(CGTradeSkillInfo::m_skillLineID);

            if (skillLine) {
                lua_pushstring(L, skillLine->m_alternateVerb);
            } else {
                lua_pushnil(L);
            }

            continue;
        }

        for (int32_t j = 0; j < g_itemSubClassDB.GetNumRecords(); j++) {
            ItemSubClassRec* rec = g_itemSubClassDB.GetRecordByIndex(j);

            if (rec->m_classID == subClass->itemClass && rec->m_subClassID == subClass->itemSubClass) {
                if (rec->m_verboseName_lang && *rec->m_verboseName_lang) {
                    lua_pushstring(L, rec->m_verboseName_lang);
                } else {
                    lua_pushstring(L, rec->m_displayName_lang);
                }

                break;
            }
        }
    }

    return count;
}

// VERIFY: 0f2e6dd9 manual
// OFFSET: 0x005DAB70
static int32_t Script_GetFirstTradeSkill(lua_State* L) {
    for (uint32_t i = 0; i < static_cast<uint32_t>(CGTradeSkillInfo::m_filteredSkills); i++) {
        TradeSkillInfo* info;

        if (i < CGTradeSkillInfo::m_numDisplayEntries && (info = CGTradeSkillInfo::m_displayList.m_data[i]) && info->spellID > 0) {
            lua_pushnumber(L, i + 1);
            return 1;
        }
    }

    lua_pushnumber(L, 0.0);
    return 1;
}

// VERIFY: 84674611 auto
// OFFSET: 0x005DAC00
static int32_t Script_DoTradeSkill(lua_State* L) {
    if (!lua_isnumber(L, 1)) {
        luaL_error(L, "Usage: DoTradeSkill(index [, repeat])");
        return 0;
    }

    uint32_t index = static_cast<uint32_t>(lua_tonumber(L, 1)) - 1;
    uint32_t times = 1;

    if (lua_isnumber(L, 2)) {
        times = static_cast<uint32_t>(lua_tonumber(L, 2));
    }

    if (index < CGTradeSkillInfo::m_numDisplayEntries) {
        TradeSkillInfo* info = CGTradeSkillInfo::m_displayList.m_data[index];

        if (info) {
            uint32_t available = info->numAvailable;

            if (available != 0xFFFFFFFF && times >= available) {
                times = info->numAvailable;
            }

            if (CGTradeSkillInfo::m_recastSpellID == info->spellID || Spell_C::CastSpell(info->spellID, nullptr, WOWGUID{ 0 }, false)) {
                CGTradeSkillInfo::DoTradeSkill(info->spellID, times);
            }
        }
    }

    return 0;
}

// VERIFY: 7c0942ae manual
// OFFSET: 0x005DB2A0
static int32_t Script_GetTradeSkillInfo(lua_State* L) {
    if (!lua_isnumber(L, 1)) {
        luaL_error(L, "Usage: GetTradeSkillInfo(index)");
        return 0;
    }

    uint32_t index = static_cast<uint32_t>(lua_tonumber(L, 1)) - 1;
    TradeSkillInfo* info;

    if (index < CGTradeSkillInfo::m_numDisplayEntries && (info = CGTradeSkillInfo::m_displayList.m_data[index])) {
        if (info->spellID == -1) {
            bool skillHeader = info->itemClass == ITEM_CLASS::ITEM_CLASS_NONE && info->itemSubClass == -1;
            ItemSubClassRec* rec = nullptr;

            if (!skillHeader) {
                for (int32_t i = 0; i < g_itemSubClassDB.GetNumRecords(); i++) {
                    ItemSubClassRec* subClass = g_itemSubClassDB.GetRecordByIndex(i);

                    if (subClass->m_classID == info->itemClass && subClass->m_subClassID == info->itemSubClass) {
                        rec = subClass;
                        break;
                    }
                }
            }

            if (skillHeader || rec) {
                if (skillHeader) {
                    SkillLineRec* skillLine = g_skillLineDB.GetRecord(CGTradeSkillInfo::m_skillLineID);

                    if (skillLine) {
                        lua_pushstring(L, skillLine->m_alternateVerb);
                    } else {
                        lua_pushnil(L);
                    }
                } else {
                    lua_pushstring(L, rec->m_verboseName_lang && *rec->m_verboseName_lang ? rec->m_verboseName_lang : rec->m_displayName_lang);
                }

                lua_pushstring(L, "header");
                lua_pushnumber(L, 0.0);

                if (CGTradeSkillInfo::IsCollapsedHeader(index)) {
                    lua_pushnil(L);
                } else {
                    lua_pushnumber(L, 1.0);
                }

                lua_pushnil(L);
                return 5;
            }
        } else {
            SpellRec spell;

            if (g_spellDB.GetRecord(info->spellID, &spell)) {
                lua_pushstring(L, spell.m_name_lang);
                lua_pushstring(L, s_difficultyNames[info->difficulty]);
                lua_pushnumber(L, info->numAvailable);
                lua_pushnil(L);

                SkillLineRec* skillLine;

                if (spell.m_effect[0] == SPELL_EFFECT_CREATE_ITEM || spell.m_effect[0] == SPELL_EFFECT_CREATE_ITEM_2 || spell.m_effect[0] == SPELL_EFFECT_CREATE_RANDOM_ITEM || !(skillLine = g_skillLineDB.GetRecord(CGTradeSkillInfo::m_skillLineID))) {
                    lua_pushnil(L);
                } else {
                    lua_pushstring(L, skillLine->m_alternateVerb);
                }

                return 5;
            }
        }
    }

    lua_pushnil(L);
    lua_pushnil(L);
    lua_pushnumber(L, 0.0);
    lua_pushnil(L);
    lua_pushnil(L);
    return 5;
}

// VERIFY: 5c82d036 auto
// OFFSET: 0x005DB550
static int32_t Script_GetTradeSkillIcon(lua_State* L) {
    if (!lua_isnumber(L, 1)) {
        luaL_error(L, "Usage: GetTradeSkillIcon(index)");
        return 0;
    }

    uint32_t index = static_cast<uint32_t>(lua_tonumber(L, 1)) - 1;
    TradeSkillInfo* info;

    if (index < CGTradeSkillInfo::m_numDisplayEntries && (info = CGTradeSkillInfo::m_displayList.m_data[index])) {
        SpellRec spell;

        if (g_spellDB.GetRecord(info->spellID, &spell)) {
            if ((spell.m_effect[0] == SPELL_EFFECT_CREATE_ITEM || spell.m_effect[0] == SPELL_EFFECT_CREATE_ITEM_2 || spell.m_effect[0] == SPELL_EFFECT_CREATE_RANDOM_ITEM) && spell.m_effectItemType[0]) {
                ItemRec* item = g_itemDB.GetRecord(spell.m_effectItemType[0]);

                if (item) {
                    char texture[260];
                    CGItem_C::GetInventoryArtPath(texture, sizeof(texture), item->m_displayInfoID);
                    lua_pushstring(L, texture);
                    return 1;
                }
            } else {
                SpellIconRec* icon = g_spellIconDB.GetRecord(spell.m_spellIconID);

                if (icon) {
                    lua_pushstring(L, icon->m_textureFilename);
                    return 1;
                }
            }
        }
    }

    lua_pushnil(L);
    return 1;
}

// VERIFY: dbf6e832 auto
// OFFSET: 0x005DB6E0
static int32_t Script_GetTradeSkillNumMade(lua_State* L) {
    if (!lua_isnumber(L, 1)) {
        luaL_error(L, "Usage: GetTradeSkillNumMade(index)");
        return 0;
    }

    uint32_t index = static_cast<uint32_t>(lua_tonumber(L, 1)) - 1;
    TradeSkillInfo* info;

    if (index < CGTradeSkillInfo::m_numDisplayEntries && (info = CGTradeSkillInfo::m_displayList.m_data[index])) {
        SpellRec spell;

        if (g_spellDB.GetRecord(info->spellID, &spell)) {
            int32_t minMade;
            int32_t maxMade;
            Spell_C_GetMinMaxPoints(&spell, 0, &minMade, &maxMade, 0, 0, 0, 0);

            if (minMade < 1) {
                minMade = 1;
            }

            if (maxMade < 1) {
                maxMade = 1;
            }

            lua_pushnumber(L, minMade);
            lua_pushnumber(L, maxMade);
            return 2;
        }
    }

    lua_pushnumber(L, 1.0);
    lua_pushnumber(L, 1.0);
    return 2;
}

// VERIFY: c6337250 manual
// OFFSET: 0x005DB810
static int32_t Script_GetTradeSkillLine(lua_State* L) {
    SkillLineRec* skillLine = g_skillLineDB.GetRecord(CGTradeSkillInfo::m_skillLineID);

    if (!skillLine) {
        lua_pushstring(L, "UNKNOWN");
        lua_pushnumber(L, 0.0);
        lua_pushnumber(L, 0.0);
        return 3;
    }

    lua_pushstring(L, skillLine->m_displayName_lang);
    CGPlayer_C* player = ClntObjMgrGetActivePlayerObj();
    int32_t rank;

    if (player && CGTradeSkillInfo::m_playerGuid == player->m_obj->m_guid) {
        rank = player->GetSkillValue(player->GetSkillIndex(CGTradeSkillInfo::m_skillLineID));
    } else {
        rank = CGTradeSkillInfo::m_skillRank;
    }

    lua_pushnumber(L, rank);
    lua_pushnumber(L, CGTradeSkillInfo::GetSkillMaxRank());
    return 3;
}

// VERIFY: aadc4baa auto
// OFFSET: 0x005DB920
static int32_t Script_GetTradeSkillRecipeLink(lua_State* L) {
    if (!lua_isnumber(L, 1)) {
        luaL_error(L, "Usage: GetTradeSkillRecipeLink(index)");
        return 0;
    }

    uint32_t index = static_cast<uint32_t>(lua_tonumber(L, 1)) - 1;

    if (index >= CGTradeSkillInfo::m_numDisplayEntries) {
        return 0;
    }

    TradeSkillInfo* info = CGTradeSkillInfo::m_displayList.m_data[index];

    if (!info) {
        return 0;
    }

    SpellRec spell;

    if (!g_spellDB.GetRecord(info->spellID, &spell) || !(spell.m_attributes & SPELL_ATTR0::SPELL_ATTR0_IS_TRADESKILL)) {
        return 0;
    }

    WOWGUID guid = ClntObjMgrGetActivePlayer();
    SkillLineRec* skillLine = CGTradeSkillInfo::GetSkillLineRec(info->spellID, guid);
    char link[1024];

    if (skillLine) {
        SStrPrintf(link, sizeof(link), "|cffffd000|Henchant:%d|h[%s: %s]|h|r", spell.m_ID, skillLine->m_displayName_lang, spell.m_name_lang);
    } else {
        SStrPrintf(link, sizeof(link), "|cffffd000|Henchant:%d|h[%s]|h|r", spell.m_ID, spell.m_name_lang);
    }

    lua_pushstring(L, link);
    return 1;
}

// VERIFY: 50491ff5 auto
// OFFSET: 0x005DBA70
static int32_t Script_GetTradeSkillItemLink(lua_State* L) {
    if (!lua_isnumber(L, 1)) {
        luaL_error(L, "Usage: GetTradeSkillItemLink(index)");
        return 0;
    }

    uint32_t index = static_cast<uint32_t>(lua_tonumber(L, 1)) - 1;

    if (index >= CGTradeSkillInfo::m_numDisplayEntries) {
        return 0;
    }

    TradeSkillInfo* info = CGTradeSkillInfo::m_displayList.m_data[index];

    if (!info) {
        return 0;
    }

    SpellRec spell;

    if (!g_spellDB.GetRecord(info->spellID, &spell)) {
        return 0;
    }

    const char* link;
    char buffer[1024];
    ItemStats_C* stats;

    if (spell.m_effect[0] == SPELL_EFFECT_CREATE_ITEM || spell.m_effect[0] == SPELL_EFFECT_CREATE_ITEM_2 || spell.m_effect[0] == SPELL_EFFECT_CREATE_RANDOM_ITEM) {
        int32_t itemId = spell.m_effectItemType[0];
        WOWGUID none = WOWGUID();

        if ((stats = g_itemDBCache.GetRecord(itemId, none, nullptr, nullptr, false))) {
            link = CGTooltip::GetItemHyperlinkString(itemId, stats->m_quality, 0, 0, 0);
            lua_pushstring(L, link);
            return 1;
        }
    }

    SStrPrintf(buffer, sizeof(buffer), "|cffffd000|Henchant:%d|h[%s]|h|r", spell.m_ID, spell.m_name_lang);
    link = buffer;
    lua_pushstring(L, link);
    return 1;
}

// VERIFY: 32109739 manual
// OFFSET: 0x005DBBA0
static int32_t Script_GetTradeSkillNumReagents(lua_State* L) {
    if (!lua_isnumber(L, 1)) {
        luaL_error(L, "Usage: GetTradeSkillNumReagents(index)");
        return 0;
    }

    uint32_t index = static_cast<uint32_t>(lua_tonumber(L, 1)) - 1;
    int32_t count = 0;

    if (index < CGTradeSkillInfo::m_numDisplayEntries) {
        TradeSkillInfo* info = CGTradeSkillInfo::m_displayList.m_data[index];

        if (info) {
            SpellRec spell;

            if (g_spellDB.GetRecord(info->spellID, &spell)) {
                for (uint32_t i = 0; i < NUM_SPELL_REAGENTS; i++) {
                    if (spell.m_reagent[i]) {
                        count++;
                    }
                }
            }
        }
    }

    lua_pushnumber(L, count);
    return 1;
}

// VERIFY: 56eb94ae manual
// OFFSET: 0x005DBCC0
static int32_t Script_GetTradeSkillReagentItemLink(lua_State* L) {
    if (!lua_isnumber(L, 1) || !lua_isnumber(L, 2)) {
        luaL_error(L, "Usage: GetTradeReagentSkillItemLink(index, reagentIndex)");
        return 0;
    }

    uint32_t index = static_cast<uint32_t>(lua_tonumber(L, 1)) - 1;
    int32_t reagentIndex = static_cast<int32_t>(lua_tonumber(L, 2));
    TradeSkillInfo* info;

    if (index < CGTradeSkillInfo::m_numDisplayEntries && (info = CGTradeSkillInfo::m_displayList.m_data[index])) {
        SpellRec spell;

        if (g_spellDB.GetRecord(info->spellID, &spell)) {
            int32_t count = 0;

            for (uint32_t i = 0; i < NUM_SPELL_REAGENTS; i++) {
                int32_t itemId = spell.m_reagent[i];

                if (!itemId || ++count != reagentIndex) {
                    continue;
                }

                WOWGUID none = WOWGUID();
                ItemStats_C* stats = g_itemDBCache.GetRecord(itemId, none, nullptr, nullptr, false);

                if (stats) {
                    lua_pushstring(L, CGTooltip::GetItemHyperlinkString(itemId, stats->m_quality, 0, 0, 0));
                    return 1;
                }
            }
        }
    }

    lua_pushnil(L);
    return 1;
}

// VERIFY: 981c3ee2 auto
// OFFSET: 0x005DBE10
static int32_t Script_GetTradeSkillDescription(lua_State* L) {
    if (!lua_isnumber(L, 1)) {
        luaL_error(L, "Usage: GetTradeSkillDescription(index)");
        return 0;
    }

    uint32_t index = static_cast<uint32_t>(lua_tonumber(L, 1)) - 1;

    if (index < CGTradeSkillInfo::m_numDisplayEntries) {
        TradeSkillInfo* info = CGTradeSkillInfo::m_displayList.m_data[index];

        if (info) {
            SpellRec spell;

            if (g_spellDB.GetRecord(info->spellID, &spell) && spell.m_description_lang && *spell.m_description_lang) {
                char description[1024];
                SpellParserParseText(&spell, description, sizeof(description), 0, 0, 0, 0, 1, 0);
                lua_pushstring(L, description);
                return 1;
            }
        }
    }

    lua_pushnil(L);
    return 1;
}

// VERIFY: 9fc2d9e5 manual
// OFFSET: 0x005DBF10
static int32_t Script_GetTradeSkillInvSlots(lua_State* L) {
    int32_t count = 0;
    TradeSkillSubClassInfo* subClass;
    uint32_t mask;

    if (CGTradeSkillInfo::m_subClassFilterIndex < CGTradeSkillInfo::m_numSubClasses && (subClass = CGTradeSkillInfo::m_subClassList.m_data[CGTradeSkillInfo::m_subClassFilterIndex])) {
        mask = subClass->invTypeMask;
    } else {
        mask = 0xFFFFFFFF;
    }

    mask &= CGTradeSkillInfo::m_invSlots;

    for (uint32_t i = 0; i < 27; i++) {
        if ((1 << i) & mask) {
            lua_pushstring(L, FrameScript_GetText(s_invSlotTokens[i], -1, GENDER_NOT_APPLICABLE));
            count++;
        }
    }

    return count;
}

// VERIFY: f80437a8 auto
// OFFSET: 0x005DBF90
static int32_t Script_GetTradeSkillInvSlotFilter(lua_State* L) {
    if (!lua_isnumber(L, 1)) {
        luaL_error(L, "Usage: GetTradeSkillInvSlotFilter(index)");
        return 0;
    }

    uint32_t filter = CGTradeSkillInfo::m_invTypeFilter;
    int32_t index = static_cast<int32_t>(lua_tonumber(L, 1)) - 1;

    if (index < 0) {
        if (CGTradeSkillInfo::m_invTypeFilter == 0xFFFFFFFF) {
            lua_pushnumber(L, 1.0);
        } else {
            lua_pushnil(L);
        }

        return 1;
    }

    if (CGTradeSkillInfo::m_invTypeFilter == 0xFFFFFFFF) {
        lua_pushnil(L);
        return 1;
    }

    uint32_t slots = CGTradeSkillInfo::GetInvSlotFilter();
    int32_t count = 0;
    uint32_t slot = 0;

    while (true) {
        if ((1 << slot) & slots) {
            if (count == index) {
                break;
            }

            count++;
        }

        if (++slot >= 27) {
            luaL_error(L, "Bad inv type in GetTradeSkillInvSlotFilter");
            return 0;
        }
    }

    if ((1 << slot) & filter) {
        lua_pushnumber(L, 1.0);
    } else {
        lua_pushnil(L);
    }

    return 1;
}

// VERIFY: abba7b34 auto
// OFFSET: 0x005DC0B0
static int32_t Script_GetTradeSkillListLink(lua_State* L) {
    char link[256];

    if (CGTradeSkillInfo::GetTradeSkillListLink(CGTradeSkillInfo::m_spellID, link, sizeof(link))) {
        lua_pushstring(L, link);
    } else {
        lua_pushnil(L);
    }

    return 1;
}

// VERIFY: b52a6ab1 auto
// OFFSET: 0x005DD070
static int32_t Script_SetTradeSkillItemNameFilter(lua_State* L) {
    CGTradeSkillInfo::SetItemNameFilter(lua_tostring(L, 1));
    return 0;
}

// VERIFY: 6022a2ad auto
// OFFSET: 0x005DD090
static int32_t Script_SetTradeSkillItemLevelFilter(lua_State* L) {
    if (!lua_isnumber(L, 1) || !lua_isnumber(L, 2)) {
        luaL_error(L, "Usage: SetTradeSkillItemLevelFilter(minLevel, maxLevel)");
        return 0;
    }

    int32_t maxLevel = lua_tointeger(L, 2);
    int32_t minLevel = lua_tointeger(L, 1);
    CGTradeSkillInfo::SetItemLevelFilter(minLevel, maxLevel);
    return 0;
}

// VERIFY: 58bc80f5 auto
// OFFSET: 0x005DD0F0
static int32_t Script_SetTradeSkillSubClassFilter(lua_State* L) {
    if (!lua_isstring(L, 1)) {
        luaL_error(L, "Usage: SetTradeSkillSubClassFilter(index [, on\\off, exclusive])");
        return 0;
    }

    int32_t index = static_cast<int32_t>(lua_tonumber(L, 1)) - 1;

    if (index < 0) {
        CGTradeSkillInfo::m_subClassFilter = 0xFFFFFFFF;
        CGTradeSkillInfo::m_subClassFilterIndex = 0xFFFFFFFF;
        CGTradeSkillInfo::SetInvTypeFilter(1);
        FrameScript_SignalEvent(SCRIPT_EVENT_TRADE_SKILL_UPDATE, nullptr);
        return 0;
    }

    if (static_cast<uint32_t>(index) >= CGTradeSkillInfo::m_numSubClasses) {
        luaL_error(L, "Bad sub class in SetTradeSkillSubClassFilter");
        return 0;
    }

    if (!lua_isnumber(L, 2)) {
        luaL_error(L, "Missing on//off parameter in SetTradeSkillSubClassFilter");
        return 0;
    }

    uint32_t filter = CGTradeSkillInfo::m_subClassFilter;

    if (!static_cast<int32_t>(lua_tonumber(L, 2))) {
        CGTradeSkillInfo::SetSubClassFilter(filter & ~(1 << index), index);
    } else if (lua_isnumber(L, 3) && static_cast<int32_t>(lua_tonumber(L, 3))) {
        CGTradeSkillInfo::SetSubClassFilter(1 << index, index);
    } else {
        CGTradeSkillInfo::SetSubClassFilter(filter | (1 << index), index);
    }

    return 0;
}

// VERIFY: f0baba28 manual
// OFFSET: 0x005DD230
static int32_t Script_SetTradeSkillInvSlotFilter(lua_State* L) {
    if (!lua_isstring(L, 1)) {
        luaL_error(L, "Usage: SetTradeSkillInvSlotFilter(index [, on\\off, exclusive])");
    }

    int32_t index = static_cast<int32_t>(lua_tonumber(L, 1)) - 1;

    if (index < 0) {
        CGTradeSkillInfo::m_invTypeFilter = 0xFFFFFFFF;
        CGTradeSkillInfo::SetInvTypeFilter(1);
        FrameScript_SignalEvent(SCRIPT_EVENT_TRADE_SKILL_UPDATE, nullptr);
        return 0;
    }

    TradeSkillSubClassInfo* subClass;
    uint32_t mask;

    if (CGTradeSkillInfo::m_subClassFilterIndex < CGTradeSkillInfo::m_numSubClasses && (subClass = CGTradeSkillInfo::m_subClassList.m_data[CGTradeSkillInfo::m_subClassFilterIndex])) {
        mask = subClass->invTypeMask;
    } else {
        mask = 0xFFFFFFFF;
    }

    int32_t count = 0;
    uint32_t slot = 0;

    while (true) {
        if ((1 << slot) & mask & CGTradeSkillInfo::m_invSlots) {
            if (count == index) {
                break;
            }

            count++;
        }

        if (++slot >= 27) {
            luaL_error(L, "Bad inv slot in SetTradeSkillInvSlotFilter");
        }
    }

    if (!lua_isnumber(L, 2)) {
        luaL_error(L, "Missing on//off parameter in SetTradeSkillInvSlotFilter");
    }

    uint32_t filter = CGTradeSkillInfo::m_invTypeFilter;

    if (!lua_tonumber(L, 2)) {
        CGTradeSkillInfo::m_invTypeFilter = filter & ~(1 << slot);
    } else if (lua_isnumber(L, 3) && lua_tonumber(L, 3)) {
        CGTradeSkillInfo::SetInvSlotFilter(1 << slot);
        return 0;
    } else {
        CGTradeSkillInfo::m_invTypeFilter = filter | (1 << slot);
    }

    CGTradeSkillInfo::SetInvTypeFilter(1);
    FrameScript_SignalEvent(SCRIPT_EVENT_TRADE_SKILL_UPDATE, nullptr);
    return 0;
}

// VERIFY: 049a4657 auto
// OFFSET: 0x005DD3E0
static int32_t Script_TradeSkillOnlyShowMakeable(lua_State* L) {
    int32_t value = StringToBOOL(L, 1, 1);

    if (value != CGTradeSkillInfo::m_showOnlyMakeable) {
        CGTradeSkillInfo::m_showOnlyMakeable = value;
        CGTradeSkillInfo::SetInvTypeFilter(1);
        FrameScript_SignalEvent(SCRIPT_EVENT_TRADE_SKILL_UPDATE, nullptr);
    }

    return 0;
}

// VERIFY: eead00f2 auto
// OFFSET: 0x005DD420
static int32_t Script_TradeSkillOnlyShowSkillUps(lua_State* L) {
    int32_t value = StringToBOOL(L, 1, 1);

    if (value != CGTradeSkillInfo::m_showOnlySkillUps) {
        CGTradeSkillInfo::m_showOnlySkillUps = value;
        CGTradeSkillInfo::SetInvTypeFilter(1);
        FrameScript_SignalEvent(SCRIPT_EVENT_TRADE_SKILL_UPDATE, nullptr);
    }

    return 0;
}

// VERIFY: c74e0f4e auto
// OFFSET: 0x005DD460
static int32_t Script_CollapseTradeSkillSubClass(lua_State* L) {
    if (!lua_isnumber(L, 1)) {
        luaL_error(L, "Usage: CollapseTradeSkillSubClass(index)");
        return 0;
    }

    int32_t index = static_cast<int32_t>(lua_tonumber(L, 1)) - 1;

    if (index >= 0) {
        int32_t subClass = CGTradeSkillInfo::GetSubClassIndexFromSkill(index);

        if (subClass < 0) {
            luaL_error(L, "Bad sub class in CollapseTradeSkillSubClass");
            return 0;
        }

        CGTradeSkillInfo::m_collapseFilter &= ~(1 << subClass);
    } else {
        CGTradeSkillInfo::m_collapseFilter = 0;
    }

    CGTradeSkillInfo::SetInvTypeFilter(1);
    FrameScript_SignalEvent(SCRIPT_EVENT_TRADE_SKILL_UPDATE, nullptr);
    return 0;
}

// VERIFY: 2ef40ac1 auto
// OFFSET: 0x005DD500
static int32_t Script_ExpandTradeSkillSubClass(lua_State* L) {
    if (!lua_isnumber(L, 1)) {
        luaL_error(L, "Usage: ExpandTradeSkillSubClass(index)");
        return 0;
    }

    int32_t index = static_cast<int32_t>(lua_tonumber(L, 1)) - 1;

    if (index >= 0) {
        int32_t subClass = CGTradeSkillInfo::GetSubClassIndexFromSkill(index);

        if (subClass < 0) {
            luaL_error(L, "Bad skill line in ExpandTradeSkillSubClass");
            return 0;
        }

        CGTradeSkillInfo::m_collapseFilter |= 1 << subClass;
    } else {
        CGTradeSkillInfo::m_collapseFilter = 0xFFFFFFFF;
    }

    CGTradeSkillInfo::SetInvTypeFilter(1);
    FrameScript_SignalEvent(SCRIPT_EVENT_TRADE_SKILL_UPDATE, nullptr);
    return 0;
}

// VERIFY: 89248ba3 auto
// OFFSET: 0x005DE100
static void TradeSkillItemCallback(int32_t id, const WOWGUID& guid, void* param, bool success) {
    if (success) {
        CGTradeSkillInfo::RefreshList(0);
    }
}

// VERIFY: 54980266 manual
// OFFSET: 0x005DE400
static int32_t Script_GetTradeSkillReagentInfo(lua_State* L) {
    if (!lua_isnumber(L, 1) || !lua_isnumber(L, 2)) {
        luaL_error(L, "Usage: GetTradeSkillReagentInfo(index, reagentIndex)");
        return 0;
    }

    uint32_t index = static_cast<uint32_t>(lua_tonumber(L, 1)) - 1;
    int32_t reagentIndex = static_cast<int32_t>(lua_tonumber(L, 2));
    TradeSkillInfo* info;

    if (index < CGTradeSkillInfo::m_numDisplayEntries && (info = CGTradeSkillInfo::m_displayList.m_data[index])) {
        SpellRec spell;

        if (g_spellDB.GetRecord(info->spellID, &spell)) {
            int32_t count = 0;

            for (uint32_t i = 0; i < NUM_SPELL_REAGENTS; i++) {
                if (!spell.m_reagent[i] || ++count != reagentIndex) {
                    continue;
                }

                int32_t itemId = spell.m_reagent[i];
                WOWGUID requester;
                requester.m_guid = static_cast<uint64_t>(static_cast<int64_t>(info->spellID)) | WOWGUID_SPELL_QUERY_TAG;
                ItemStats_C* stats = g_itemDBCache.GetRecord(itemId, requester, TradeSkillItemCallback, nullptr, false);

                if (stats) {
                    lua_pushstring(L, stats->GetName(0));
                    char texture[260];
                    CGItem_C::GetInventoryArtPath(texture, sizeof(texture), stats->m_displayId);
                    lua_pushstring(L, texture);
                } else {
                    lua_pushnil(L);
                    lua_pushnil(L);
                }

                lua_pushnumber(L, spell.m_reagentCount[i]);
                CGPlayer_C* player = ClntObjMgrGetActivePlayerObj();
                lua_pushnumber(L, player ? player->m_bag.GetItemTypeCount(itemId, BAG_SEARCH_NONE) : 0.0);
                return 4;
            }
        }
    }

    lua_pushnil(L);
    lua_pushnil(L);
    lua_pushnil(L);
    lua_pushnil(L);
    return 4;
}

// VERIFY: db33e997 manual
// OFFSET: 0x005DE620
static int32_t Script_GetTradeSkillTools(lua_State* L) {
    if (!lua_isnumber(L, 1)) {
        luaL_error(L, "Usage: GetTradeSkillTools(index)");
        return 0;
    }

    int32_t count = 0;
    uint32_t index = static_cast<uint32_t>(lua_tonumber(L, 1)) - 1;
    TradeSkillInfo* info = index < CGTradeSkillInfo::m_numDisplayEntries ? CGTradeSkillInfo::m_displayList.m_data[index] : nullptr;
    CGPlayer_C* player = ClntObjMgrGetActivePlayerObj();

    if (!info || !player) {
        return 0;
    }

    SpellRec spell;

    if (g_spellDB.GetRecord(info->spellID, &spell)) {
        if (spell.m_requiresSpellFocus) {
            SpellFocusObjectRec* focus = g_spellFocusObjectDB.GetRecord(spell.m_requiresSpellFocus);

            if (focus) {
                lua_checkstack(L, 2);
                lua_pushstring(L, focus->m_name_lang);
                lua_pushnumber(L, 1.0);
                count = 1;
            }
        }

        if (spell.m_requiredAreasID > 0) {
            AreaGroupRec* group = g_areaGroupDB.GetRecord(spell.m_requiredAreasID);

            if (group) {
                AreaTableRec* area = g_areaTableDB.GetRecord(group->m_areaID[0]);

                if (area) {
                    lua_checkstack(L, 2);
                    lua_pushstring(L, area->m_AreaName_lang);
                    lua_pushnumber(L, 1.0);
                    count++;
                }
            }
        }

        for (uint32_t i = 0; i < 2; i++) {
            if (!spell.m_totem[i]) {
                continue;
            }

            WOWGUID requester;
            requester.m_guid = static_cast<uint64_t>(static_cast<int64_t>(info->spellID)) | WOWGUID_SPELL_QUERY_TAG;
            ItemStats_C* stats = g_itemDBCache.GetRecord(spell.m_totem[i], requester, TradeSkillItemCallback, nullptr, false);

            if (stats) {
                lua_checkstack(L, 2);
                lua_pushstring(L, stats->m_name[0]);

                if (player->m_bag.FindItemOfType(spell.m_totem[i], BAG_SEARCH_NONE)) {
                    lua_pushnumber(L, 1.0);
                } else {
                    lua_pushnil(L);
                }

                count++;
            }
        }

        for (uint32_t i = 0; i < 2; i++) {
            TotemCategoryRec* category;

            if (spell.m_requiredTotemCategoryID[i] && (category = g_totemCategoryDB.GetRecord(spell.m_requiredTotemCategoryID[i]))) {
                lua_checkstack(L, 2);
                lua_pushstring(L, category->m_name);

                if (player->m_bag.FindTotemCategory(spell.m_requiredTotemCategoryID[i], BAG_SEARCH_NONE)) {
                    lua_pushnumber(L, 1.0);
                } else {
                    lua_pushnil(L);
                }

                count++;
            }
        }
    }

    return 2 * count;
}

// STATIC: 0x00AD0E80
static FrameScript_Method s_ScriptFunctions[] = {
    { "CloseTradeSkill", &Script_CloseTradeSkill },
    { "GetNumTradeSkills", &Script_GetNumTradeSkills },
    { "GetTradeSkillInfo", &Script_GetTradeSkillInfo },
    { "SelectTradeSkill", &Script_SelectTradeSkill },
    { "GetTradeSkillSelectionIndex", &Script_GetTradeSkillSelectionIndex },
    { "GetTradeSkillCooldown", &Script_GetTradeSkillCooldown },
    { "GetTradeSkillIcon", &Script_GetTradeSkillIcon },
    { "GetTradeSkillNumMade", &Script_GetTradeSkillNumMade },
    { "GetTradeSkillLine", &Script_GetTradeSkillLine },
    { "GetTradeSkillItemLink", &Script_GetTradeSkillItemLink },
    { "SetTradeSkillItemNameFilter", &Script_SetTradeSkillItemNameFilter },
    { "GetTradeSkillItemNameFilter", &Script_GetTradeSkillItemNameFilter },
    { "SetTradeSkillItemLevelFilter", &Script_SetTradeSkillItemLevelFilter },
    { "GetTradeSkillItemLevelFilter", &Script_GetTradeSkillItemLevelFilter },
    { "GetTradeSkillNumReagents", &Script_GetTradeSkillNumReagents },
    { "GetTradeSkillReagentInfo", &Script_GetTradeSkillReagentInfo },
    { "GetTradeSkillReagentItemLink", &Script_GetTradeSkillReagentItemLink },
    { "GetTradeSkillTools", &Script_GetTradeSkillTools },
    { "GetTradeSkillDescription", &Script_GetTradeSkillDescription },
    { "GetTradeSkillSubClasses", &Script_GetTradeSkillSubClasses },
    { "GetTradeSkillInvSlots", &Script_GetTradeSkillInvSlots },
    { "SetTradeSkillSubClassFilter", &Script_SetTradeSkillSubClassFilter },
    { "GetTradeSkillSubClassFilter", &Script_GetTradeSkillSubClassFilter },
    { "SetTradeSkillInvSlotFilter", &Script_SetTradeSkillInvSlotFilter },
    { "GetTradeSkillInvSlotFilter", &Script_GetTradeSkillInvSlotFilter },
    { "TradeSkillOnlyShowMakeable", &Script_TradeSkillOnlyShowMakeable },
    { "TradeSkillOnlyShowSkillUps", &Script_TradeSkillOnlyShowSkillUps },
    { "CollapseTradeSkillSubClass", &Script_CollapseTradeSkillSubClass },
    { "ExpandTradeSkillSubClass", &Script_ExpandTradeSkillSubClass },
    { "GetFirstTradeSkill", &Script_GetFirstTradeSkill },
    { "GetTradeskillRepeatCount", &Script_GetTradeskillRepeatCount },
    { "DoTradeSkill", &Script_DoTradeSkill },
    { "GetTradeSkillRecipeLink", &Script_GetTradeSkillRecipeLink },
    { "StopTradeSkillRepeat", &Script_StopTradeSkillRepeat },
    { "GetTradeSkillListLink", &Script_GetTradeSkillListLink },
    { "IsTradeSkillLinked", &Script_IsTradeSkillLinked },
};

// VERIFY: c517a484 auto
// OFFSET: 0x005DA3A0
void TradeSkillRegisterScriptFunctions() {
    for (uint32_t i = 0; i < sizeof(s_ScriptFunctions) / sizeof(s_ScriptFunctions[0]); i++) {
        FrameScript_RegisterFunction(s_ScriptFunctions[i].name, s_ScriptFunctions[i].method);
    }
}

// VERIFY: 02805132 auto
// OFFSET: 0x005DA3D0
void TradeSkillUnregisterScriptFunctions() {
    for (uint32_t i = 0; i < sizeof(s_ScriptFunctions) / sizeof(s_ScriptFunctions[0]); i++) {
        FrameScript_UnregisterFunction(s_ScriptFunctions[i].name);
    }
}
