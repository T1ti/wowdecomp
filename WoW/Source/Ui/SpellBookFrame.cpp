#include "SpellBookFrame.h"
#include "WoW/Common/Types.h"
#include <cstdlib>
#include <cstring>
#include "Engine/Source/Base/ConvertUTF.h"
#include "Engine/Source/FrameScript/FrameScript.h"
#include "Engine/Source/Storm/H/stpl.h"
#include "Engine/Source/lua-5.1/src/lauxlib.h"
#include "Engine/Source/lua-5.1/src/lua.h"
#include "WoW/Source/DB/DBClient/DBClient.h"
#include "WoW/Source/DB/Rec/SpellRec.h"
#include "WoW/Source/DB/DBClient/DBCacheInstances.h"
#include "WoW/Source/DB/Rec/SkillLineAbilityRec.h"
#include "WoW/Source/DB/Rec/SpellIconRec.h"
#include "WoW/Source/Game/ValidateName.h"
#include "WoW/Source/Magic/MagicClient/SpellEnums.h"
#include "WoW/Source/Magic/MagicClient/SpellTable.h"
#include "WoW/Source/Magic/MagicClient/Spell_C.h"
#include "WoW/Source/Object/ObjectClient/Item_C.h"
#include "WoW/Source/Object/ObjectClient/Player_C.h"
#include "WoW/Source/Object/ObjectClient/UnitCombatLog_C.h"
#include "WoW/Source/ObjectMgrClient/ObjectMgrClient.h"
#include "WoW/Source/Ui/ActionBarFrame.h"
#include "WoW/Source/Ui/ChatFrame.h"
#include "WoW/Source/Ui/GameUI.h"
#include "WoW/Source/Ui/PetInfo.h"
#include "WoW/Source/Ui/ScriptEvents.h"
#include "WoW/Source/Ui/TradeSkillFrame.h"
#include "WoW/Source/Ui/Tutorial.h"
#include "WoW/Source/Ui/Types.h"
#include "WoW/Source/Ui/UIMacros.h"
#include "WoW/Source/SoundInterface/SoundInterface2.h"
#include "WoW/Source/Magic/Spell.h"
#include "WoW/Source/Object/ObjectClient/AuraData.h"
#include "WoW/Source/DB/Rec/SkillRaceClassInfoRec.h"
#include "Engine/Source/BlizzardCore/SFile2-Core.h"
#include "WoW/Source/DB/Rec/SpellVisualEffectNameRec.h"
#include "WoW/Source/DB/Rec/SpellVisualKitRec.h"
#include "WoW/Source/DB/Rec/SpellVisualRec.h"
#include <cstdio>
#include <cstdint>
#include "Engine/Source/FrameScript/FrameScript_Object.h"
#include "Engine/Source/FrameXML/LoadXML.h"
#include "WoW/Source/DB/Rec/SkillLineRec.h"
#include "WoW/Source/DB/DBClient/CreatureStats_C.h"
#include "WoW/Source/DB/Rec/ChrClassesRec.h"
#include "Engine/Source/Tempest/cmath.h"
#include "WoW/Source/Object/ObjectClient/Unit_C.h"
#include "WoW/Source/UIUtil/Tooltip.h"
#include "WoW/Source/WowSvcs/WowSvcsClient/ClientServices.h"
#include "WoW/Source/Net/Types.h"
#include "Engine/Source/Base/CDataStore.h"

// STATIC: 0x00BE8E24
TSGrowableArray<SpellUsableInfo> s_shapeshiftSpells;

// STATIC: 0x00BE8E54
TSGrowableArray<SpellUsableInfo> CGSpellBook::m_combatFeedbackSpells;

// STATIC: 0x00BE5D84
int32_t CGSpellBook::m_autoRangedSpell;

// STATIC: 0x00BE8DA8
uint32_t CGSpellBook::m_interruptSchoolMask;

// STATIC: 0x00BE8DAC
uint32_t CGSpellBook::m_interruptSpecialSchoolMask;

// STATIC: 0x00BE8DB0
uint32_t CGSpellBook::m_silenceSchoolMask;

// STATIC: 0x00BE8DB4
uint32_t CGSpellBook::m_silenceSpecialSchoolMask;

// STATIC: 0x00BE7D98
uint32_t s_petSpellList[MAXIMUM_LEARNED_SPELLS];

// STATIC: 0x00BE8DA4
uint32_t CGSpellBook::m_numPetSpells;

// STATIC: 0x00BE8DB8
TSBitField<TSFixedArray<uint32_t> > s_knownSpellBits;

// STATIC: 0x00BE8DD8
TSFixedArray<int32_t> CGSpellBook::m_languageSpells;

// Inferred name: length of the multi-cast totem spell table below.
static const int32_t NUM_MULTI_CAST_SPELLS = 4;

// STATIC: 0x00ACCCCC
static int32_t s_multiCastSpells[NUM_MULTI_CAST_SPELLS] = { 66842, 66843, 66844, 36936 };

// STATIC: 0x00BE5D68
static int32_t s_dispelMask;

// STATIC: 0x00BE5D6C
static int32_t s_skinningSpells[NUM_SKINNING_TYPES];

// STATIC: 0x00BE5D7C
static int32_t s_skinPlayerCorpseSpell;

// STATIC: 0x00BE5D80
static int32_t s_pendingCompanions;

// STATIC: 0x00BE5D88
uint32_t CGSpellBook::m_knownHighestRankSpells[MAXIMUM_LEARNED_SPELLS];

// STATIC: 0x00BE6D88
int32_t CGSpellBook::m_knownSpells[MAXIMUM_LEARNED_SPELLS];

// STATIC: 0x00BE7D88
int32_t CGSpellBook::m_summonFriendSpell;

// STATIC: 0x00BE7D8C
int32_t CGSpellBook::m_stuckSpell;

// STATIC: 0x00BE7D90
int32_t CGSpellBook::m_duelSpell;

// STATIC: 0x00BE8D98
uint32_t s_numSpells;

// STATIC: 0x00BE8D9C
int32_t CGSpellBook::m_numHighestRankSpells;

// STATIC: 0x00BE8DA0
uint32_t s_numSkillInfos;

// STATIC: 0x00BE8DC8
TSGrowableArray<SpellBookSkillInfo*> s_skillInfos;

// STATIC: 0x00BE8DE4
TSGrowableArray<int32_t> s_trackingSpells;

// STATIC: 0x00BE8DF4
TSGrowableArray<int32_t> CGSpellBook::m_companions[NUM_COMPANION_TYPES];

// STATIC: 0x00BE8E14
TSGrowableArray<int32_t> s_openLockSpells;

// STATIC: 0x00BE8E34
static TSGrowableArray<int32_t> s_dispelTypes;

// STATIC: 0x00BE8E44
static TSGrowableArray<int32_t> s_summonCreatures;

// STATIC: 0x00BE8EA0
TSGrowableArray<int32_t> CGSpellBook::m_totemSpells[MAX_TOTEMS];

// STATIC: 0x00BE8E64
static TSHashTable<SPELLSBYNAME, HASHKEY_UTF8I> s_spellsByName;

// STATIC: 0x00BE8E8C
TSGrowableArray<int32_t> CGSpellBook::m_unlearnedSpells;

// INLINED
SPELLSBYNAME::~SPELLSBYNAME() {
    this->m_spells.Clear();
}

// VERIFY: ee08c995 manual
// OFFSET: 0x0053CF10
void CGSpellBook::UpdateUsable() {
    CGActionBar::UpdateUsable();
    CGPlayer_C* player = static_cast<CGPlayer_C*>(ClntObjMgrObjectPtr(ClntObjMgrGetActivePlayer(), TYPE_PLAYER, __FILE__, __LINE__));

    if (player) {
        SpellRec spell;

        for (uint32_t i = 0; i < m_combatFeedbackSpells.m_count; i++) {
            SpellUsableInfo* info = &m_combatFeedbackSpells.m_data[i];
            STORM_ASSERT(g_spellDB.RecordExists(info->spellID));
            g_spellDB.GetRecord(info->spellID, &spell);

            WOWGUID target = { 0 };
            bool usable = Spell_C_IsUsableAction(player, &spell, target, nullptr, false);
            bool power = Spell_C_HaveSpellPower(player, &spell);
            bool noMana = !power;

            if ((usable && power) != (info->usable && !info->noMana) && usable && !noMana) {
                SendToCombatText(COMBAT_TEXT_TYPE::COMBAT_TEXT_SPELL_ACTIVE, spell.m_name_lang);
            }

            info->usable = usable;
            info->noMana = noMana;
        }

        BOOL changed = 0;

        if (s_shapeshiftSpells.m_count) {
            for (uint32_t i = 0; i < s_shapeshiftSpells.m_count; i++) {
                SpellUsableInfo* info = &s_shapeshiftSpells.m_data[i];
                STORM_ASSERT(g_spellDB.RecordExists(info->spellID));
                g_spellDB.GetRecord(info->spellID, &spell);

                WOWGUID target = { 0 };
                bool usable = Spell_C_IsUsableAction(player, &spell, target, nullptr, false);
                bool power = Spell_C_HaveSpellPower(player, &spell);

                if ((usable && power) != (info->usable && !info->noMana)) {
                    changed = 1;
                }

                info->usable = usable;
                info->noMana = !power;
            }

            if (changed) {
                FrameScript_SignalEvent(SCRIPT_EVENT_UPDATE_SHAPESHIFT_USABLE, nullptr);
            }
        }
    }

    FrameScript_SignalEvent(SCRIPT_EVENT_SPELL_UPDATE_USABLE, nullptr);
}

// VERIFY: bcebf4cf manual
// OFFSET: 0x0053F1F0
void CGSpellBook::InitializeGame() {
    s_knownSpellBits.m_numBits = g_spellDB.GetMaxID() + 1;
    s_knownSpellBits.m_array.SetCount(s_knownSpellBits.m_numBits ? ((s_knownSpellBits.m_numBits - 1) >> 5) + 1 : 0);
    CGSpellBook::m_languageSpells.SetCount(g_languagesDB.GetMaxID() + 1);
    CGSpellBook::ClearSpells();
    memset(s_petSpellList, 0, sizeof(s_petSpellList));
    CGSpellBook::m_numPetSpells = 0;
}

// VERIFY: adefcf10 manual
// OFFSET: 0x0053B540
int32_t CGSpellBook::GetSpellProgressionRank(const SpellRec* spell) {
    const char* subtext = spell->m_nameSubtext_lang;
    int32_t rank = 0;
    uint32_t length = SStrLen(subtext);

    for (uint32_t i = 0; i < length; i++) {
        if (IsNumeric(static_cast<uint16_t>(subtext[i]))) {
            rank = rank * 10 + subtext[i] - '0';
        } else if (rank) {
            return rank;
        }
    }

    return rank;
}

// VERIFY: 3e93ab26 manual
// OFFSET: 0x0053EC40
void CGSpellBook::ClearSpells() {
    if (s_knownSpellBits.m_numBits) {
        memset(s_knownSpellBits.m_array.m_data, 0, sizeof(s_knownSpellBits.m_array.m_data[0]) * s_knownSpellBits.m_array.m_count);
    }

    s_numSpells = 0;
    m_numHighestRankSpells = 0;
    memset(m_knownSpells, 0, sizeof(m_knownSpells));
    memset(m_knownHighestRankSpells, 0, sizeof(m_knownHighestRankSpells));

    for (uint32_t i = 0; i < s_skillInfos.Count(); i++) {
        if (s_skillInfos.m_data[i]) {
            delete s_skillInfos.m_data[i];
        }
    }

    for (uint32_t i = 0; i < sizeof(s_skinningSpells) / sizeof(s_skinningSpells[0]); i++) {
        s_skinningSpells[i] = 0;
    }

    s_skinPlayerCorpseSpell = 0;
    s_skillInfos.Clear();
    s_numSkillInfos = 0;
    CGSpellBook::m_duelSpell = 0;
    CGSpellBook::m_stuckSpell = 0;
    CGSpellBook::m_summonFriendSpell = 0;
    CGSpellBook::m_autoRangedSpell = 0;
    s_pendingCompanions = 0;

    for (uint32_t i = CGSpellBook::m_languageSpells.Count(); i;) {
        CGSpellBook::m_languageSpells.m_data[--i] = 0;
    }

    s_trackingSpells.Clear();

    for (uint32_t i = 0; i < sizeof(CGSpellBook::m_companions) / sizeof(CGSpellBook::m_companions[0]); i++) {
        CGSpellBook::m_companions[i].Clear();
    }

    s_openLockSpells.Clear();
    s_shapeshiftSpells.Clear();
    s_dispelTypes.Clear();
    s_summonCreatures.Clear();
    s_dispelMask = 0;
    m_combatFeedbackSpells.Clear();

    for (uint32_t i = 0; i < sizeof(CGSpellBook::m_totemSpells) / sizeof(CGSpellBook::m_totemSpells[0]); i++) {
        CGSpellBook::m_totemSpells[i].Clear();
    }
}

