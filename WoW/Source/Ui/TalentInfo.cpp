#include "TalentInfo.h"
#include "WoW/Source/Object/ObjectClient/Unit_C.h"
#include "WoW/Source/ObjectMgrClient/ObjectMgrClient.h"
#include "WoW/Source/Ui/PetInfo.h"
#include <cstdlib>
#include "Engine/Source/Base/CDataStore.h"
#include "Engine/Source/FrameScript/FrameScript.h"
#include "WoW/Source/DB/DBClient/DBClient.h"
#include "WoW/Source/DB/Rec/TalentRec.h"
#include "WoW/Source/DB/Rec/TalentTabRec.h"
#include "WoW/Source/DB/Rec/CreatureFamilyRec.h"
#include "WoW/Source/DB/Rec/SpellRec.h"
#include "WoW/Source/Object/ObjectClient/Player_C.h"
#include "WoW/Source/Ui/Types.h"
#include "Engine/Source/lua-5.1/src/lua.h"
#include <cstdint>
#include "Engine/Source/FrameScript/FrameScript_Object.h"
#include "Engine/Source/FrameXML/LoadXML.h"
#include "Engine/Source/lua-5.1/src/lauxlib.h"
#include "WoW/Source/WowSvcs/WowSvcsClient/ClientServices.h"
#include "WoW/Source/DB/Rec/SpellIconRec.h"
#include "WoW/Source/Magic/MagicClient/Spell_C.h"
#include "WoW/Source/Net/Types.h"
#include "WoW/Source/UIUtil/Tooltip.h"

// STATIC: 0x00C21008
WOWGUID CGTalentInfo_Inspect::m_inspectTarget;

// STATIC: 0x00C20FF4
uint32_t CGTalentInfo::m_activeTalentGroup;

// STATIC: 0x00C21004
uint32_t CGTalentInfo_Inspect::m_activeTalentGroup;

// STATIC: 0x00C20FF8
uint32_t CGTalentInfo::m_numTalentGroups;

// STATIC: 0x00C21000
int32_t CGTalentInfo::m_petTalentTab;

// STATIC: 0x00C21018
TSFixedArray<TalentTabInfo*> CGTalentInfo::m_tabs;

// STATIC: 0x00C21024
TSFixedArray<TalentTabInfo*> CGTalentInfo::m_petTabs;

// STATIC: 0x00C21030
CGTalentGroup_C CGTalentInfo::m_talentGroups[MAX_TALENT_GROUPS];

// STATIC: 0x00C210D8
CGTalentGroup_C CGTalentInfo::m_petTalentGroup;

// STATIC: 0x00C20FF0
int32_t CGTalentInfo::m_tabsInitialized;

// STATIC: 0x00C20FFC
int32_t CGTalentInfo::m_unspentTalentPoints;

// STATIC: 0x00C21010
uint32_t CGTalentInfo_Inspect::m_numTalentGroups;

// STATIC: 0x00C21014
int32_t CGTalentInfo_Inspect::m_unspentTalentPoints;

// STATIC: 0x00C2112C
TSFixedArray<TalentTabInfo*> CGTalentInfo_Inspect::m_tabs;

// STATIC: 0x00C21138
CGTalentGroup_C CGTalentInfo_Inspect::m_talentGroups[MAX_TALENT_GROUPS];

// VERIFY: 05fa25fb auto
// OFFSET: 0x005C57C0
void CGTalentInfo_Inspect::EnterWorld() {
    CGTalentInfo_Inspect::m_inspectTarget = WOWGUID{ 0 };
}

// VERIFY: 1636395f manual
// OFFSET: 0x005C5BE0
int32_t CGTalentInfo::SumPreviewPointsSpent(int32_t pet) {
    int32_t total = 0;

    if (pet) {
        if (CGTalentInfo::m_petTalentTab && CGTalentInfo::m_petTabs.m_count) {
            for (uint32_t i = 0; i < CGTalentInfo::m_petTalentGroup.m_tabs.m_count; i++) {
                total += CGTalentInfo::m_petTalentGroup.m_tabs.m_data[i].m_previewPointsSpent;
            }
        }
    } else {
        for (uint32_t group = 0; group < CGTalentInfo::m_numTalentGroups; group++) {
            int32_t spent = 0;

            for (uint32_t i = 0; i < CGTalentInfo::m_talentGroups[group].m_tabs.m_count; i++) {
                spent += CGTalentInfo::m_talentGroups[group].m_tabs.m_data[i].m_previewPointsSpent;
            }

            total += spent;
        }
    }

    return total;
}

// VERIFY: b993cffb manual
// OFFSET: 0x005C70D0
void CGTalentInfo::RecalculatePreviewPoints(int32_t pet) {
    if (pet) {
        if (CGTalentInfo::m_petTalentTab && CGTalentInfo::m_petTabs.m_count) {
            CGTalentInfo::m_petTalentGroup.ResetAllPreviewTalentPoints();
        }
    } else {
        for (uint32_t group = 0; group < CGTalentInfo::m_numTalentGroups; group++) {
            CGTalentInfo::m_talentGroups[group].ResetAllPreviewTalentPoints();
        }
    }
}

// VERIFY: 9d9e1595 auto
// OFFSET: 0x005C57A0
uint32_t CGTalentInfo::GetActiveTalentGroup(int32_t pet) {
    return pet == 0 ? CGTalentInfo::m_activeTalentGroup : 0;
}

// VERIFY: 34afe472 auto
// OFFSET: 0x005C5B30
TalentGroupTab_C* CGTalentGroup_C::GetTabFromID(int32_t tabId) {
    for (uint32_t i = 0; i < this->m_tabs.m_count; i++) {
        if (this->m_tabs.m_data[i].m_tabId == tabId) {
            return &this->m_tabs.m_data[i];
        }
    }

    return nullptr;
}

// VERIFY: 624e530c manual
// OFFSET: 0x005C5F70
uint32_t CGTalentInfo::GetUnspentTalentPoints(uint32_t index, int32_t pet) {
    uint32_t count;

    if (pet) {
        if (!CGTalentInfo::m_petTalentTab || !CGTalentInfo::m_petTabs.m_count) {
            return 0;
        }

        count = 1;
    } else {
        count = CGTalentInfo::m_numTalentGroups;
    }

    if (index >= count) {
        return 0;
    }

    if (pet) {
        return CGTalentInfo::m_petTalentGroup.m_unspentPoints;
    }

    CGTalentGroup_C* group = &CGTalentInfo::m_talentGroups[index];
    return group ? group->m_unspentPoints : 0;
}

// VERIFY: 73a4e27f auto
// OFFSET: 0x005C5FC0
CGTalentGroup_C* CGTalentInfo::GetTalentGroup(uint32_t index, int32_t pet) {
    uint32_t count;

    if (pet) {
        if (!CGTalentInfo::m_petTalentTab || !CGTalentInfo::m_petTabs.m_count) {
            return nullptr;
        }

        count = 1;
    } else {
        count = CGTalentInfo::m_numTalentGroups;
    }

    if (index >= count) {
        return nullptr;
    }

    return pet ? &CGTalentInfo::m_petTalentGroup : &CGTalentInfo::m_talentGroups[index];
}

// VERIFY: 02243f68 manual
// OFFSET: 0x005C60C0
int32_t TalentInfoIsSpellKnown(int32_t spellId, BOOL isInspect, BOOL isPet) {
    if (isInspect) {
        return isPet == 0;
    }

    CGUnit_C* unit = static_cast<CGUnit_C*>(ClntObjMgrObjectPtr(ClntObjMgrGetActivePlayer(), TYPE_PLAYER, __FILE__, __LINE__));

    if (!unit) {
        return 0;
    }

    if (isPet) {
        unit = static_cast<CGUnit_C*>(ClntObjMgrObjectPtr(CGPetInfo::GetPet(0), TYPE_UNIT, __FILE__, __LINE__));

        if (!unit) {
            return 0;
        }
    }

    return unit->IsSpellKnown(spellId) || unit->IsSpellSuperceded(spellId);
}

// VERIFY: 7cbaa1c1 auto
// OFFSET: 0x005C5750
static int TierCompare(const void* a, const void* b) {
    TalentGroupTier_C* tier1 = *static_cast<TalentGroupTier_C* const*>(a);
    TalentGroupTier_C* tier2 = *static_cast<TalentGroupTier_C* const*>(b);
    STORM_ASSERT(tier1 && tier2);
    return tier1->m_tier - tier2->m_tier;
}

// VERIFY: 2584c2bc auto
// OFFSET: 0x005C5770
uint32_t CGTalentGroup_C::GetGlyph(uint32_t index) {
    // Out-of-range slots return the slot count.
    return index < NUM_GLYPH_SLOTS ? this->m_glyphs[index] : NUM_GLYPH_SLOTS;
}

