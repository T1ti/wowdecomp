#include "SkillInfo.h"
#include "Engine/Source/Storm/H/storm.h"
#include "WoW/Source/DB/DBClient/DBClient.h"
#include <cstdlib>
#include "Engine/Source/FrameScript/FrameScript.h"
#include "WoW/Source/Magic/MagicClient/SpellTable.h"
#include "WoW/Source/Object/ObjectClient/Player_C.h"
#include "WoW/Source/Object/Player.h"
#include "WoW/Source/ObjectMgrClient/ObjectMgrClient.h"
#include "WoW/Source/Ui/Types.h"
#include "WoW/Source/DB/Rec/SkillLineRec.h"
#include "WoW/Source/Object/Unit.h"
#include "WoW/Source/Ui/ScriptEvents.h"
#include <cstdint>
#include "Engine/Source/FrameScript/FrameScript_Object.h"
#include <cmath>
#include "Engine/Source/lua-5.1/src/lauxlib.h"
#include "Engine/Source/Base/CDataStore.h"
#include "WoW/Source/Net/Types.h"
#include "WoW/Source/WowSvcs/WowSvcsClient/ClientServices.h"
#include "WoW/Source/DB/Rec/SkillRaceClassInfoRec.h"

// STATIC: 0x00C22AE8
uint32_t CGSkillInfo::m_numLines;

// STATIC: 0x00C22AEC
uint32_t CGSkillInfo::m_numTypes;

// STATIC: 0x00C22AF0
uint32_t CGSkillInfo::m_numSkillLines;

// STATIC: 0x00C22AF4
int32_t CGSkillInfo::m_selectedSkill;

// STATIC: 0x00C22AF8
int32_t CGSkillInfo::m_expandedTypes;

// STATIC: 0x00C22AFC
int32_t CGSkillInfo::m_hideUnlearned;

// STATIC: 0x00C22B00
int32_t CGSkillInfo::m_skillUpPoints;

// STATIC: 0x00C22B04
TSFixedArray<SkillLineInfo*> CGSkillInfo::m_lines;

// STATIC: 0x00C22B10
TSFixedArray<SkillTypeInfo*> CGSkillInfo::m_types;

// VERIFY: f1687dc0 manual
// OFFSET: 0x005CDBF0
void CGSkillInfo::AddSkillUp(uint32_t index) {
    if (index >= CGSkillInfo::m_numLines) {
        return;
    }

    CGPlayer_C* player = ClntObjMgrGetActivePlayerObj();

    if (!player) {
        return;
    }

    SkillLineRec* skillLine = g_skillLineDB.GetRecord(CGSkillInfo::m_lines.m_data[index]->m_skillLineID);
    const SkillRaceClassInfoRec* info = SpellTableLookupInfo(player->m_unit->raceID, player->m_unit->classId, CGSkillInfo::m_lines.m_data[index]->m_skillLineID);

    if (!skillLine || !info) {
        return;
    }

    int32_t skillIndex = player->GetSkillIndex(CGSkillInfo::m_lines.m_data[index]->m_skillLineID);
    int32_t value = player->GetSkillValue(skillIndex);

    if (value + CGSkillInfo::m_lines.m_data[index]->m_skillUps >= static_cast<int32_t>(player->GetSkillMaxRank(skillIndex))) {
        return;
    }

    int32_t cost = CGSkillInfo::GetSkillCostField(info, CGSkillInfo::m_lines.m_data[index]->m_skillUps + value + 1);

    if (cost + CGSkillInfo::m_skillUpPoints <= player->GetCharacterPoints(1)) {
        CGSkillInfo::m_lines.m_data[index]->m_skillUps++;
        CGSkillInfo::m_skillUpPoints += cost;
        FrameScript_SignalEvent(SCRIPT_EVENT_SKILL_LINES_CHANGED, nullptr);
    }
}