// VERIFY: f6883164 manual
// OFFSET: 0x00542030
void CGSpellBook::AddKnownSpell(int32_t spellId, BOOL notify, int32_t learned) {
    SpellRec spell;

    if (!g_spellDB.GetRecord(spellId, &spell)) {
        return;
    }

    s_knownSpellBits.Set(spellId);

    switch (spell.m_effect[0]) {
        case SPELL_EFFECT_SUMMON:
        case SPELL_EFFECT_SUMMON_PET: {
            int32_t creature = spell.m_effectMiscValue[0];

            if (creature) {
                uint32_t i;

                for (i = 0; i < s_summonCreatures.Count(); i++) {
                    if (s_summonCreatures.m_data[i] == creature) {
                        break;
                    }
                }

                if (i >= s_summonCreatures.Count()) {
                    *s_summonCreatures.New() = creature;
                }
            }

            break;
        }

        case SPELL_EFFECT_OPEN_LOCK: {
            *s_openLockSpells.New() = spellId;
            break;
        }

        case SPELL_EFFECT_LANGUAGE: {
            // 12213: "info.m_effectMiscValue[0] < int(m_languageSpells.Count())"
            STORM_ASSERT(spell.m_effectMiscValue[0] < int(CGSpellBook::m_languageSpells.Count()));
            CGSpellBook::m_languageSpells.m_data[spell.m_effectMiscValue[0]] = spellId;
            CGChat::UpdateLanguages();
            break;
        }

        case SPELL_EFFECT_DUEL: {
            CGSpellBook::m_duelSpell = spellId;
            break;
        }

        case SPELL_EFFECT_STUCK: {
            CGSpellBook::m_stuckSpell = spellId;
            break;
        }

        case SPELL_EFFECT_SKINNING: {
            s_skinningSpells[spell.m_effectMiscValue[0]] = spellId;
            break;
        }

        case SPELL_EFFECT_SKIN_PLAYER_CORPSE: {
            s_skinPlayerCorpseSpell = spellId;
            break;
        }

        case SPELL_EFFECT_SUMMON_RAF_FRIEND: {
            CGSpellBook::m_summonFriendSpell = spellId;
            break;
        }
    }

    if (SpellIsTrackingAura(&spell)) {
        *s_trackingSpells.New() = spellId;
    }

    for (uint32_t i = 0; i < NUM_SPELL_EFFECTS; i++) {
        if (spell.m_effect[i] != SPELL_EFFECT_DISPEL || spell.m_implicitTargetA[i] == SPELL_IMPLICIT_TARGET::TARGET_UNIT_TARGET_ENEMY) {
            continue;
        }

        uint32_t j;

        for (j = 0; j < s_dispelTypes.Count(); j++) {
            if (s_dispelTypes.m_data[j] == spell.m_effectMiscValue[i]) {
                break;
            }
        }

        if (j >= s_dispelTypes.Count()) {
            *s_dispelTypes.New() = spell.m_effectMiscValue[i];
        }
    }

    if (spell.m_effect[0] == SPELL_EFFECT_STEAL_BENEFICIAL_BUFF && spell.m_implicitTargetA[0] == SPELL_IMPLICIT_TARGET::TARGET_UNIT_TARGET_ENEMY) {
        SpellDispelTypeRec* dispel = g_spellDispelTypeDB.GetRecord(spell.m_effectMiscValue[0]);

        if (dispel && dispel->m_mask) {
            s_dispelMask = dispel->m_mask;
        } else {
            s_dispelMask = 1 << spell.m_effectMiscValue[0];
        }
    }

    if (spell.m_attributesExD & SPELL_ATTR4::SPELL_ATTR4_AUTO_RANGED_COMBAT) {
        CGSpellBook::m_autoRangedSpell = spellId;
    }

    if (spell.m_attributesExD & SPELL_ATTR4::SPELL_ATTR4_COMBAT_FEEDBACK_WHEN_USABLE) {
        uint32_t i;

        for (i = 0; i < m_combatFeedbackSpells.Count(); i++) {
            SpellRec other;
            STORM_ASSERT(g_spellDB.RecordExists(m_combatFeedbackSpells[i].spellID));
            g_spellDB.GetRecord(m_combatFeedbackSpells.m_data[i].spellID, &other);

            if (SStrCmp(spell.m_name_lang, other.m_name_lang, STORM_MAX_STR)) {
                continue;
            }

            int32_t rank = CGSpellBook::GetSpellProgressionRank(&spell);

            if (!rank) {
                rank = spell.m_spellLevel;
            }

            int32_t otherRank = CGSpellBook::GetSpellProgressionRank(&other);

            if (!otherRank) {
                otherRank = other.m_spellLevel;
            }

            if (static_cast<uint32_t>(rank) > static_cast<uint32_t>(otherRank)) {
                m_combatFeedbackSpells.m_data[i].spellID = spellId;
            }

            break;
        }

        if (i >= m_combatFeedbackSpells.Count()) {
            SpellUsableInfo* info = m_combatFeedbackSpells.New();
            info->spellID = spellId;
            info->usable = 0;
            info->noMana = 0;
        }
    }

    if (spell.m_attributesExB & (SPELL_ATTR2::SPELL_ATTR2_INCLUDE_IN_ADVANCED_COMBAT_LOG | SPELL_ATTR2::SPELL_ATTR2_DO_NOT_CONSUME_IF_GAINED_DURING_CAST)) {
        Spell_C_SetCooldownLeft(spell.m_ID, 0, spell.m_category, spell.m_recoveryTime, 0, true, 0);
    }

    if (!(spell.m_attributesExB & SPELL_ATTR2::SPELL_ATTR2_NO_SHAPESHIFT_UI)) {
        bool shapeshift = false;

        for (uint32_t i = 0; i < NUM_SPELL_EFFECTS; i++) {
            if (spell.m_effectAura[i] == SPELL_AURA_MOD_SHAPESHIFT || (spell.m_attributesExB & SPELL_ATTR2::SPELL_ATTR2_USE_SHAPESHIFT_BAR)) {
                shapeshift = true;
                break;
            }
        }

        if (shapeshift) {
            CGPlayer_C* player = static_cast<CGPlayer_C*>(ClntObjMgrObjectPtr(ClntObjMgrGetActivePlayer(), TYPE_PLAYER, __FILE__, __LINE__));
            uint32_t count = s_shapeshiftSpells.Count();

            if (learned) {
                for (uint32_t i = 0; i < count; i++) {
                    if (s_shapeshiftSpells.m_data[i].spellID != learned) {
                        continue;
                    }

                    s_shapeshiftSpells.m_data[i].spellID = spellId;
                    WOWGUID target = WOWGUID();
                    s_shapeshiftSpells.m_data[i].usable = Spell_C_IsUsableAction(player, &spell, target, nullptr, false);
                    s_shapeshiftSpells.m_data[i].noMana = !Spell_C_HaveSpellPower(player, &spell);
                    Script_SendUniqueSignal(SCRIPT_EVENT_UPDATE_SHAPESHIFT_FORMS);
                    break;
                }
            } else {
                uint32_t i;

                for (i = 0; i < count; i++) {
                    if (s_shapeshiftSpells.m_data[i].spellID == spellId) {
                        break;
                    }
                }

                if (i >= count) {
                    s_shapeshiftSpells.SetCount(count + 1);
                    s_shapeshiftSpells.m_data[count].spellID = spellId;
                    WOWGUID target = WOWGUID();
                    s_shapeshiftSpells.m_data[count].usable = Spell_C_IsUsableAction(player, &spell, target, nullptr, false);
                    s_shapeshiftSpells.m_data[count].noMana = !Spell_C_HaveSpellPower(player, &spell);
                    qsort(s_shapeshiftSpells.m_data, s_shapeshiftSpells.Count(), sizeof(s_shapeshiftSpells.m_data[0]), SortSpellUsableInfo);
                    Script_SendUniqueSignal(SCRIPT_EVENT_UPDATE_SHAPESHIFT_FORMS);
                }
            }
        }
    }

    if (spell.m_attributes & SPELL_ATTR0::SPELL_ATTR0_DO_NOT_DISPLAY_SPELLBOOK_AURA_ICON_COMBAT_LOG) {
        return;
    }

    if (spell.m_attributes & SPELL_ATTR0::SPELL_ATTR0_IS_TRADESKILL) {
        if (notify) {
            CGGameUI::DisplayError(ERR_LEARN_RECIPE_S, spell.m_name_lang);
        }

        return;
    }

    CGSpellBook::AddSpellToNameCache(spellId, 0);

    if (SpellIsCallCompanion(&spell)) {
        int32_t type = CGSpellBook::GetCompanionType(&spell);
        *CGSpellBook::m_companions[type].New() = spellId;

        if (type == COMPANION_TYPE_CRITTER) {
            CGTutorial::TriggerTutorial(TUTORIAL::TUTORIAL_COMPANIONS);
        } else if (type == COMPANION_TYPE_MOUNT) {
            CGTutorial::TriggerTutorial(TUTORIAL::TUTORIAL_MOUNTS);
        }

        WOWGUID requester = { 0 };
        requester.m_guid = static_cast<uint32_t>(spellId) | WOWGUID_SPELL_QUERY_TAG;
        CreatureStats_C* creature = g_creatureDBCache.GetRecord(spell.m_effectMiscValue[0], requester, CGSpellBook::CompanionCallback, reinterpret_cast<void*>(static_cast<intptr_t>(notify)), false);

        if (!creature) {
            s_pendingCompanions++;
            return;
        }

        if (notify) {
            CGGameUI::DisplayError(ERR_LEARN_COMPANION_S, creature->m_name[0]);
            CGSpellBook::UpdateCompanions();
            FrameScript_SignalEvent(SCRIPT_EVENT_COMPANION_LEARNED, nullptr);
        }

        return;
    }

    if (notify) {
        char name[512];

        if (*spell.m_nameSubtext_lang) {
            SStrPrintf(name, sizeof(name), "%s (%s)", spell.m_name_lang, spell.m_nameSubtext_lang);
        } else {
            SStrCopy(name, spell.m_name_lang, sizeof(name));
        }

        CGGameUI::DisplayError(spell.m_attributes & SPELL_ATTR0::SPELL_ATTR0_IS_ABILITY ? ERR_LEARN_ABILITY_S : ERR_LEARN_SPELL_S, name);
    }

    if (spell.m_attributesExD & SPELL_ATTR4::SPELL_ATTR4_NOT_IN_SPELLBOOK) {
        return;
    }

    CGPlayer_C* player = static_cast<CGPlayer_C*>(ClntObjMgrObjectPtr(ClntObjMgrGetActivePlayer(), TYPE_PLAYER, __FILE__, __LINE__));
    int32_t updateMultiCast = 0;
    bool canTriggerTotemTutorial = CanTriggerTutorial(TUTORIAL::TUTORIAL_TOTEM_BAR);

    if (spell.m_attributesExG & SPELL_ATTR7::SPELL_ATTR7_CAN_BE_MULTI_CAST) {
        for (uint32_t i = 0; i < NUM_SPELL_REQUIRED_TOTEM_CATEGORIES; i++) {
            int32_t category = spell.m_requiredTotemCategoryID[i];
            uint32_t slotMask = CGActionBar::GetMultiCastSlotMaskForTotemCategory(category);

            for (uint32_t slot = 0; slot < MAX_TOTEMS; slot++) {
                if (!((1 << slot) & slotMask)) {
                    continue;
                }

                TSGrowableArray<int32_t>& totems = CGSpellBook::m_totemSpells[slot];
                uint32_t j;

                for (j = 0; j < totems.Count(); j++) {
                    if (totems.m_data[j] == spellId) {
                        break;
                    }
                }

                if (j < totems.Count()) {
                    continue;
                }

                bool found = false;
                int32_t replace = -1;
                uint32_t rank = CGSpellBook::GetSpellProgressionRank(&spell);

                if (!rank) {
                    rank = spell.m_spellLevel;
                }

                if (rank) {
                    SpellRec other;

                    for (j = 0; j < totems.Count(); j++) {
                        if (!g_spellDB.GetRecord(totems.m_data[j], &other)) {
                            continue;
                        }

                        if (SStrCmp(spell.m_name_lang, other.m_name_lang, STORM_MAX_STR)) {
                            continue;
                        }

                        found = true;
                        uint32_t otherRank = CGSpellBook::GetSpellProgressionRank(&other);

                        if (!otherRank) {
                            otherRank = other.m_spellLevel;
                        }

                        if (otherRank < rank) {
                            replace = j;
                        }

                        break;
                    }
                }

                if (found) {
                    if (replace >= 0) {
                        totems.m_data[replace] = spellId;
                        updateMultiCast = notify;
                    }
                } else {
                    int32_t* entry = totems.New();

                    if (entry) {
                        *entry = spellId;
                    }

                    updateMultiCast = notify;
                }

                // The native test is inverted: it only triggers once the tutorial can no longer trigger.
                if (!canTriggerTotemTutorial && updateMultiCast && player && player->m_bag.FindTotemCategory(category, BAG_SEARCH_BANK)) {
                    CGTutorial::TriggerTutorial(TUTORIAL::TUTORIAL_TOTEM_BAR);
                    canTriggerTotemTutorial = true;
                }
            }
        }
    }

    int32_t skillLine = 0;

    if (player) {
        SkillLineAbilityRec* ability = player->LookupAbility(spellId);

        if (ability) {
            const SkillRaceClassInfoRec* info = SpellTableLookupInfo(player->m_unit->raceID, player->m_unit->classId, ability->m_skillLine);

            if (info && !(info->m_flags & SKILL_RACE_CLASS_FLAG_NO_SPELLBOOK_SKILL)) {
                skillLine = info->m_skillID;
            }
        }
    }

    int32_t tab = -1;

    for (uint32_t i = 0; i < s_numSkillInfos; i++) {
        if (s_skillInfos.m_data[i]->m_skillLine == skillLine) {
            s_skillInfos.m_data[i]->m_count++;
            tab = i;
            break;
        }
    }

    if (tab == -1) {
        if (s_numSkillInfos == s_skillInfos.Count()) {
            s_skillInfos.SetCount(s_numSkillInfos + 1);
            s_skillInfos.m_data[s_numSkillInfos] = static_cast<SpellBookSkillInfo*>(SMemAlloc(sizeof(SpellBookSkillInfo), __FILE__, __LINE__, 0));
        }

        s_skillInfos.m_data[s_numSkillInfos]->m_skillLine = skillLine;
        s_skillInfos.m_data[s_numSkillInfos]->m_count = 1;
        s_skillInfos.m_data[s_numSkillInfos++]->m_visibleCount = 1;
    }

    m_knownSpells[s_numSpells++] = spellId;

    if (notify) {
        CGSpellBook::UpdateSpells(1, 0, 1);

        if (tab == -1) {
            for (uint32_t i = 0; i < s_numSkillInfos; i++) {
                if (s_skillInfos.m_data[i]->m_skillLine == skillLine) {
                    tab = i;
                    break;
                }
            }
        }

        FrameScript_SignalEvent(SCRIPT_EVENT_LEARNED_SPELL_IN_TAB, "%d", tab + 1);
        CGTutorial::TriggerTutorial(TUTORIAL::TUTORIAL_SPELLBOOK);

        for (uint32_t i = 0; i < sizeof(s_multiCastSpells) / sizeof(s_multiCastSpells[0]); i++) {
            if (s_multiCastSpells[i] == spellId) {
                updateMultiCast = 1;
                break;
            }
        }

        if (player && player->m_unit->unitFieldLevel <= 10 && CGSpellBook::GetSpellProgressionRank(&spell) <= 1 && !(spell.m_attributes & SPELL_ATTR0::SPELL_ATTR0_PASSIVE) && !(spell.m_attributesExB & SPELL_ATTR2::SPELL_ATTR2_USE_SHAPESHIFT_BAR) && !SpellRec::HasAura(&spell, SPELL_AURA_MOD_SHAPESHIFT)) {
            int32_t offset = GetActionBarPageOffset(player, &spell);

            for (int32_t slot = offset; slot < offset + 12; slot++) {
                if (!CGActionBar::HasAction(slot)) {
                    CGGameUI::SetCursorSpell(spell.m_ID);
                    CGActionBar::PutActionInSlot(slot);
                    break;
                }
            }
        }
    }

    if (updateMultiCast) {
        CGActionBar::UpdateMultiCastBar();
    }
}

// VERIFY: fe19e0f0 auto
// OFFSET: 0x0053CEC0
void CGSpellBook::UpdateCompanions() {
    if (s_pendingCompanions) {
        return;
    }

    bool sorted = false;

    for (uint32_t i = 0; i < sizeof(CGSpellBook::m_companions) / sizeof(CGSpellBook::m_companions[0]); i++) {
        if (CGSpellBook::m_companions[i].Count()) {
            qsort(CGSpellBook::m_companions[i].m_data, CGSpellBook::m_companions[i].Count(), sizeof(CGSpellBook::m_companions[i].m_data[0]), SortCompanions);
            sorted = true;
        }
    }

    if (sorted) {
        FrameScript_SignalEvent(SCRIPT_EVENT_COMPANION_UPDATE, nullptr);
    }
}

// VERIFY: 3365a24e manual
// OFFSET: 0x0053CA70
void CGSpellBook::UpdateSpells(BOOL sortSpells, BOOL sortPetSpells, BOOL updateSchoolMasks) {
    if (sortSpells) {
        qsort(s_skillInfos.m_data, s_numSkillInfos, sizeof(s_skillInfos.m_data[0]), SortSkillInfoByName);
        qsort(m_knownSpells, s_numSpells, sizeof(m_knownSpells[0]), SortSpellsForDisplay);

        if (s_trackingSpells.Count()) {
            qsort(s_trackingSpells.m_data, s_trackingSpells.Count(), sizeof(s_trackingSpells.m_data[0]), SortSpellsForDisplay);
        }
    }

    if (sortPetSpells) {
        qsort(s_petSpellList, CGSpellBook::m_numPetSpells, sizeof(s_petSpellList[0]), SortSpellsForDisplay);
    }

    uint32_t spellOffset = 0;
    m_numHighestRankSpells = 0;
    memset(m_knownHighestRankSpells, 0, sizeof(m_knownHighestRankSpells));

    for (uint32_t tab = 0; tab < s_numSkillInfos; tab++) {
        SpellRec previous;
        SpellRec current;
        int32_t visible = 0;
        bool found = g_spellDB.GetRecord(m_knownSpells[spellOffset], &previous) != 0;
        spellOffset++;

        if (found && s_skillInfos.m_data[tab]->m_count) {
            int32_t* spell = &m_knownSpells[spellOffset];
            uint32_t index = 0;

            while (true) {
                if (!g_spellDB.GetRecord(*spell, &current)) {
                    visible++;
                    STORM_ASSERT(m_numHighestRankSpells >= 0 && m_numHighestRankSpells < ARRSIZE(m_knownHighestRankSpells));
                    STORM_ASSERT(spellOffset + index - 1 < ARRSIZE(m_knownSpells)); // 12213: "spellOffset+index-1 >= 0 && spellOffset+index-1 < ARRSIZE(m_knownSpells)"
                    m_knownHighestRankSpells[m_numHighestRankSpells++] = m_knownSpells[spellOffset + index - 1];
                    break;
                }

                if (SStrCmp(current.m_name_lang, previous.m_name_lang, STORM_MAX_STR) || !CGSpellBook::GetSpellProgressionRank(&current)) {
                    visible++;
                    STORM_ASSERT(m_numHighestRankSpells >= 0 && m_numHighestRankSpells < ARRSIZE(m_knownHighestRankSpells));
                    STORM_ASSERT(spellOffset + index - 1 < ARRSIZE(m_knownSpells)); // 12213: "spellOffset+index-1 >= 0 && spellOffset+index-1 < ARRSIZE(m_knownSpells)"
                    m_knownHighestRankSpells[m_numHighestRankSpells++] = spell[-1];
                    previous = current;
                }

                spell++;

                if (++index >= static_cast<uint32_t>(s_skillInfos.m_data[tab]->m_count)) {
                    break;
                }
            }
        }

        s_skillInfos.m_data[tab]->m_visibleCount = visible;
        spellOffset += s_skillInfos.m_data[tab]->m_count - 1;
    }

    if (updateSchoolMasks) {
        CGSpellBook::m_interruptSchoolMask = 0;
        CGSpellBook::m_interruptSpecialSchoolMask = 0;
        CGSpellBook::m_silenceSchoolMask = 0;
        CGSpellBook::m_silenceSpecialSchoolMask = 0;

        for (uint32_t i = 0; i < s_numSpells; i++) {
            SpellRec spell;

            if (!g_spellDB.GetRecord(m_knownSpells[i], &spell)) {
                continue;
            }

            for (uint32_t index = 0; index < NUM_SPELL_EFFECTS; index++) {
                if (spell.m_effect[index] == SPELL_EFFECT_APPLY_AURA) {
                    if (spell.m_effectAura[index] == SPELL_AURA_MOD_SILENCE) {
                        CGSpellBook::m_silenceSchoolMask |= spell.m_schoolMask;
                    }
                } else if (spell.m_effect[index] == SPELL_EFFECT_INTERRUPT_CAST) {
                    CGSpellBook::m_interruptSchoolMask |= spell.m_schoolMask;
                }
            }

            if (spell.m_attributesExG & SPELL_ATTR7::SPELL_ATTR7_CAN_CAUSE_INTERRUPT) {
                CGSpellBook::m_interruptSpecialSchoolMask |= spell.m_schoolMask;
            }

            if (spell.m_attributesExG & SPELL_ATTR7::SPELL_ATTR7_CAN_CAUSE_SILENCE) {
                CGSpellBook::m_silenceSpecialSchoolMask |= spell.m_schoolMask;
            }
        }
    }

    if (sortSpells || sortPetSpells) {
        CGUIMacros::UpdateMacroSpells();
    }

    FrameScript_SignalEvent(SCRIPT_EVENT_SPELLS_CHANGED, nullptr);
}