// VERIFY: 577e032d auto
// OFFSET: 0x005C5790
void CGTalentInfo::LeaveWorld() {
    CGTalentInfo::m_tabsInitialized = 0;
    CGTalentInfo::m_petTalentTab = 0;
}

// VERIFY: 0d3d49d3 auto
// OFFSET: 0x005C57D0
uint32_t TalentInfoGetScriptGroupIndex(lua_State* L, int32_t index) {
    if (lua_isnumber(L, index)) {
        return lua_tointeger(L, index) - 1;
    }

    return CGTalentInfo::m_activeTalentGroup;
}

// VERIFY: 09a769af manual
// OFFSET: 0x005C5A20
BOOL CGTalentInfo::IsTalentAvailableForPet(CGUnit_C* pet, const TalentRec* talent) {
    if (!pet || !talent) {
        return 0;
    }

    CreatureFamilyRec* family = g_creatureFamilyDB.GetRecord(pet->GetCreatureFamily());

    if (!family) {
        return 0;
    }

    int32_t category = family->m_categoryEnumID;
    uint32_t word = 0;
    uint8_t bit = 0;

    if (category >= 0) {
        word = category / 32;

        if (word > 2) {
            return 0;
        }

        bit = category % 32;
    }

    for (uint32_t i = 0; !talent->m_categoryMask[i]; i++) {
        if (i + 1 >= 2) {
            return 1;
        }
    }

    return category < 0 || (talent->m_categoryMask[word] & (1 << bit)) != 0;
}

// VERIFY: 6d864da3 manual
// OFFSET: 0x005C5AC0
TalentGroupTier_C* TalentGroupTab_C::FindTier(int32_t tier) {
    int32_t low = 0;
    int32_t high = this->m_tiers.m_count - 1;

    while (low <= high) {
        uint32_t mid = static_cast<uint32_t>(low + high) >> 1;
        TalentGroupTier_C* entry = this->m_tiers.m_data[mid];

        if (entry) {
            if (entry->m_tier < tier) {
                low = mid + 1;
            } else if (entry->m_tier > tier) {
                high = mid - 1;
            } else {
                return entry;
            }
        }
    }

    return nullptr;
}

// VERIFY: af668ec5 auto
// OFFSET: 0x005C5B00
TalentGroupTab_C* CGTalentGroup_C::GetTab(uint32_t index) {
    return index < this->m_tabs.m_count ? &this->m_tabs.m_data[index] : nullptr;
}

// VERIFY: 70c6be1a auto
// OFFSET: 0x005C5B70
TalentGroupTab_C* CGTalentGroup_C::GetTabFromTalentID(int32_t talentId) {
    TalentRec* talent = g_talentDB.GetRecord(talentId);

    if (!talent) {
        return nullptr;
    }

    return this->GetTabFromID(talent->m_tabID);
}

// VERIFY: 9f0c24f3 auto
// OFFSET: 0x005C5C60
TalentTabInfo* CGTalentInfo::GetTab(uint32_t index, int32_t inspect, int32_t pet) {
    if (inspect) {
        if (!pet && index < CGTalentInfo_Inspect::m_tabs.m_count) {
            return CGTalentInfo_Inspect::m_tabs.m_data[index];
        }
    } else if (pet) {
        if (index < CGTalentInfo::m_petTabs.m_count) {
            return CGTalentInfo::m_petTabs.m_data[index];
        }
    } else if (index < CGTalentInfo::m_tabs.m_count) {
        return CGTalentInfo::m_tabs.m_data[index];
    }

    return nullptr;
}

// VERIFY: 9f151dec manual
// OFFSET: 0x005C6010
int32_t CGTalentInfo::GetPreviewPointsSpent(uint32_t group, int32_t pet) {
    CGTalentGroup_C* talentGroup = CGTalentInfo::GetTalentGroup(group, pet);

    if (!talentGroup) {
        return 0;
    }

    int32_t total = 0;

    for (uint32_t i = 0; i < talentGroup->m_tabs.m_count; i++) {
        total += talentGroup->m_tabs.m_data[i].m_previewPointsSpent;
    }

    return total;
}

// VERIFY: ccdc02e4 manual
// OFFSET: 0x005C6080
CGTalentGroup_C* TalentInfoGetTalentGroup(uint32_t index, int32_t inspect, int32_t pet) {
    if (!inspect) {
        return CGTalentInfo::GetTalentGroup(index, pet);
    }

    if (pet || index >= CGTalentInfo_Inspect::m_numTalentGroups) {
        return nullptr;
    }

    return &CGTalentInfo_Inspect::m_talentGroups[index];
}

// VERIFY: f000d43c manual
// OFFSET: 0x005C64D0
static void BuildTabInfo(CGPlayer_C* player, TSFixedArray<TalentTabInfo*>* tabs, int32_t family) {
    if (!tabs) {
        return;
    }

    int32_t petTalentType = -1;

    if (!player) {
        CreatureFamilyRec* familyRec = g_creatureFamilyDB.GetRecord(family);

        if (!familyRec) {
            return;
        }

        petTalentType = familyRec->m_petTalentType;

        if (petTalentType < 0) {
            return;
        }
    }

    uint32_t numTabs = g_talentTabDB.GetNumRecords();
    uint32_t count = 0;

    for (uint32_t i = 0; i < numTabs; i++) {
        TalentTabRec* tab = g_talentTabDB.GetRecordByIndex(i);

        if (player) {
            if (tab->m_raceMask) {
                if (!(tab->m_raceMask & (1 << (player->m_unit->raceID - 1)))) {
                    continue;
                }

                if (tab->m_classMask && !(tab->m_classMask & (1 << (player->m_unit->classId - 1)))) {
                    continue;
                }
            } else if (!tab->m_classMask || !(tab->m_classMask & (1 << (player->m_unit->classId - 1)))) {
                continue;
            }
        } else if (!tab->m_categoryEnumID || petTalentType < 0 || !(tab->m_categoryEnumID & (1 << petTalentType))) {
            continue;
        }

        count++;
    }

    for (uint32_t i = 0; i < tabs->m_count; i++) {
        if (tabs->m_data[i]) {
            delete tabs->m_data[i];
        }

        tabs->m_data[i] = nullptr;
    }

    tabs->SetCount(count);

    uint32_t index = 0;

    for (uint32_t i = 0; i < numTabs; i++) {
        TalentTabRec* tab = g_talentTabDB.GetRecordByIndex(i);

        if (player) {
            if (tab->m_raceMask) {
                if (!(tab->m_raceMask & (1 << (player->m_unit->raceID - 1)))) {
                    continue;
                }

                if (tab->m_classMask && !(tab->m_classMask & (1 << (player->m_unit->classId - 1)))) {
                    continue;
                }
            } else if (!tab->m_classMask || !(tab->m_classMask & (1 << (player->m_unit->classId - 1)))) {
                continue;
            }
        } else if (!tab->m_categoryEnumID || petTalentType < 0 || !(tab->m_categoryEnumID & (1 << petTalentType))) {
            continue;
        }

        tabs->m_data[index] = static_cast<TalentTabInfo*>(SMemAlloc(sizeof(TalentTabInfo), __FILE__, __LINE__, 0));
        tabs->m_data[index]->m_tabId = tab->m_id;
        tabs->m_data[index]->m_numTalents = 0;
        tabs->m_data[index]->m_talents = nullptr;
        index++;

        if (index == count) {
            break;
        }
    }

    int32_t lastTabId = -1;
    TalentTabInfo* info = nullptr;
    int32_t numTalents = g_talentDB.GetNumRecords();

    for (int32_t i = 0; i < numTalents; i++) {
        TalentRec* talent = g_talentDB.GetRecordByIndex(i);
        int32_t tabId = talent->m_tabID;

        if (tabId == lastTabId) {
            if (info) {
                info->m_numTalents++;
            }

            continue;
        }

        STORM_ASSERT(g_talentTabDB.GetRecord(talent->m_tabID)); // 12213: "g_talentTabDB.GetRecord(rec->m_tabID)"
        info = nullptr;
        lastTabId = tabId;

        for (uint32_t j = 0; j < count; j++) {
            if (tabs->m_data[j]->m_tabId == tabId) {
                info = tabs->m_data[j];
                info->m_talents = talent;
                info->m_numTalents = 1;
                break;
            }
        }
    }
}