// VERIFY: c1910f28 manual
// OFFSET: 0x005CDD20
void CGSkillInfo::RemoveSkillUp(uint32_t index) {
    if (index >= CGSkillInfo::m_numLines) {
        return;
    }

    CGPlayer_C* player = ClntObjMgrGetActivePlayerObj();

    if (!player || !CGSkillInfo::m_lines.m_data[index]->m_skillUps) {
        return;
    }

    SkillLineRec* skillLine = g_skillLineDB.GetRecord(CGSkillInfo::m_lines.m_data[index]->m_skillLineID);
    const SkillRaceClassInfoRec* info = SpellTableLookupInfo(player->m_unit->raceID, player->m_unit->classId, CGSkillInfo::m_lines.m_data[index]->m_skillLineID);

    if (!skillLine || !info) {
        return;
    }

    int32_t skillIndex = player->GetSkillIndex(CGSkillInfo::m_lines.m_data[index]->m_skillLineID);
    int32_t value = player->GetSkillValue(skillIndex);
    int32_t cost = CGSkillInfo::GetSkillCostField(info, value + CGSkillInfo::m_lines.m_data[index]->m_skillUps);
    CGSkillInfo::m_lines.m_data[index]->m_skillUps--;
    CGSkillInfo::m_skillUpPoints -= cost;
    FrameScript_SignalEvent(SCRIPT_EVENT_SKILL_LINES_CHANGED, nullptr);
}

// VERIFY: 579e798b manual
// OFFSET: 0x005CE880
void CGSkillInfo::InitializeGame() {
    uint32_t numTypes = g_skillLineCategoryDB.GetNumRecords();
    uint32_t numLines = numTypes + 128;

    CGSkillInfo::m_lines.SetCount(numLines);

    for (uint32_t i = 0; i < numLines; i++) {
        CGSkillInfo::m_lines.m_data[i] = static_cast<SkillLineInfo*>(SMemAlloc(sizeof(SkillLineInfo), __FILE__, __LINE__, 0));
        CGSkillInfo::m_lines.m_data[i]->m_skillLineID = 0;
        CGSkillInfo::m_lines.m_data[i]->m_categoryID = 0;
        CGSkillInfo::m_lines.m_data[i]->m_expanded = 1;
    }

    CGSkillInfo::m_types.SetCount(numTypes);

    for (uint32_t i = 0; i < numTypes; i++) {
        CGSkillInfo::m_types.m_data[i] = static_cast<SkillTypeInfo*>(SMemAlloc(sizeof(SkillTypeInfo), __FILE__, __LINE__, 0));
        CGSkillInfo::m_types.m_data[i]->m_categoryID = 0;
        CGSkillInfo::m_types.m_data[i]->m_collapsed = 0;
    }

    CGSkillInfo::m_numLines = 0;
    CGSkillInfo::m_numTypes = 0;
    CGSkillInfo::m_numSkillLines = 0;
    CGSkillInfo::m_selectedSkill = 0;
    CGSkillInfo::m_skillUpPoints = 0;
    CGSkillInfo::m_expandedTypes = -1;
}

// VERIFY: c9c769d1 manual
// OFFSET: 0x005CD360
int32_t CGSkillInfo::GetSelectedIndex() {
    if (!CGSkillInfo::m_selectedSkill || !CGSkillInfo::m_numSkillLines) {
        return -1;
    }

    for (uint32_t i = 0; i < CGSkillInfo::m_numSkillLines; i++) {
        if (CGSkillInfo::m_lines.m_data[i]->m_skillLineID == CGSkillInfo::m_selectedSkill) {
            return i;
        }
    }

    return -1;
}

// VERIFY: 3729603c manual
// OFFSET: 0x005CD430
static int32_t SortSkillTypes(const void* a, const void* b) {
    STORM_ASSERT(a);
    STORM_ASSERT(b);

    const SkillTypeInfo* typeA = *static_cast<SkillTypeInfo* const*>(a);
    const SkillTypeInfo* typeB = *static_cast<SkillTypeInfo* const*>(b);
    SkillLineCategoryRec* recA = g_skillLineCategoryDB.GetRecord(typeA->m_categoryID);
    SkillLineCategoryRec* recB = g_skillLineCategoryDB.GetRecord(typeB->m_categoryID);
    return recA->m_sortIndex >= recB->m_sortIndex ? 1 : -1;
}