// VERIFY: 5c7e305b manual
// OFFSET: 0x0053B970
int32_t GetActionBarPageOffset(const CGPlayer_C* player, const SpellRec* spell) {
    uint8_t classId = player->m_unit->classId;

    if (classId != CLASS_WARRIOR && classId != CLASS_ROGUE && classId != CLASS_DRUID) {
        return 0;
    }

    SpellShapeshiftFormRec* form;

    if ((spell->m_shapeshiftMask[0] || spell->m_shapeshiftMask[1]) && !(spell->m_attributesExB & SPELL_ATTR2::SPELL_ATTR2_ALLOW_WHILE_NOT_SHAPESHIFTED_CASTER_FORM)) {
        uint32_t mask = spell->m_shapeshiftMask[0];
        bool high = false;

        if (!mask) {
            mask = spell->m_shapeshiftMask[1];
            high = true;
        }

        int32_t index = 1;

        for (; mask; index++) {
            if (mask & 1) {
                break;
            }

            mask >>= 1;
        }

        if (high) {
            index += SPELL_MASK_BITS_PER_WORD;
        }

        form = g_spellShapeshiftFormDB.GetRecord(index);
    } else {
        if (classId != CLASS_WARRIOR) {
            return 0;
        }

        form = g_spellShapeshiftFormDB.GetRecord(player->GetShapeshiftForm());
    }

    if (!form) {
        return 0;
    }

    return 12 * (form->m_bonusActionBar + 5);
}

// VERIFY: aefb1bad auto
// OFFSET: 0x0053BA40
int __cdecl SortSkillInfoByName(const void* a, const void* b) {
    STORM_ASSERT(a);
    STORM_ASSERT(b);

    int32_t skillA = (*static_cast<SpellBookSkillInfo* const*>(a))->m_skillLine;

    if (!skillA) {
        return -1;
    }

    int32_t skillB = (*static_cast<SpellBookSkillInfo* const*>(b))->m_skillLine;

    if (!skillB) {
        return 1;
    }

    SkillLineRec* recA = g_skillLineDB.GetRecord(skillA);
    SkillLineRec* recB = g_skillLineDB.GetRecord(skillB);

    if (!recA || !recB) {
        return 0;
    }

    return SStrSortUTF8I(recA->m_displayName_lang, recB->m_displayName_lang, STORM_MAX_STR);
}

// VERIFY: 10561fff manual
// OFFSET: 0x0053C680
int __cdecl SortSpellUsableInfo(const void* a, const void* b) {
    STORM_ASSERT(a);
    STORM_ASSERT(b);

    SpellRec spellA;
    SpellRec spellB;

    if (!g_spellDB.GetRecord(static_cast<const SpellUsableInfo*>(a)->spellID, &spellA) || !g_spellDB.GetRecord(static_cast<const SpellUsableInfo*>(b)->spellID, &spellB)) {
        return 0;
    }

    if (spellA.m_stanceBarOrder < 0 && spellB.m_stanceBarOrder < 0) {
        return spellA.m_ID >= spellB.m_ID ? 1 : -1;
    }

    if (spellA.m_stanceBarOrder == -1) {
        return 1;
    }

    if (spellB.m_stanceBarOrder == -1) {
        return -1;
    }

    if (spellA.m_stanceBarOrder == spellB.m_stanceBarOrder) {
        return 0;
    }

    return spellA.m_stanceBarOrder >= spellB.m_stanceBarOrder ? 1 : -1;
}

// VERIFY: 19695381 auto
// OFFSET: 0x0053C7C0
int __cdecl SortCompanions(const void* a, const void* b) {
    STORM_ASSERT(a);
    STORM_ASSERT(b);

    CreatureStats_C* creatureA = nullptr;
    CreatureStats_C* creatureB = nullptr;
    SpellRec spell;

    if (g_spellDB.GetRecord(*static_cast<const int32_t*>(a), &spell)) {
        WOWGUID requester = WOWGUID();
        creatureA = g_creatureDBCache.GetRecord(spell.m_effectMiscValue[0], requester, nullptr, nullptr, false);
    }

    if (g_spellDB.GetRecord(*static_cast<const int32_t*>(b), &spell)) {
        WOWGUID requester = WOWGUID();
        creatureB = g_creatureDBCache.GetRecord(spell.m_effectMiscValue[0], requester, nullptr, nullptr, false);
    }

    if (creatureA && creatureB) {
        return SStrSortUTF8I(creatureA->m_name[0], creatureB->m_name[0], STORM_MAX_STR);
    }

    return static_cast<int>(creatureB - creatureA);
}

// VERIFY: d0921763 manual
// OFFSET: 0x0053C430
static void MakeSpellVisualEffectNameLocal(int32_t id) {
    if (!id) {
        return;
    }

    SpellVisualEffectNameRec* effect = g_spellVisualEffectNameDB.GetRecord(id);

    if (!effect) {
        return;
    }

    char path[260];
    strcpy(path, effect->m_fileName);
    SStrLower(path);
    char* extension = strrchr(path, '.');

    if (!extension) {
        return;
    }

    if (!strcmp(extension, ".mdl") || !strcmp(extension, ".mdx")) {
        strcpy(extension, ".m2");
    }

    SFile::MakeFileLocal(path, 1, false);

    for (uint32_t i = 0; i < 4; i++) {
        sprintf(extension, "%02d.skin", i);

        if (!SFile::MakeFileLocal(path, 1, false)) {
            break;
        }
    }
}

// VERIFY: a19bd6f1 auto
// OFFSET: 0x0053C520
static void MakeSpellVisualKitLocal(int32_t id) {
    if (!id) {
        return;
    }

    SpellVisualKitRec* kit = g_spellVisualKitDB.GetRecord(id);

    if (!kit) {
        return;
    }

    MakeSpellVisualEffectNameLocal(kit->m_headEffect);
    MakeSpellVisualEffectNameLocal(kit->m_chestEffect);
    MakeSpellVisualEffectNameLocal(kit->m_baseEffect);
    MakeSpellVisualEffectNameLocal(kit->m_leftHandEffect);
    MakeSpellVisualEffectNameLocal(kit->m_rightHandEffect);
    MakeSpellVisualEffectNameLocal(kit->m_breathEffect);
    MakeSpellVisualEffectNameLocal(kit->m_leftWeaponEffect);
    MakeSpellVisualEffectNameLocal(kit->m_rightWeaponEffect);

    for (uint32_t i = 0; i < NUM_SPELL_VISUAL_SPECIAL_EFFECTS; i++) {
        MakeSpellVisualEffectNameLocal(kit->m_specialEffect[i]);
    }

    MakeSpellVisualEffectNameLocal(kit->m_worldEffect);
}

// VERIFY: 4e059ff6 auto
// OFFSET: 0x0053E810
void CGSpellBook::MakeKnownSpellVisualKitsLocal(int32_t SpellVisualRec::* kit) {
    SpellRec spell;

    for (uint32_t i = 0; i < s_numSpells; i++) {
        if (!g_spellDB.GetRecord(m_knownSpells[i], &spell)) {
            continue;
        }

        for (uint32_t j = 0; j < NUM_SPELL_VISUALS; j++) {
            if (!spell.m_spellVisualID[j]) {
                continue;
            }

            SpellVisualRec* visual = g_spellVisualDB.GetRecord(spell.m_spellVisualID[j]);

            if (visual) {
                MakeSpellVisualKitLocal(visual->*kit);
            }
        }
    }
}

// VERIFY: 1d27c5ca manual
// OFFSET: 0x0053E930
void CGSpellBook::MakeKnownSpellMissilesLocal() {
    SpellRec spell;

    for (uint32_t i = 0; i < s_numSpells; i++) {
        if (!g_spellDB.GetRecord(m_knownSpells[i], &spell)) {
            continue;
        }

        for (uint32_t j = 0; j < NUM_SPELL_VISUALS; j++) {
            if (!spell.m_spellVisualID[j]) {
                continue;
            }

            SpellVisualRec* visual = g_spellVisualDB.GetRecord(spell.m_spellVisualID[j]);

            if (visual && visual->m_hasMissile) {
                MakeSpellVisualEffectNameLocal(visual->m_missileModel);
            }
        }
    }
}

// OFFSET: 0x0053EA40
void CGSpellBook::MakeKnownSpellModelsLocal() {
    MakeKnownSpellMissilesLocal();
    MakeKnownSpellVisualKitsLocal(&SpellVisualRec::m_castKit);
    MakeKnownSpellVisualKitsLocal(&SpellVisualRec::m_stateKit);
    MakeKnownSpellVisualKitsLocal(&SpellVisualRec::m_channelKit);
    MakeKnownSpellVisualKitsLocal(&SpellVisualRec::m_missileTargetingKit);
    MakeKnownSpellVisualKitsLocal(&SpellVisualRec::m_instantAreaKit);
    MakeKnownSpellVisualKitsLocal(&SpellVisualRec::m_persistentAreaKit);
    MakeKnownSpellVisualKitsLocal(&SpellVisualRec::m_impactKit);
    MakeKnownSpellVisualKitsLocal(&SpellVisualRec::m_casterImpactKit);
    MakeKnownSpellVisualKitsLocal(&SpellVisualRec::m_targetImpactKit);
    MakeKnownSpellVisualKitsLocal(&SpellVisualRec::m_impactAreaKit);
    MakeKnownSpellVisualKitsLocal(&SpellVisualRec::m_precastKit);
    MakeKnownSpellVisualKitsLocal(&SpellVisualRec::m_stateDoneKit);
}

// VERIFY: 356de315 auto
// OFFSET: 0x0053EAA0
void PrefetchSpellVisuals(int32_t spellId) {
    SpellRec spell;

    if (!g_spellDB.GetRecord(spellId, &spell)) {
        return;
    }

    for (uint32_t i = 0; i < NUM_SPELL_VISUALS; i++) {
        if (!spell.m_spellVisualID[i]) {
            continue;
        }

        SpellVisualRec* visual = g_spellVisualDB.GetRecord(spell.m_spellVisualID[i]);

        if (!visual) {
            continue;
        }

        if (visual->m_hasMissile) {
            MakeSpellVisualEffectNameLocal(visual->m_missileModel);
        }

        MakeSpellVisualKitLocal(visual->m_castKit);
        MakeSpellVisualKitLocal(visual->m_stateKit);
        MakeSpellVisualKitLocal(visual->m_channelKit);
        MakeSpellVisualKitLocal(visual->m_missileTargetingKit);
        MakeSpellVisualKitLocal(visual->m_instantAreaKit);
        MakeSpellVisualKitLocal(visual->m_persistentAreaKit);
        MakeSpellVisualKitLocal(visual->m_impactKit);
        MakeSpellVisualKitLocal(visual->m_casterImpactKit);
        MakeSpellVisualKitLocal(visual->m_targetImpactKit);
        MakeSpellVisualKitLocal(visual->m_impactAreaKit);
        MakeSpellVisualKitLocal(visual->m_precastKit);
        MakeSpellVisualKitLocal(visual->m_stateDoneKit);
    }
}

// VERIFY: c8864654 auto
// OFFSET: 0x0053EBC0
void CGSpellBook::CompanionCallback(int32_t id, const WOWGUID& guid, void* param, bool success) {
    if (s_pendingCompanions <= 0) {
        return;
    }

    int32_t remaining = --s_pendingCompanions;

    if (param && success) {
        WOWGUID requester = WOWGUID();
        CreatureStats_C* stats = g_creatureDBCache.GetRecord(id, requester, nullptr, nullptr, false);
        STORM_ASSERT(stats);
        CGGameUI::DisplayError(ERR_LEARN_COMPANION_S, stats->m_name[0]);
        CGSpellBook::UpdateCompanions();
        FrameScript_SignalEvent(SCRIPT_EVENT_COMPANION_LEARNED, nullptr);
    } else if (!remaining) {
        CGSpellBook::UpdateCompanions();
    }
}

// VERIFY: 7adc0202 auto
// OFFSET: 0x0053B4E0
int32_t GetSpellSlot(int32_t spellId, int32_t petSpell) {
    if (!spellId) {
        return -1;
    }

    if (!petSpell) {
        for (uint32_t i = s_numSpells; i;) {
            if (spellId == CGSpellBook::m_knownSpells[--i]) {
                return i;
            }
        }

        return -1;
    }

    for (uint32_t i = CGSpellBook::m_numPetSpells; i;) {
        if (spellId == static_cast<int32_t>(s_petSpellList[--i])) {
            return i;
        }
    }

    return -1;
}

// VERIFY: 317d9288 manual
// OFFSET: 0x0053C5F0
static uint32_t GetSpellSkillInfoIndex(int32_t spellId) {
    int32_t skillLine = 0;
    CGPlayer_C* player = static_cast<CGPlayer_C*>(ClntObjMgrObjectPtr(ClntObjMgrGetActivePlayer(), TYPE_PLAYER, __FILE__, __LINE__));

    if (player) {
        SkillLineAbilityRec* ability = player->LookupAbility(spellId);

        if (ability) {
            const SkillRaceClassInfoRec* info = SpellTableLookupInfo(player->m_unit->raceID, player->m_unit->classId, ability->m_skillLine);

            if (info && !(info->m_flags & SKILL_RACE_CLASS_FLAG_NO_SPELLBOOK_SKILL)) {
                skillLine = info->m_skillID;
            }
        }
    }

    uint32_t i = 0;

    for (; i < s_numSkillInfos; i++) {
        if (s_skillInfos.m_data[i]->m_skillLine == skillLine) {
            break;
        }
    }

    return i;
}

// VERIFY: 1b7ec0ca manual
// OFFSET: 0x0053C8B0
int __cdecl SortSpellsForDisplay(const void* a, const void* b) {
    STORM_ASSERT(a);
    STORM_ASSERT(b);

    SpellRec spellA;
    SpellRec spellB;

    if (!g_spellDB.GetRecord(*static_cast<const int32_t*>(a), &spellA) || !g_spellDB.GetRecord(*static_cast<const int32_t*>(b), &spellB)) {
        return 0;
    }

    uint32_t tabA = GetSpellSkillInfoIndex(spellA.m_ID);
    uint32_t tabB = GetSpellSkillInfoIndex(spellB.m_ID);

    if (tabA != tabB) {
        return tabA < tabB ? -1 : 1;
    }

    int result = SStrSortUTF8I(spellA.m_name_lang, spellB.m_name_lang, STORM_MAX_STR);

    if (result) {
        return result;
    }

    uint32_t rankA = CGSpellBook::GetSpellProgressionRank(&spellA);

    if (!rankA) {
        rankA = spellA.m_spellLevel;
    }

    uint32_t rankB = CGSpellBook::GetSpellProgressionRank(&spellB);

    if (!rankB) {
        rankB = spellB.m_spellLevel;
    }

    if (!rankA || !rankB) {
        return SStrSortUTF8I(spellA.m_nameSubtext_lang, spellB.m_nameSubtext_lang, STORM_MAX_STR);
    }

    if (rankA < rankB) {
        return -1;
    }

    return rankA > rankB ? 1 : 0;
}

