#include "ClassTrainerFrame.h"
#include "WoW/Source/Ui/ChatFrame.h"
#include "Engine/Source/FrameScript/FrameScript.h"
#include "WoW/Source/ObjectMgrClient/ObjectMgrClient.h"
#include "WoW/Source/Ui/GameUI.h"
#include "WoW/Source/Ui/Types.h"
#include <cstdlib>
#include "WoW/Source/Console/ConsoleVar.h"
#include "Engine/Source/Storm/H/storm.h"
#include "WoW/Source/DB/DBClient/DBClient.h"
#include "WoW/Source/DB/Rec/SpellRec.h"
#include "WoW/Source/Magic/MagicClient/Spell_C.h"
#include "WoW/Source/Magic/MagicClient/SpellEnums.h"
#include "WoW/Source/Object/ObjectClient/Player_C.h"
#include "WoW/Source/Object/Player.h"
#include "WoW/Source/Object/Unit.h"
#include "WoW/Source/Ui/SpellBookFrame.h"
#include "WoW/Source/DB/Rec/SkillLineRec.h"
#include "Engine/Source/Base/CDataStore.h"
#include "WoW/Source/Net/Types.h"
#include "WoW/Source/WowSvcs/WowSvcsClient/ClientServices.h"
#include "Engine/Source/FrameScript/Types.h"
#include <cstdint>
#include "Engine/Source/FrameScript/FrameScript_Object.h"
#include "Engine/Source/lua-5.1/src/lua.h"
#include "Engine/Source/lua-5.1/src/lauxlib.h"
#include "WoW/Source/DB/Rec/SkillLineAbilityRec.h"
#include "WoW/Source/Magic/MagicClient/SpellTable.h"
#include "WoW/Source/DB/DBClient/DBCacheInstances.h"
#include "WoW/Source/DB/Rec/ItemRec.h"
#include "WoW/Source/DB/Rec/SpellIconRec.h"
#include "WoW/Source/Object/ItemStats.h"
#include "WoW/Source/Object/ObjectClient/Item_C.h"
#include "WoW/Source/Ui/QuestTextParser.h"
#include "WoW/Source/UIUtil/Tooltip.h"

// STATIC: 0x00A13E08
static const char s_tradeSkillServiceHeaders[4][64] = { "", "TRADESKILL_SERVICE_STEP", "TRADESKILL_SERVICE_LEARN", "TRADESKILL_SERVICE_PASSIVE" };

// STATIC: 0x00C0E490
WOWGUID CGClassTrainer::m_trainer;

// STATIC: 0x00C0DC90
char CGClassTrainer::m_greetingText[2048];

// STATIC: 0x00C0E498
TRAINER_TYPE CGClassTrainer::m_trainerType;

// STATIC: 0x00C0E49C
int32_t CGClassTrainer::m_currentSelection;

// STATIC: 0x00C0E4A0
uint32_t CGClassTrainer::m_numServices;

// STATIC: 0x00C0E4A4
int32_t CGClassTrainer::m_numSkillLines;

// STATIC: 0x00C0E4A8
uint32_t CGClassTrainer::m_filteredServices;

// STATIC: 0x00C0E4AC
uint32_t CGClassTrainer::m_skillLineFilter;

// STATIC: 0x00C0E4B0
uint32_t CGClassTrainer::m_expandedSkillLines;

// STATIC: 0x00C0E4B4
TSGrowableArray<TrainerServiceInfo*> CGClassTrainer::m_services;

// STATIC: 0x00C0E4C4
TSGrowableArray<TrainerSkillLineInfo*> CGClassTrainer::m_skillLines;

// VERIFY: 03233b9e auto
// OFFSET: 0x005EEB70
void CGClassTrainer::InitializeGame() {
}

// VERIFY: a50c2177 auto
// OFFSET: 0x005940E0
void CGClassTrainer::SetTrainer(const WOWGUID& trainer, TRAINER_TYPE type) {
    if (trainer == CGClassTrainer::m_trainer) {
        return;
    }

    if (!trainer) {
        FrameScript_SignalEvent(SCRIPT_EVENT_TRAINER_CLOSED, nullptr);
        CGGameUI::ClearInteractTarget(CGClassTrainer::m_trainer, 0);
        CGClassTrainer::m_trainer = WOWGUID();
        CGClassTrainer::m_numSkillLines = 0;
        CGClassTrainer::m_numServices = 0;
        return;
    }

    if (trainer != ClntObjMgrGetActivePlayer()) {
        CGGameUI::SetInteractTarget(trainer);
    }

    CGClassTrainer::m_trainer = trainer;
    CGClassTrainer::m_trainerType = type;
}

// VERIFY: c25a1094 auto
// OFFSET: 0x00593CA0
void TrainerItemCallback(int32_t id, const WOWGUID& guid, void* param, bool success) {
    if (success) {
        FrameScript_SignalEvent(SCRIPT_EVENT_TRAINER_DESCRIPTION_UPDATE, nullptr);
    }
}

// VERIFY: d723d8b2 auto
// OFFSET: 0x00593CC0
void CGClassTrainer::EnterWorld() {
    CGClassTrainer::m_trainer = WOWGUID{ 0 };
    CGClassTrainer::m_currentSelection = 0;
    CGClassTrainer::m_numServices = 0;
    CGClassTrainer::m_greetingText[0] = '\0';
}

// VERIFY: a1f9f4bf auto
// OFFSET: 0x00594170
int32_t CGClassTrainer::GetSelectionIndex() {
    if (!CGClassTrainer::m_currentSelection) {
        return -1;
    }

    uint32_t i;

    for (i = 0; i < CGClassTrainer::m_numServices; i++) {
        if (CGClassTrainer::m_services.m_data[i]->spellID == CGClassTrainer::m_currentSelection) {
            break;
        }
    }

    if (i == CGClassTrainer::m_numServices) {
        return -1;
    }

    return i;
}

// VERIFY: 0107b6eb manual
// OFFSET: 0x00594240
TrainerServiceInfo* CGClassTrainer::GetService(uint32_t index) {
    if (index < CGClassTrainer::m_numServices) {
        return CGClassTrainer::m_services.m_data[index];
    }

    return nullptr;
}

// VERIFY: a0d27311 manual
// OFFSET: 0x00594260
const char* CGClassTrainer::GetServiceType(uint32_t index) {
    if (index >= CGClassTrainer::m_numServices) {
        return nullptr;
    }

    TrainerServiceInfo* service = CGClassTrainer::m_services.m_data[index];

    if (service->spellID < 0) {
        return "header";
    }

    if (!service->state) {
        return "available";
    }

    if (service->state == TRAINER_SERVICE_USED) {
        return "used";
    }

    return "unavailable";
}

// VERIFY: 1710d0ee manual
// OFFSET: 0x005942B0
int32_t CGClassTrainer::GetSkillLineIndexFromService(uint32_t index) {
    if (index >= CGClassTrainer::m_numServices) {
        return -1;
    }

    TrainerServiceInfo* service = CGClassTrainer::m_services.m_data[index];

    if (service->spellID >= 0) {
        return -1;
    }

    for (int32_t i = 0; i < CGClassTrainer::m_numSkillLines; i++) {
        if (CGClassTrainer::m_skillLines.m_data[i]->skillLine == service->skillLine) {
            return i;
        }
    }

    return -1;
}

// VERIFY: b36e2c37 manual
// OFFSET: 0x00594300
BOOL CGClassTrainer::IsCollapsedHeader(uint32_t index) {
    if (index >= CGClassTrainer::m_numServices) {
        return 0;
    }

    TrainerServiceInfo* service = CGClassTrainer::m_services.m_data[index];

    if (service->spellID >= 0) {
        return 0;
    }

    for (int32_t i = 0; i < CGClassTrainer::m_numSkillLines; i++) {
        if (CGClassTrainer::m_skillLines.m_data[i]->skillLine == service->skillLine) {
            return !(CGClassTrainer::m_expandedSkillLines & (1 << i));
        }
    }

    return 0;
}