// VERIFY: 7e295b15 manual
// OFFSET: 0x005C6880
void CGTalentInfo::ResetTabInfo(int32_t pet) {
    if (pet) {
        for (uint32_t i = 0; i < CGTalentInfo::m_petTabs.m_count; i++) {
            if (CGTalentInfo::m_petTabs.m_data[i]) {
                delete CGTalentInfo::m_petTabs.m_data[i];
            }

            CGTalentInfo::m_petTabs.m_data[i] = nullptr;
        }

        CGTalentInfo::m_petTabs.Clear();
    } else {
        for (uint32_t i = 0; i < CGTalentInfo::m_tabs.m_count; i++) {
            if (CGTalentInfo::m_tabs.m_data[i]) {
                delete CGTalentInfo::m_tabs.m_data[i];
            }

            CGTalentInfo::m_tabs.m_data[i] = nullptr;
        }

        CGTalentInfo::m_tabs.Clear();
    }
}

// VERIFY: 4ade9896 manual
// OFFSET: 0x005C6980
void CGTalentInfo_Inspect::ResetTabInfo() {
    for (uint32_t i = 0; i < CGTalentInfo_Inspect::m_tabs.m_count; i++) {
        if (CGTalentInfo_Inspect::m_tabs.m_data[i]) {
            delete CGTalentInfo_Inspect::m_tabs.m_data[i];
        }

        CGTalentInfo_Inspect::m_tabs.m_data[i] = nullptr;
    }

    CGTalentInfo_Inspect::m_tabs.Clear();
}

// VERIFY: 8281146a manual
// OFFSET: 0x005C6F20
void CGTalentGroup_C::ResetPreviewTalentPoints(uint32_t tabIndex) {
    if (tabIndex >= this->m_tabs.m_count) {
        return;
    }

    for (uint32_t i = 0; i < this->m_tabs.m_data[tabIndex].m_tiers.m_count; i++) {
        TalentGroupTier_C* tier = this->m_tabs.m_data[tabIndex].m_tiers.m_data[i];

        for (TalentGroupTierItem_C* node = tier->m_items.m_fulllist.Head(); node; node = tier->m_items.Next(node)) {
            node->m_item->m_previewRank = node->m_item->m_rank;
        }
    }

    this->m_tabs.m_data[tabIndex].m_previewPointsSpent = 0;
}

// VERIFY: a371eed5 manual
// OFFSET: 0x005C6FB0
void CGTalentGroup_C::ResetAllPreviewTalentPoints() {
    for (TalentGroupItem_C* item = this->m_items.m_fulllist.Head(); item; item = this->m_items.Next(item)) {
        item->m_previewRank = item->m_rank;
    }

    for (uint32_t i = 0; i < this->m_tabs.m_count; i++) {
        this->m_tabs.m_data[i].m_previewPointsSpent = 0;
    }
}

// VERIFY: 7ec3d912 manual
// OFFSET: 0x005C7010
void CGTalentInfo::ResetPreviewTalentPoints(uint32_t group, uint32_t tab, int32_t pet) {
    CGTalentGroup_C* talentGroup = CGTalentInfo::GetTalentGroup(group, pet);

    if (talentGroup) {
        talentGroup->ResetPreviewTalentPoints(tab);
    }
}

// VERIFY: 4a3205f0 auto
// OFFSET: 0x005C7070
void CGTalentInfo::ResetGroupPreviewTalentPoints(uint32_t group, int32_t pet) {
    CGTalentGroup_C* talentGroup = CGTalentInfo::GetTalentGroup(group, pet);

    if (talentGroup) {
        talentGroup->ResetAllPreviewTalentPoints();
    }
}

// VERIFY: 45900bce auto
// OFFSET: 0x005C73B0
TalentGroupItem_C* CGTalentGroup_C::GetTalentItem(int32_t talentId) {
    HASHKEY_NONE key;
    return this->m_items.Ptr(talentId, key);
}

// VERIFY: be725aca manual
// OFFSET: 0x005C73D0
int32_t CGTalentGroup_C::ValidatePreviewTalentPoints(uint32_t tabIndex, const TalentRec* talent, int32_t points, int32_t* delta, int32_t pet) {
    *delta = 0;

    if (!points) {
        return 1;
    }

    if (!talent || tabIndex >= this->m_tabs.m_count) {
        return 0;
    }

    int32_t previewSpent = 0;

    for (uint32_t i = 0; i < this->m_tabs.m_count; i++) {
        previewSpent += this->m_tabs.m_data[i].m_previewPointsSpent;
    }

    if (static_cast<int32_t>(this->m_unspentPoints - previewSpent) <= 0 && points > 0) {
        return 0;
    }

    TalentGroupTab_C* tab = &this->m_tabs.m_data[tabIndex];

    if (!tab) {
        return 0;
    }

    int32_t talentId = talent->m_id;
    int32_t tierId = talent->m_tierID;
    int32_t pointsPerTier = pet ? PET_TALENTS_PER_TIER : PLAYER_TALENTS_PER_TIER;

    if (tab->m_pointsSpent + tab->m_previewPointsSpent < static_cast<uint32_t>(tierId * pointsPerTier)) {
        return 0;
    }

    TalentGroupItem_C* item = this->GetTalentItem(talent->m_id);
    int32_t rank = item ? item->m_rank : -1;
    int32_t previewRank = item ? item->m_previewRank : -1;

    for (uint32_t i = 0; i < MAX_TALENT_PREREQS; i++) {
        int32_t prereqId = talent->m_prereqTalent[i];

        if (prereqId && g_talentDB.GetRecord(prereqId)) {
            TalentGroupItem_C* prereq = this->GetTalentItem(prereqId);

            if (!prereq || prereq->m_previewRank < talent->m_prereqRank[i]) {
                return 0;
            }
        }
    }

    int32_t maxRank = rank;

    for (int32_t i = MAX_TALENT_RANKS - 1; i >= 0; i--) {
        if (talent->m_spellRank[i]) {
            maxRank = i;
            break;
        }
    }

    int32_t room = maxRank - rank;
    int32_t wanted = previewRank + points - rank;
    int32_t newRank = rank + (wanted < 0 ? 0 : wanted > room ? room : wanted);
    int32_t change = newRank - previewRank;
    *delta = change;

    if (!change) {
        return 0;
    }

    if (change >= 0) {
        return 1;
    }

    for (TalentGroupItem_C* other = this->m_items.m_fulllist.Head(); other; other = this->m_items.Next(other)) {
        if (other->m_previewRank < 0) {
            continue;
        }

        TalentRec* otherTalent = g_talentDB.GetRecord(other->m_talentId);

        if (!otherTalent) {
            continue;
        }

        for (uint32_t i = 0; i < MAX_TALENT_PREREQS; i++) {
            int32_t prereqId = otherTalent->m_prereqTalent[i];

            if (prereqId && g_talentDB.GetRecord(prereqId) == talent && item && change + item->m_previewRank < otherTalent->m_prereqRank[i]) {
                return 0;
            }
        }
    }

    uint32_t numTiers = tab->m_tiers.m_count;

    if (numTiers <= 1) {
        return 1;
    }

    int32_t total = 0;

    for (uint32_t i = 0; i < numTiers; i++) {
        TalentGroupTier_C* tier = tab->m_tiers.m_data[i];
        int32_t tierSpent = 0;

        for (TalentGroupTierItem_C* node = tier->m_items.m_fulllist.Head(); node; node = tier->m_items.Next(node)) {
            int32_t spent = node->m_item->m_previewRank + 1;
            tierSpent += spent;
            total += spent + (node->m_item->m_talentId != talentId ? 0 : change);
        }

        if (tierSpent > 0 && tier->m_tier > tierId && total - tierSpent < pointsPerTier * tier->m_tier) {
            return 0;
        }
    }

    return 1;
}

// VERIFY: ed5f15fd auto
// OFFSET: 0x005C76E0
BOOL CGTalentGroup_C::CanAddPreviewTalentPoints(const TalentRec* talent, int32_t points, int32_t* delta, int32_t pet) {
    *delta = 0;

    if (!points) {
        return 1;
    }

    if (!talent) {
        return 0;
    }

    TalentGroupTab_C* groupTab = nullptr;
    uint32_t i = 0;

    for (; i < this->m_tabs.m_count; i++) {
        if (this->m_tabs.m_data[i].m_tabId == talent->m_tabID) {
            groupTab = &this->m_tabs.m_data[i];
            break;
        }
    }

    if (!groupTab) {
        STORM_ASSERT_RECOVERABLE(groupTab);
        return 0;
    }

    return this->ValidatePreviewTalentPoints(i, talent, points, delta, pet);
}

// VERIFY: b579a45c manual
// OFFSET: 0x005C7750
TalentGroupItem_C* CGTalentInfo::GetTalentItem(uint32_t group, int32_t talentId, int32_t pet) {
    CGTalentGroup_C* talentGroup = CGTalentInfo::GetTalentGroup(group, pet);

    if (!talentGroup) {
        return nullptr;
    }

    return talentGroup->GetTalentItem(talentId);
}