// VERIFY: c77f786b manual
// OFFSET: 0x00541DF0
void CGSpellBook::AddSpellToNameCache(int32_t spellId, BOOL isPet) {
    SpellRec spell;

    if (!g_spellDB.GetRecord(spellId, &spell)) {
        return;
    }

    SPELLSBYNAME* entry = s_spellsByName.Ptr(spell.m_name_lang);

    if (!entry) {
        entry = s_spellsByName.New(spell.m_name_lang, 0, 0);
    }

    uint32_t rank = CGSpellBook::GetSpellProgressionRank(&spell);

    if (!rank) {
        rank = spell.m_spellLevel;
    }

    SPELLBYNAME* next = nullptr;

    for (SPELLBYNAME* node = entry->m_spells.Head(); node; node = node->m_link.Next()) {
        if (node->m_spellId == spellId) {
            return;
        }

        if (rank > node->m_rank && !isPet) {
            next = node;
            break;
        }
    }

    SPELLBYNAME* node = new (SMemAlloc(sizeof(SPELLBYNAME), __FILE__, __LINE__, 0)) SPELLBYNAME;
    node->m_spellId = spellId;
    node->m_petSpell = isPet;

    if (*spell.m_nameSubtext_lang) {
        node->m_subtext.Copy(spell.m_nameSubtext_lang);
    }

    node->m_rank = rank;

    if (next) {
        entry->m_spells.LinkNode(node, TSLIST_LINK_BEFORE, next);
    } else {
        entry->m_spells.LinkToTail(node);
    }

    CGItem_C::RemoveNameFromCache(spell.m_name_lang);
}

// VERIFY: 766957c7 auto
// OFFSET: 0x0053B480
void CGSpellBook::UpdateSelection() {
    CGActionBar::UpdateSelection();
    FrameScript_SignalEvent(SCRIPT_EVENT_CURRENT_SPELL_CAST_CHANGED, nullptr);
}

// VERIFY: e14c5005 manual
// OFFSET: 0x0053B410
int32_t CGSpellBook::GetCompanionType(const SpellRec* spell) {
    if (spell->m_effect[0] == SPELL_EFFECT_SUMMON) {
        return COMPANION_TYPE_CRITTER;
    }

    if (spell->m_effectAura[0] == SPELL_AURA_MOUNTED) {
        return COMPANION_TYPE_MOUNT;
    }

    STORM_ASSERT(!"Unknown companion spell type");
    return COMPANION_TYPE_NONE;
}

// VERIFY: d8053ee4 manual
// OFFSET: 0x0053BCE0
int32_t CGSpellBook::GetSkinningSpell(const CGObject_C* object) {
    uint32_t type = object->m_obj->m_type;

    if (type & (TYPE_PLAYER | TYPE_CORPSE)) {
        return s_skinPlayerCorpseSpell;
    }

    if (type & TYPE_UNIT) {
        return s_skinningSpells[static_cast<const CGUnit_C*>(object)->GetSkinningType()];
    }

    return 0;
}

// VERIFY: 645ce4bf auto
// OFFSET: 0x0053D990
int32_t CGSpellBook::FindCompanionSlotByID(int32_t spellId, int32_t type) {
    if (!spellId) {
        return -1;
    }

    for (int32_t slot = CGSpellBook::m_companions[type].Count(); slot > 0;) {
        slot--;

        if (spellId == CGSpellBook::m_companions[type].m_data[slot]) {
            return slot;
        }
    }

    return -1;
}

// VERIFY: 67b33918 auto
// OFFSET: 0x0053B900
bool HasPetSpell(int32_t spellId) {
    if (static_cast<uint32_t>(spellId) > static_cast<uint32_t>(g_spellDB.GetMaxID())) {
        return false;
    }

    for (uint32_t i = 0; i < MAXIMUM_LEARNED_SPELLS; i++) {
        if (s_petSpellList[i] == static_cast<uint32_t>(spellId)) {
            return true;
        }
    }

    return false;
}

// VERIFY: c806ca2e auto
// OFFSET: 0x0053F5E0
int32_t CGSpellBook::FindSpellByName(const char* name, const char* subtext, int32_t* petSpell) {
    if (!name || !*name) {
        return 0;
    }

    SPELLSBYNAME* entry = s_spellsByName.Ptr(name);

    if (!entry) {
        return 0;
    }

    SPELLBYNAME* node = entry->m_spells.Head();

    if (subtext && *subtext) {
        for (; node; node = node->m_link.Next()) {
            if (node->m_subtext.m_str && !SStrCmpUTF8I(node->m_subtext.m_str, subtext, STORM_MAX_STR)) {
                break;
            }
        }
    }

    if (!node) {
        return 0;
    }

    *petSpell = node->m_petSpell;
    return node->m_spellId;
}

// VERIFY: 586da1f3 auto
// OFFSET: 0x005401D0
int32_t FindSpellSlotByName(const char* name, const char* subtext, int32_t* petSpell) {
    return GetSpellSlot(CGSpellBook::FindSpellByName(name, subtext, petSpell), *petSpell);
}

// VERIFY: efee71cd auto
// OFFSET: 0x00540200
int32_t GetSpellIdByName(const char* name, int32_t* petSpell) {
    if (!name || !*name) {
        return 0;
    }

    char spellName[1024];
    char subtext[512];
    spellName[0] = '\0';
    subtext[0] = '\0';

    if (*name == '!') {
        name++;
    }

    SStrCopy(spellName, name, sizeof(spellName));
    int32_t spellId = CGSpellBook::FindSpellByName(spellName, subtext, petSpell);

    if (spellId) {
        return spellId;
    }

    char* paren = SStrChrR(spellName, '(');

    if (paren) {
        *paren = '\0';
        SStrCopy(subtext, paren + 1, sizeof(subtext));
    } else {
        subtext[0] = '\0';
    }

    char* current = subtext;
    int32_t chars;
    uint32_t c = sgetu8(reinterpret_cast<const uint8_t*>(current), &chars);

    while (c != static_cast<uint32_t>(-1)) {
        if (c == ')') {
            *current = '\0';
            break;
        }

        current += chars;
        c = sgetu8(reinterpret_cast<const uint8_t*>(current), &chars);
    }

    return CGSpellBook::FindSpellByName(spellName, subtext, petSpell);
}

// VERIFY: 6dbee0a0 manual
// OFFSET: 0x00540670
// Parses either (slot, "bookType") or (name[, subtext|unit]) from the Lua stack. nextArg receives
// the stack index of the first argument after the spell, e.g. the unit token for IsSpellInRange.
bool GetSlotFromLua(lua_State* L, uint32_t* slot, int32_t* petSpell, int32_t* nextArg, BOOL allowName) {
    *petSpell = 0;

    if (lua_isnumber(L, 1) && lua_isstring(L, 2)) {
        *slot = static_cast<uint32_t>(lua_tonumber(L, 1) - 1.0);

        if (*slot < MAXIMUM_LEARNED_SPELLS) {
            if (!SStrCmpI("pet", lua_tolstring(L, 2, nullptr), STORM_MAX_STR)) {
                *petSpell = 1;
            }

            if (nextArg) {
                *nextArg = 3;
            }

            return true;
        }
    } else if (allowName && lua_isstring(L, 1)) {
        WOWGUID guid;

        if (!lua_isstring(L, 2) || Script_GetGUIDFromToken(lua_tolstring(L, 2, nullptr), guid, false)) {
            *slot = GetSpellSlot(GetSpellIdByName(lua_tolstring(L, 1, nullptr), petSpell), *petSpell);

            if (nextArg) {
                *nextArg = 2;
            }
        } else {
            *slot = FindSpellSlotByName(lua_tolstring(L, 1, nullptr), lua_tolstring(L, 2, nullptr), petSpell);

            if (nextArg) {
                *nextArg = 3;
            }
        }

        return static_cast<int32_t>(*slot) >= 0;
    }

    char function[1024];
    luaL_error(L, "%s(): Invalid spell slot", FrameScript_GetCurrentFunction(L, function, sizeof(function)));
    return false;
}

// VERIFY: 50e56750 manual
// OFFSET: 0x0053DC20
const char* CGSpellBook::GetSpellTexture(int32_t slot, int32_t petSpell) {
    SpellRec spell;
    int32_t spellId = GetSpellIdBySlot(slot, petSpell);

    if (!g_spellDB.GetRecord(spellId, &spell)) {
        return nullptr;
    }

    if (spell.m_effect[0] == SPELL_EFFECT_ATTACK) {
        return CGActionBar::GetAttackTexture();
    }

    if ((spell.m_attributes & SPELL_ATTR0::SPELL_ATTR0_USES_RANGED_SLOT) && (spell.m_attributesExB & SPELL_ATTR2::SPELL_ATTR2_AUTO_REPEAT)) {
        const char* texture = CGActionBar::GetRangedTexture();

        if (texture) {
            return texture;
        }
    }

    SpellIconRec* icon = g_spellIconDB.GetRecord(spell.m_spellIconID);

    if (!icon) {
        return nullptr;
    }

    return icon->m_textureFilename;
}

// VERIFY: aa6df244 manual
// OFFSET: 0x0053D350
BOOL CGSpellBook::IsSelectedSlot(int32_t slot, int32_t petSpell) {
    STORM_ASSERT(slot >= 0);
    STORM_ASSERT(slot < MAXIMUM_LEARNED_SPELLS);

    SpellRec spell;
    int32_t spellId = GetSpellIdBySlot(slot, petSpell);

    if (!g_spellDB.GetRecord(spellId, &spell)) {
        return 0;
    }

    CGPlayer_C* player = static_cast<CGPlayer_C*>(ClntObjMgrObjectPtr(ClntObjMgrGetActivePlayer(), TYPE_PLAYER, __FILE__, __LINE__));

    if (player && spell.m_effect[0] == SPELL_EFFECT_TRADE_SKILL) {
        SkillLineAbilityRec* ability = player->LookupAbility(spell.m_ID);

        if (ability && !CGTradeSkillInfo::m_linkData && CGTradeSkillInfo::m_skillLineID == ability->m_skillLine) {
            return 1;
        }
    }

    for (uint32_t i = 0; i < NUM_SPELL_EFFECTS; i++) {
        if (spell.m_effectAura[i] != SPELL_AURA_MOD_SHAPESHIFT) {
            continue;
        }

        int32_t form = spell.m_effectMiscValue[i];

        if (form && player && static_cast<int32_t>(player->GetShapeshiftForm()) == form) {
            return 1;
        }

        break;
    }

    return 0;
}

int32_t CGSpellBook::GetKnownSlotFromHighestRankSlot(uint32_t slot) {
    int32_t index = -1;

    if (slot < static_cast<uint32_t>(m_numHighestRankSpells)) {
        int32_t spell = m_knownHighestRankSpells[slot];

        for (uint32_t i = 0; i < s_numSpells; i++) {
            if (m_knownSpells[i] == spell) {
                index = i;
                break;
            }
        }
    }

    return index;
}

// VERIFY: 6fab80de manual
// OFFSET: 0x0053B4A0
int32_t GetSpellIdBySlot(int32_t slot, int32_t petSpell) {
    if (slot < 0) {
        return 0;
    }

    if (petSpell) {
        return slot < MAXIMUM_LEARNED_SPELLS ? s_petSpellList[slot] : 0;
    }

    return static_cast<uint32_t>(slot) < s_numSpells ? CGSpellBook::m_knownSpells[slot] : 0;
}

// VERIFY: 008f2f37 manual
// OFFSET: 0x0053B930
bool HasSpell(int32_t spellId, int32_t petSpell) {
    if (GetSpellSlot(spellId, petSpell) >= 0) {
        return true;
    }

    if (petSpell) {
        return CGPetInfo::FindSpellByID(spellId) != nullptr;
    }

    return false;
}

// VERIFY: 346d7716 auto
// OFFSET: 0x0053BAC0
void CGSpellBook::UpdateCooldowns() {
    CGActionBar::SignalUpdateCooldown();

    if (s_shapeshiftSpells.Count()) {
        FrameScript_SignalEvent(SCRIPT_EVENT_UPDATE_SHAPESHIFT_COOLDOWN, nullptr);
    }

    FrameScript_SignalEvent(SCRIPT_EVENT_SPELL_UPDATE_COOLDOWN, nullptr);
}

// VERIFY: 47f87173 auto
// OFFSET: 0x0053BD10
BOOL CGSpellBook::IsTrackingSpell(int32_t spellId) {
    for (uint32_t i = s_trackingSpells.Count(); i; ) {
        i--;

        if (spellId == s_trackingSpells.m_data[i]) {
            return 1;
        }
    }

    return 0;
}

// VERIFY: 5e582599 auto
// OFFSET: 0x0053B3F0
void ClearPetSpellInfo() {
    memset(s_petSpellList, 0, sizeof(s_petSpellList));
    CGSpellBook::m_numPetSpells = 0;
}

// VERIFY: 0870e37a auto
// OFFSET: 0x0053B440
void CGSpellBook::SendCompanionUpdate(int32_t type) {
    if (type == COMPANION_TYPE_NONE) {
        FrameScript_SignalEvent(SCRIPT_EVENT_COMPANION_UPDATE, nullptr);
    } else {
        FrameScript_SignalEvent(SCRIPT_EVENT_COMPANION_UPDATE, "%s", s_companionTypes[type]);
    }
}

// VERIFY: 99fbc6c2 auto
// OFFSET: 0x0053B5A0
int32_t CGSpellBook::GetSpellRankOrLevel(const SpellRec* spell) {
    int32_t rank = CGSpellBook::GetSpellProgressionRank(spell);

    if (!rank) {
        return spell->m_spellLevel;
    }

    return rank;
}

// VERIFY: 97097f8a manual
// OFFSET: 0x0053BAF0
void CGSpellBook::PickupSpell(int32_t slot, int32_t petSpell) {
    STORM_ASSERT(slot >= 0);
    STORM_ASSERT(slot < MAXIMUM_LEARNED_SPELLS);

    if (!CGGameUI::CanPerformAction(UI_ACTION::UI_ACTION_ACTION_MANIPULATION)) {
        return;
    }

    int32_t spellId;

    if (slot < 0) {
        spellId = 0;
    } else if (petSpell) {
        spellId = slot < MAXIMUM_LEARNED_SPELLS ? s_petSpellList[slot] : 0;
    } else {
        spellId = static_cast<uint32_t>(slot) < s_numSpells ? m_knownSpells[slot] : 0;
    }

    int32_t cursorSpell = CGGameUI::GetCursorSpell();
    CGGameUI::ClearCursor(1, 1);

    if (spellId == cursorSpell) {
        if (spellId) {
            SI2::PlaySoundKit("igSpellBookSpellIconDrop", nullptr, nullptr, nullptr);
        }
    } else if (cursorSpell <= 0 && spellId) {
        if (petSpell) {
            PetAction* action = CGPetInfo::GetPetSpellAction(spellId);
            STORM_ASSERT(action);
            CGGameUI::SetCursorPetAction(action);
        } else {
            CGGameUI::SetCursorSpell(spellId);
        }

        SI2::PlaySoundKit("igSpellBookSpellIconPickup", nullptr, nullptr, nullptr);
    }
}

// VERIFY: e86b1382 auto
// OFFSET: 0x0053BBC0
void CGSpellBook::PickupCompanion(int32_t type, uint32_t index) {
    if (!CGGameUI::CanPerformAction(UI_ACTION::UI_ACTION_ACTION_MANIPULATION) || index >= CGSpellBook::m_companions[type].m_count) {
        return;
    }

    int32_t spellId = CGSpellBook::m_companions[type].m_data[index];
    int32_t cursorSpell = CGGameUI::GetCursorSpell();
    CGGameUI::ClearCursor(1, 1);

    if (spellId == cursorSpell) {
        SI2::PlaySoundKit("igSpellBookSpellIconDrop", nullptr, nullptr, nullptr);
    } else if (cursorSpell <= 0) {
        CGGameUI::SetCursorSpell(spellId);
        SI2::PlaySoundKit("igSpellBookSpellIconPickup", nullptr, nullptr, nullptr);
    }
}

// VERIFY: 95549e84 manual
// OFFSET: 0x0053BC40
void CGSpellBook::CastSpell(int32_t slot, int32_t petSpell, WOWGUID target) {
    STORM_ASSERT(slot >= 0);
    STORM_ASSERT(slot < MAXIMUM_LEARNED_SPELLS);

    if (CGGameUI::GetCursorSpell() > 0) {
        CGSpellBook::PickupSpell(slot, petSpell);
        return;
    }

    CGGameUI::ClearCursor(1, 1);

    int32_t spellId;

    if (slot < 0) {
        spellId = 0;
    } else if (petSpell) {
        spellId = slot < MAXIMUM_LEARNED_SPELLS ? s_petSpellList[slot] : 0;
    } else {
        spellId = static_cast<uint32_t>(slot) < s_numSpells ? m_knownSpells[slot] : 0;
    }

    if (!petSpell) {
        Spell_C_ClickSpell(spellId, nullptr, target);
        return;
    }

    PetAction action;
    action.SetSpell(spellId);
    CGPetInfo::SendPetAction(action, target, 0);
}