// VERIFY: 53d4c1b1 manual
// OFFSET: 0x005947D0
static int32_t QSortServices_General(const void* a, const void* b) {
    STORM_ASSERT(a);
    STORM_ASSERT(b);

    const TrainerServiceInfo* serviceA = *static_cast<TrainerServiceInfo* const*>(a);
    const TrainerServiceInfo* serviceB = *static_cast<TrainerServiceInfo* const*>(b);

    if (!serviceA->visible || !serviceB->visible) {
        if (!serviceA->visible && !serviceB->visible) {
            return 0;
        }

        return serviceB->visible ? 1 : -1;
    }

    if (CGClassTrainer::m_numSkillLines) {
        int32_t lineA = 0;
        int32_t lineB = 0;

        for (uint32_t i = 0; i < static_cast<uint32_t>(CGClassTrainer::m_numSkillLines); i++) {
            if (CGClassTrainer::m_skillLines.m_data[i]->skillLine == serviceA->skillLine) {
                lineA = i;
            }

            if (CGClassTrainer::m_skillLines.m_data[i]->skillLine == serviceB->skillLine) {
                lineB = i;
            }
        }

        if (lineA != lineB) {
            return lineA > lineB ? 1 : -1;
        }
    }

    if (serviceA->spellID < 0 || serviceB->spellID < 0) {
        return serviceA->spellID >= 0 ? 1 : -1;
    }

    SpellRec spellA;
    SpellRec spellB;

    if (!g_spellDB.GetRecord(serviceA->spellID, &spellA) || !g_spellDB.GetRecord(serviceB->spellID, &spellB)) {
        return 0;
    }

    if (serviceB->levelReq != serviceA->levelReq) {
        return serviceB->levelReq < serviceA->levelReq ? 1 : -1;
    }

    if (static_cast<uint32_t>(serviceB->skillRankReq) != static_cast<uint32_t>(serviceA->skillRankReq)) {
        return static_cast<uint32_t>(serviceB->skillRankReq) < static_cast<uint32_t>(serviceA->skillRankReq) ? 1 : -1;
    }

    int32_t result = SStrSortUTF8I(spellA.m_name_lang, spellB.m_name_lang, STORM_MAX_STR);

    if (!result) {
        result = SStrSortUTF8I(spellA.m_nameSubtext_lang, spellB.m_nameSubtext_lang, STORM_MAX_STR);
    }

    return result;
}

// VERIFY: 5cc286cb manual
// OFFSET: 0x005949A0
static int32_t QSortServices_Tradeskill(const void* a, const void* b) {
    STORM_ASSERT(a);
    STORM_ASSERT(b);

    const TrainerServiceInfo* serviceA = *static_cast<TrainerServiceInfo* const*>(a);
    const TrainerServiceInfo* serviceB = *static_cast<TrainerServiceInfo* const*>(b);

    if (!serviceA->visible || !serviceB->visible) {
        if (!serviceA->visible && !serviceB->visible) {
            return 0;
        }

        return serviceB->visible ? 1 : -1;
    }

    if (serviceA->skillLine != serviceB->skillLine) {
        return serviceA->skillLine > serviceB->skillLine ? 1 : -1;
    }

    if (serviceA->spellID < 0 || serviceB->spellID < 0) {
        return serviceA->spellID >= 0 ? 1 : -1;
    }

    SpellRec spellA;
    SpellRec spellB;

    if (!g_spellDB.GetRecord(serviceA->spellID, &spellA) || !g_spellDB.GetRecord(serviceB->spellID, &spellB)) {
        return 0;
    }

    if (static_cast<uint32_t>(serviceB->skillRankReq) != static_cast<uint32_t>(serviceA->skillRankReq)) {
        return static_cast<uint32_t>(serviceB->skillRankReq) < static_cast<uint32_t>(serviceA->skillRankReq) ? 1 : -1;
    }

    return SStrSortUTF8I(spellA.m_name_lang, spellB.m_name_lang, STORM_MAX_STR);
}

// VERIFY: f786a100 manual
// OFFSET: 0x00594BA0
void CGClassTrainer::FilterAndSortServices() {
    CGClassTrainer::m_filteredServices = CGClassTrainer::m_numServices;
    int32_t filter = g_serviceTypeFilterCVar->m_intValue;

    for (uint32_t i = 0; i < static_cast<uint32_t>(CGClassTrainer::m_numSkillLines); i++) {
        BOOL visible = 0;

        for (uint32_t state = 0; state < NUM_TRAINER_SERVICE_TYPES; state++) {
            if (((1 << state) & filter) && CGClassTrainer::m_skillLines.m_data[i]->stateCounts[state]) {
                visible = ((1 << i) & CGClassTrainer::m_skillLineFilter) != 0;
                break;
            }
        }

        CGClassTrainer::m_skillLines.m_data[i]->visible = visible;
        CGClassTrainer::m_skillLines.m_data[i]->collapsed = (CGClassTrainer::m_expandedSkillLines & (1 << i)) == 0;
    }

    for (uint32_t i = 0; i < CGClassTrainer::m_numServices; i++) {
        TrainerServiceInfo* service = CGClassTrainer::m_services.m_data[i];

        if (service->spellID >= 0 && !((1 << service->state) & filter)) {
            service->visible = 0;
            CGClassTrainer::m_filteredServices--;
            continue;
        }

        service->visible = 1;

        if (!CGClassTrainer::m_numSkillLines) {
            continue;
        }

        uint32_t index = 0;

        for (uint32_t j = 0; j < static_cast<uint32_t>(CGClassTrainer::m_numSkillLines); j++) {
            if (CGClassTrainer::m_skillLines.m_data[j]->skillLine == service->skillLine) {
                index = j;
                break;
            }
        }

        TrainerSkillLineInfo* line = CGClassTrainer::m_skillLines.m_data[index];

        if (!line->visible || (service->spellID >= 0 && line->collapsed)) {
            service->visible = 0;
            CGClassTrainer::m_filteredServices--;
        }
    }

    if (CGClassTrainer::m_trainerType == TRAINER_TYPE_TRADESKILLS) {
        qsort(CGClassTrainer::m_services.m_data, CGClassTrainer::m_numServices, sizeof(TrainerServiceInfo*), QSortServices_Tradeskill);
    } else {
        qsort(CGClassTrainer::m_services.m_data, CGClassTrainer::m_numServices, sizeof(TrainerServiceInfo*), QSortServices_General);
    }

    uint32_t i;

    for (i = 0; i < CGClassTrainer::m_numServices; i++) {
        TrainerServiceInfo* service = CGClassTrainer::m_services.m_data[i];

        if (service && service->spellID > 0 && !service->state && service->visible) {
            break;
        }
    }

    if (i < CGClassTrainer::m_numServices) {
        CGClassTrainer::m_currentSelection = CGClassTrainer::m_services.m_data[i]->spellID;

        if (CGClassTrainer::m_currentSelection < 0) {
            CGClassTrainer::m_currentSelection = 0;
        }
    }

    if (i == CGClassTrainer::m_numServices) {
        CGClassTrainer::m_currentSelection = CGClassTrainer::m_numServices > 1 ? CGClassTrainer::m_services.m_data[1]->spellID : 0;

        if (CGClassTrainer::m_currentSelection < 0) {
            CGClassTrainer::m_currentSelection = 0;
        }
    }
}