// VERIFY: 4448ea95 manual
// OFFSET: 0x005CD4A0
static int32_t SortSkillLines(const void* a, const void* b) {
    STORM_ASSERT(a);
    STORM_ASSERT(b);

    const SkillLineInfo* lineA = *static_cast<SkillLineInfo* const*>(a);
    const SkillLineInfo* lineB = *static_cast<SkillLineInfo* const*>(b);

    if (!lineA->m_expanded || !lineB->m_expanded) {
        if (!lineA->m_expanded && !lineB->m_expanded) {
            return 0;
        }

        return lineA->m_expanded ? -1 : 1;
    }

    uint32_t typeA = 0;
    uint32_t typeB = 0;

    for (uint32_t i = 0; i < CGSkillInfo::m_numTypes; i++) {
        if (CGSkillInfo::m_types.m_data[i]->m_categoryID == lineA->m_categoryID) {
            typeA = i;
        }

        if (CGSkillInfo::m_types.m_data[i]->m_categoryID == lineB->m_categoryID) {
            typeB = i;
        }
    }

    if (typeA != typeB) {
        return static_cast<int32_t>(typeA) >= static_cast<int32_t>(typeB) ? 1 : -1;
    }

    if (!lineA->m_skillLineID) {
        return -1;
    }

    if (!lineB->m_skillLineID) {
        return 1;
    }

    if (lineA->m_unlearned != lineB->m_unlearned) {
        return lineA->m_unlearned ? 1 : -1;
    }

    SkillLineRec* recA = g_skillLineDB.GetRecord(lineA->m_skillLineID);
    SkillLineRec* recB = g_skillLineDB.GetRecord(lineB->m_skillLineID);

    if (!recA || !recB) {
        return 0;
    }

    return SStrSortUTF8I(recA->m_displayName_lang, recB->m_displayName_lang, STORM_MAX_STR);
}

// VERIFY: f7f8fa48 auto
// OFFSET: 0x005CD5E0
void CGSkillInfo::UpdateSkillLines() {
    CGSkillInfo::m_numSkillLines = CGSkillInfo::m_numLines;

    for (uint32_t i = 0; i < CGSkillInfo::m_numTypes; i++) {
        CGSkillInfo::m_types.m_data[i]->m_collapsed = !(CGSkillInfo::m_expandedTypes & (1 << i));
    }

    for (uint32_t i = 0; i < CGSkillInfo::m_numLines; i++) {
        SkillLineInfo* line = CGSkillInfo::m_lines.m_data[i];

        if (!line->m_skillLineID) {
            line->m_expanded = 1;
            continue;
        }

        uint32_t type;

        for (type = 0; type < CGSkillInfo::m_numTypes; type++) {
            if (CGSkillInfo::m_types.m_data[type]->m_categoryID == line->m_categoryID) {
                break;
            }
        }

        if (type == CGSkillInfo::m_numTypes) {
            continue;
        }

        line->m_expanded = !CGSkillInfo::m_types.m_data[type]->m_collapsed && (!CGSkillInfo::m_hideUnlearned || !line->m_unlearned);

        if (!CGSkillInfo::m_lines.m_data[i]->m_expanded) {
            CGSkillInfo::m_numSkillLines--;
        }
    }

    qsort(CGSkillInfo::m_types.m_data, CGSkillInfo::m_numTypes, sizeof(SkillTypeInfo*), SortSkillTypes);
    qsort(CGSkillInfo::m_lines.m_data, CGSkillInfo::m_numLines, sizeof(SkillLineInfo*), SortSkillLines);
    FrameScript_SignalEvent(SCRIPT_EVENT_SKILL_LINES_CHANGED, nullptr);
}

// VERIFY: 8003513c auto
// OFFSET: 0x005CD760
void CGSkillInfo::CollapseHeader(uint32_t index) {
    if (index >= CGSkillInfo::m_numLines) {
        return;
    }

    for (uint32_t i = 0; i < CGSkillInfo::m_numTypes; i++) {
        if (CGSkillInfo::m_types.m_data[i]->m_categoryID == CGSkillInfo::m_lines.m_data[index]->m_categoryID) {
            CGSkillInfo::m_expandedTypes &= ~(1 << i);
            CGSkillInfo::UpdateSkillLines();
            return;
        }
    }
}