// VERIFY: cb3b2a4b manual
// OFFSET: 0x0053BD70
BOOL CGSpellBook::IsAuraCaster(WOWGUID guid, const WOWGUID* caster) {
    if (!guid.m_guid || !caster || !caster->m_guid) {
        return 0;
    }

    if (guid == *caster) {
        return 1;
    }

    CGUnit_C* unit = static_cast<CGUnit_C*>(ClntObjMgrObjectPtr(*caster, TYPE_UNIT, __FILE__, __LINE__));

    if (!unit) {
        return 0;
    }

    const WOWGUID& pet = unit->GetCharmOrSummon();

    return guid == pet || guid == *unit->GetOwnerGUID();
}

// VERIFY: 586419fd auto
// OFFSET: 0x0053BDF0
int32_t CGSpellBook::FindRaidDispel(int32_t dispelType) {
    for (uint32_t i = 0; i < s_dispelTypes.m_count; i++) {
        if (s_dispelTypes.m_data[i] == dispelType) {
            return 1;
        }
    }

    return 0;
}

// VERIFY: 53ad8165 auto
// OFFSET: 0x0053BE30
bool CGSpellBook::IsUnlearnedSpell(int32_t spellId) {
    for (uint32_t i = 0; i < CGSpellBook::m_unlearnedSpells.m_count; i++) {
        if (CGSpellBook::m_unlearnedSpells.m_data[i] == spellId) {
            return true;
        }
    }

    return false;
}

// VERIFY: 64002cc0 manual
// OFFSET: 0x0053C5B0
bool HasSpell(uint32_t spellId) {
    return spellId <= static_cast<uint32_t>(g_spellDB.GetMaxID()) && s_knownSpellBits.IsSet(spellId);
}

// VERIFY: 230462f8 manual
// OFFSET: 0x0053F550
void CGSpellBook::DelSpellFromNameCache(int32_t spellId, int32_t petSpell) {
    SpellRec spell;

    if (!g_spellDB.GetRecord(spellId, &spell)) {
        return;
    }

    SPELLSBYNAME* entry = s_spellsByName.Ptr(spell.m_name_lang);

    if (!entry) {
        return;
    }

    for (SPELLBYNAME* node = entry->m_spells.Head(); node; node = node->m_link.Next()) {
        if (node->m_spellId == spellId && node->m_petSpell == petSpell) {
            entry->m_spells.DeleteNode(node);
            break;
        }
    }
}

// VERIFY: e855f5ff auto
// OFFSET: 0x00540650
int32_t IsValidSpell(const char* name, int32_t* petSpell) {
    return GetSpellSlot(GetSpellIdByName(name, petSpell), *petSpell);
}

// VERIFY: 5b1aa4c6 auto
// OFFSET: 0x00542EB0
void CGSpellBook::ReplaceSpell(int32_t oldSpell, int32_t newSpell) {
    CGSpellBook::DelKnownSpell(oldSpell, 1);
    CGSpellBook::AddKnownSpell(newSpell, 1, oldSpell);
}

// VERIFY: bd1e6229 auto
// OFFSET: 0x00542EE0
void CGSpellBook::AddPetSpell(int32_t spellId) {
    SpellRec spell;

    if (g_spellDB.GetRecord(spellId, &spell) && !(spell.m_attributes & SPELL_ATTR0::SPELL_ATTR0_DO_NOT_DISPLAY_SPELLBOOK_AURA_ICON_COMBAT_LOG) && !(spell.m_attributesExD & SPELL_ATTR4::SPELL_ATTR4_NOT_IN_SPELLBOOK)) {
        CGSpellBook::AddSpellToNameCache(spellId, 1);
        s_petSpellList[CGSpellBook::m_numPetSpells++] = spellId;
    }
}

// VERIFY: 415a64e8 manual
// OFFSET: 0x0053D1B0
void CGSpellBook::UpdateUsablePower() {
    CGActionBar::UpdateUsablePower();

    CGUnit_C* player = ClntObjMgrGetActivePlayerObj();

    if (!player) {
        return;
    }

    SpellRec spell;

    for (uint32_t i = 0; i < m_combatFeedbackSpells.m_count; i++) {
        SpellUsableInfo* info = &m_combatFeedbackSpells.m_data[i];

        if (!info->usable) {
            continue;
        }

        STORM_ASSERT(g_spellDB.RecordExists(info->spellID));
        g_spellDB.GetRecord(info->spellID, &spell);
        bool havePower = Spell_C_HaveSpellPower(player, &spell);

        if (!havePower != info->noMana) {
            if (havePower) {
                SendToCombatText(COMBAT_TEXT_TYPE::COMBAT_TEXT_SPELL_ACTIVE, spell.m_name_lang);
            }

            info->noMana = !havePower;
        }
    }

    BOOL changed = 0;

    for (uint32_t i = 0; i < s_shapeshiftSpells.m_count; i++) {
        SpellUsableInfo* info = &s_shapeshiftSpells.m_data[i];

        if (!info->usable) {
            continue;
        }

        STORM_ASSERT(g_spellDB.RecordExists(info->spellID));
        g_spellDB.GetRecord(info->spellID, &spell);
        uint8_t noMana = !Spell_C_HaveSpellPower(player, &spell);

        if (noMana != info->noMana) {
            changed = 1;
            info->noMana = noMana;
        }
    }

    if (s_shapeshiftSpells.m_count && changed) {
        FrameScript_SignalEvent(SCRIPT_EVENT_UPDATE_SHAPESHIFT_USABLE, nullptr);
    }
}

// VERIFY: 29941820 manual
// OFFSET: 0x0053D4B0
uint32_t CGSpellBook::GetShapeshiftForm(int32_t requireForm) {
    CGUnit_C* player = ClntObjMgrGetActivePlayerObj();

    if (!player || (requireForm && !player->GetShapeshiftForm())) {
        return 0;
    }

    SpellRec spell;
    uint32_t form = s_shapeshiftSpells.m_count;

    for (; form; form--) {
        if (g_spellDB.GetRecord(s_shapeshiftSpells.m_data[form - 1].spellID, &spell) && Spell_C_IsActiveSpell(&spell, player)) {
            break;
        }
    }

    if (!form && player->GetShapeshiftForm()) {
        form = s_shapeshiftSpells.m_count + 1;
    }

    return form;
}

// VERIFY: cfe23c3b manual
// OFFSET: 0x0053D580
BOOL CGSpellBook::CanShowAura(const SpellRec* spell, const WOWGUID* caster, bool helpful) {
    if ((spell->m_attributes & SPELL_ATTR0::SPELL_ATTR0_DO_NOT_DISPLAY_SPELLBOOK_AURA_ICON_COMBAT_LOG) || (spell->m_attributesEx & SPELL_ATTR1::SPELL_ATTR1_NO_AURA_ICON)) {
        return 0;
    }

    if (spell->m_attributes & SPELL_ATTR0::SPELL_ATTR0_PASSIVE) {
        uint32_t i = 0;

        while (!Spell_IsAreaAuraEffect(spell->m_effect[i])) {
            if (++i >= NUM_SPELL_EFFECTS) {
                return 0;
            }
        }
    }

    bool hidden = helpful ? (spell->m_attributesExE & SPELL_ATTR5::SPELL_ATTR5_NO_CASTER_AURA_ICON) != 0 : (spell->m_attributesExE & SPELL_ATTR5::SPELL_ATTR5_NO_TARGET_AURA_ICON) != 0;

    if (hidden) {
        return 0;
    }

    if ((spell->m_attributesExF & SPELL_ATTR6::SPELL_ATTR6_AURA_ICON_ONLY_FOR_CASTER_LIMIT10) && !(caster->m_guid && (*caster == ClntObjMgrGetActivePlayer() || *caster == CGPetInfo::GetPet(0)))) {
        return 0;
    }

    if (!spell->m_requiredAuraVision) {
        return 1;
    }

    CGPlayer_C* player = ClntObjMgrGetActivePlayerObj();

    if (player && player->HasAuraVision(spell->m_requiredAuraVision)) {
        return 1;
    }

    return 0;
}

// VERIFY: ce8605b3 manual
// OFFSET: 0x0053D750
BOOL CGSpellBook::CanApplyAura(const AuraData* aura) {
    if (!aura) {
        STORM_ASSERT_RECOVERABLE(aura);
        return 0;
    }

    int32_t spellId = aura->m_spellId;

    if (HasSpell(static_cast<uint32_t>(spellId)) || HasPetSpell(spellId)) {
        SpellRec spell;

        if (!g_spellDB.GetRecord(spellId, &spell)) {
            return 0;
        }

        for (uint32_t i = 0; i < NUM_SPELL_EFFECTS; i++) {
            if (Spell_IsAuraEffect(spell.m_effect[i])) {
                return 1;
            }
        }
    }

    if (!aura->m_creator.m_guid) {
        return 0;
    }

    CGUnit_C* unit = static_cast<CGUnit_C*>(ClntObjMgrObjectPtr(aura->m_creator, TYPE_UNIT, __FILE__, __LINE__));

    if (!unit || !unit->m_stats) {
        return 0;
    }

    const WOWGUID& owner = *unit->GetOwnerGUID();

    if (!owner.m_guid) {
        return 0;
    }

    uint32_t entry = unit->m_obj->m_entryID;

    for (uint32_t i = 0; i < s_summonCreatures.m_count; i++) {
        if (entry == static_cast<uint32_t>(s_summonCreatures.m_data[i])) {
            return 1;
        }
    }

    return 0;
}

// VERIFY: 51d10eb7 manual
// OFFSET: 0x0053D8A0
int32_t CGSpellBook::FindRaidBuff(int32_t spellId) {
    if (!HasSpell(static_cast<uint32_t>(spellId)) && !HasPetSpell(spellId)) {
        return 0;
    }

    SpellRec spell;

    if (!g_spellDB.GetRecord(spellId, &spell) || (spell.m_attributesExC & SPELL_ATTR3::SPELL_ATTR3_HIDE_IN_RAID_FILTER) || spell.m_implicitTargetA[0] == SPELL_IMPLICIT_TARGET::TARGET_UNIT_CASTER) {
        return 0;
    }

    for (uint32_t i = 0; i < NUM_SPELL_EFFECTS; i++) {
        int32_t effect = spell.m_effect[i];

        if (effect == SPELL_EFFECT_APPLY_AREA_AURA_PARTY || effect == SPELL_EFFECT_APPLY_AREA_AURA_RAID || effect == SPELL_EFFECT_APPLY_AREA_AURA_PET || effect == SPELL_EFFECT_APPLY_AREA_AURA_OWNER || effect == SPELL_EFFECT_APPLY_AREA_AURA_FRIEND || effect == SPELL_EFFECT_APPLY_AREA_AURA_ENEMY || effect == SPELL_EFFECT_PERSISTENT_AREA_AURA) {
            return 0;
        }
    }

    return 1;
}

// VERIFY: 66b38b26 manual
// OFFSET: 0x0053D9D0
void CGSpellBook::GetAppropriateSpellRank(uint32_t* spellId, CGUnit_C* caster, CGUnit_C* target) {
    SpellRec spell;

    if (!g_spellDB.GetRecord(*spellId, &spell) || (spell.m_attributes & SPELL_ATTR0::SPELL_ATTR0_AURA_IS_DEBUFF) || (spell.m_attributesExB & SPELL_ATTR2::SPELL_ATTR2_ALLOW_LOW_LEVEL_BUFF)) {
        return;
    }

    uint32_t i = 0;

    while (!spell.m_effectAura[i]) {
        if (++i >= NUM_SPELL_EFFECTS) {
            return;
        }
    }

    if (!caster) {
        return;
    }

    if (!caster->IsActivePlayer() && caster->m_obj->m_guid != CGPetInfo::GetPet(0)) {
        return;
    }

    if (!target || !caster->CanAssist(target, false)) {
        return;
    }

    uint32_t level = target->m_unit->unitFieldLevel;

    if (target->HasSummoner()) {
        CGUnit_C* summoner = static_cast<CGUnit_C*>(ClntObjMgrObjectPtr(target->GetSummonedBy(), TYPE_UNIT, __FILE__, __LINE__));

        if (summoner) {
            level = summoner->m_unit->unitFieldLevel;
        }
    }

    int32_t maxLevel = level + 10;

    if (spell.m_spellLevel <= maxLevel) {
        return;
    }

    int32_t bestLevel = 0;
    SpellRec other;

    if (!caster->IsActivePlayer()) {
        for (uint32_t slot = CGSpellBook::m_numPetSpells; slot; ) {
            slot--;

            if (g_spellDB.GetRecord(s_petSpellList[slot], &other) && !SStrCmp(spell.m_name_lang, other.m_name_lang, STORM_MAX_STR)) {
                if (other.m_spellLevel <= maxLevel && other.m_spellLevel > bestLevel) {
                    *spellId = other.m_ID;
                    bestLevel = other.m_spellLevel;
                }
            }
        }

        return;
    }

    for (uint32_t slot = s_numSpells; slot; ) {
        slot--;

        if (g_spellDB.GetRecord(m_knownSpells[slot], &other) && !SStrCmp(spell.m_name_lang, other.m_name_lang, STORM_MAX_STR)) {
            if (other.m_spellLevel <= maxLevel && other.m_spellLevel > bestLevel) {
                *spellId = other.m_ID;
                bestLevel = other.m_spellLevel;
            }
        }
    }
}

// VERIFY: a1eaf271 manual
// OFFSET: 0x0053D680
BOOL CGSpellBook::CanStealAura(const CGUnit_C* unit, const AuraData* aura, const SpellRec* spell) {
    if (!s_dispelMask) {
        return 0;
    }

    CGPlayer_C* player = ClntObjMgrGetActivePlayerObj();

    if (!player || !player->CanAttack(unit) || (aura->m_flags & AURA_FLAG_HARMFUL)) {
        return 0;
    }

    if (spell->m_attributes & SPELL_ATTR0::SPELL_ATTR0_PASSIVE) {
        return 0;
    }

    for (uint32_t i = 0; i < NUM_SPELL_EFFECTS; i++) {
        if (((1 << i) & aura->m_flags) && Spell_IsAreaAuraEffect(spell->m_effect[i])) {
            return 0;
        }
    }

    if ((spell->m_attributesEx & (SPELL_ATTR1::SPELL_ATTR1_IS_CHANNELLED | SPELL_ATTR1::SPELL_ATTR1_IS_SELF_CHANNELLED)) || (spell->m_attributesExD & SPELL_ATTR4::SPELL_ATTR4_CANNOT_BE_STOLEN)) {
        return 0;
    }

    return (s_dispelMask & (1 << spell->m_dispelType)) != 0;
}

// VERIFY: 88e8003e auto
// OFFSET: 0x0053BD40
BOOL CGSpellBook::IsShapeshiftSpell(int32_t spellId) {
    for (uint32_t i = s_shapeshiftSpells.m_count; i; ) {
        i--;

        if (spellId == s_shapeshiftSpells.m_data[i].spellID) {
            return 1;
        }
    }

    return 0;
}