// VERIFY: c9bb5ec3 manual
// OFFSET: 0x00596B00
void CGClassTrainer::RefreshList() {
    if (!CGClassTrainer::m_trainer) {
        return;
    }

    CGPlayer_C* player = static_cast<CGPlayer_C*>(ClntObjMgrObjectPtr(ClntObjMgrGetActivePlayer(), TYPE_PLAYER, __FILE__, __LINE__));

    if (!player) {
        return;
    }

    for (uint32_t s = 0; s < CGClassTrainer::m_numServices; s++) {
        if (CGClassTrainer::m_services.m_data[s]->spellID == -1) {
            continue;
        }

        SpellRec spell;

        if (!g_spellDB.GetRecord(CGClassTrainer::m_services.m_data[s]->spellID, &spell)) {
            continue;
        }

        CGClassTrainer::m_services.m_data[s]->state = static_cast<uint8_t>(TRAINER_SERVICE_AVAILABLE);
        bool teaches = false;
        int32_t total = 0;
        int32_t known = 0;

        for (uint32_t e = 0; e < NUM_SPELL_EFFECTS; e++) {
            int32_t effect = spell.m_effect[e];

            if (!effect) {
                continue;
            }

            if (effect == SPELL_EFFECT_SKILL_STEP) {
                int32_t minPoints;
                int32_t maxPoints;
                Spell_C_GetMinMaxPoints(&spell, e, &minPoints, &maxPoints, 0, 0, 0, 0);
                total++;

                for (int32_t i = 0; i < NUM_PLAYER_SKILLS; i++) {
                    uint16_t skillId = player->IsActivePlayer() ? player->m_player->m_playerSkillInfo[i].m_skillId : 0;

                    if (skillId == spell.m_effectMiscValue[e]) {
                        uint16_t step = player->IsActivePlayer() ? player->m_player->m_playerSkillInfo[i].m_step : 0;

                        if (step >= maxPoints) {
                            known++;
                        }

                        break;
                    }
                }

                continue;
            }

            int32_t spellId;

            if (effect == SPELL_EFFECT_LEARN_SPELL && spell.m_implicitTargetA[e] != SPELL_IMPLICIT_TARGET::TARGET_UNIT_PET) {
                spellId = spell.m_effectTriggerSpell[e];
                teaches = true;
            } else {
                if (teaches) {
                    continue;
                }

                spellId = spell.m_ID;
            }

            total++;

            if (player->IsSpellKnown(spellId) || player->IsSpellSuperceded(spellId)) {
                known++;
            }

            if (spellId == spell.m_ID) {
                break;
            }
        }

        if (total > 0 && known == total) {
            CGClassTrainer::m_services.m_data[s]->state = static_cast<uint8_t>(TRAINER_SERVICE_USED);
        }

        if (CGClassTrainer::m_services.m_data[s]->state) {
            continue;
        }

        if (CGClassTrainer::m_services.m_data[s]->skillReq) {
            int32_t maxRank = 0;

            for (int32_t i = 0; i < NUM_PLAYER_SKILLS; i++) {
                uint16_t skillId = player->IsActivePlayer() ? player->m_player->m_playerSkillInfo[i].m_skillId : 0;

                if (skillId == CGClassTrainer::m_services.m_data[s]->skillReq) {
                    if (player->IsActivePlayer()) {
                        maxRank = player->m_player->m_playerSkillInfo[i].m_maxRank;

                        if (maxRank > 0) {
                            maxRank += player->m_player->m_playerSkillInfo[i].m_permBonus;
                        }
                    } else {
                        maxRank = 0;
                    }

                    if (static_cast<int32_t>(player->GetSkillValue(i)) < CGClassTrainer::m_services.m_data[s]->skillRankReq) {
                        CGClassTrainer::m_services.m_data[s]->state = static_cast<uint8_t>(TRAINER_SERVICE_UNAVAILABLE);
                    }

                    break;
                }
            }

            SpellRec stepSpell;

            if (g_spellDB.GetRecord(CGClassTrainer::m_services.m_data[s]->stepSpellID, &stepSpell)) {
                for (uint32_t e = 0; e < NUM_SPELL_EFFECTS; e++) {
                    if (stepSpell.m_effect[e] == SPELL_EFFECT_SKILL_STEP && stepSpell.m_effectMiscValue[e] == CGClassTrainer::m_services.m_data[s]->skillReq) {
                        int32_t minPoints;
                        int32_t maxPoints;
                        Spell_C_GetMinMaxPoints(&stepSpell, e, &minPoints, &maxPoints, 0, 0, 0, 0);

                        if (maxRank < 5 * maxPoints) {
                            CGClassTrainer::m_services.m_data[s]->state = static_cast<uint8_t>(TRAINER_SERVICE_UNAVAILABLE);
                        }

                        break;
                    }
                }
            }
        }

        if (CGClassTrainer::m_services.m_data[s]->state) {
            continue;
        }

        bool abilitiesKnown = true;

        for (uint32_t i = 0; i < 3; i++) {
            int32_t ability = CGClassTrainer::m_services.m_data[s]->abilityReq[i];

            if (ability && !player->IsSpellKnown(ability) && !player->IsSpellSuperceded(ability)) {
                abilitiesKnown = false;
                break;
            }
        }

        TrainerServiceInfo* service = CGClassTrainer::m_services.m_data[s];

        if (CGSpellBook::IsUnlearnedSpell(service->spellID)) {
            service->state = static_cast<uint8_t>(TRAINER_SERVICE_USED);
        } else if (!abilitiesKnown) {
            service->state = static_cast<uint8_t>(TRAINER_SERVICE_UNAVAILABLE);
        } else if (service->levelReq > 1 && static_cast<int32_t>(player->m_unit->unitFieldLevel) < service->levelReq) {
            service->state = static_cast<uint8_t>(TRAINER_SERVICE_UNAVAILABLE);
        }
    }

    for (uint32_t i = 0; i < static_cast<uint32_t>(CGClassTrainer::m_numSkillLines); i++) {
        TrainerSkillLineInfo* line = CGClassTrainer::m_skillLines.m_data[i];

        for (uint32_t state = 0; state < NUM_TRAINER_SERVICE_TYPES; state++) {
            line->stateCounts[state] = 0;
        }

        line->allServicesCostPoints = 1;
    }

    for (uint32_t s = 0; s < CGClassTrainer::m_numServices; s++) {
        TrainerServiceInfo* service = CGClassTrainer::m_services.m_data[s];

        if (service->spellID == -1) {
            continue;
        }

        for (uint32_t i = 0; i < static_cast<uint32_t>(CGClassTrainer::m_numSkillLines); i++) {
            if (CGClassTrainer::m_skillLines.m_data[i]->skillLine == service->skillLine) {
                CGClassTrainer::m_skillLines.m_data[i]->stateCounts[service->state]++;
                break;
            }
        }
    }

    CGClassTrainer::FilterAndSortServices();
    FrameScript_SignalEvent(SCRIPT_EVENT_TRAINER_UPDATE, nullptr);
}

// VERIFY: 19f1da85 manual
// OFFSET: 0x00594DA0
void CGPlayer_C::TrainerBuySpell(uint32_t index) {
    if (index >= CGClassTrainer::m_numServices) {
        return;
    }

    TrainerServiceInfo* service = CGClassTrainer::m_services.m_data[index];

    if (!service || service->state) {
        return;
    }

    CDataStore msg;
    msg.Put(static_cast<uint32_t>(CMSG_TRAINER_BUY_SPELL));
    msg.Put(CGClassTrainer::m_trainer.m_guid);
    msg.Put(static_cast<uint32_t>(service->spellID));
    msg.Finalize();
    ClientServices::Send2(&msg);
}

// VERIFY: c1d5fe20 auto
// OFFSET: 0x00594E50
void CGClassTrainer::BuyService() {
    for (uint32_t i = 0; i < CGClassTrainer::m_filteredServices; i++) {
        CGPlayer_C::TrainerBuySpell(i);
    }
}

// VERIFY: f21793b5 manual
// OFFSET: 0x00594E80
const char* CGClassTrainer::GetServiceName(uint32_t index) {
    if (index >= CGClassTrainer::m_numServices) {
        return nullptr;
    }

    TrainerServiceInfo* service = CGClassTrainer::m_services.m_data[index];

    if (service->spellID < 0) {
        if (CGClassTrainer::m_trainerType == TRAINER_TYPE_TRADESKILLS) {
            return FrameScript_GetText(s_tradeSkillServiceHeaders[service->skillLine], -1, GENDER_NOT_APPLICABLE);
        }

        SkillLineRec* skillLine = g_skillLineDB.GetRecord(service->skillLine);
        return skillLine ? skillLine->m_displayName_lang : nullptr;
    }

    SpellRec spell;
    const char* name = g_spellDB.GetRecord(CGClassTrainer::m_services.m_data[index]->spellID, &spell) ? spell.m_name_lang : nullptr;
    return name;
}

// VERIFY: bba747ef auto
// OFFSET: 0x00594F60
const char* CGClassTrainer::GetServiceSubtext(uint32_t index) {
    if (index >= CGClassTrainer::m_numServices) {
        return nullptr;
    }

    if (CGClassTrainer::m_services.m_data[index]->spellID < 0) {
        return "";
    }

    SpellRec spell;
    const char* subtext = g_spellDB.GetRecord(CGClassTrainer::m_services.m_data[index]->spellID, &spell) ? spell.m_nameSubtext_lang : nullptr;
    return subtext;
}

// VERIFY: 2bfe5774 auto
// OFFSET: 0x00594FE0
void CGClassTrainer::SetServiceTypeFilter(int32_t filter) {
    g_serviceTypeFilterCVar->Set(filter, true, false, false, true);
    CGClassTrainer::FilterAndSortServices();
    FrameScript_SignalEvent(SCRIPT_EVENT_TRAINER_UPDATE, nullptr);
}

// VERIFY: 46387f38 auto
// OFFSET: 0x00595010
void CGClassTrainer::SetSkillLineFilter(uint32_t filter) {
    CGClassTrainer::m_skillLineFilter = filter;
    CGClassTrainer::FilterAndSortServices();
    FrameScript_SignalEvent(SCRIPT_EVENT_TRAINER_UPDATE, nullptr);
}