// VERIFY: 58bf5833 auto
// OFFSET: 0x005CD7C0
void CGSkillInfo::ExpandHeader(uint32_t index) {
    if (index >= CGSkillInfo::m_numLines) {
        return;
    }

    for (uint32_t i = 0; i < CGSkillInfo::m_numTypes; i++) {
        if (CGSkillInfo::m_types.m_data[i]->m_categoryID == CGSkillInfo::m_lines.m_data[index]->m_categoryID) {
            CGSkillInfo::m_expandedTypes |= 1 << i;
            CGSkillInfo::UpdateSkillLines();
            return;
        }
    }
}

// VERIFY: c12af19b manual
// OFFSET: 0x005CD9B0
void PlayerSignalSkillStatChanges() {
    CGPlayer_C* player = static_cast<CGPlayer_C*>(ClntObjMgrObjectPtr(ClntObjMgrGetActivePlayer(), TYPE_PLAYER, __FILE__, __LINE__));

    if (!player) {
        return;
    }

    CGSkillInfo::m_expandedTypes = -1;
    CGSkillInfo::m_numLines = 0;
    CGSkillInfo::m_numTypes = 0;
    CGSkillInfo::m_numSkillLines = 0;
    CGSkillInfo::m_skillUpPoints = 0;

    for (uint32_t i = 0; i < NUM_PLAYER_SKILLS; i++) {
        CGPlayerLocalData* data = static_cast<CGPlayerLocalData*>(player->m_player);
        uint16_t skillId = player->IsActivePlayer() ? data->m_playerSkillInfo[i].m_skillId : 0;

        if (!skillId) {
            continue;
        }

        SkillLineRec* rec = g_skillLineDB.GetRecord(skillId);
        const SkillRaceClassInfoRec* info = SpellTableLookupInfo(player->m_unit->raceID, player->m_unit->classId, skillId);

        if (!rec || !info || !g_skillLineCategoryDB.GetRecord(rec->m_categoryID) || (info->m_flags & SKILL_RACE_CLASS_FLAG_HIDDEN)) {
            continue;
        }

        uint16_t rank = data->m_playerSkillInfo[i].m_rank;

        if (!(info->m_flags & SKILL_RACE_CLASS_FLAG_SHOW_UNLEARNED) && !rank && (!(info->m_flags & SKILL_RACE_CLASS_FLAG_SHOW_AT_MIN_LEVEL) || static_cast<int32_t>(player->m_unit->unitFieldLevel) < info->m_minLevel)) {
            continue;
        }

        CGSkillInfo::m_lines.m_data[CGSkillInfo::m_numLines]->m_skillLineID = skillId;
        CGSkillInfo::m_lines.m_data[CGSkillInfo::m_numLines]->m_categoryID = rec->m_categoryID;
        CGSkillInfo::m_lines.m_data[CGSkillInfo::m_numLines]->m_unlearned = rank == 0;
        CGSkillInfo::m_lines.m_data[CGSkillInfo::m_numLines]->m_skillUps = 0;
        CGSkillInfo::m_numLines++;

        uint32_t type;

        for (type = 0; type < CGSkillInfo::m_numTypes; type++) {
            if (CGSkillInfo::m_types.m_data[type]->m_categoryID == rec->m_categoryID) {
                break;
            }
        }

        if (type != CGSkillInfo::m_numTypes) {
            continue;
        }

        CGSkillInfo::m_types.m_data[CGSkillInfo::m_numTypes++]->m_categoryID = rec->m_categoryID;
        CGSkillInfo::m_lines.m_data[CGSkillInfo::m_numLines]->m_skillLineID = 0;
        CGSkillInfo::m_lines.m_data[CGSkillInfo::m_numLines]->m_categoryID = rec->m_categoryID;
        CGSkillInfo::m_numLines++;
    }

    CGSkillInfo::UpdateSkillLines();
}

// VERIFY: 8c467dbf auto
// OFFSET: 0x005CD710
int32_t CGSkillInfo::GetSkillTypeCollapsed(uint32_t index) {
    if (index >= CGSkillInfo::m_numLines) {
        return 0;
    }

    for (uint32_t i = 0; i < CGSkillInfo::m_numTypes; i++) {
        SkillTypeInfo* type = CGSkillInfo::m_types.m_data[i];

        if (type->m_categoryID == CGSkillInfo::m_lines.m_data[index]->m_categoryID) {
            return type->m_collapsed;
        }
    }

    return 0;
}