// VERIFY: f3047ba9 manual
// OFFSET: 0x0053FAD0
void CGSpellBook::DelKnownSpell(int32_t spellId, BOOL notify) {
    s_knownSpellBits.Clear(spellId);

    if (spellId == CGSpellBook::m_duelSpell) {
        CGSpellBook::m_duelSpell = 0;
    }

    if (spellId == CGSpellBook::m_stuckSpell) {
        CGSpellBook::m_stuckSpell = 0;
    }

    if (spellId == CGSpellBook::m_summonFriendSpell) {
        CGSpellBook::m_summonFriendSpell = 0;
    }

    if (spellId == CGSpellBook::m_autoRangedSpell) {
        CGSpellBook::m_autoRangedSpell = 0;
    }

    for (uint32_t i = 0; i < NUM_SKINNING_TYPES; i++) {
        if (spellId == s_skinningSpells[i]) {
            s_skinningSpells[i] = 0;
        }
    }

    if (spellId == s_skinPlayerCorpseSpell) {
        s_skinPlayerCorpseSpell = 0;
    }

    CGSpellBook::DelSpellFromNameCache(spellId, 0);

    int32_t removed = 0;

    for (uint32_t i = 0; i < MAXIMUM_LEARNED_SPELLS; i++) {
        if (m_knownSpells[i] != spellId) {
            continue;
        }

        uint32_t last = s_numSpells - 1;

        if (i < last) {
            memcpy(&m_knownSpells[i], &m_knownSpells[i + 1], sizeof(m_knownSpells[0]) * (s_numSpells - i) - sizeof(m_knownSpells[0]));
        }

        s_numSpells = last;
        m_knownSpells[last] = 0;
        removed = 1;
        break;
    }

    for (uint32_t i = CGSpellBook::m_languageSpells.m_count; i; ) {
        i--;

        if (CGSpellBook::m_languageSpells.m_data[i] == spellId) {
            CGSpellBook::m_languageSpells.m_data[i] = 0;
        }
    }

    for (uint32_t i = s_trackingSpells.m_count; i; ) {
        i--;

        if (s_trackingSpells.m_data[i] == spellId) {
            uint32_t last = s_trackingSpells.m_count - 1;

            if (i < last) {
                memcpy(&s_trackingSpells.m_data[i], &s_trackingSpells.m_data[i + 1], sizeof(int32_t) * (last - i));
            }

            s_trackingSpells.SetCount(last);
            break;
        }
    }

    for (uint32_t i = s_openLockSpells.m_count; i; ) {
        i--;

        if (s_openLockSpells.m_data[i] == spellId) {
            uint32_t last = s_openLockSpells.m_count - 1;

            if (i < last) {
                memcpy(&s_openLockSpells.m_data[i], &s_openLockSpells.m_data[i + 1], sizeof(int32_t) * (last - i));
            }

            s_openLockSpells.SetCount(last);
            break;
        }
    }

    if (!notify) {
        for (uint32_t i = s_shapeshiftSpells.m_count; i; ) {
            i--;

            if (s_shapeshiftSpells.m_data[i].spellID == spellId) {
                uint32_t last = s_shapeshiftSpells.m_count - 1;

                if (i < last) {
                    memcpy(&s_shapeshiftSpells.m_data[i], &s_shapeshiftSpells.m_data[i + 1], sizeof(SpellUsableInfo) * (last - i));
                }

                s_shapeshiftSpells.SetCount(last);
                Script_SendUniqueSignal(SCRIPT_EVENT_UPDATE_SHAPESHIFT_FORMS);
                break;
            }
        }
    }

    bool totemsEmptied = false;

    for (uint32_t t = 0; t < MAX_TOTEMS; t++) {
        TSGrowableArray<int32_t>& totems = CGSpellBook::m_totemSpells[t];

        for (uint32_t i = totems.m_count; i; ) {
            i--;

            if (totems.m_data[i] == spellId) {
                uint32_t last = totems.m_count - 1;

                if (i < last) {
                    memcpy(&totems.m_data[i], &totems.m_data[i + 1], sizeof(int32_t) * (last - i));
                }

                totems.SetCount(last);

                if (!last) {
                    totemsEmptied = true;
                }

                break;
            }
        }
    }

    uint32_t multiCast;

    for (multiCast = 0; multiCast < NUM_MULTI_CAST_SPELLS; multiCast++) {
        if (spellId == s_multiCastSpells[multiCast]) {
            break;
        }
    }

    if (multiCast < NUM_MULTI_CAST_SPELLS || totemsEmptied) {
        CGActionBar::UpdateMultiCastBar();
    }

    if (removed) {
        int32_t skillLine = 0;
        CGPlayer_C* player = ClntObjMgrGetActivePlayerObj();

        if (player) {
            SkillLineAbilityRec* ability = player->LookupAbility(spellId);

            if (ability) {
                const SkillRaceClassInfoRec* info = SpellTableLookupInfo(player->m_unit->raceID, player->m_unit->classId, ability->m_skillLine);

                if (info && !(info->m_flags & SKILL_RACE_CLASS_FLAG_NO_SPELLBOOK_SKILL)) {
                    skillLine = info->m_skillID;
                }
            }
        }

        for (uint32_t i = 0; i < s_numSkillInfos; i++) {
            SpellBookSkillInfo* skill = s_skillInfos.m_data[i];

            if (skill->m_skillLine != skillLine) {
                continue;
            }

            skill->m_count--;

            if (!s_skillInfos.m_data[i]->m_count && i < --s_numSkillInfos) {
                for (; i < s_numSkillInfos; i++) {
                    *s_skillInfos.m_data[i] = *s_skillInfos.m_data[i + 1];
                }
            }

            break;
        }
    }

    SpellRec spell;

    if (g_spellDB.GetRecord(spellId, &spell) && SpellRec::WillSummonCritter(&spell)) {
        uint32_t type = CGSpellBook::GetCompanionType(&spell);
        TSGrowableArray<int32_t>& companions = CGSpellBook::m_companions[type];
        int32_t count = companions.m_count;
        bool found = false;

        for (int32_t i = 0; i < count; i++) {
            if (companions.m_data[i] == spellId) {
                found = true;
            } else if (!found) {
                continue;
            }

            companions.m_data[i] = i == count - 1 ? 0 : companions.m_data[i + 1];
        }

        if (found) {
            companions.SetCount(count - 1);
            CGSpellBook::UpdateCompanions();
            FrameScript_SignalEvent(SCRIPT_EVENT_COMPANION_UNLEARNED, nullptr);
        }
    }

    CGSpellBook::UpdateSpells(removed, 0, 1);
}

// VERIFY: 1789a24e manual
// OFFSET: 0x0053F290
void CGSpellBook::ShutdownGame() {
    for (uint32_t i = 0; i < s_skillInfos.m_count; i++) {
        delete s_skillInfos.m_data[i];
    }

    s_skillInfos.Clear();
    s_numSkillInfos = 0;
    s_knownSpellBits.m_numBits = 0;

    if (s_knownSpellBits.m_array.m_count) {
        s_knownSpellBits.m_array.Clear();
    }

    CGSpellBook::m_languageSpells.Clear();
    s_spellsByName.Clear();
}

// STATIC: 0x00ACCCC4
const char* s_companionTypes[NUM_COMPANION_TYPES] = { "CRITTER", "MOUNT" };

// VERIFY: d9335da2 manual
// OFFSET: 0x0053C0B0
static int32_t Script_GetNumShapeshiftForms(lua_State* L) {
    lua_pushnumber(L, s_shapeshiftSpells.m_count);
    return 1;
}

// VERIFY: a27f3d8b auto
// OFFSET: 0x0053DD10
static int32_t Script_UpdateSpells(lua_State* L) {
    CGSpellBook::UpdateSpells(0, 0, 0);
    return 0;
}

// VERIFY: dd465bdc manual
// OFFSET: 0x0053B5C0
static int32_t Script_GetNumSpellTabs(lua_State* L) {
    lua_pushnumber(L, s_numSkillInfos);
    return 1;
}

// VERIFY: 0a46e79d manual
// OFFSET: 0x0053B6C0
static int32_t Script_FindSpellBookSlotByID(lua_State* L) {
    int32_t spellId;

    if (!lua_isnumber(L, 1) || (spellId = static_cast<int32_t>(lua_tointeger(L, 1))) <= 0) {
        luaL_error(L, "Usage: FindSpellBookSlotByID(spellID[, isPet])");
        return 0;
    }

    int32_t slot = GetSpellSlot(spellId, StringToBOOL(L, 2, 0));

    if (slot >= 0) {
        lua_pushinteger(L, slot);
    } else {
        lua_pushnil(L);
    }

    return 1;
}

// VERIFY: 6fb2c8d5 auto
// OFFSET: 0x0053B650
static int32_t Script_GetKnownSlotFromHighestRankSlot(lua_State* L) {
    uint32_t slot = lua_tointeger(L, 1) - 1;
    int32_t index = CGSpellBook::GetKnownSlotFromHighestRankSlot(slot);

    lua_pushnumber(L, index + 1);
    return 1;
}

// VERIFY: 809ea20d manual
// OFFSET: 0x0053BE70
static int32_t Script_GetSpellTabInfo(lua_State* L) {
    if (!lua_isnumber(L, 1)) {
        luaL_error(L, "Usage: GetSpellTabInfo(index)");
        return 0;
    }

    int32_t index = static_cast<int32_t>(lua_tonumber(L, 1)) - 1;
    SpellBookSkillInfo* info;

    if (static_cast<uint32_t>(index) >= s_numSkillInfos || !(info = s_skillInfos.m_data[index])) {
        lua_pushnil(L);
        lua_pushnil(L);
        lua_pushnumber(L, 0.0);
        lua_pushnumber(L, 0.0);
        lua_pushnumber(L, 0.0);
        lua_pushnumber(L, 0.0);
        return 6;
    }

    if (!info->m_skillLine) {
        lua_pushstring(L, FrameScript_GetText("GENERAL_SPELLS", -1, GENDER_NOT_APPLICABLE));
        lua_pushstring(L, "Interface\\Icons\\Ability_Kick");
    } else {
        SkillLineRec* skill = g_skillLineDB.GetRecord(info->m_skillLine);

        if (skill) {
            lua_pushstring(L, skill->m_displayName_lang);
            SpellIconRec* icon = g_spellIconDB.GetRecord(skill->m_spellIconID);

            if (icon) {
                lua_pushstring(L, icon->m_textureFilename);
            } else {
                lua_pushnil(L);
            }
        } else {
            lua_pushnil(L);
            lua_pushnil(L);
        }
    }

    uint32_t offset = 0;

    if (index && static_cast<uint32_t>(index) < s_numSkillInfos) {
        for (int32_t i = index - 1; i >= 0; i--) {
            offset += s_skillInfos.m_data[i]->m_count;
        }
    }

    lua_pushnumber(L, offset);
    lua_pushnumber(L, info->m_count);
    uint32_t visibleOffset = 0;

    if (index && static_cast<uint32_t>(index) < s_numSkillInfos) {
        for (int32_t i = index - 1; i >= 0; i--) {
            visibleOffset += s_skillInfos.m_data[i]->m_visibleCount;
        }
    }

    lua_pushnumber(L, visibleOffset);
    lua_pushnumber(L, info->m_visibleCount);
    return 6;
}

// VERIFY: 18466665 auto
// OFFSET: 0x0053B600
static bool GetLuaCompanionType(lua_State* L, int32_t* type) {
    const char* token = lua_tolstring(L, 1, nullptr);

    if (!token) {
        return false;
    }

    for (int32_t i = 0; i < NUM_COMPANION_TYPES; i++) {
        if (!SStrCmpI(token, s_companionTypes[i], STORM_MAX_STR)) {
            *type = i;
            return true;
        }
    }

    return false;
}

// VERIFY: 5b1a870f manual
// OFFSET: 0x0053DD30
static int32_t Script_HasPetSpells(lua_State* L) {
    if (!CGSpellBook::m_numPetSpells) {
        lua_pushnil(L);
        lua_pushnil(L);
        return 2;
    }

    lua_pushnumber(L, CGSpellBook::m_numPetSpells);
    CGPlayer_C* player = static_cast<CGPlayer_C*>(ClntObjMgrObjectPtr(ClntObjMgrGetActivePlayer(), TYPE_PLAYER, __FILE__, __LINE__));

    if (!player) {
        lua_pushstring(L, "PET");
        return 2;
    }

    ChrClassesRec* rec = g_chrClassesDB.GetRecord(player->m_unit->classId);
    lua_pushstring(L, rec->m_petNameToken);
    return 2;
}

// VERIFY: f846068d manual
// OFFSET: 0x0053E2C0
static int32_t Script_GetCompanionInfo(lua_State* L) {
    int32_t type;

    if (!GetLuaCompanionType(L, &type) || lua_tonumber(L, 2) == 0.0) {
        luaL_error(L, "Usage: GetCompanionInfo(type, index)");
        return 0;
    }

    uint32_t index = static_cast<int32_t>(lua_tonumber(L, 2)) - 1;
    TSGrowableArray<int32_t>& companions = CGSpellBook::m_companions[type];

    if (index >= companions.m_count) {
        return 0;
    }

    SpellRec spell;

    if (!g_spellDB.GetRecord(companions.m_data[index], &spell)) {
        return 0;
    }

    int32_t creatureId = spell.m_effectMiscValue[0];
    lua_pushinteger(L, creatureId);
    CreatureStats_C* stats = g_creatureDBCache.GetRecord(creatureId, WOWGUID(), nullptr, nullptr, false);

    if (stats) {
        lua_pushstring(L, stats->GetName(0));
    } else {
        lua_pushnil(L);
    }

    lua_pushinteger(L, spell.m_ID);
    bool active = Spell_C_IsActiveSpell(&spell, ClntObjMgrGetActivePlayerObj());
    SpellIconRec* icon = g_spellIconDB.GetRecord(active && spell.m_activeIconID ? spell.m_activeIconID : spell.m_spellIconID);

    if (icon) {
        lua_pushstring(L, icon->m_textureFilename);
    } else {
        lua_pushnil(L);
    }

    if (active) {
        lua_pushnumber(L, 1.0);
    } else {
        lua_pushnil(L);
    }

    return 5;
}

// VERIFY: c4c6702d manual
// OFFSET: 0x005407F0
static int32_t Script_GetSpellName(lua_State* L) {
    uint32_t slot = 0;
    int32_t petSpell;

    if (!GetSlotFromLua(L, &slot, &petSpell, nullptr, 1)) {
        return 0;
    }

    SpellRec spell;

    if (g_spellDB.GetRecord(GetSpellIdBySlot(slot, petSpell), &spell)) {
        lua_pushstring(L, spell.m_name_lang);
        lua_pushstring(L, spell.m_nameSubtext_lang);
    } else {
        lua_pushnil(L);
        lua_pushnil(L);
    }

    return 2;
}

// VERIFY: 867b8465 manual
// OFFSET: 0x00541340
static int32_t Script_IsPassiveSpell(lua_State* L) {
    uint32_t slot = 0;
    int32_t petSpell;

    if (!GetSlotFromLua(L, &slot, &petSpell, nullptr, 1)) {
        return 0;
    }

    SpellRec spell;

    if (g_spellDB.GetRecord(GetSpellIdBySlot(slot, petSpell), &spell) && (spell.m_attributes & SPELL_ATTR0::SPELL_ATTR0_PASSIVE)) {
        lua_pushnumber(L, 1.0);
    } else {
        lua_pushnil(L);
    }

    return 1;
}

// VERIFY: 9622fae9 manual
// OFFSET: 0x00541420
static int32_t Script_IsAttackSpell(lua_State* L) {
    uint32_t slot = 0;
    int32_t petSpell;

    if (!GetSlotFromLua(L, &slot, &petSpell, nullptr, 1)) {
        return 0;
    }

    SpellRec spell;

    if (g_spellDB.GetRecord(GetSpellIdBySlot(slot, petSpell), &spell) && spell.m_effect[0] == SPELL_EFFECT_ATTACK) {
        lua_pushnumber(L, 1.0);
    } else {
        lua_pushnil(L);
    }

    return 1;
}

// VERIFY: 1dfe31dc manual
// OFFSET: 0x005415D0
static int32_t Script_IsAutoRepeatSpell(lua_State* L) {
    uint32_t slot = 0;
    int32_t petSpell;

    if (!GetSlotFromLua(L, &slot, &petSpell, nullptr, 1)) {
        return 0;
    }

    int32_t spellId = GetSpellIdBySlot(slot, petSpell);

    if (spellId && !petSpell && (Spell_C_GetAutoRepeatingSpell() == spellId || Spell_C_GetAutoRangedCombatSpell() == spellId)) {
        lua_pushnumber(L, 1.0);
    } else {
        lua_pushnil(L);
    }

    return 1;
}

// VERIFY: 450169e3 manual
// OFFSET: 0x005419F0
static int32_t Script_IsConsumableSpell(lua_State* L) {
    uint32_t slot = 0;
    int32_t petSpell;

    if (!GetSlotFromLua(L, &slot, &petSpell, nullptr, 1)) {
        return 0;
    }

    SpellRec spell;

    if (g_spellDB.GetRecord(GetSpellIdBySlot(slot, petSpell), &spell)) {
        for (uint32_t i = 0; i < NUM_SPELL_REAGENTS; i++) {
            if (spell.m_reagent[i] && spell.m_reagentCount[i] > 0) {
                lua_pushnumber(L, 1.0);
                return 1;
            }
        }
    }

    lua_pushnil(L);
    return 1;
}

// VERIFY: 33061c66 auto
// OFFSET: 0x0053C2A0
static int32_t Script_GetNumCompanions(lua_State* L) {
    int32_t type;

    if (!GetLuaCompanionType(L, &type)) {
        luaL_error(L, "Usage: GetNumCompanions(type)");
        return 0;
    }

    lua_pushnumber(L, CGSpellBook::m_companions[type].Count());
    return 1;
}