// VERIFY: a07b4562 manual
// OFFSET: 0x005963C0
void CGClassTrainer::ShutdownGame() {
    for (uint32_t i = 0; i < CGClassTrainer::m_services.m_count; i++) {
        delete CGClassTrainer::m_services.m_data[i];
    }

    CGClassTrainer::m_services.m_count = 0;

    for (uint32_t i = 0; i < CGClassTrainer::m_skillLines.m_count; i++) {
        delete CGClassTrainer::m_skillLines.m_data[i];
    }

    CGClassTrainer::m_skillLines.m_count = 0;
}

// VERIFY: 2d160ac6 manual
// OFFSET: 0x00593CE0
static int32_t QSortTradeSkillTypes(const void* a, const void* b) {
    STORM_ASSERT(a);
    STORM_ASSERT(b);

    int32_t lineA = (*static_cast<TrainerSkillLineInfo* const*>(a))->skillLine;
    int32_t lineB = (*static_cast<TrainerSkillLineInfo* const*>(b))->skillLine;

    if (lineA == lineB) {
        return 0;
    }

    return lineA > lineB ? 1 : -1;
}

// VERIFY: cc874a7b auto
// OFFSET: 0x005941B0
static int32_t QSortSkillLines(const void* a, const void* b) {
    STORM_ASSERT(a);
    STORM_ASSERT(b);

    const TrainerSkillLineInfo* infoA = *static_cast<TrainerSkillLineInfo* const*>(a);
    const TrainerSkillLineInfo* infoB = *static_cast<TrainerSkillLineInfo* const*>(b);

    if (infoA->skillLine == infoB->skillLine) {
        return 0;
    }

    if (infoA->allServicesCostPoints != infoB->allServicesCostPoints) {
        return infoA->allServicesCostPoints ? 1 : -1;
    }

    SkillLineRec* lineA = g_skillLineDB.GetRecord(infoA->skillLine);
    SkillLineRec* lineB = g_skillLineDB.GetRecord(infoB->skillLine);

    if (lineA && lineB) {
        return SStrSortUTF8I(lineA->m_displayName_lang, lineB->m_displayName_lang, STORM_MAX_STR);
    }

    return 0;
}

// VERIFY: 2b6f7341 manual
// OFFSET: 0x00594AE0
static int32_t GetSkillLineFromService(int32_t spellId) {
    SpellRec spell;

    if (!g_spellDB.GetRecord(spellId, &spell)) {
        return 0;
    }

    int32_t effect = -1;

    for (int32_t i = 0; i < NUM_SPELL_EFFECTS; i++) {
        if (spell.m_effect[i] == SPELL_EFFECT_LEARN_SPELL && spell.m_implicitTargetA[i] != SPELL_IMPLICIT_TARGET::TARGET_UNIT_PET) {
            effect = i;
            break;
        }
    }

    CGPlayer_C* player = ClntObjMgrGetActivePlayerObj();

    if (!player) {
        return 0;
    }

    return player->GetAbilitySkillLine(effect < 0 ? spell.m_ID : spell.m_effectTriggerSpell[effect]);
}

// VERIFY: 24a792d1 manual
// OFFSET: 0x00596450
void CGClassTrainer::AddServices(uint32_t count, const int32_t* spellIds, const int32_t* moneyCosts, const int32_t* const* pointCosts, const uint8_t* levelReqs, const int32_t* skillReqs, const int32_t* skillRankReqs, const int32_t* stepSpells, const int32_t* const* abilityReqs, const uint8_t* states, const char* greeting) {
    for (uint32_t i = CGClassTrainer::m_services.Count(); i < count; i++) {
        TrainerServiceInfo* info = static_cast<TrainerServiceInfo*>(SMemAlloc(sizeof(TrainerServiceInfo), __FILE__, __LINE__, 0));
        *CGClassTrainer::m_services.New() = info;
    }

    CGClassTrainer::m_skillLineFilter = 0xFFFFFFFF;
    CGClassTrainer::m_expandedSkillLines = 0xFFFFFFFF;
    CGClassTrainer::m_numSkillLines = 0;
    uint32_t skipped = 0;

    for (uint32_t i = 0; i + skipped < count; i++) {
        uint32_t source = i + skipped;
        TrainerServiceInfo* info = CGClassTrainer::m_services.m_data[i];
        info->spellID = spellIds[source];
        info->moneyCost = moneyCosts[source];
        info->talentCost = pointCosts[0][source];
        info->professionCost = pointCosts[1][source];
        info->levelReq = levelReqs[source];
        info->skillReq = skillReqs[source];
        info->skillRankReq = skillRankReqs[source];
        info->stepSpellID = stepSpells[source];
        info->abilityReq[0] = abilityReqs[0][source];
        info->abilityReq[1] = abilityReqs[1][source];
        info->abilityReq[2] = abilityReqs[2][source];
        info->state = states[source];
        int32_t skillLine;

        if (CGClassTrainer::m_trainerType != TRAINER_TYPE_TRADESKILLS) {
            skillLine = GetSkillLineFromService(info->spellID);
        } else {
            skillLine = 2;
            SpellRec spell;

            if (g_spellDB.GetRecord(info->spellID, &spell)) {
                if (spell.m_attributes & SPELL_ATTR0::SPELL_ATTR0_PASSIVE) {
                    skillLine = 3;
                } else {
                    for (int32_t j = 0; j < NUM_SPELL_EFFECTS; j++) {
                        if (spell.m_effect[j] == SPELL_EFFECT_SKILL_STEP) {
                            skillLine = 1;
                            break;
                        }
                    }
                }
            }
        }

        info->skillLine = skillLine;

        if (!skillLine) {
            i--;
            skipped++;
            continue;
        }

        int32_t line;

        for (line = 0; line < CGClassTrainer::m_numSkillLines; line++) {
            TrainerSkillLineInfo* lineInfo = CGClassTrainer::m_skillLines.m_data[line];

            if (lineInfo->skillLine != skillLine) {
                continue;
            }

            lineInfo->stateCounts[info->state]++;

            if (lineInfo->allServicesCostPoints) {
                lineInfo->allServicesCostPoints = info->talentCost || info->professionCost;
            }

            break;
        }

        if (line != CGClassTrainer::m_numSkillLines) {
            continue;
        }

        if (static_cast<uint32_t>(CGClassTrainer::m_numSkillLines) >= CGClassTrainer::m_skillLines.Count()) {
            TrainerSkillLineInfo* lineInfo = static_cast<TrainerSkillLineInfo*>(SMemAlloc(sizeof(TrainerSkillLineInfo), __FILE__, __LINE__, 0));
            *CGClassTrainer::m_skillLines.New() = lineInfo;
        }

        TrainerSkillLineInfo* lineInfo = CGClassTrainer::m_skillLines.m_data[CGClassTrainer::m_numSkillLines];
        lineInfo->skillLine = skillLine;

        for (uint32_t k = 0; k < NUM_TRAINER_SERVICE_TYPES; k++) {
            lineInfo->stateCounts[k] = 0;
        }

        lineInfo->allServicesCostPoints = 1;
        lineInfo->stateCounts[info->state]++;
        lineInfo->allServicesCostPoints = info->talentCost || info->professionCost;
        CGClassTrainer::m_numSkillLines++;
    }

    CGClassTrainer::m_numServices = count - skipped;
    qsort(CGClassTrainer::m_skillLines.m_data, CGClassTrainer::m_numSkillLines, sizeof(TrainerSkillLineInfo*), CGClassTrainer::m_trainerType != TRAINER_TYPE_TRADESKILLS ? QSortSkillLines : QSortTradeSkillTypes);

    for (uint32_t i = CGClassTrainer::m_services.Count(); i < CGClassTrainer::m_numSkillLines + CGClassTrainer::m_numServices; i++) {
        TrainerServiceInfo* info = static_cast<TrainerServiceInfo*>(SMemAlloc(sizeof(TrainerServiceInfo), __FILE__, __LINE__, 0));
        *CGClassTrainer::m_services.New() = info;
    }

    for (int32_t i = 0; i < CGClassTrainer::m_numSkillLines; i++) {
        TrainerServiceInfo* header = CGClassTrainer::m_services.m_data[CGClassTrainer::m_numServices + i];
        header->spellID = -1;
        header->skillLine = CGClassTrainer::m_skillLines.m_data[i]->skillLine;
    }

    CGClassTrainer::m_numServices += CGClassTrainer::m_numSkillLines;
    CGClassTrainer::FilterAndSortServices();

    if (greeting) {
        QuestParserParseText(greeting, CGClassTrainer::m_greetingText, sizeof(CGClassTrainer::m_greetingText), ClntObjMgrGetActivePlayer(), nullptr, 0);
    }

    FrameScript_SignalEvent(SCRIPT_EVENT_TRAINER_SHOW, nullptr);
}