// VERIFY: bd3e004d manual
// OFFSET: 0x005C77B0
TalentGroupItem_C* TalentInfoGetTalentItem(uint32_t group, int32_t talentId, int32_t inspect, int32_t pet) {
    if (!inspect) {
        return CGTalentInfo::GetTalentItem(group, talentId, pet);
    }

    CGTalentGroup_C* talentGroup = TalentInfoGetTalentGroup(group, inspect, pet);

    if (!talentGroup) {
        return nullptr;
    }

    return talentGroup->GetTalentItem(talentId);
}

// INLINED
TalentGroupItem_C::TalentGroupItem_C() : m_talentId(0), m_rank(-1), m_previewRank(-1) {
}

// VERIFY: ebac1df8 auto
// OFFSET: 0x005C8DE0
TalentGroupTier_C::TalentGroupTier_C() : m_tier(-1) {
    this->m_items.Clear();
}

// VERIFY: e3c846a1 manual
// OFFSET: 0x005C8E10
TalentGroupTier_C::~TalentGroupTier_C() {
    this->m_items.Clear();
}

// INLINED
TalentGroupTab_C::TalentGroupTab_C() : m_tabId(0), m_pointsSpent(0), m_previewPointsSpent(0) {
}

// VERIFY: 6fcfa30a manual
// OFFSET: 0x005C8F90
TalentGroupTab_C::~TalentGroupTab_C() {
    for (uint32_t i = 0; i < this->m_tiers.m_count; i++) {
        if (this->m_tiers.m_data[i]) {
            delete this->m_tiers.m_data[i];
        }
    }

    this->m_tiers.Clear();
}

// VERIFY: ecdccebe manual
// OFFSET: 0x005C9230
int32_t TalentGroupTab_C::AddItem(const TalentRec* talent, TalentGroupItem_C* item) {
    if (!talent || !item) {
        return 0;
    }

    HASHKEY_NONE key;
    TalentGroupTier_C* tier = this->FindTier(talent->m_tierID);

    if (tier) {
        tier->m_items.New(talent->m_columnIndex, key, 0, 0)->m_item = item;
        return 1;
    }

    tier = new (SMemAlloc(sizeof(TalentGroupTier_C), __FILE__, __LINE__, 0)) TalentGroupTier_C();

    if (tier) {
        TalentGroupTier_C** slot = this->m_tiers.New();

        if (slot) {
            *slot = tier;
            tier->m_tier = talent->m_tierID;
            tier->m_items.New(talent->m_columnIndex, key, 0, 0)->m_item = item;
            qsort(this->m_tiers.m_data, this->m_tiers.m_count, sizeof(TalentGroupTier_C*), TierCompare);
            return 1;
        }

        delete tier;
    }

    return 1;
}

// VERIFY: 7b121db1 manual
// OFFSET: 0x005C9310
void CGTalentGroup_C::AddTalentItem(int32_t talentId, int32_t rank) {
    if (rank < 0) {
        return;
    }

    TalentRec* talent = g_talentDB.GetRecord(talentId);

    if (!talent || static_cast<uint32_t>(rank) >= MAX_TALENT_RANKS || !talent->m_spellRank[rank]) {
        return;
    }

    SpellRec spell;

    if (!g_spellDB.GetRecord(talent->m_spellRank[rank], &spell)) {
        return;
    }

    HASHKEY_NONE key;
    TalentGroupItem_C* item = this->m_items.Ptr(talentId, key);

    if (item) {
        TalentGroupTab_C* tab = this->GetTabFromTalentID(item->m_talentId);

        if (tab) {
            tab->m_previewPointsSpent += item->m_rank - item->m_previewRank;
        }

        item->m_rank = rank;
        item->m_previewRank = rank;
    } else {
        item = this->m_items.New(talentId, key, 0, 0);
        item->m_talentId = talentId;
        item->m_rank = rank;
        item->m_previewRank = rank;
    }
}

// VERIFY: 45a90b6c manual
// OFFSET: 0x005C9450
void CGTalentGroup_C::AddPreviewTalentPoints(uint32_t tabIndex, const TalentRec* talent, int32_t points, int32_t pet) {
    int32_t delta;

    if (!this->ValidatePreviewTalentPoints(tabIndex, talent, points, &delta, pet)) {
        return;
    }

    int32_t talentId = talent->m_id;
    HASHKEY_NONE key;
    TalentGroupItem_C* item = this->m_items.Ptr(talentId, key);

    if (!item) {
        item = this->m_items.New(talentId, key, 0, 0);
        item->m_talentId = talentId;
        this->m_tabs.m_data[tabIndex].AddItem(talent, item);
    }

    item->m_previewRank += delta;
    this->m_tabs.m_data[tabIndex].m_previewPointsSpent += delta;
}

// VERIFY: 709c5981 manual
// OFFSET: 0x005C94F0
void CGTalentInfo::AddPreviewTalentPoints(uint32_t group, uint32_t tab, uint32_t talentIndex, int32_t points, int32_t pet) {
    CGTalentGroup_C* talentGroup = CGTalentInfo::GetTalentGroup(group, pet);

    if (!talentGroup) {
        return;
    }

    TalentTabInfo* info = CGTalentInfo::GetTab(tab, 0, pet);

    if (info && talentIndex < info->m_numTalents) {
        const TalentRec* talent = &info->m_talents[talentIndex];

        if (talent) {
            talentGroup->AddPreviewTalentPoints(tab, talent, points, pet);
        }
    }
}

// VERIFY: cf0844b0 auto
// OFFSET: 0x005C9740
static void ReadTalentGroups(CDataStore* msg, uint32_t* activeGroup, int32_t* unspent, CGTalentGroup_C* groups, uint32_t count, uint32_t* numGroups) {
    if (activeGroup) {
        *activeGroup = 0;
    }

    if (numGroups) {
        *numGroups = 0;
    }

    if (unspent) {
        *unspent = 0;
    }

    if (!msg || !groups) {
        return;
    }

    uint32_t points;
    msg->Get(points);

    if (unspent) {
        *unspent = static_cast<int32_t>(points) < 0 ? 0 : points;
    }

    uint8_t num;
    msg->Get(num);

    if (numGroups) {
        *numGroups = num;
    }

    uint8_t active;
    msg->Get(active);

    if (activeGroup) {
        *activeGroup = active;
    }

    for (uint8_t i = 0; i < num; i++) {
        CGTalentGroup_C* group = i < count ? &groups[i] : nullptr;
        uint8_t numTalents;
        msg->Get(numTalents);

        for (uint8_t j = 0; j < numTalents; j++) {
            uint32_t talentId;
            msg->Get(talentId);
            uint8_t rank;
            msg->Get(rank);

            if (group) {
                group->AddTalentItem(talentId, rank);
            }
        }

        uint8_t numGlyphs;
        msg->Get(numGlyphs);

        for (uint8_t j = 0; j < numGlyphs; j++) {
            uint16_t glyph;
            msg->Get(glyph);

            if (group && j < NUM_GLYPH_SLOTS) {
                group->m_glyphs[j] = glyph;
            }
        }
    }
}

// VERIFY: 8694975f auto
// OFFSET: 0x005C98A0
static void ReadPetTalents(CDataStore* msg, CGTalentGroup_C* group) {
    if (!msg || !group) {
        return;
    }

    uint32_t points;
    msg->Get(points);
    group->m_unspentPoints = points;
    uint8_t count;
    msg->Get(count);

    for (uint16_t i = 0; i < count; i++) {
        uint32_t talentId;
        msg->Get(talentId);
        uint8_t rank;
        msg->Get(rank);
        group->AddTalentItem(talentId, rank);
    }
}

// VERIFY: 4b149495 manual
// OFFSET: 0x005C9910
void CGTalentGroup_C::Reset() {
    this->m_items.Clear();
    this->m_tabs.Clear();
    this->m_unspentPoints = 0;

    for (uint32_t i = 0; i < NUM_GLYPH_SLOTS; i++) {
        this->m_glyphs[i] = 0;
    }
}

// VERIFY: 26ee2dd9 manual
// OFFSET: 0x005C9960
void CGTalentGroup_C::UpdateTabs(const TSFixedArray<TalentTabInfo*>* tabs) {
    uint32_t count = tabs->m_count;
    this->m_tabs.SetCount(count);

    for (uint32_t i = 0; i < count; i++) {
        this->m_tabs.m_data[i].m_tabId = tabs->m_data[i]->m_tabId;
        this->m_tabs.m_data[i].m_pointsSpent = 0;

        for (uint32_t j = 0; j < tabs->m_data[i]->m_numTalents; j++) {
            const TalentRec* talent = &tabs->m_data[i]->m_talents[j];

            if (!talent) {
                continue;
            }

            HASHKEY_NONE key;
            TalentGroupItem_C* item = this->m_items.Ptr(talent->m_id, key);

            if (item) {
                this->m_tabs.m_data[i].m_pointsSpent += item->m_rank + 1;
                this->m_tabs.m_data[i].AddItem(talent, item);
            }
        }
    }
}