// VERIFY: ef9ff06e manual
// OFFSET: 0x0053C3A0
static int32_t Script_IsSpellKnown(lua_State* L) {
    int32_t spellId;

    if (!lua_isnumber(L, 1) || (spellId = lua_tointeger(L, 1)) <= 0) {
        luaL_error(L, "Usage: IsSpellKnown(spellID[, isPet])");
        return 0;
    }

    int32_t isPet = StringToBOOL(L, 2, 0);
    bool known;

    if (GetSpellSlot(spellId, isPet) >= 0) {
        known = true;
    } else if (isPet) {
        known = CGPetInfo::FindSpellByID(spellId) != nullptr;
    } else {
        known = false;
    }

    lua_pushboolean(L, known);
    return 1;
}

// VERIFY: 9bf51350 auto
// OFFSET: 0x00540D70
static int32_t Script_GetSpellTexture(lua_State* L) {
    uint32_t slot = 0;
    int32_t petSpell;

    if (!GetSlotFromLua(L, &slot, &petSpell, nullptr, 1)) {
        return 0;
    }

    const char* texture = CGSpellBook::GetSpellTexture(slot, petSpell);

    if (texture && *texture) {
        lua_pushstring(L, texture);
    } else {
        lua_pushnil(L);
    }

    return 1;
}

// VERIFY: 80a729be auto
// OFFSET: 0x005412C0
static int32_t Script_IsSelectedSpell(lua_State* L) {
    uint32_t slot = 0;
    int32_t petSpell;

    if (!GetSlotFromLua(L, &slot, &petSpell, nullptr, 1)) {
        return 0;
    }

    if (CGSpellBook::IsSelectedSlot(slot, petSpell)) {
        lua_pushnumber(L, 1.0);
    } else {
        lua_pushnil(L);
    }

    return 1;
}

// VERIFY: 0553b4ec manual
// OFFSET: 0x00541800
static int32_t Script_IsHelpfulSpell(lua_State* L) {
    uint32_t slot = 0;
    int32_t petSpell;

    if (!GetSlotFromLua(L, &slot, &petSpell, nullptr, 1)) {
        return 0;
    }

    SpellRec spell;

    if (g_spellDB.GetRecord(GetSpellIdBySlot(slot, petSpell), &spell) && SpellRec::IsHelpfulOrHarmful(&spell) == SPELL_DISPOSITION_HELPFUL) {
        lua_pushnumber(L, 1.0);
    } else {
        lua_pushnil(L);
    }

    return 1;
}

// VERIFY: ae8a4c53 manual
// OFFSET: 0x005418F0
static int32_t Script_IsHarmfulSpell(lua_State* L) {
    uint32_t slot = 0;
    int32_t petSpell;

    if (!GetSlotFromLua(L, &slot, &petSpell, nullptr, 1)) {
        return 0;
    }

    SpellRec spell;

    if (g_spellDB.GetRecord(GetSpellIdBySlot(slot, petSpell), &spell) && SpellRec::IsHelpfulOrHarmful(&spell) == SPELL_DISPOSITION_HARMFUL) {
        lua_pushnumber(L, 1.0);
    } else {
        lua_pushnil(L);
    }

    return 1;
}

// VERIFY: 8c2be304 manual
// OFFSET: 0x00540DF0
static int32_t Script_GetSpellCount(lua_State* L) {
    uint32_t slot = 0;
    int32_t petSpell;

    if (!GetSlotFromLua(L, &slot, &petSpell, nullptr, 1)) {
        return 0;
    }

    lua_pushnumber(L, Spell_C_GetSpellReagentUses(GetSpellIdBySlot(slot, petSpell)));
    return 1;
}

// VERIFY: b125a9fb manual
// OFFSET: 0x00540E80
static int32_t Script_GetSpellCooldown(lua_State* L) {
    int32_t petSpell = 0;
    int32_t spellId;

    if (lua_isnumber(L, 1) && lua_gettop(L) == 1) {
        spellId = static_cast<int32_t>(lua_tonumber(L, 1));

        if (GetSpellSlot(spellId, 0) >= 0) {
            petSpell = 0;
        } else if (GetSpellSlot(spellId, 1) >= 0 || CGPetInfo::FindSpellByID(spellId)) {
            petSpell = 1;
        }
    } else {
        uint32_t slot = 0;

        if (!GetSlotFromLua(L, &slot, &petSpell, nullptr, 1)) {
            return 0;
        }

        spellId = GetSpellIdBySlot(slot, petSpell);
    }

    uint32_t start = 0;
    uint32_t duration = 0;
    uint32_t enable = 0;
    Spell_C_GetSpellCooldown(spellId, petSpell, &duration, &start, &enable);
    lua_pushnumber(L, start * 0.001);
    lua_pushnumber(L, duration * 0.001);
    lua_pushnumber(L, enable);
    return 3;
}

// VERIFY: 8f904716 manual
// OFFSET: 0x00541010
static int32_t Script_GetSpellAutocast(lua_State* L) {
    uint32_t slot = 0;
    int32_t petSpell;

    if (!GetSlotFromLua(L, &slot, &petSpell, nullptr, 1)) {
        return 0;
    }

    PetAction* action = nullptr;
    int32_t spellId = GetSpellIdBySlot(slot, petSpell);

    if (petSpell && (action = CGPetInfo::GetPetSpellAction(spellId)) && (action->m_action & PetAction::AutocastFlags::AUTOCAST_ALLOWED)) {
        lua_pushnumber(L, 1.0);
    } else {
        lua_pushnil(L);
    }

    if (action && (action->m_action & PetAction::AutocastFlags::AUTOCAST_ENABLED)) {
        lua_pushnumber(L, 1.0);
    } else {
        lua_pushnil(L);
    }

    return 2;
}

// VERIFY: f7b499fd auto
// OFFSET: 0x005410E0
static int32_t Script_ToggleSpellAutocast(lua_State* L) {
    uint32_t slot = 0;
    int32_t petSpell;

    if (GetSlotFromLua(L, &slot, &petSpell, nullptr, 1) && petSpell && slot < MAXIMUM_LEARNED_SPELLS && s_petSpellList[slot]) {
        CGPetInfo::SetSpellAutocast(s_petSpellList[slot], -1);
    }

    return 0;
}

// VERIFY: 7ac0a6a3 auto
// OFFSET: 0x00541140
static int32_t Script_EnableSpellAutocast(lua_State* L) {
    uint32_t slot = 0;
    int32_t petSpell;

    if (GetSlotFromLua(L, &slot, &petSpell, nullptr, 1) && petSpell && slot < MAXIMUM_LEARNED_SPELLS && s_petSpellList[slot]) {
        CGPetInfo::SetSpellAutocast(s_petSpellList[slot], 1);
    }

    return 0;
}

// VERIFY: e8d81005 auto
// OFFSET: 0x005411A0
static int32_t Script_DisableSpellAutocast(lua_State* L) {
    uint32_t slot = 0;
    int32_t petSpell;

    if (GetSlotFromLua(L, &slot, &petSpell, nullptr, 1) && petSpell && slot < MAXIMUM_LEARNED_SPELLS && s_petSpellList[slot]) {
        CGPetInfo::SetSpellAutocast(s_petSpellList[slot], 0);
    }

    return 0;
}

// VERIFY: 155d2aba auto
// OFFSET: 0x00541200
static int32_t Script_PickupSpell(lua_State* L) {
    uint32_t slot = 0;
    int32_t petSpell;

    if (GetSlotFromLua(L, &slot, &petSpell, nullptr, 1)) {
        CGSpellBook::PickupSpell(slot, petSpell);
    }

    return 0;
}

// VERIFY: 73de6661 auto
// OFFSET: 0x00541250
static int32_t Script_CastSpell(lua_State* L) {
    uint32_t slot = 0;
    int32_t petSpell;

    if (GetSlotFromLua(L, &slot, &petSpell, nullptr, 0)) {
        WOWGUID target = CGGameUI::m_lockedTarget;

        if (StringToBOOL(L, 3, 0)) {
            target = ClntObjMgrGetActivePlayer();
        }

        CGSpellBook::CastSpell(slot, petSpell, target);
    }

    return 0;
}

// VERIFY: 37a181ff manual
// OFFSET: 0x00541500
static int32_t Script_IsCurrentSpell(lua_State* L) {
    int32_t spellId;

    if (lua_isnumber(L, 1) && lua_gettop(L) == 1) {
        spellId = lua_tointeger(L, 1);
    } else {
        uint32_t slot = 0;
        int32_t petSpell;

        if (!GetSlotFromLua(L, &slot, &petSpell, nullptr, 1)) {
            return 0;
        }

        spellId = GetSpellIdBySlot(slot, petSpell);
    }

    if (Spell_C_IsCurrentSpell(spellId)) {
        lua_pushnumber(L, 1.0);
    } else {
        lua_pushnil(L);
    }

    return 1;
}

// VERIFY: 6c00b0fc manual
// OFFSET: 0x00541680
static int32_t Script_IsUsableSpell(lua_State* L) {
    uint32_t slot = 0;
    int32_t petSpell;

    if (!GetSlotFromLua(L, &slot, &petSpell, nullptr, 1)) {
        return 0;
    }

    bool noMana = false;
    SpellRec spell;
    int32_t spellId = GetSpellIdBySlot(slot, petSpell);
    bool usable = false;

    if (g_spellDB.GetRecord(spellId, &spell)) {
        CGUnit_C* caster = petSpell ? static_cast<CGUnit_C*>(ClntObjMgrObjectPtr(CGPetInfo::GetPet(0), TYPE_UNIT, __FILE__, __LINE__)) : static_cast<CGUnit_C*>(ClntObjMgrGetActivePlayerObj());

        if (caster && Spell_C_IsUsableAction(caster, &spell, WOWGUID{ 0 }, nullptr, false)) {
            noMana = !Spell_C_HaveSpellPower(caster, &spell);
            usable = !noMana;
        }
    }

    if (usable) {
        lua_pushnumber(L, 1.0);
    } else {
        lua_pushnil(L);
    }

    if (noMana) {
        lua_pushnumber(L, 1.0);
    } else {
        lua_pushnil(L);
    }

    return 2;
}

// VERIFY: c550d244 manual
// OFFSET: 0x00541AF0
static int32_t Script_SpellHasRange(lua_State* L) {
    uint32_t slot = 0;
    int32_t petSpell;

    if (!GetSlotFromLua(L, &slot, &petSpell, nullptr, 1)) {
        return 0;
    }

    SpellRec spell;
    int32_t spellId = GetSpellIdBySlot(slot, petSpell);
    CGUnit_C* caster;
    float minRange;
    float maxRange;

    if (g_spellDB.GetRecord(spellId, &spell)
        && (caster = petSpell ? static_cast<CGUnit_C*>(ClntObjMgrObjectPtr(CGPetInfo::GetPet(0), TYPE_UNIT, __FILE__, __LINE__)) : static_cast<CGUnit_C*>(ClntObjMgrGetActivePlayerObj()))) {
        Spell_C_GetMinMaxRange(caster, &spell, &minRange, &maxRange, nullptr);

        if (fnotequal(minRange, 0.0f) || fnotequal(maxRange, 0.0f)) {
            lua_pushnumber(L, 1.0);
            return 1;
        }
    }

    lua_pushnil(L);
    return 1;
}

// VERIFY: 3ecc20db manual
// OFFSET: 0x00541C60
static int32_t Script_IsSpellInRange(lua_State* L) {
    uint32_t slot = 0;
    int32_t petSpell;
    int32_t unitIndex;

    if (!GetSlotFromLua(L, &slot, &petSpell, &unitIndex, 1)) {
        return 0;
    }

    SpellRec spell;
    int32_t spellId = GetSpellIdBySlot(slot, petSpell);
    CGUnit_C* caster;
    WOWGUID target;
    uint8_t inRange;

    if (g_spellDB.GetRecord(spellId, &spell)
        && (caster = petSpell ? static_cast<CGUnit_C*>(ClntObjMgrObjectPtr(CGPetInfo::GetPet(0), TYPE_UNIT, __FILE__, __LINE__)) : static_cast<CGUnit_C*>(ClntObjMgrGetActivePlayerObj()))
        && Script_GetGUIDFromToken(lua_tolstring(L, unitIndex, nullptr), target, true)
        && Spell_C_RangeCheckSelected(caster, &spell, target, &inRange, false, nullptr)) {
        lua_pushnumber(L, inRange ? 1.0 : 0.0);
        return 1;
    }

    lua_pushnil(L);
    return 1;
}

// VERIFY: 9e0e8af9 manual
// OFFSET: 0x0053C0F0
static int32_t Script_CastShapeshiftForm(lua_State* L) {
    if (lua_tonumber(L, 1) == 0.0) {
        luaL_error(L, "Usage: CastShapeshiftForm(index)");
        return 0;
    }

    uint32_t index = static_cast<uint32_t>(lua_tonumber(L, 1)) - 1;

    if (index < s_shapeshiftSpells.m_count) {
        Spell_C_ClickSpell(s_shapeshiftSpells.m_data[index].spellID, nullptr, WOWGUID{ 0 });
    }

    return 0;
}

// VERIFY: e1b78d65 manual
// OFFSET: 0x0053C180
static int32_t Script_GetShapeshiftFormCooldown(lua_State* L) {
    if (lua_tonumber(L, 1) == 0.0) {
        luaL_error(L, "Usage: GetShapeshiftFormCooldown(index)");
        return 0;
    }

    uint32_t index = static_cast<uint32_t>(lua_tonumber(L, 1)) - 1;

    if (index >= s_shapeshiftSpells.m_count) {
        lua_pushnumber(L, 0.0);
        lua_pushnumber(L, 0.0);
        lua_pushnumber(L, 1.0);
        return 3;
    }

    uint32_t start = 0;
    uint32_t duration = 0;
    uint32_t enable = 0;
    Spell_C_GetSpellCooldown(s_shapeshiftSpells.m_data[index].spellID, 0, &duration, &start, &enable);
    lua_pushnumber(L, start * 0.001);
    lua_pushnumber(L, duration * 0.001);
    lua_pushnumber(L, enable);
    return 3;
}

// VERIFY: 2cf49f7e auto
// OFFSET: 0x0053C310
static int32_t Script_PickupCompanion(lua_State* L) {
    int32_t type;

    if (!GetLuaCompanionType(L, &type) || lua_tonumber(L, 2) == 0.0) {
        luaL_error(L, "Usage: PickupCompanion(type, index)");
        return 0;
    }

    CGSpellBook::PickupCompanion(type, static_cast<uint32_t>(lua_tonumber(L, 2)) - 1);
    return 0;
}

// VERIFY: a881f31c manual
// OFFSET: 0x0053DE10
static int32_t Script_GetShapeshiftForm(lua_State* L) {
    lua_pushnumber(L, CGSpellBook::GetShapeshiftForm(StringToBOOL(L, 1, 0)));
    return 1;
}

// VERIFY: 0cf3162e manual
// OFFSET: 0x0053DE60
static int32_t Script_CancelShapeshiftForm(lua_State* L) {
    CGUnit_C* player = ClntObjMgrGetActivePlayerObj();

    if (player) {
        player->CancelShapeshift();
    }

    return 0;
}

// VERIFY: f72ddf21 manual
// OFFSET: 0x0053DE90
static int32_t Script_GetShapeshiftFormInfo(lua_State* L) {
    if (lua_tonumber(L, 1) == 0.0) {
        luaL_error(L, "Usage: GetShapeshiftFormInfo(index)");
        return 0;
    }

    uint32_t index = static_cast<uint32_t>(lua_tonumber(L, 1)) - 1;
    CGUnit_C* player = ClntObjMgrGetActivePlayerObj();

    if (index >= s_shapeshiftSpells.m_count || !player) {
        return 0;
    }

    SpellRec spell;
    SpellUsableInfo* info = &s_shapeshiftSpells.m_data[index];

    if (!g_spellDB.GetRecord(info->spellID, &spell)) {
        return 0;
    }

    bool active = Spell_C_IsActiveSpell(&spell, player);
    bool castable;
    int32_t iconId;

    if (!active && (!info->usable || info->noMana)) {
        castable = false;
        iconId = spell.m_spellIconID;
    } else {
        castable = true;
        iconId = active && spell.m_activeIconID ? spell.m_activeIconID : spell.m_spellIconID;
    }

    SpellIconRec* icon = g_spellIconDB.GetRecord(iconId);

    if (icon) {
        lua_pushstring(L, icon->m_textureFilename);
    } else {
        lua_pushnil(L);
    }

    lua_pushstring(L, spell.m_name_lang);

    if (active) {
        lua_pushnumber(L, 1.0);
    } else {
        lua_pushnil(L);
    }

    if (castable) {
        lua_pushnumber(L, 1.0);
    } else {
        lua_pushnil(L);
    }

    return 4;
}