// VERIFY: 0b0f7a6c auto
// OFFSET: 0x005947B0
void CGClassTrainer::LeaveWorld() {
    WOWGUID trainer = { 0 };
    CGClassTrainer::SetTrainer(trainer, TRAINER_TYPE_GENERAL);
}

// VERIFY: cea75209 auto
// OFFSET: 0x00593D90
static int32_t Script_GetTrainerGreetingText(lua_State* L) {
    lua_pushstring(L, CGClassTrainer::m_greetingText);
    return 1;
}

// VERIFY: 0f2603fe manual
// OFFSET: 0x00593D10
static int32_t Script_GetNumTrainerServices(lua_State* L) {
    lua_pushnumber(L, CGClassTrainer::m_filteredServices);
    return 1;
}

// VERIFY: ea1fc55f auto
// OFFSET: 0x00593D50
static int32_t Script_IsTradeskillTrainer(lua_State* L) {
    if (CGClassTrainer::m_trainerType == TRAINER_TYPE_TRADESKILLS) {
        lua_pushnumber(L, 1.0);
    } else {
        lua_pushnil(L);
    }

    return 1;
}

// VERIFY: c40929fc manual
// OFFSET: 0x005943A0
static int32_t Script_SelectTrainerService(lua_State* L) {
    if (!lua_isnumber(L, 1)) {
        luaL_error(L, "Usage: SelectTrainerService(index)");
        return 0;
    }

    uint32_t index = static_cast<uint32_t>(lua_tonumber(L, 1)) - 1;

    if (index >= CGClassTrainer::m_numServices || (CGClassTrainer::m_currentSelection = CGClassTrainer::m_services.m_data[index]->spellID) < 0) {
        CGClassTrainer::m_currentSelection = 0;
    }

    return 0;
}

// VERIFY: 2aa7a31c auto
// OFFSET: 0x00594480
static int32_t Script_GetTrainerServiceCost(lua_State* L) {
    if (!lua_isnumber(L, 1)) {
        luaL_error(L, "Usage: GetTrainerServiceCost(index)");
        return 0;
    }

    uint32_t index = static_cast<uint32_t>(lua_tonumber(L, 1)) - 1;
    TrainerServiceInfo* service = index < CGClassTrainer::m_numServices ? CGClassTrainer::m_services.m_data[index] : nullptr;
    int32_t moneyCost = 0;
    int32_t talentCost;
    int32_t professionCost;

    if (service) {
        moneyCost = service->moneyCost;
        talentCost = service->talentCost;
        professionCost = service->professionCost;
    } else {
        talentCost = 0;
        professionCost = 0;
    }

    lua_pushnumber(L, moneyCost);
    lua_pushnumber(L, talentCost);
    lua_pushnumber(L, professionCost);
    return 3;
}

// VERIFY: bdbc7f4e auto
// OFFSET: 0x00594530
static int32_t Script_GetTrainerServiceLevelReq(lua_State* L) {
    if (!lua_isnumber(L, 1)) {
        luaL_error(L, "Usage: GetTrainerServiceLevelReq(index)");
        return 0;
    }

    uint32_t index = static_cast<uint32_t>(lua_tonumber(L, 1)) - 1;
    int32_t levelReq = 0;

    if (index < CGClassTrainer::m_numServices) {
        TrainerServiceInfo* service = CGClassTrainer::m_services.m_data[index];

        if (service) {
            levelReq = service->levelReq;
        }
    }

    lua_pushnumber(L, levelReq);
    return 1;
}

// VERIFY: 023b70fb auto
// OFFSET: 0x005945B0
static int32_t Script_GetTrainerServiceNumAbilityReq(lua_State* L) {
    if (!lua_isnumber(L, 1)) {
        luaL_error(L, "Usage: GetTrainerServiceAbilityReq(index)");
        return 0;
    }

    uint32_t index = static_cast<uint32_t>(lua_tonumber(L, 1)) - 1;
    TrainerServiceInfo* service = index < CGClassTrainer::m_numServices ? CGClassTrainer::m_services.m_data[index] : nullptr;
    uint32_t count = 0;

    if (service) {
        if (service->abilityReq[0] > 0) {
            count = 1;
        }

        if (service->abilityReq[1] > 0) {
            count++;
        }

        if (service->abilityReq[2] > 0) {
            count++;
        }
    }

    lua_pushnumber(L, count);
    return 1;
}

// VERIFY: e8d6bc99 auto
// OFFSET: 0x00595B60
static int32_t Script_IsTrainerServiceSkillStep(lua_State* L) {
    if (!lua_isnumber(L, 1)) {
        luaL_error(L, "Usage: IsTrainerServiceSkillStep(index)");
        return 0;
    }

    uint32_t index = static_cast<uint32_t>(lua_tonumber(L, 1)) - 1;

    if (index < CGClassTrainer::m_numServices) {
        TrainerServiceInfo* service = CGClassTrainer::m_services.m_data[index];

        if (service) {
            SpellRec spell;

            if (g_spellDB.GetRecord(service->spellID, &spell)) {
                for (uint32_t i = 0; i < NUM_SPELL_EFFECTS; i++) {
                    if (spell.m_effect[i] == SPELL_EFFECT_SKILL_STEP) {
                        lua_pushnumber(L, 1.0);
                        return 1;
                    }
                }
            }
        }
    }

    lua_pushnil(L);
    return 1;
}

// VERIFY: 48b1be31 auto
// OFFSET: 0x00594650
static int32_t Script_GetTrainerSkillLines(lua_State* L) {
    uint32_t count = CGClassTrainer::m_numSkillLines;

    for (uint32_t i = 0; i < count; i++) {
        int32_t skillLine = i < CGClassTrainer::m_numSkillLines ? CGClassTrainer::m_skillLines.m_data[i]->skillLine : 0;
        SkillLineRec* rec = g_skillLineDB.GetRecord(skillLine);
        lua_pushstring(L, rec ? rec->m_displayName_lang : nullptr);
    }

    return count;
}

// VERIFY: fedc35c9 auto
// OFFSET: 0x00593EB0
static int32_t Script_GetTrainerSkillLineFilter(lua_State* L) {
    if (!lua_isnumber(L, 1)) {
        luaL_error(L, "Usage: GetTrainerSkillLineFilter(index)");
        return 0;
    }

    uint32_t filter = CGClassTrainer::m_skillLineFilter;
    int32_t index = static_cast<int32_t>(lua_tonumber(L, 1)) - 1;

    if (index < 0) {
        for (uint32_t i = 0; i < CGClassTrainer::m_numSkillLines; i++) {
            if (!((1 << i) & filter)) {
                lua_pushnil(L);
                return 1;
            }
        }

        lua_pushnumber(L, 1.0);
        return 1;
    }

    if (index >= CGClassTrainer::m_numSkillLines) {
        luaL_error(L, "Bad skill line in GetTrainerSkillLineFilter");
        return 0;
    }

    if ((1 << index) & filter) {
        lua_pushnumber(L, 1.0);
        return 1;
    }

    lua_pushnil(L);
    return 1;
}

// VERIFY: 57f4fadd manual
// OFFSET: 0x005952F0
static int32_t Script_GetTrainerServiceSkillLine(lua_State* L) {
    if (!lua_isnumber(L, 1)) {
        luaL_error(L, "Usage: GetTrainerServiceSkillLine(index)");
        return 0;
    }

    CGPlayer_C* player = static_cast<CGPlayer_C*>(ClntObjMgrObjectPtr(ClntObjMgrGetActivePlayer(), TYPE_PLAYER, __FILE__, __LINE__));
    uint32_t index = static_cast<uint32_t>(lua_tonumber(L, 1)) - 1;
    TrainerServiceInfo* service = index < CGClassTrainer::m_numServices ? CGClassTrainer::m_services.m_data[index] : nullptr;

    if (player && service) {
        SpellRec spell;

        if (g_spellDB.GetRecord(service->spellID, &spell)) {
            for (uint32_t i = 0; i < NUM_SPELL_EFFECTS; i++) {
                int32_t effect = spell.m_effect[i];

                if (!effect) {
                    continue;
                }

                SkillLineRec* skill;

                if (effect == SPELL_EFFECT_SKILL_STEP) {
                    skill = g_skillLineDB.GetRecord(spell.m_effectMiscValue[i]);
                } else {
                    int32_t spellId = effect != SPELL_EFFECT_LEARN_SPELL || spell.m_implicitTargetA[i] == SPELL_IMPLICIT_TARGET::TARGET_UNIT_PET ? spell.m_ID : spell.m_effectTriggerSpell[i];
                    SkillLineAbilityRec* ability = SpellTableLookupAbility(player->m_unit->raceID, player->m_unit->classId, spellId);

                    if (!ability) {
                        continue;
                    }

                    skill = g_skillLineDB.GetRecord(ability->m_skillLine);
                }

                if (skill) {
                    lua_pushstring(L, skill->m_displayName_lang);
                    return 1;
                }
            }
        }
    }

    lua_pushnil(L);
    return 1;
}