// VERIFY: 0108b1fc manual
// OFFSET: 0x005C9A30
void CGTalentInfo::ResetTalentGroups(int32_t pet) {
    if (pet) {
        CGTalentInfo::m_petTalentGroup.Reset();
        return;
    }

    for (uint32_t i = 0; i < MAX_TALENT_GROUPS; i++) {
        CGTalentInfo::m_talentGroups[i].Reset();
    }

    CGTalentInfo::m_activeTalentGroup = 0;
    CGTalentInfo::m_numTalentGroups = 0;
    CGTalentInfo::m_unspentTalentPoints = 0;
}

// VERIFY: b1d0ceef manual
// OFFSET: 0x005C9AD0
void CGTalentInfo_Inspect::Reset() {
    for (uint32_t i = 0; i < MAX_TALENT_GROUPS; i++) {
        CGTalentInfo_Inspect::m_talentGroups[i].Reset();
    }

    CGTalentInfo_Inspect::m_activeTalentGroup = 0;
    CGTalentInfo_Inspect::m_numTalentGroups = 0;
    CGTalentInfo_Inspect::m_unspentTalentPoints = 0;
}

// VERIFY: e22bac27 manual
// OFFSET: 0x005C9BB0
CGTalentGroup_C::CGTalentGroup_C() {
    this->Reset();
}

// VERIFY: 4ce05bcd manual
// OFFSET: 0x005C9C10
CGTalentGroup_C::~CGTalentGroup_C() {
    this->Reset();
}

// VERIFY: fbf3b704 manual
// OFFSET: 0x005C9CA0
static void UpdateTalentGroups(const TSFixedArray<TalentTabInfo*>* tabs, CGTalentGroup_C* groups, uint32_t count, uint32_t activeGroup, uint32_t numGroups, int32_t unspent) {
    if (!numGroups) {
        return;
    }

    for (uint32_t i = 0; i < count; i++) {
        groups[i].UpdateTabs(tabs);
    }

    int32_t total = unspent;

    if (activeGroup < numGroups) {
        CGTalentGroup_C* group = &groups[activeGroup];
        int32_t spent = 0;

        for (uint32_t i = 0; i < group->m_tabs.m_count; i++) {
            spent += group->m_tabs.m_data[i].m_pointsSpent;
        }

        total = spent + unspent;
        group->m_unspentPoints = unspent;
    }

    for (uint32_t i = 0; i < count; i++) {
        if (i == activeGroup) {
            continue;
        }

        int32_t spent = 0;

        for (uint32_t j = 0; j < groups[i].m_tabs.m_count; j++) {
            spent += groups[i].m_tabs.m_data[j].m_pointsSpent;
        }

        int32_t left = total - spent;

        if (left < 0) {
            left = 0;
        }

        groups[i].m_unspentPoints = left;
    }
}

// VERIFY: 0219faf4 manual
// OFFSET: 0x005C9D50
void CGTalentInfo::EnterWorld() {
    if (CGTalentInfo::m_tabsInitialized) {
        return;
    }

    CGPlayer_C* player = ClntObjMgrGetActivePlayerObj();
    BuildTabInfo(player, &CGTalentInfo::m_tabs, 0);
    CGTalentInfo::m_tabsInitialized = 1;
    UpdateTalentGroups(&CGTalentInfo::m_tabs, CGTalentInfo::m_talentGroups, 2, CGTalentInfo::m_activeTalentGroup, CGTalentInfo::m_numTalentGroups, CGTalentInfo::m_unspentTalentPoints);
}

// VERIFY: 62894563 auto
// OFFSET: 0x005C9DC0
void CGTalentInfo::ShutdownGame() {
    CGTalentInfo::ResetTabInfo(0);
    CGTalentInfo::ResetTabInfo(1);
    CGTalentInfo::ResetTalentGroups(0);
    CGTalentInfo::m_petTalentGroup.Reset();
}

// VERIFY: 3c64c384 auto
// OFFSET: 0x005C9DF0
void CGTalentInfo::UpdatePetTabInfo(int32_t family) {
    if (family) {
        if (CGTalentInfo::m_petTalentTab != family) {
            BuildTabInfo(nullptr, &CGTalentInfo::m_petTabs, family);
            CGTalentInfo::m_petTalentGroup.UpdateTabs(&CGTalentInfo::m_petTabs);
        }
    } else {
        CGTalentInfo::ResetTabInfo(1);
        CGTalentInfo::m_petTalentGroup.Reset();
    }

    CGTalentInfo::m_petTalentTab = family;
}

// VERIFY: fd8c0d16 manual
// OFFSET: 0x005C9E50
void CGTalentInfo::UpdateTalentData(CDataStore* msg) {
    if (!msg) {
        return;
    }

    uint32_t oldNumGroups = CGTalentInfo::m_numTalentGroups;
    uint32_t oldActiveGroup = CGTalentInfo::m_activeTalentGroup;
    CGTalentInfo::ResetTalentGroups(0);
    ReadTalentGroups(msg, &CGTalentInfo::m_activeTalentGroup, &CGTalentInfo::m_unspentTalentPoints, CGTalentInfo::m_talentGroups, 2, &CGTalentInfo::m_numTalentGroups);

    if (CGTalentInfo::m_tabsInitialized) {
        UpdateTalentGroups(&CGTalentInfo::m_tabs, CGTalentInfo::m_talentGroups, 2, CGTalentInfo::m_activeTalentGroup, CGTalentInfo::m_numTalentGroups, CGTalentInfo::m_unspentTalentPoints);
    }

    FrameScript_SignalEvent(SCRIPT_EVENT_PLAYER_TALENT_UPDATE, nullptr);

    if (oldActiveGroup != CGTalentInfo::m_activeTalentGroup) {
        uint32_t newActive = CGTalentInfo::m_numTalentGroups ? CGTalentInfo::m_activeTalentGroup : -1;
        uint32_t oldActive = oldNumGroups ? oldActiveGroup : -1;
        FrameScript_SignalEvent(SCRIPT_EVENT_ACTIVE_TALENT_GROUP_CHANGED, "%d%d", newActive + 1, oldActive + 1);
    }
}

// VERIFY: f51325dc auto
// OFFSET: 0x005C9F10
void CGTalentInfo::UpdatePetTalentData(CDataStore* msg) {
    if (!msg) {
        return;
    }

    CGTalentInfo::m_petTalentGroup.Reset();
    ReadPetTalents(msg, &CGTalentInfo::m_petTalentGroup);

    if (CGTalentInfo::m_petTalentTab) {
        CGTalentInfo::m_petTalentGroup.UpdateTabs(&CGTalentInfo::m_petTabs);
    }

    FrameScript_SignalEvent(SCRIPT_EVENT_PET_TALENT_UPDATE, nullptr);
}

// VERIFY: 8688bf1f auto
// OFFSET: 0x005C9F60
void CGTalentInfo_Inspect::ShutdownGame() {
    CGTalentInfo_Inspect::ResetTabInfo();
    CGTalentInfo_Inspect::Reset();
}

// VERIFY: a8bdf404 manual
// OFFSET: 0x005C9F70
void CGTalentInfo_Inspect::SetInspectTarget(const WOWGUID& guid) {
    CGTalentInfo_Inspect::ResetTabInfo();
    CGPlayer_C* player = static_cast<CGPlayer_C*>(ClntObjMgrObjectPtr(guid, TYPE_PLAYER, __FILE__, __LINE__));

    if (player) {
        BuildTabInfo(player, &CGTalentInfo_Inspect::m_tabs, 0);
        CGTalentInfo_Inspect::m_inspectTarget = guid;
        UpdateTalentGroups(&CGTalentInfo_Inspect::m_tabs, CGTalentInfo_Inspect::m_talentGroups, 2, CGTalentInfo_Inspect::m_activeTalentGroup, CGTalentInfo_Inspect::m_numTalentGroups, CGTalentInfo_Inspect::m_unspentTalentPoints);
    }
}

// VERIFY: 7870c364 auto
// OFFSET: 0x005C9FF0
void CGTalentInfo_Inspect::UpdateTalentData(CDataStore* msg) {
    if (!msg) {
        return;
    }

    CGTalentInfo_Inspect::Reset();
    ReadTalentGroups(msg, &CGTalentInfo_Inspect::m_activeTalentGroup, &CGTalentInfo_Inspect::m_unspentTalentPoints, CGTalentInfo_Inspect::m_talentGroups, 2, &CGTalentInfo_Inspect::m_numTalentGroups);

    if (CGTalentInfo_Inspect::m_inspectTarget.m_guid) {
        UpdateTalentGroups(&CGTalentInfo_Inspect::m_tabs, CGTalentInfo_Inspect::m_talentGroups, 2, CGTalentInfo_Inspect::m_activeTalentGroup, CGTalentInfo_Inspect::m_numTalentGroups, CGTalentInfo_Inspect::m_unspentTalentPoints);
    }
}