// VERIFY: 3727cac0 manual
// OFFSET: 0x005CD3A0
void CGSkillInfo::ShutdownGame() {
    for (uint32_t i = 0; i < CGSkillInfo::m_lines.m_count; i++) {
        delete CGSkillInfo::m_lines.m_data[i];
        CGSkillInfo::m_lines.m_data[i] = nullptr;
    }

    for (uint32_t i = 0; i < CGSkillInfo::m_types.m_count; i++) {
        delete CGSkillInfo::m_types.m_data[i];
        CGSkillInfo::m_types.m_data[i] = nullptr;
    }
}

// VERIFY: 0141b453 auto
// OFFSET: 0x005EEB70
void CGSkillInfo::LeaveWorld() {
}

// VERIFY: b1ab49e5 manual
// OFFSET: 0x005CD1B0
static int32_t Script_GetNumSkillLines(lua_State* L) {
    lua_pushnumber(L, CGSkillInfo::m_numSkillLines);
    return 1;
}

// VERIFY: 6e3565d9 auto
// OFFSET: 0x005CD820
static int32_t Script_CancelSkillUps(lua_State* L) {
    for (uint32_t i = 0; i < CGSkillInfo::m_numLines; i++) {
        CGSkillInfo::m_lines.m_data[i]->m_skillUps = 0;
    }

    CGSkillInfo::m_skillUpPoints = 0;
    FrameScript_SignalEvent(SCRIPT_EVENT_SKILL_LINES_CHANGED, nullptr);
    return 0;
}

// VERIFY: 7fed7462 manual
// OFFSET: 0x005CD860
static int32_t Script_SetSelectedSkill(lua_State* L) {
    if (!lua_isnumber(L, 1)) {
        luaL_error(L, "Usage: SetSelectedSkill(index)");
        return 0;
    }

    uint32_t index = static_cast<uint32_t>(lua_tonumber(L, 1)) - 1;
    CGSkillInfo::m_selectedSkill = index >= CGSkillInfo::m_numLines ? 0 : CGSkillInfo::m_lines.m_data[index]->m_skillLineID;
    return 0;
}

// VERIFY: fa236c5d auto
// OFFSET: 0x005CD8F0
static int32_t Script_GetSelectedSkill(lua_State* L) {
    lua_pushnumber(L, CGSkillInfo::GetSelectedIndex() + 1);
    return 1;
}

// VERIFY: 7eaea3f3 manual
// OFFSET: 0x005CE540
static int32_t Script_GetAdjustedSkillPoints(lua_State* L) {
    CGPlayer_C* player = static_cast<CGPlayer_C*>(ClntObjMgrObjectPtr(ClntObjMgrGetActivePlayer(), TYPE_PLAYER, __FILE__, __LINE__));
    int32_t points = 0;

    if (player) {
        if (player->IsActivePlayer()) {
            points = player->m_player->m_playerCharacterPoints[1] - CGSkillInfo::m_skillUpPoints;
        } else {
            points = -CGSkillInfo::m_skillUpPoints;
        }
    }

    lua_pushnumber(L, points);
    return 1;
}