// VERIFY: 800b7538 auto
// OFFSET: 0x00593DB0
static TRAINER_SERVICE GetServiceTypeFromString(const char* type) {
    if (!type) {
        return NUM_TRAINER_SERVICE_TYPES;
    }

    if (!SStrCmpI(type, "available", STORM_MAX_STR)) {
        return TRAINER_SERVICE_AVAILABLE;
    }

    if (!SStrCmpI(type, "unavailable", STORM_MAX_STR)) {
        return TRAINER_SERVICE_UNAVAILABLE;
    }

    return SStrCmpI(type, "used", STORM_MAX_STR) ? NUM_TRAINER_SERVICE_TYPES : TRAINER_SERVICE_USED;
}

// VERIFY: e17cbd49 auto
// OFFSET: 0x00593E10
static int32_t Script_GetTrainerServiceTypeFilter(lua_State* L) {
    if (!lua_isstring(L, 1)) {
        luaL_error(L, "Usage: GetTrainerServiceTypeFilter(\"type\")");
        return 0;
    }

    TRAINER_SERVICE type = GetServiceTypeFromString(lua_tolstring(L, 1, nullptr));

    if (type == NUM_TRAINER_SERVICE_TYPES) {
        luaL_error(L, "Bad service type in GetTrainerServiceTypeFilter");
        return 0;
    }

    if ((1 << type) & g_serviceTypeFilterCVar->m_intValue) {
        lua_pushnumber(L, 1.0);
    } else {
        lua_pushnil(L);
    }

    return 1;
}

// VERIFY: d3fae411 auto
// OFFSET: 0x00594370
static int32_t Script_CloseTrainer(lua_State* L) {
    WOWGUID none = WOWGUID();
    CGClassTrainer::SetTrainer(none, TRAINER_TYPE_GENERAL);
    return 0;
}

// VERIFY: 400374a9 manual
// OFFSET: 0x00594430
static int32_t Script_GetTrainerSelectionIndex(lua_State* L) {
    if (CGClassTrainer::GetSelectionIndex() < 0) {
        lua_pushnil(L);
    } else {
        lua_pushnumber(L, CGClassTrainer::GetSelectionIndex() + 1);
    }

    return 1;
}

// VERIFY: df37d019 manual
// OFFSET: 0x00595040
static int32_t Script_OpenTrainer(lua_State* L) {
    CGPlayer_C* player = ClntObjMgrGetActivePlayerObj();

    if (player) {
        WOWGUID guid = player->m_obj->m_guid;
        CGPlayer_C::TalkToTrainer(guid);
    }

    return 0;
}

// VERIFY: 08dbb36d manual
// OFFSET: 0x00595090
static int32_t Script_GetTrainerServiceInfo(lua_State* L) {
    if (!lua_isnumber(L, 1)) {
        luaL_error(L, "Usage: GetTrainerServiceInfo(index)");
        return 0;
    }

    uint32_t index = static_cast<uint32_t>(lua_tonumber(L, 1)) - 1;
    lua_pushstring(L, CGClassTrainer::GetServiceName(index));
    lua_pushstring(L, CGClassTrainer::GetServiceSubtext(index));
    lua_pushstring(L, CGClassTrainer::GetServiceType(index));

    if (CGClassTrainer::IsCollapsedHeader(index)) {
        lua_pushnil(L);
    } else {
        lua_pushnumber(L, 1.0);
    }

    return 4;
}

// VERIFY: 287a55ea auto
// OFFSET: 0x00595150
static int32_t Script_GetTrainerServiceIcon(lua_State* L) {
    if (!lua_isnumber(L, 1)) {
        luaL_error(L, "Usage: GetTrainerServiceIcon(index)");
        return 0;
    }

    uint32_t index = static_cast<uint32_t>(lua_tonumber(L, 1)) - 1;
    TrainerServiceInfo* service;

    if (index >= CGClassTrainer::m_numServices || !(service = CGClassTrainer::m_services.m_data[index])) {
        lua_pushnil(L);
        return 1;
    }

    SpellRec spell;

    if (!g_spellDB.GetRecord(service->spellID, &spell)) {
        lua_pushnil(L);
        return 1;
    }

    ItemRec* item;

    if (CGClassTrainer::m_trainerType == TRAINER_TYPE_TRADESKILLS && (spell.m_effect[0] == SPELL_EFFECT_CREATE_ITEM || spell.m_effect[0] == SPELL_EFFECT_CREATE_ITEM_2 || spell.m_effect[0] == SPELL_EFFECT_CREATE_RANDOM_ITEM) && (item = g_itemDB.GetRecord(spell.m_effectItemType[0]))) {
        char texture[260];
        CGItem_C::GetInventoryArtPath(texture, sizeof(texture), item->m_displayInfoID);
        lua_pushstring(L, texture);
        return 1;
    }

    SpellIconRec* icon = g_spellIconDB.GetRecord(spell.m_spellIconID);

    if (icon) {
        lua_pushstring(L, icon->m_textureFilename);
        return 1;
    }

    lua_pushnil(L);
    return 1;
}

// VERIFY: c73f9ea5 manual
// OFFSET: 0x00595470
static int32_t Script_GetTrainerServiceSkillReq(lua_State* L) {
    if (!lua_isnumber(L, 1)) {
        luaL_error(L, "Usage: GetTrainerServiceSkillReq(index)");
        return 0;
    }

    uint32_t index = static_cast<uint32_t>(lua_tonumber(L, 1)) - 1;
    int32_t met = 1;
    CGPlayer_C* player = ClntObjMgrGetActivePlayerObj();
    TrainerServiceInfo* service = index < CGClassTrainer::m_numServices ? CGClassTrainer::m_services.m_data[index] : nullptr;
    SkillLineRec* skillLine;

    if (player && service && service->skillReq && service->skillRankReq && (skillLine = g_skillLineDB.GetRecord(service->skillReq))) {
        int32_t i;

        for (i = 0; i < NUM_PLAYER_SKILLS; i++) {
            if (player->GetSkillLineID(i) == service->skillReq) {
                break;
            }
        }

        if (i >= NUM_PLAYER_SKILLS || static_cast<int32_t>(player->GetSkillValue(i)) < service->skillRankReq) {
            met = 0;
        }

        if (skillLine->m_displayName_lang && *skillLine->m_displayName_lang) {
            lua_pushstring(L, skillLine->m_displayName_lang);
            lua_pushnumber(L, service->skillRankReq);

            if (met) {
                lua_pushnumber(L, 1.0);
            } else {
                lua_pushnil(L);
            }

            return 3;
        }
    }

    lua_pushnil(L);
    lua_pushnumber(L, 0.0);

    if (met) {
        lua_pushnumber(L, 1.0);
    } else {
        lua_pushnil(L);
    }

    return 3;
}

// VERIFY: d5f23f70 manual
// OFFSET: 0x005955E0
static int32_t Script_GetTrainerServiceAbilityReq(lua_State* L) {
    if (!lua_isnumber(L, 1) || !lua_isnumber(L, 2)) {
        luaL_error(L, "Usage: GetTrainerServiceAbilityReq(index)");
        return 0;
    }

    uint32_t index = static_cast<uint32_t>(lua_tonumber(L, 1)) - 1;
    char text[256] = { 0 };
    uint32_t ability = static_cast<uint32_t>(lua_tonumber(L, 2)) - 1;
    int32_t met = 1;
    CGPlayer_C* player = ClntObjMgrGetActivePlayerObj();
    TrainerServiceInfo* service = index < CGClassTrainer::m_numServices ? CGClassTrainer::m_services.m_data[index] : nullptr;

    if (player && service && ability < 3) {
        SpellRec spell;

        if (g_spellDB.GetRecord(service->abilityReq[ability], &spell)) {
            if (spell.m_nameSubtext_lang && *spell.m_nameSubtext_lang) {
                SStrPrintf(text, sizeof(text), "%s (%s)", spell.m_name_lang, spell.m_nameSubtext_lang);
            } else {
                SStrCopy(text, spell.m_name_lang, sizeof(text));
            }

            if (!player->IsSpellKnown(service->abilityReq[ability]) && !player->IsSpellSuperceded(service->abilityReq[ability])) {
                met = 0;
            }
        }
    }

    if (text[0]) {
        lua_pushstring(L, text);
    } else {
        lua_pushnil(L);
    }

    if (met) {
        lua_pushnumber(L, 1.0);
    } else {
        lua_pushnil(L);
    }

    return 2;
}