// STATIC: 0x00AD05E8
static int32_t s_activateTalentGroupSpells[MAX_TALENT_GROUPS] = { 63645, 63644 };

// VERIFY: 29096ec7 manual
// OFFSET: 0x005C5CC0
static int32_t Script_GetNumTalentTabs(lua_State* L) {
    int32_t inspect = StringToBOOL(L, 1, 0);
    int32_t pet = StringToBOOL(L, 2, 0);
    uint32_t count;

    if (inspect) {
        if (pet) {
            lua_pushnumber(L, 0.0);
            return 1;
        }

        count = CGTalentInfo_Inspect::m_tabs.m_count;
    } else {
        count = pet ? CGTalentInfo::m_petTabs.m_count : CGTalentInfo::m_tabs.m_count;
    }

    lua_pushnumber(L, count);
    return 1;
}

// VERIFY: b59980be manual
// OFFSET: 0x005C5D40
static int32_t Script_GetNumTalents(lua_State* L) {
    if (!lua_isnumber(L, 1)) {
        luaL_error(L, "Usage: GetNumTalents(tabIndex[, isInspect[, isPet]])");
        return 0;
    }

    uint32_t tabIndex = static_cast<uint32_t>(lua_tonumber(L, 1)) - 1;
    int32_t inspect = StringToBOOL(L, 2, 0);
    int32_t pet = StringToBOOL(L, 3, 0);
    TalentTabInfo* tab = CGTalentInfo::GetTab(tabIndex, inspect, pet);
    lua_pushnumber(L, tab ? tab->m_numTalents : 0);
    return 1;
}

// VERIFY: a4b3fa55 manual
// OFFSET: 0x005C5DF0
static int32_t Script_GetNumTalentGroups(lua_State* L) {
    int32_t inspect = StringToBOOL(L, 1, 0);
    int32_t pet = StringToBOOL(L, 2, 0);
    uint32_t count;

    if (inspect) {
        count = CGTalentInfo_Inspect::m_numTalentGroups;
    } else if (pet) {
        count = CGTalentInfo::m_petTalentTab && CGTalentInfo::m_petTabs.m_count;
    } else {
        count = CGTalentInfo::m_numTalentGroups;
    }

    lua_pushnumber(L, count);
    return 1;
}

// VERIFY: ede92045 manual
// OFFSET: 0x005C5E70
static int32_t Script_SetActiveTalentGroup(lua_State* L) {
    if (!lua_isnumber(L, 1)) {
        luaL_error(L, "Usage: SetActiveTalentGroup(groupIndex)");
        return 0;
    }

    uint32_t group = static_cast<uint32_t>(lua_tonumber(L, 1)) - 1;

    if (group != CGTalentInfo::m_activeTalentGroup && group < CGTalentInfo::m_numTalentGroups && group < MAX_TALENT_GROUPS) {
        Spell_C_ClickSpell(s_activateTalentGroupSpells[group], nullptr, ClntObjMgrGetActivePlayer());
    }

    return 0;
}

// VERIFY: 2d682fac manual
// OFFSET: 0x005C6150
static int32_t Script_GetTalentTabInfo(lua_State* L) {
    if (!lua_isnumber(L, 1)) {
        luaL_error(L, "Usage: GetTalentTabInfo(tabIndex[, isInspect[, isPet[, groupIndex]]])");
        return 0;
    }

    uint32_t tabIndex = static_cast<uint32_t>(lua_tonumber(L, 1)) - 1;
    int32_t pet = StringToBOOL(L, 3, 0);
    int32_t inspect = StringToBOOL(L, 2, 0);
    TalentTabInfo* info = CGTalentInfo::GetTab(tabIndex, inspect, pet);
    TalentTabRec* tab;

    if (!info || !(tab = g_talentTabDB.GetRecord(info->m_tabId))) {
        lua_pushnil(L);
        lua_pushnil(L);
        lua_pushinteger(L, 0);
        lua_pushnil(L);
        lua_pushinteger(L, 0);
        return 5;
    }

    lua_pushstring(L, tab->m_name);
    SpellIconRec* icon = g_spellIconDB.GetRecord(tab->m_spellIconID);

    if (icon) {
        lua_pushstring(L, icon->m_textureFilename);
    } else {
        lua_pushnil(L);
    }

    CGTalentGroup_C* group = TalentInfoGetTalentGroup(TalentInfoGetScriptGroupIndex(L, 4), inspect, pet);
    TalentGroupTab_C* groupTab;

    if (group && (groupTab = group->GetTab(tabIndex))) {
        lua_pushinteger(L, groupTab->m_pointsSpent);
        lua_pushstring(L, tab->m_backgroundFile);
        lua_pushinteger(L, groupTab->m_previewPointsSpent);
    } else {
        lua_pushinteger(L, 0);
        lua_pushstring(L, tab->m_backgroundFile);
        lua_pushinteger(L, 0);
    }

    return 5;
}

// VERIFY: bf0a4c25 manual
// OFFSET: 0x005C6310
static int32_t Script_GetUnspentTalentPoints(lua_State* L) {
    int32_t inspect = StringToBOOL(L, 1, 0);
    int32_t pet = StringToBOOL(L, 2, 0);
    CGTalentGroup_C* group = TalentInfoGetTalentGroup(TalentInfoGetScriptGroupIndex(L, 3), inspect, pet);
    lua_pushinteger(L, group ? group->m_unspentPoints : 0);
    return 1;
}

// VERIFY: 2177362a manual
// OFFSET: 0x005C6420
static int32_t Script_GetGroupPreviewTalentPointsSpent(lua_State* L) {
    int32_t pet = StringToBOOL(L, 1, 0);
    uint32_t group = TalentInfoGetScriptGroupIndex(L, 2);
    lua_pushinteger(L, CGTalentInfo::GetPreviewPointsSpent(group, pet));
    return 1;
}

// VERIFY: 45eacd6e manual
// OFFSET: 0x005C6A10
static int32_t Script_LearnPreviewTalents(lua_State* L) {
    int32_t pet = StringToBOOL(L, 1, 0);
    CGTalentGroup_C* group = CGTalentInfo::GetTalentGroup(CGTalentInfo::GetActiveTalentGroup(pet), pet);

    if (!group) {
        return 0;
    }

    int32_t spent = 0;

    for (uint32_t i = 0; i < group->m_tabs.m_count; i++) {
        spent += group->m_tabs.m_data[i].m_previewPointsSpent;
    }

    if (spent <= 0) {
        return 0;
    }

    CGUnit_C* unit = pet ? static_cast<CGUnit_C*>(ClntObjMgrObjectPtr(CGPetInfo::GetPet(0), TYPE_UNIT, __FILE__, __LINE__)) : ClntObjMgrGetActivePlayerObj();

    if (!unit) {
        return 0;
    }

    CDataStore msg;

    if (pet) {
        msg.Put(static_cast<uint32_t>(CMSG_LEARN_PREVIEW_TALENTS_PET));
        msg.Put(unit->m_obj->m_guid.m_guid);
    } else {
        msg.Put(static_cast<uint32_t>(CMSG_LEARN_PREVIEW_TALENTS));
    }

    uint32_t count = 0;
    uint32_t countPos = msg.m_size;
    msg.Put(0u);

    for (uint32_t i = 0; i < group->m_tabs.m_count; i++) {
        TalentGroupTab_C* tab = &group->m_tabs.m_data[i];

        for (uint32_t j = 0; j < tab->m_tiers.m_count; j++) {
            TalentGroupTier_C* tier = tab->m_tiers.m_data[j];

            for (TalentGroupTierItem_C* node = tier->m_items.m_fulllist.Head(); node; node = tier->m_items.Next(node)) {
                TalentGroupItem_C* item = node->m_item;

                if (item && item->m_previewRank > item->m_rank) {
                    msg.Put(static_cast<uint32_t>(item->m_talentId));
                    msg.Put(static_cast<uint32_t>(item->m_previewRank));
                    count++;
                }
            }
        }
    }

    if (count) {
        msg.Set(countPos, count);
        msg.Finalize();
        ClientServices::Send2(&msg);
    }

    return 0;
}