// VERIFY: e41d75e7 manual
// OFFSET: 0x005CDE20
static int32_t Script_GetSkillLineInfo(lua_State* L) {
    if (!lua_isnumber(L, 1)) {
        luaL_error(L, "Usage: GetSkillLineInfo(index)");
        return 0;
    }

    CGPlayer_C* player = static_cast<CGPlayer_C*>(ClntObjMgrObjectPtr(ClntObjMgrGetActivePlayer(), TYPE_PLAYER, __FILE__, __LINE__));
    uint32_t index = static_cast<uint32_t>(lua_tonumber(L, 1)) - 1;
    SkillLineInfo* line = index < CGSkillInfo::m_numLines ? CGSkillInfo::m_lines.m_data[index] : nullptr;

    if (player && line) {
        if (!line->m_skillLineID) {
            SkillLineCategoryRec* category = g_skillLineCategoryDB.GetRecord(line->m_categoryID);

            if (category) {
                lua_pushstring(L, category->m_name);
                lua_pushnumber(L, 1.0);

                if (CGSkillInfo::GetSkillTypeCollapsed(index)) {
                    lua_pushnil(L);
                } else {
                    lua_pushnumber(L, 1.0);
                }

                lua_pushnumber(L, 0.0);
                lua_pushnumber(L, 0.0);
                lua_pushnumber(L, 0.0);
                lua_pushnumber(L, 0.0);
                lua_pushnil(L);
                lua_pushnil(L);
                lua_pushnil(L);
                lua_pushnumber(L, 0.0);
                lua_pushnumber(L, 0.0);
                return 12;
            }
        } else {
            SkillLineRec* skillLine = g_skillLineDB.GetRecord(line->m_skillLineID);
            const SkillRaceClassInfoRec* info = SpellTableLookupInfo(player->m_unit->raceID, player->m_unit->classId, line->m_skillLineID);

            if (skillLine) {
                lua_pushstring(L, skillLine->m_displayName_lang);
                lua_pushnil(L);
                lua_pushnil(L);

                int32_t skillIndex = player->GetSkillIndex(line->m_skillLineID);
                int32_t value = player->GetSkillValue(skillIndex);
                int32_t maxRank = player->GetSkillMaxRank(skillIndex);
                uint32_t step = player->GetSkillStep(skillIndex);
                int32_t hand = 0;

                while (player->GetSkillLineForSlot(hand) != line->m_skillLineID) {
                    if (++hand >= 3) {
                        break;
                    }
                }

                if (hand < 3) {
                    int32_t bonus = static_cast<int32_t>(lrintf(player->GetCombatRatingPct(COMBAT_RATING::CR_WEAPON_SKILL) - 0.5f));

                    if (hand == 0) {
                        bonus = static_cast<int32_t>(lrintf(player->GetCombatRatingPct(COMBAT_RATING::CR_WEAPON_SKILL_MAINHAND) - 0.5f)) + bonus;
                    } else if (hand == 1) {
                        bonus = static_cast<int32_t>(lrintf(player->GetCombatRatingPct(COMBAT_RATING::CR_WEAPON_SKILL_OFFHAND) - 0.5f)) + bonus;
                    } else if (hand == 2) {
                        bonus = bonus + static_cast<int32_t>(lrintf(player->GetCombatRatingPct(COMBAT_RATING::CR_WEAPON_SKILL_RANGED) - 0.5f));
                    }

                    value += bonus;
                }

                if (info->m_flags & SKILL_RACE_CLASS_FLAG_SINGLE_RANK) {
                    maxRank = 1;

                    if (value > 1) {
                        value = 1;
                    }
                }

                lua_pushnumber(L, value);
                lua_pushnumber(L, static_cast<uint32_t>(line->m_skillUps));
                lua_pushnumber(L, player->GetSkillModifier(skillIndex));
                lua_pushnumber(L, maxRank);

                if (step && (info->m_flags & SKILL_RACE_CLASS_FLAG_ABANDONABLE)) {
                    lua_pushnumber(L, 1.0);
                } else {
                    lua_pushnil(L);
                }

                int32_t tierCost;

                if (((info->m_flags & SKILL_RACE_CLASS_FLAG_SHOW_TIER_COST) || (!step && (info->m_flags & SKILL_RACE_CLASS_FLAG_SHOW_AT_MIN_LEVEL))) && (tierCost = GetSkillTierCost(info, step)) != 0) {
                    lua_pushnumber(L, tierCost);
                } else {
                    lua_pushnil(L);
                }

                int32_t skillCost = CGSkillInfo::GetSkillCostField(info, value + line->m_skillUps + 1);

                if (skillCost) {
                    lua_pushnumber(L, skillCost);
                } else {
                    lua_pushnil(L);
                }

                lua_pushnumber(L, info->m_minLevel);
                lua_pushnumber(L, info->m_skillCostIndex + 1);
                lua_pushstring(L, skillLine->m_description);
                return 13;
            }
        }
    }

    lua_pushnil(L);
    lua_pushnil(L);
    lua_pushnil(L);
    lua_pushnumber(L, 0.0);
    lua_pushnumber(L, 0.0);
    lua_pushnumber(L, 0.0);
    lua_pushnumber(L, 0.0);
    lua_pushnil(L);
    lua_pushnil(L);
    lua_pushnil(L);
    lua_pushnumber(L, 0.0);
    lua_pushnumber(L, 0.0);
    lua_pushnil(L);
    return 13;
}