// VERIFY: f19026cb manual
// OFFSET: 0x005957D0
static int32_t Script_GetTrainerServiceStepReq(lua_State* L) {
    if (!lua_isnumber(L, 1)) {
        luaL_error(L, "Usage: GetTrainerServiceStepReq(index)");
        return 0;
    }

    uint32_t index = static_cast<uint32_t>(lua_tonumber(L, 1)) - 1;
    const char* name = nullptr;
    int32_t met = 1;
    CGPlayer_C* player = ClntObjMgrGetActivePlayerObj();
    TrainerServiceInfo* service = index < CGClassTrainer::m_numServices ? CGClassTrainer::m_services.m_data[index] : nullptr;

    if (player && service && service->stepSpellID) {
        SpellRec spell;

        if (g_spellDB.GetRecord(service->stepSpellID, &spell)) {
            met = 0;
            int32_t effect;

            for (effect = 0; effect < NUM_SPELL_EFFECTS; effect++) {
                if (spell.m_effect[effect] == SPELL_EFFECT_SKILL_STEP) {
                    break;
                }
            }

            if (effect < NUM_SPELL_EFFECTS) {
                for (int32_t i = 0; i < NUM_PLAYER_SKILLS; i++) {
                    uint16_t skillId = player->IsActivePlayer() ? player->m_player->m_playerSkillInfo[i].m_skillId : 0;

                    if (skillId == spell.m_effectMiscValue[effect]) {
                        int32_t minPoints;
                        int32_t maxPoints;
                        Spell_C_GetMinMaxPoints(&spell, effect, &minPoints, &maxPoints, 0, 0, 0, 0);

                        if (static_cast<int32_t>(player->GetSkillMaxRank(i)) >= 5 * maxPoints) {
                            met = 1;
                        }

                        break;
                    }
                }
            }

            name = spell.m_name_lang;
        }
    }

    if (name && *name) {
        lua_pushstring(L, name);
    } else {
        lua_pushnil(L);
    }

    if (met) {
        lua_pushnumber(L, 1.0);
    } else {
        lua_pushnil(L);
    }

    return 2;
}

// VERIFY: 98de4b57 auto
// OFFSET: 0x005959D0
static int32_t Script_GetTrainerServiceDescription(lua_State* L) {
    if (!lua_isnumber(L, 1)) {
        luaL_error(L, "Usage: GetTrainerServiceDescription(index)");
        return 0;
    }

    uint32_t index = static_cast<uint32_t>(lua_tonumber(L, 1)) - 1;
    TrainerServiceInfo* service;

    if (index < CGClassTrainer::m_numServices && (service = CGClassTrainer::m_services.m_data[index])) {
        SpellRec spell;

        if (g_spellDB.GetRecord(service->spellID, &spell)) {
            if (spell.m_description_lang && *spell.m_description_lang) {
                char text[1024];
                SpellParserParseText(&spell, text, sizeof(text), 0, 0, 0, 0, 1, 0);
                lua_pushstring(L, text);
                return 1;
            }

            if ((spell.m_attributes & SPELL_ATTR0::SPELL_ATTR0_IS_TRADESKILL) && (spell.m_effect[0] == SPELL_EFFECT_CREATE_ITEM || spell.m_effect[0] == SPELL_EFFECT_CREATE_ITEM_2 || spell.m_effect[0] == SPELL_EFFECT_CREATE_RANDOM_ITEM) && spell.m_effectItemType[0]) {
                WOWGUID guid;
                guid.m_guid = static_cast<uint32_t>(spell.m_ID) | WOWGUID_SPELL_QUERY_TAG;
                ItemStats_C* stats = g_itemDBCache.GetRecord(spell.m_effectItemType[0], guid, TrainerItemCallback, nullptr, false);

                if (stats && stats->m_description && *stats->m_description) {
                    lua_pushstring(L, stats->m_description);
                    return 1;
                }
            }
        }
    }

    lua_pushnil(L);
    return 1;
}

// VERIFY: 7d343579 auto
// OFFSET: 0x00595C40
static int32_t Script_GetTrainerServiceStepIncrease(lua_State* L) {
    if (!lua_isnumber(L, 1)) {
        luaL_error(L, "Usage: GetTrainerServiceStepIncrease(index)");
        return 0;
    }

    uint32_t index = static_cast<uint32_t>(lua_tonumber(L, 1)) - 1;
    TrainerServiceInfo* service;

    if (index < CGClassTrainer::m_numServices && (service = CGClassTrainer::m_services.m_data[index])) {
        SpellRec spell;

        if (g_spellDB.GetRecord(service->spellID, &spell)) {
            int32_t effect;

            for (effect = 0; effect < NUM_SPELL_EFFECTS; effect++) {
                if (spell.m_effect[effect] == SPELL_EFFECT_SKILL_STEP) {
                    break;
                }
            }

            if (effect < NUM_SPELL_EFFECTS && service->state != TRAINER_SERVICE_USED) {
                int32_t previous = 0;
                SpellRec step;
                int32_t minPoints;
                int32_t maxPoints;

                if (g_spellDB.GetRecord(service->stepSpellID, &step)) {
                    int32_t stepEffect;

                    for (stepEffect = 0; stepEffect < NUM_SPELL_EFFECTS; stepEffect++) {
                        if (step.m_effect[stepEffect] == SPELL_EFFECT_SKILL_STEP) {
                            break;
                        }
                    }

                    if (stepEffect < NUM_SPELL_EFFECTS) {
                        Spell_C_GetMinMaxPoints(&step, stepEffect, &minPoints, &maxPoints, 0, 0, 0, 0);
                        previous = maxPoints;
                    }
                }

                Spell_C_GetMinMaxPoints(&spell, effect, &minPoints, &maxPoints, 0, 0, 0, 0);
                int32_t increase = maxPoints - previous;
                SkillLineRec* skillLine;

                if (maxPoints != previous && (skillLine = g_skillLineDB.GetRecord(spell.m_effectMiscValue[effect]))) {
                    char format[256];
                    char text[256];
                    SStrCopy(format, FrameScript_GetText("INCREASE_POTENTIAL", -1, GENDER_NOT_APPLICABLE), sizeof(format));
                    SStrPrintf(text, sizeof(text), format, skillLine->m_displayName_lang, 5 * increase);
                    lua_pushstring(L, text);
                    return 1;
                }
            }
        }
    }

    lua_pushnil(L);
    return 1;
}

// VERIFY: f83e44a1 auto
// OFFSET: 0x00595E60
static int32_t Script_BuyTrainerService(lua_State* L) {
    if (!lua_isnumber(L, 1)) {
        luaL_error(L, "Usage: BuyTrainerService(index)");
        return 0;
    }

    int32_t index = static_cast<int32_t>(lua_tonumber(L, 1)) - 1;

    if (index >= 0) {
        CGPlayer_C::TrainerBuySpell(index);
    } else {
        CGClassTrainer::BuyService();
    }

    return 0;
}

// VERIFY: 71ea3b5a auto
// OFFSET: 0x00595EC0
static int32_t Script_SetTrainerServiceTypeFilter(lua_State* L) {
    if (!lua_isstring(L, 1)) {
        luaL_error(L, "Usage: SetTrainerServiceTypeFilter(\"type\", on/off [, exclusive])");
        return 0;
    }

    const char* type = lua_tolstring(L, 1, nullptr);

    if (!SStrCmpI(type, "all", STORM_MAX_STR)) {
        g_serviceTypeFilterCVar->Set(7, true, false, false, true);
        CGClassTrainer::FilterAndSortServices();
        FrameScript_SignalEvent(SCRIPT_EVENT_TRAINER_UPDATE, nullptr);
        return 0;
    }

    TRAINER_SERVICE serviceType = GetServiceTypeFromString(type);

    if (serviceType == NUM_TRAINER_SERVICE_TYPES) {
        luaL_error(L, "Bad service type in SetTrainerServiceTypeFilter");
        return 0;
    }

    if (!lua_isnumber(L, 2)) {
        luaL_error(L, "Missing on/off parameter in SetTrainerServiceTypeFilter");
        return 0;
    }

    int32_t filter = g_serviceTypeFilterCVar->m_intValue;

    if (!static_cast<int32_t>(lua_tonumber(L, 2))) {
        CGClassTrainer::SetServiceTypeFilter(filter & ~(1 << serviceType));
        return 0;
    }

    if (lua_isnumber(L, 3) && static_cast<int32_t>(lua_tonumber(L, 3))) {
        CGClassTrainer::SetServiceTypeFilter(1 << serviceType);
        return 0;
    }

    CGClassTrainer::SetServiceTypeFilter(filter | (1 << serviceType));
    return 0;
}