// VERIFY: 2c893b81 manual
// OFFSET: 0x005C7130
static int32_t Script_ResetPreviewTalentPoints(lua_State* L) {
    if (!lua_isnumber(L, 1)) {
        luaL_error(L, "Usage: ResetPreviewTalentPoints(tabIndex[, isPet[, groupIndex]])");
        return 0;
    }

    uint32_t tab = lua_tointeger(L, 1) - 1;
    int32_t pet = StringToBOOL(L, 2, 0);
    uint32_t group = TalentInfoGetScriptGroupIndex(L, 3);
    int32_t before = CGTalentInfo::GetPreviewPointsSpent(group, pet);
    CGTalentInfo::ResetPreviewTalentPoints(group, tab, pet);
    int32_t after = CGTalentInfo::GetPreviewPointsSpent(group, pet);

    if (after != before) {
        FrameScript_SignalEvent(pet ? SCRIPT_EVENT_PREVIEW_PET_TALENT_POINTS_CHANGED : SCRIPT_EVENT_PREVIEW_TALENT_POINTS_CHANGED, "%d%d%d%d", 0, tab + 1, group + 1, after - before);
    }

    return 0;
}

// VERIFY: 50931f10 auto
// OFFSET: 0x005C7200
static int32_t Script_ResetGroupPreviewTalentPoints(lua_State* L) {
    int32_t pet = StringToBOOL(L, 1, 0);
    uint32_t group = TalentInfoGetScriptGroupIndex(L, 2);
    int32_t before = CGTalentInfo::GetPreviewPointsSpent(group, pet);
    CGTalentInfo::ResetGroupPreviewTalentPoints(group, pet);
    int32_t after = CGTalentInfo::GetPreviewPointsSpent(group, pet);

    if (after != before) {
        FrameScript_SignalEvent(pet ? SCRIPT_EVENT_PREVIEW_PET_TALENT_POINTS_CHANGED : SCRIPT_EVENT_PREVIEW_TALENT_POINTS_CHANGED, "%d%d%d%d", 0, 0, group + 1, after - before);
    }

    return 0;
}

// VERIFY: 1ba1dad4 manual
// OFFSET: 0x005C7800
static int32_t Script_GetTalentInfo(lua_State* L) {
    if (!lua_isnumber(L, 1) || !lua_isnumber(L, 2)) {
        luaL_error(L, "Usage: GetTalentInfo(tabIndex, talentIndex[, isInspect[, isPet[, groupIndex]]])");
        return 0;
    }

    uint32_t tabIndex = static_cast<uint32_t>(lua_tonumber(L, 1)) - 1;
    uint32_t talentIndex = static_cast<uint32_t>(lua_tonumber(L, 2)) - 1;
    int32_t inspect = StringToBOOL(L, 3, 0);
    int32_t pet = StringToBOOL(L, 4, 0);
    TalentTabInfo* tab = CGTalentInfo::GetTab(tabIndex, inspect, pet);

    if (tab && talentIndex < tab->m_numTalents) {
        CGUnit_C* unit = pet ? static_cast<CGUnit_C*>(ClntObjMgrObjectPtr(CGPetInfo::GetPet(0), TYPE_UNIT, __FILE__, __LINE__)) : ClntObjMgrGetActivePlayerObj();
        const TalentRec* talent = &tab->m_talents[talentIndex];

        if (talent && (!pet || CGTalentInfo::IsTalentAvailableForPet(unit, talent))) {
            int32_t maxRank = -1;

            for (int32_t i = MAX_TALENT_RANKS - 1; i >= 0; i--) {
                if (talent->m_spellRank[i] && maxRank < 0) {
                    maxRank = i;
                }
            }

            int32_t rank = -1;
            int32_t previewRank = -1;
            TalentGroupItem_C* item = TalentInfoGetTalentItem(TalentInfoGetScriptGroupIndex(L, 5), talent->m_id, inspect, pet);

            if (item) {
                rank = item->m_rank;
                previewRank = item->m_previewRank;
            }

            SpellRec spell;

            if (g_spellDB.GetRecord(rank < 0 ? talent->m_spellRank[0] : talent->m_spellRank[rank], &spell)) {
                lua_pushstring(L, spell.m_name_lang);
                SpellIconRec* icon = g_spellIconDB.GetRecord(spell.m_spellIconID);

                if (icon) {
                    lua_pushstring(L, icon->m_textureFilename);
                } else {
                    lua_pushnil(L);
                }

                lua_pushnumber(L, talent->m_tierID + 1);
                lua_pushnumber(L, talent->m_columnIndex + 1);
                lua_pushnumber(L, rank + 1);
                lua_pushnumber(L, maxRank + 1);

                if (talent->m_flags & TALENT_FLAG_EXCEPTIONAL) {
                    lua_pushnumber(L, 1.0);
                } else {
                    lua_pushnil(L);
                }

                int32_t available = 0;

                if (inspect) {
                    available = !pet && rank >= 0;
                } else if (unit) {
                    int32_t requiredSpell = talent->m_requiredSpellID;
                    available = 1;

                    if (requiredSpell && !pet) {
                        CGUnit_C* player = ClntObjMgrGetActivePlayerObj();

                        if ((!player || (!player->IsSpellKnown(requiredSpell) && !player->IsSpellSuperceded(requiredSpell))) && !unit->IsSpellSuperceded(talent->m_requiredSpellID)) {
                            available = 0;
                        }
                    }
                }

                if (available) {
                    lua_pushnumber(L, 1.0);
                } else {
                    lua_pushnil(L);
                }

                lua_pushnumber(L, previewRank + 1);

                int32_t previewAvailable = 0;

                if (inspect) {
                    previewAvailable = !pet && previewRank >= 0;
                } else if (unit) {
                    int32_t requiredSpell = talent->m_requiredSpellID;
                    previewAvailable = 1;

                    if (requiredSpell && !pet) {
                        CGUnit_C* player = ClntObjMgrGetActivePlayerObj();

                        if ((!player || (!player->IsSpellKnown(requiredSpell) && !player->IsSpellSuperceded(requiredSpell))) && !unit->IsSpellSuperceded(talent->m_requiredSpellID)) {
                            previewAvailable = 0;
                        }
                    }
                }

                if (previewAvailable) {
                    lua_pushnumber(L, 1.0);
                } else {
                    lua_pushnil(L);
                }

                return 10;
            }
        }
    }

    lua_pushnil(L);
    lua_pushnil(L);
    lua_pushnumber(L, 1.0);
    lua_pushnumber(L, 1.0);
    lua_pushnumber(L, 0.0);
    lua_pushnumber(L, 0.0);
    lua_pushnumber(L, 0.0);
    lua_pushnil(L);
    lua_pushnumber(L, 0.0);
    lua_pushnil(L);
    return 10;
}

// VERIFY: 6dac478d manual
// OFFSET: 0x005C7ED0
static int32_t Script_GetTalentPrereqs(lua_State* L) {
    if (!lua_isnumber(L, 1) || !lua_isnumber(L, 2)) {
        luaL_error(L, "Usage: GetTalentPrereqs(tabIndex, talentIndex[, isInspect[, isPet[, groupIndex]]])");
        return 0;
    }

    int32_t count = 0;
    uint32_t tabIndex = static_cast<uint32_t>(lua_tonumber(L, 1)) - 1;
    uint32_t talentIndex = static_cast<uint32_t>(lua_tonumber(L, 2)) - 1;
    int32_t inspect = StringToBOOL(L, 3, 0);
    int32_t pet = StringToBOOL(L, 4, 0);
    uint32_t group = TalentInfoGetScriptGroupIndex(L, 5);
    TalentTabInfo* tab = CGTalentInfo::GetTab(tabIndex, inspect, pet);

    if (tab && talentIndex < tab->m_numTalents) {
        const TalentRec* talent = &tab->m_talents[talentIndex];

        if (talent) {
            for (uint32_t i = 0; i < MAX_TALENT_PREREQS; i++) {
                int32_t prereqId = talent->m_prereqTalent[i];

                if (!prereqId) {
                    continue;
                }

                TalentRec* prereq = g_talentDB.GetRecord(prereqId);

                if (!prereq) {
                    continue;
                }

                lua_checkstack(L, 4);
                lua_pushnumber(L, prereq->m_tierID + 1);
                lua_pushnumber(L, prereq->m_columnIndex + 1);
                TalentGroupItem_C* item = TalentInfoGetTalentItem(group, prereqId, inspect, pet);

                if (item) {
                    if (item->m_rank < talent->m_prereqRank[i]) {
                        lua_pushnil(L);
                    } else {
                        lua_pushnumber(L, 1.0);
                    }

                    if (item->m_previewRank < talent->m_prereqRank[i]) {
                        lua_pushnil(L);
                    } else {
                        lua_pushnumber(L, 1.0);
                    }
                } else {
                    lua_pushnil(L);
                    lua_pushnil(L);
                }

                count++;
            }
        }
    }

    return 4 * count;
}