// VERIFY: dbc14ce1 manual
// OFFSET: 0x0053E490
static int32_t Script_GetCompanionCooldown(lua_State* L) {
    int32_t type;

    if (!GetLuaCompanionType(L, &type) || lua_tonumber(L, 2) == 0.0) {
        luaL_error(L, "Usage: GetCompanionCooldown(type, index)");
        return 0;
    }

    if (!ClntObjMgrGetActivePlayerObj()) {
        return 0;
    }

    uint32_t index = static_cast<uint32_t>(lua_tonumber(L, 2)) - 1;

    if (index >= CGSpellBook::m_companions[type].m_count) {
        return 0;
    }

    uint32_t start = 0;
    uint32_t duration = 0;
    uint32_t enable = 0;
    Spell_C_GetSpellCooldown(CGSpellBook::m_companions[type].m_data[index], 0, &duration, &start, &enable);
    lua_pushnumber(L, start * 0.001);
    lua_pushnumber(L, duration * 0.001);
    lua_pushnumber(L, enable);
    return 3;
}

// VERIFY: 7c5d589b manual
// OFFSET: 0x0053E5E0
static int32_t Script_CallCompanion(lua_State* L) {
    int32_t type;

    if (!GetLuaCompanionType(L, &type) || lua_tonumber(L, 2) == 0.0) {
        luaL_error(L, "Usage: CallCompanion(type, index)");
        return 0;
    }

    if (!ClntObjMgrGetActivePlayerObj()) {
        return 0;
    }

    uint32_t index = static_cast<uint32_t>(lua_tonumber(L, 2)) - 1;

    if (index >= CGSpellBook::m_companions[type].m_count) {
        return 0;
    }

    Spell_C::CastSpell(CGSpellBook::m_companions[type].m_data[index], nullptr, WOWGUID{ 0 }, false);
    return 0;
}

// VERIFY: 75ea406b manual
// OFFSET: 0x0053E6B0
static int32_t Script_DismissCompanion(lua_State* L) {
    int32_t type;

    if (!GetLuaCompanionType(L, &type)) {
        luaL_error(L, "Usage: DismissCompanion(type)");
        return 0;
    }

    CGUnit_C* player = ClntObjMgrGetActivePlayerObj();

    for (uint32_t i = 0; i < CGSpellBook::m_companions[type].m_count; i++) {
        SpellRec spell;

        if (g_spellDB.GetRecord(CGSpellBook::m_companions[type].m_data[i], &spell) && Spell_C_IsActiveSpell(&spell, player)) {
            Spell_C_CancelAura(&spell, player, -1);
        }
    }

    return 0;
}

// VERIFY: d79d2bf4 manual
// OFFSET: 0x0053E7E0
static int32_t Script_SummonRandomCritter(lua_State* L) {
    CGPlayer_C* player = ClntObjMgrGetActivePlayerObj();

    if (player) {
        player->CastRandomCritter();
    }

    return 1;
}

// VERIFY: e3bbfec9 auto
// OFFSET: 0x0053E060
static int32_t Script_CastSpellByID(lua_State* L) {
    if (!lua_isnumber(L, 1)) {
        luaL_error(L, "Usage: CastSpellByID(spellID[, target])");
        return 0;
    }

    CGPlayer_C* player = ClntObjMgrGetActivePlayerObj();

    if (!player) {
        return 0;
    }

    WOWGUID target;

    if (!Script_GetGUIDFromToken(lua_tolstring(L, 2, nullptr), target, true)) {
        return 0;
    }

    int32_t spellId = lua_tointeger(L, 1);

    if (!spellId) {
        return 0;
    }

    if (GetSpellSlot(spellId, 0) >= 0) {
        Spell_C::CastSpell(spellId, nullptr, target, false);
        return 0;
    }

    if (!CGPetInfo::PetActionsUsable(false)) {
        return 0;
    }

    PetAction petAction;
    petAction.m_action = 0;
    PetAction* action = CGPetInfo::FindSpellByID(spellId);

    if (!action) {
        if (GetSpellSlot(spellId, 1) < 0) {
            return 0;
        }

        petAction.SetSpell(spellId);
        action = &petAction;
    }

    CGUnit_C* pet = static_cast<CGUnit_C*>(ClntObjMgrObjectPtr(CGPetInfo::GetPet(0), TYPE_UNIT, __FILE__, __LINE__));

    if (!pet) {
        return 0;
    }

    SpellRec spell;
    g_spellDB.GetRecord(spellId, &spell);

    if (!(spell.m_attributesExD & SPELL_ATTR4::SPELL_ATTR4_ALLOW_CLIENT_TARGETING) && player->GetPossessedUnit() != pet) {
        Spell_C_StartSpellCooldown(&spell, pet);

        CDataStore msg;
        msg.Put(static_cast<uint32_t>(CMSG_PET_ACTION));
        msg.Put(CGPetInfo::GetPet(0).m_guid);
        msg.Put(action->m_action);
        msg.Put(target.m_guid);
        msg.Finalize();
        ClientServices::Send2(&msg);
        return 0;
    }

    Spell_C_CastSpell(pet, spell.m_ID, nullptr, target, nullptr, false);
    return 0;
}

// VERIFY: c96444c2 manual
// OFFSET: 0x00540310
static int32_t Script_CastSpellByName(lua_State* L) {
    if (!lua_isstring(L, 1)) {
        luaL_error(L, "Usage: CastSpellByName(name[, target])");
        return 0;
    }

    CGPlayer_C* player = ClntObjMgrGetActivePlayerObj();

    if (!player) {
        return 0;
    }

    WOWGUID target;

    if (!Script_GetGUIDFromToken(lua_tolstring(L, 2, nullptr), target, true)) {
        return 0;
    }

    const char* name = lua_tolstring(L, 1, nullptr);
    int32_t petSpell;
    int32_t spellId = GetSpellIdByName(name, &petSpell);

    if (!spellId) {
        return 0;
    }

    if (*name != '!') {
        int32_t slot = GetSpellSlot(spellId, petSpell);

        if (slot >= 0) {
            CGSpellBook::CastSpell(slot, petSpell, target);
            return 0;
        }

        PetAction* action = CGPetInfo::FindSpellByID(spellId);

        if (action) {
            CGPetInfo::SendPetAction(*action, target, 0);
            return 0;
        }

        if (!petSpell) {
            Spell_C_ClickSpell(spellId, nullptr, target);
        }

        return 0;
    }

    if (!petSpell) {
        Spell_C::CastSpell(spellId, nullptr, target, false);
        return 0;
    }

    if (!CGPetInfo::PetActionsUsable(false)) {
        return 0;
    }

    PetAction petAction;
    petAction.m_action = 0;
    PetAction* action = CGPetInfo::FindSpellByID(spellId);

    if (!action) {
        if (GetSpellSlot(spellId, petSpell) < 0) {
            return 0;
        }

        petAction.SetSpell(spellId);
        action = &petAction;
    }

    CGUnit_C* pet = static_cast<CGUnit_C*>(ClntObjMgrObjectPtr(CGPetInfo::GetPet(0), TYPE_UNIT, __FILE__, __LINE__));

    if (!pet) {
        return 0;
    }

    SpellRec spell;
    g_spellDB.GetRecord(spellId, &spell);

    if ((spell.m_attributesExD & SPELL_ATTR4::SPELL_ATTR4_ALLOW_CLIENT_TARGETING) || player->GetPossessedUnit() == pet) {
        Spell_C_CastSpell(pet, spell.m_ID, nullptr, target, nullptr, false);
        return 0;
    }

    Spell_C_StartSpellCooldown(&spell, pet);

    CDataStore msg;
    msg.Put(static_cast<uint32_t>(CMSG_PET_ACTION));
    msg.Put(CGPetInfo::GetPet(0).m_guid);
    msg.Put(action->m_action);
    msg.Put(target.m_guid);
    msg.Finalize();
    ClientServices::Send2(&msg);
    return 0;
}

// VERIFY: cfe51b8e manual
// OFFSET: 0x005408E0
static int32_t Script_GetSpellLink(lua_State* L) {
    int32_t spellId;

    if (lua_isnumber(L, 1) && lua_gettop(L) == 1) {
        spellId = static_cast<int32_t>(lua_tonumber(L, 1));
    } else {
        uint32_t slot = 0;
        int32_t petSpell;

        if (!GetSlotFromLua(L, &slot, &petSpell, nullptr, 1)) {
            return 0;
        }

        spellId = GetSpellIdBySlot(slot, petSpell);
    }

    SpellRec spell;
    char link[256];

    if (!g_spellDB.GetRecord(spellId, &spell) || ((spell.m_attributes & SPELL_ATTR0::SPELL_ATTR0_DO_NOT_DISPLAY_SPELLBOOK_AURA_ICON_COMBAT_LOG) && (spell.m_attributes & SPELL_ATTR0::SPELL_ATTR0_DO_NOT_LOG))) {
        lua_pushnil(L);
        lua_pushnil(L);
        return 2;
    }

    lua_pushstring(L, CGTooltip::GetSpellLink(spellId));

    if (!CGTradeSkillInfo::GetTradeSkillListLink(spellId, link, sizeof(link))) {
        lua_pushnil(L);
        return 2;
    }

    lua_pushstring(L, link);
    return 2;
}

// VERIFY: 2db217bf manual
// OFFSET: 0x00540A30
static int32_t Script_GetSpellInfo(lua_State* L) {
    int32_t petSpell = 0;
    int32_t spellId;

    if (lua_isnumber(L, 1) && lua_gettop(L) == 1) {
        spellId = static_cast<int32_t>(lua_tonumber(L, 1));
    } else {
        uint32_t slot = 0;

        if (!GetSlotFromLua(L, &slot, &petSpell, nullptr, 1)) {
            return 0;
        }

        spellId = GetSpellIdBySlot(slot, petSpell);
    }

    SpellRec spell;

    if (!g_spellDB.GetRecord(spellId, &spell)) {
        return 0;
    }

    CGPlayer_C* player = ClntObjMgrGetActivePlayerObj();
    CGUnit_C* caster = petSpell ? static_cast<CGUnit_C*>(ClntObjMgrObjectPtr(CGPetInfo::GetPet(0), TYPE_UNIT, __FILE__, __LINE__)) : player;

    lua_pushstring(L, spell.m_name_lang);
    lua_pushstring(L, spell.m_nameSubtext_lang);

    const char* texture = "";

    if (spell.m_effect[0] == SPELL_EFFECT_ATTACK) {
        texture = CGActionBar::GetAttackTexture();
    } else if ((spell.m_attributes & SPELL_ATTR0::SPELL_ATTR0_USES_RANGED_SLOT) && (spell.m_attributesExB & SPELL_ATTR2::SPELL_ATTR2_AUTO_REPEAT)) {
        texture = CGActionBar::GetRangedTexture();
    } else {
        SpellIconRec* icon = g_spellIconDB.GetRecord(spell.m_spellIconID);

        if (icon) {
            texture = icon->m_textureFilename;
        }
    }

    lua_pushstring(L, texture);

    uint32_t powerCost = Spell_C_GetPowerCost(&spell, caster);
    uint32_t powerCostPerSecond = Spell_C_GetPowerCostPerSecond(&spell, caster);
    uint32_t cost = powerCost / Spell_C_GetPowerDisplayMod(static_cast<POWER_TYPE>(spell.m_powerType));
    int32_t costPerSecond = powerCostPerSecond / Spell_C_GetPowerDisplayMod(static_cast<POWER_TYPE>(spell.m_powerType));

    if (costPerSecond <= 0) {
        lua_pushnumber(L, cost);
        lua_pushboolean(L, 0);
    } else {
        lua_pushnumber(L, costPerSecond);
        lua_pushboolean(L, 1);
    }

    lua_pushnumber(L, spell.m_powerType);

    if (spell.m_attributes & SPELL_ATTR0::SPELL_ATTR0_PASSIVE) {
        lua_pushnumber(L, 0.0);
    } else {
        lua_pushnumber(L, static_cast<uint32_t>(SpellRec::GetCastTime(&spell, petSpell, 0, 1)));
    }

    if (!player || !caster) {
        return 7;
    }

    if (SpellRec::IsMeleeRange(&spell)) {
        lua_pushnumber(L, 0.0);
        lua_pushnumber(L, 0.0);
        return 9;
    }

    float minRange = 0.0f;
    float maxRange = 0.0f;
    Spell_C_GetMinMaxRange(caster, &spell, &minRange, &maxRange, nullptr);

    if (SpellRec::IsMinimumRange(&spell)) {
        SpellRec::GetMinRange(&spell, &minRange);
    }

    lua_pushnumber(L, minRange);
    lua_pushnumber(L, maxRange);
    return 9;
}

// STATIC: 0x00ACCCE0
static FrameScript_Method s_ScriptFunctions[] = {
    { "GetNumSpellTabs", &Script_GetNumSpellTabs },
    { "GetSpellTabInfo", &Script_GetSpellTabInfo },
    { "GetSpellName", &Script_GetSpellName },
    { "GetSpellLink", &Script_GetSpellLink },
    { "GetSpellInfo", &Script_GetSpellInfo },
    { "GetSpellTexture", &Script_GetSpellTexture },
    { "GetSpellCount", &Script_GetSpellCount },
    { "GetSpellCooldown", &Script_GetSpellCooldown },
    { "GetSpellAutocast", &Script_GetSpellAutocast },
    { "ToggleSpellAutocast", &Script_ToggleSpellAutocast },
    { "EnableSpellAutocast", &Script_EnableSpellAutocast },
    { "DisableSpellAutocast", &Script_DisableSpellAutocast },
    { "PickupSpell", &Script_PickupSpell },
    { "CastSpell", &Script_CastSpell },
    { "IsSelectedSpell", &Script_IsSelectedSpell },
    { "IsPassiveSpell", &Script_IsPassiveSpell },
    { "IsAttackSpell", &Script_IsAttackSpell },
    { "IsCurrentSpell", &Script_IsCurrentSpell },
    { "IsAutoRepeatSpell", &Script_IsAutoRepeatSpell },
    { "IsUsableSpell", &Script_IsUsableSpell },
    { "IsHelpfulSpell", &Script_IsHelpfulSpell },
    { "IsHarmfulSpell", &Script_IsHarmfulSpell },
    { "IsConsumableSpell", &Script_IsConsumableSpell },
    { "SpellHasRange", &Script_SpellHasRange },
    { "IsSpellInRange", &Script_IsSpellInRange },
    { "UpdateSpells", &Script_UpdateSpells },
    { "HasPetSpells", &Script_HasPetSpells },
    { "GetNumShapeshiftForms", &Script_GetNumShapeshiftForms },
    { "GetShapeshiftForm", &Script_GetShapeshiftForm },
    { "CancelShapeshiftForm", &Script_CancelShapeshiftForm },
    { "GetShapeshiftFormInfo", &Script_GetShapeshiftFormInfo },
    { "CastShapeshiftForm", &Script_CastShapeshiftForm },
    { "GetShapeshiftFormCooldown", &Script_GetShapeshiftFormCooldown },
    { "CastSpellByName", &Script_CastSpellByName },
    { "CastSpellByID", &Script_CastSpellByID },
    { "GetNumCompanions", &Script_GetNumCompanions },
    { "GetCompanionInfo", &Script_GetCompanionInfo },
    { "GetCompanionCooldown", &Script_GetCompanionCooldown },
    { "PickupCompanion", &Script_PickupCompanion },
    { "CallCompanion", &Script_CallCompanion },
    { "DismissCompanion", &Script_DismissCompanion },
    { "GetKnownSlotFromHighestRankSlot", &Script_GetKnownSlotFromHighestRankSlot },
    { "IsSpellKnown", &Script_IsSpellKnown },
    { "FindSpellBookSlotByID", &Script_FindSpellBookSlotByID },
    { "SummonRandomCritter", &Script_SummonRandomCritter },
};

// VERIFY: e97b7dd8 auto
// OFFSET: 0x0053B740
void SpellBookRegisterScriptFunctions() {
    for (uint32_t i = 0; i < sizeof(s_ScriptFunctions) / sizeof(s_ScriptFunctions[0]); i++) {
        FrameScript_RegisterFunction(s_ScriptFunctions[i].name, s_ScriptFunctions[i].method);
    }
}

// VERIFY: c614d7c6 auto
// OFFSET: 0x0053B770
void SpellBookUnregisterScriptFunctions() {
    for (uint32_t i = 0; i < sizeof(s_ScriptFunctions) / sizeof(s_ScriptFunctions[0]); i++) {
        FrameScript_UnregisterFunction(s_ScriptFunctions[i].name);
    }
}