// VERIFY: cb7d0499 auto
// OFFSET: 0x00596010
static int32_t Script_SetTrainerSkillLineFilter(lua_State* L) {
    if (!lua_isnumber(L, 1)) {
        luaL_error(L, "Usage: SetTrainerSkillLineFilter(index [, on\\off, exclusive])");
        return 0;
    }

    int32_t index = static_cast<int32_t>(lua_tonumber(L, 1)) - 1;

    if (index < 0) {
        CGClassTrainer::m_skillLineFilter = 0xFFFFFFFF;
        CGClassTrainer::FilterAndSortServices();
        FrameScript_SignalEvent(SCRIPT_EVENT_TRAINER_UPDATE, nullptr);
        return 0;
    }

    if (index >= CGClassTrainer::m_numSkillLines) {
        luaL_error(L, "Bad skill line in SetTrainerSkillLineFilter");
        return 0;
    }

    if (!lua_isnumber(L, 2)) {
        luaL_error(L, "Missing on//off parameter in SetTrainerSkillLineFilter");
        return 0;
    }

    uint32_t filter = CGClassTrainer::m_skillLineFilter;

    if (!static_cast<int32_t>(lua_tonumber(L, 2))) {
        CGClassTrainer::SetSkillLineFilter(filter & ~(1 << index));
        return 0;
    }

    if (lua_isnumber(L, 3) && static_cast<int32_t>(lua_tonumber(L, 3))) {
        CGClassTrainer::SetSkillLineFilter(1 << index);
        return 0;
    }

    CGClassTrainer::SetSkillLineFilter(filter | (1 << index));
    return 0;
}

// VERIFY: 05a5d0f5 auto
// OFFSET: 0x00596150
static int32_t Script_CollapseTrainerSkillLine(lua_State* L) {
    if (!lua_isnumber(L, 1)) {
        luaL_error(L, "Usage: CollapseTrainerSkillLine(index)");
        return 0;
    }

    int32_t index = static_cast<int32_t>(lua_tonumber(L, 1)) - 1;

    if (index >= 0) {
        int32_t skillLine = CGClassTrainer::GetSkillLineIndexFromService(index);

        if (skillLine < 0) {
            luaL_error(L, "Bad skill line in CollapseTrainerSkillLine");
            return 0;
        }

        CGClassTrainer::m_expandedSkillLines &= ~(1 << skillLine);
    } else {
        CGClassTrainer::m_expandedSkillLines = 0;
    }

    CGClassTrainer::FilterAndSortServices();
    FrameScript_SignalEvent(SCRIPT_EVENT_TRAINER_UPDATE, nullptr);
    return 0;
}

// VERIFY: 9515160f auto
// OFFSET: 0x005961F0
static int32_t Script_ExpandTrainerSkillLine(lua_State* L) {
    if (!lua_isnumber(L, 1)) {
        luaL_error(L, "Usage: ExpandTrainerSkillLine(index)");
        return 0;
    }

    int32_t index = static_cast<int32_t>(lua_tonumber(L, 1)) - 1;

    if (index >= 0) {
        int32_t skillLine = CGClassTrainer::GetSkillLineIndexFromService(index);

        if (skillLine < 0) {
            luaL_error(L, "Bad skill line in ExpandTrainerSkillLine");
            return 0;
        }

        CGClassTrainer::m_expandedSkillLines |= 1 << skillLine;
    } else {
        CGClassTrainer::m_expandedSkillLines = 0xFFFFFFFF;
    }

    CGClassTrainer::FilterAndSortServices();
    FrameScript_SignalEvent(SCRIPT_EVENT_TRAINER_UPDATE, nullptr);
    return 0;
}

// VERIFY: 34d380d3 auto
// OFFSET: 0x00596290
static int32_t Script_GetTrainerServiceItemLink(lua_State* L) {
    if (!lua_isnumber(L, 1)) {
        luaL_error(L, "Usage: GetTrainerServiceItemLink(index)");
        return 0;
    }

    uint32_t index = static_cast<uint32_t>(lua_tonumber(L, 1)) - 1;
    TrainerServiceInfo* service;

    if (index < CGClassTrainer::m_numServices && (service = CGClassTrainer::m_services.m_data[index])) {
        SpellRec spell;

        if (g_spellDB.GetRecord(service->spellID, &spell) && CGClassTrainer::m_trainerType == TRAINER_TYPE_TRADESKILLS && (spell.m_effect[0] == SPELL_EFFECT_CREATE_ITEM || spell.m_effect[0] == SPELL_EFFECT_CREATE_ITEM_2 || spell.m_effect[0] == SPELL_EFFECT_CREATE_RANDOM_ITEM) && spell.m_effectItemType[0]) {
            WOWGUID none = WOWGUID();
            ItemStats_C* stats = g_itemDBCache.GetRecord(spell.m_effectItemType[0], none, nullptr, nullptr, false);

            if (stats) {
                lua_pushstring(L, CGTooltip::GetItemHyperlinkString(spell.m_effectItemType[0], stats->m_quality, 0, 0, 0));
                return 1;
            }
        }
    }

    lua_pushnil(L);
    return 1;
}

// STATIC: 0x00ACF3E8
static FrameScript_Method s_ScriptFunctions[] = {
    { "OpenTrainer", &Script_OpenTrainer },
    { "CloseTrainer", &Script_CloseTrainer },
    { "GetNumTrainerServices", &Script_GetNumTrainerServices },
    { "GetTrainerServiceInfo", &Script_GetTrainerServiceInfo },
    { "SelectTrainerService", &Script_SelectTrainerService },
    { "IsTradeskillTrainer", &Script_IsTradeskillTrainer },
    { "GetTrainerSelectionIndex", &Script_GetTrainerSelectionIndex },
    { "GetTrainerGreetingText", &Script_GetTrainerGreetingText },
    { "GetTrainerServiceIcon", &Script_GetTrainerServiceIcon },
    { "GetTrainerServiceSkillLine", &Script_GetTrainerServiceSkillLine },
    { "GetTrainerServiceCost", &Script_GetTrainerServiceCost },
    { "GetTrainerServiceLevelReq", &Script_GetTrainerServiceLevelReq },
    { "GetTrainerServiceSkillReq", &Script_GetTrainerServiceSkillReq },
    { "GetTrainerServiceNumAbilityReq", &Script_GetTrainerServiceNumAbilityReq },
    { "GetTrainerServiceAbilityReq", &Script_GetTrainerServiceAbilityReq },
    { "GetTrainerServiceStepReq", &Script_GetTrainerServiceStepReq },
    { "GetTrainerServiceDescription", &Script_GetTrainerServiceDescription },
    { "IsTrainerServiceSkillStep", &Script_IsTrainerServiceSkillStep },
    { "GetTrainerServiceStepIncrease", &Script_GetTrainerServiceStepIncrease },
    { "BuyTrainerService", &Script_BuyTrainerService },
    { "SetTrainerServiceTypeFilter", &Script_SetTrainerServiceTypeFilter },
    { "SetTrainerSkillLineFilter", &Script_SetTrainerSkillLineFilter },
    { "GetTrainerServiceTypeFilter", &Script_GetTrainerServiceTypeFilter },
    { "GetTrainerSkillLineFilter", &Script_GetTrainerSkillLineFilter },
    { "GetTrainerSkillLines", &Script_GetTrainerSkillLines },
    { "CollapseTrainerSkillLine", &Script_CollapseTrainerSkillLine },
    { "ExpandTrainerSkillLine", &Script_ExpandTrainerSkillLine },
    { "GetTrainerServiceItemLink", &Script_GetTrainerServiceItemLink },
};

// VERIFY: 9493cc0a auto
// OFFSET: 0x00593F70
void ClassTrainerRegisterScriptFunctions() {
    for (uint32_t i = 0; i < sizeof(s_ScriptFunctions) / sizeof(s_ScriptFunctions[0]); i++) {
        FrameScript_RegisterFunction(s_ScriptFunctions[i].name, s_ScriptFunctions[i].method);
    }
}

// VERIFY: b1982bc0 auto
// OFFSET: 0x00593FA0
void ClassTrainerUnregisterScriptFunctions() {
    for (uint32_t i = 0; i < sizeof(s_ScriptFunctions) / sizeof(s_ScriptFunctions[0]); i++) {
        FrameScript_UnregisterFunction(s_ScriptFunctions[i].name);
    }
}