// VERIFY: 9014dcdf manual
// OFFSET: 0x005CE2C0
static int32_t Script_AbandonSkill(lua_State* L) {
    if (!lua_isnumber(L, 1)) {
        luaL_error(L, "Usage: AbandonSkill(index)");
        return 0;
    }

    uint32_t index = static_cast<uint32_t>(lua_tonumber(L, 1)) - 1;

    if (index < CGSkillInfo::m_numLines) {
        SkillLineInfo* line = CGSkillInfo::m_lines.m_data[index];

        if (line) {
            CDataStore msg;
            msg.Put(static_cast<uint32_t>(CMSG_UNLEARN_SKILL));
            msg.Put(static_cast<uint32_t>(line->m_skillLineID));
            msg.Finalize();
            ClientServices::Send2(&msg);
        }
    }

    return 0;
}

// VERIFY: 407a57be auto
// OFFSET: 0x005CE3A0
static int32_t Script_CollapseSkillHeader(lua_State* L) {
    if (!lua_isnumber(L, 1)) {
        luaL_error(L, "Usage: CollapseSkillHeader(index)");
        return 0;
    }

    int32_t index = static_cast<int32_t>(lua_tonumber(L, 1)) - 1;

    if (index >= 0) {
        CGSkillInfo::CollapseHeader(index);
    } else {
        CGSkillInfo::m_expandedTypes = 0;
        CGSkillInfo::UpdateSkillLines();
    }

    return 0;
}

// VERIFY: 3836a490 auto
// OFFSET: 0x005CE400
static int32_t Script_ExpandSkillHeader(lua_State* L) {
    if (!lua_isnumber(L, 1)) {
        luaL_error(L, "Usage: ExpandSkillHeader(index)");
        return 0;
    }

    int32_t index = static_cast<int32_t>(lua_tonumber(L, 1)) - 1;

    if (index >= 0) {
        CGSkillInfo::ExpandHeader(index);
    } else {
        CGSkillInfo::m_expandedTypes = -1;
        CGSkillInfo::UpdateSkillLines();
    }

    return 0;
}

// VERIFY: 4bd54e72 auto
// OFFSET: 0x005CE460
static int32_t Script_AddSkillUp(lua_State* L) {
    if (!lua_isnumber(L, 1)) {
        luaL_error(L, "Usage: AddSkillUp(index)");
        return 0;
    }

    uint32_t index = static_cast<uint32_t>(lua_tonumber(L, 1)) - 1;
    CGSkillInfo::AddSkillUp(index);
    return 0;
}

// VERIFY: fea9ba45 auto
// OFFSET: 0x005CE4D0
static int32_t Script_RemoveSkillUp(lua_State* L) {
    if (!lua_isnumber(L, 1)) {
        luaL_error(L, "Usage: RemoveSkillUp(index)");
        return 0;
    }

    uint32_t index = static_cast<uint32_t>(lua_tonumber(L, 1)) - 1;
    CGSkillInfo::RemoveSkillUp(index);
    return 0;
}

// VERIFY: 32c1e0b1 manual
// OFFSET: 0x005CE5D0
static int32_t Script_AcceptSkillUps(lua_State* L) {
    if (!CGSkillInfo::m_skillUpPoints) {
        return 0;
    }

    CDataStore msg;
    msg.Put(static_cast<uint32_t>(CMSG_SKILL_BUY_RANK));
    uint32_t count = 0;
    uint32_t countPos = msg.m_size;
    msg.Put(static_cast<uint32_t>(0));

    for (uint32_t i = 0; i < CGSkillInfo::m_numSkillLines; i++) {
        SkillLineInfo* line = i < CGSkillInfo::m_numLines ? CGSkillInfo::m_lines.m_data[i] : nullptr;

        if (line->m_skillLineID && line->m_skillUps) {
            msg.Put(static_cast<uint32_t>(line->m_skillLineID));
            msg.Put(static_cast<uint32_t>(line->m_skillUps));
            count++;
        }
    }

    msg.Set(countPos, count);
    msg.Finalize();
    ClientServices::Send2(&msg);

    for (uint32_t i = 0; i < CGSkillInfo::m_numLines; i++) {
        CGSkillInfo::m_lines.m_data[i]->m_skillUps = 0;
    }

    CGSkillInfo::m_skillUpPoints = 0;
    return 0;
}