// VERIFY: 47fcce66 auto
// OFFSET: 0x005C7CE0
static int32_t Script_GetTalentLink(lua_State* L) {
    if (!lua_isnumber(L, 1) || !lua_isnumber(L, 2)) {
        luaL_error(L, "Usage: GetTalentLink(tabIndex, talentIndex[, isInspect[, isPet[, groupIndex[, isPreview]]]])");
        return 0;
    }

    uint32_t tabIndex = static_cast<uint32_t>(lua_tonumber(L, 1)) - 1;
    uint32_t talentIndex = static_cast<uint32_t>(lua_tonumber(L, 2)) - 1;
    int32_t inspect = StringToBOOL(L, 3, 0);
    int32_t pet = StringToBOOL(L, 4, 0);
    TalentTabInfo* tab = CGTalentInfo::GetTab(tabIndex, inspect, pet);

    if (tab && talentIndex < tab->m_numTalents) {
        CGUnit_C* unit = pet ? static_cast<CGUnit_C*>(ClntObjMgrObjectPtr(CGPetInfo::GetPet(0), TYPE_UNIT, __FILE__, __LINE__)) : nullptr;
        const TalentRec* talent = &tab->m_talents[talentIndex];

        if (talent && (!pet || CGTalentInfo::IsTalentAvailableForPet(unit, talent))) {
            int32_t rank = -1;
            TalentGroupItem_C* item = TalentInfoGetTalentItem(TalentInfoGetScriptGroupIndex(L, 5), talent->m_id, inspect, pet);

            if (item) {
                rank = StringToBOOL(L, 5, 0) ? item->m_previewRank : item->m_rank;
            }

            SpellRec spell;

            if (g_spellDB.GetRecord(talent->m_spellRank[rank < 0 ? 0 : rank], &spell)) {
                lua_pushstring(L, CGTooltip::GetTalentHyperlinkString(talent, spell.m_name_lang, rank));
                return 1;
            }
        }
    }

    lua_pushnil(L);
    return 1;
}

// VERIFY: 141c8756 manual
// OFFSET: 0x005C80E0
static int32_t Script_LearnTalent(lua_State* L) {
    if (!lua_isnumber(L, 1) || !lua_isnumber(L, 2)) {
        luaL_error(L, "Usage: LearnTalent(tabIndex, talentIndex[, isPet])");
        return 0;
    }

    uint32_t tabIndex = static_cast<uint32_t>(lua_tonumber(L, 1)) - 1;
    uint32_t talentIndex = static_cast<uint32_t>(lua_tonumber(L, 2)) - 1;
    int32_t pet = StringToBOOL(L, 3, 0);
    CGUnit_C* unit = pet ? static_cast<CGUnit_C*>(ClntObjMgrObjectPtr(CGPetInfo::GetPet(0), TYPE_UNIT, __FILE__, __LINE__)) : ClntObjMgrGetActivePlayerObj();
    TalentTabInfo* tab = CGTalentInfo::GetTab(tabIndex, 0, pet);

    if (!unit || !tab || talentIndex >= tab->m_numTalents) {
        return 0;
    }

    const TalentRec* talent = &tab->m_talents[talentIndex];

    if (!talent || (pet && !CGTalentInfo::IsTalentAvailableForPet(unit, talent))) {
        return 0;
    }

    int32_t rank = -1;
    int32_t maxRank = -1;

    for (int32_t i = MAX_TALENT_RANKS - 1; i >= 0; i--) {
        if (talent->m_spellRank[i]) {
            maxRank = i;
            break;
        }
    }

    TalentGroupItem_C* item = CGTalentInfo::GetTalentItem(CGTalentInfo::GetActiveTalentGroup(pet), talent->m_id, pet);

    if (item) {
        rank = item->m_rank;
    }

    if (rank < maxRank) {
        CDataStore msg;

        if (pet) {
            msg.Put(static_cast<uint32_t>(CMSG_PET_LEARN_TALENT));
            msg.Put(unit->m_obj->m_guid.m_guid);
        } else {
            msg.Put(static_cast<uint32_t>(CMSG_LEARN_TALENT));
        }

        msg.Put(static_cast<uint32_t>(talent->m_id));
        msg.Put(static_cast<uint32_t>(rank + 1));
        msg.Finalize();
        ClientServices::Send2(&msg);
    }

    return 0;
}

// VERIFY: d7959687 manual
// OFFSET: 0x005C9590
static int32_t Script_AddPreviewTalentPoints(lua_State* L) {
    if (!lua_isnumber(L, 1) || !lua_isnumber(L, 2) || !lua_isnumber(L, 3)) {
        luaL_error(L, "Usage: AddPreviewTalentPoints(tabIndex, talentIndex, points[, isPet[, groupIndex]])");
        return 0;
    }

    uint32_t tab = lua_tointeger(L, 1) - 1;
    uint32_t talent = lua_tointeger(L, 2) - 1;
    int32_t points = lua_tointeger(L, 3);
    int32_t pet = StringToBOOL(L, 4, 0);
    uint32_t group = TalentInfoGetScriptGroupIndex(L, 5);
    int32_t before = CGTalentInfo::GetPreviewPointsSpent(group, pet);
    CGTalentInfo::AddPreviewTalentPoints(group, tab, talent, points, pet);
    int32_t after = CGTalentInfo::GetPreviewPointsSpent(group, pet);

    if (after != before) {
        FrameScript_SignalEvent(pet ? SCRIPT_EVENT_PREVIEW_PET_TALENT_POINTS_CHANGED : SCRIPT_EVENT_PREVIEW_TALENT_POINTS_CHANGED, "%d%d%d%d", talent + 1, tab + 1, group + 1, after - before);
    }

    return 0;
}

// VERIFY: 3e3b2c80 auto
// OFFSET: 0x005C5810
static int32_t Script_GetActiveTalentGroup(lua_State* L) {
    int32_t inspect = StringToBOOL(L, 1, 0);
    int32_t pet = StringToBOOL(L, 2, 0);
    uint32_t group;

    if (inspect) {
        group = CGTalentInfo_Inspect::m_activeTalentGroup;
    } else {
        group = pet ? 0 : CGTalentInfo::m_activeTalentGroup;
    }

    lua_pushnumber(L, group + 1);
    return 1;
}

// VERIFY: 8eb75c42 auto
// OFFSET: 0x005C63B0
static int32_t Script_GetPreviewTalentPointsSpent(lua_State* L) {
    if (!lua_isnumber(L, 1)) {
        luaL_error(L, "Usage: GetPreviewTalentPointsSpent(tabIndex[, isPet[, groupIndex]])");
        return 0;
    }

    lua_tointeger(L, 1);
    StringToBOOL(L, 2, 0);

    if (lua_isnumber(L, 3)) {
        lua_tointeger(L, 3);
    }

    lua_pushinteger(L, 0);
    return 1;
}

// STATIC: 0x00AD05F0
static FrameScript_Method s_ScriptFunctions[] = {
    { "GetNumTalentTabs", &Script_GetNumTalentTabs },
    { "GetTalentTabInfo", &Script_GetTalentTabInfo },
    { "GetNumTalents", &Script_GetNumTalents },
    { "GetTalentInfo", &Script_GetTalentInfo },
    { "GetTalentLink", &Script_GetTalentLink },
    { "GetTalentPrereqs", &Script_GetTalentPrereqs },
    { "LearnTalent", &Script_LearnTalent },
    { "GetUnspentTalentPoints", &Script_GetUnspentTalentPoints },
    { "GetNumTalentGroups", &Script_GetNumTalentGroups },
    { "GetActiveTalentGroup", &Script_GetActiveTalentGroup },
    { "SetActiveTalentGroup", &Script_SetActiveTalentGroup },
    { "GetPreviewTalentPointsSpent", &Script_GetPreviewTalentPointsSpent },
    { "GetGroupPreviewTalentPointsSpent", &Script_GetGroupPreviewTalentPointsSpent },
    { "AddPreviewTalentPoints", &Script_AddPreviewTalentPoints },
    { "ResetPreviewTalentPoints", &Script_ResetPreviewTalentPoints },
    { "ResetGroupPreviewTalentPoints", &Script_ResetGroupPreviewTalentPoints },
    { "LearnPreviewTalents", &Script_LearnPreviewTalents },
};

// VERIFY: c3db1349 auto
// OFFSET: 0x005C5880
void TalentInfoRegisterScriptFunctions() {
    for (uint32_t i = 0; i < sizeof(s_ScriptFunctions) / sizeof(s_ScriptFunctions[0]); i++) {
        FrameScript_RegisterFunction(s_ScriptFunctions[i].name, s_ScriptFunctions[i].method);
    }
}

// VERIFY: 3367c21b auto
// OFFSET: 0x005C58B0
void TalentInfoUnregisterScriptFunctions() {
    for (uint32_t i = 0; i < sizeof(s_ScriptFunctions) / sizeof(s_ScriptFunctions[0]); i++) {
        FrameScript_UnregisterFunction(s_ScriptFunctions[i].name);
    }
}