// VERIFY: a3367e9c auto
// OFFSET: 0x005CE6F0
static int32_t Script_BuySkillTier(lua_State* L) {
    if (!lua_isnumber(L, 1)) {
        luaL_error(L, "Usage: BuySkillTier(index)");
        return 0;
    }

    CGPlayer_C* player = ClntObjMgrGetActivePlayerObj();
    uint32_t index = static_cast<uint32_t>(lua_tonumber(L, 1)) - 1;
    SkillLineInfo* line = index < CGSkillInfo::m_numLines ? CGSkillInfo::m_lines.m_data[index] : nullptr;

    if (!player || !line) {
        return 0;
    }

    SkillLineRec* skillLine = g_skillLineDB.GetRecord(line->m_skillLineID);
    const SkillRaceClassInfoRec* info = SpellTableLookupInfo(player->m_unit->raceID, player->m_unit->classId, line->m_skillLineID);

    if (!skillLine || !info) {
        return 0;
    }

    uint32_t step = player->GetSkillStep(player->GetSkillIndex(line->m_skillLineID));

    if (!(info->m_flags & SKILL_RACE_CLASS_FLAG_SHOW_TIER_COST) && (step || !(info->m_flags & SKILL_RACE_CLASS_FLAG_SHOW_AT_MIN_LEVEL))) {
        return 0;
    }

    int32_t cost = GetSkillTierCost(info, step);

    if (cost && cost <= player->GetCharacterPoints(1)) {
        CDataStore msg;
        msg.Put(static_cast<uint32_t>(CMSG_SKILL_BUY_STEP));
        msg.Put(static_cast<uint32_t>(line->m_skillLineID));
        msg.Finalize();
        ClientServices::Send2(&msg);
    }

    return 0;
}

// STATIC: 0x00AD09B8
static FrameScript_Method s_ScriptFunctions[] = {
    { "GetNumSkillLines", &Script_GetNumSkillLines },
    { "GetSkillLineInfo", &Script_GetSkillLineInfo },
    { "AbandonSkill", &Script_AbandonSkill },
    { "CollapseSkillHeader", &Script_CollapseSkillHeader },
    { "ExpandSkillHeader", &Script_ExpandSkillHeader },
    { "AddSkillUp", &Script_AddSkillUp },
    { "RemoveSkillUp", &Script_RemoveSkillUp },
    { "GetAdjustedSkillPoints", &Script_GetAdjustedSkillPoints },
    { "AcceptSkillUps", &Script_AcceptSkillUps },
    { "CancelSkillUps", &Script_CancelSkillUps },
    { "BuySkillTier", &Script_BuySkillTier },
    { "SetSelectedSkill", &Script_SetSelectedSkill },
    { "GetSelectedSkill", &Script_GetSelectedSkill },
};

// VERIFY: 8f357cd9 auto
// OFFSET: 0x005CD1F0
void SkillInfoRegisterScriptFunctions() {
    for (uint32_t i = 0; i < sizeof(s_ScriptFunctions) / sizeof(s_ScriptFunctions[0]); i++) {
        FrameScript_RegisterFunction(s_ScriptFunctions[i].name, s_ScriptFunctions[i].method);
    }
}

// VERIFY: bec2993b auto
// OFFSET: 0x005CD220
void SkillInfoUnregisterScriptFunctions() {
    for (uint32_t i = 0; i < sizeof(s_ScriptFunctions) / sizeof(s_ScriptFunctions[0]); i++) {
        FrameScript_UnregisterFunction(s_ScriptFunctions[i].name);
    }
}
