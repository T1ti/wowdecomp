#include "UIMacros.h"
#include "WoW/Source/Ui/ActionBarFrame.h"
#include "Engine/Source/Storm/H/storm.h"
#include "WoW/Source/DB/DBClient/DBCacheInstances.h"
#include "WoW/Source/DB/DBClient/DBClient.h"
#include "WoW/Source/DB/Rec/SpellRec.h"
#include "WoW/Source/Object/ItemStats.h"
#include "WoW/Source/Object/ObjectClient/Item_C.h"
#include "WoW/Source/Object/ObjectClient/Unit_C.h"
#include "WoW/Source/ObjectMgrClient/ObjectMgrClient.h"
#include "WoW/Source/Ui/PetInfo.h"
#include "WoW/Source/Ui/UIMacroOptions.h"
#include "WoW/Source/WowSvcs/WowSvcsClient/AccountData.h"
#include <cstdlib>
#include <cstring>
#include <malloc.h>
#include "Engine/Source/BlizzardCore/SFile2-Core.h"
#include "Engine/Source/FrameScript/FrameScript.h"
#include "Engine/Source/Os/OsFile.h"
#include "Engine/Source/lua-5.1/src/lua.h"
#include "WoW/Source/Client.h"
#include "WoW/Source/Ui/GameUI.h"
#include "WoW/Source/Ui/ScriptEvents.h"
#include "Engine/Source/Base/ConvertUTF.h"
#include "WoW/Source/Ui/ContainerFrame.h"
#include "WoW/Source/Ui/SpellBookFrame.h"
#include "WoW/Source/Object/ObjectClient/Bag_C.h"
#include "WoW/Source/Object/ObjectClient/Player_C.h"
#include "WoW/Source/Ui/MacroConditions.h"
#include <cstdint>
#include "Engine/Source/FrameScript/FrameScript_Object.h"
#include "Engine/Source/lua-5.1/src/lauxlib.h"
#include "WoW/Source/UIUtil/Tooltip.h"
#include "Engine/Source/FrameXML/LoadXML.h"

// STATIC: 0x00ACE2A0
static TSExplicitList<MACRONODE, offsetof(MACRONODE, dynamicLink)> s_dynamicMacros;

// STATIC: 0x00BEAE20
uint32_t CGUIMacros::m_sortedMacros[NUM_SORTED_MACRO_SLOTS];

// STATIC: 0x00BEAF68
static TSHashTable<MACRONODE, HASHKEY_NONE> s_macros;

// STATIC: 0x00ACE1E8
const char* s_macroIconPath = "Interface\\Icons\\";

// STATIC: 0x00BEAF40
int32_t CGUIMacros::m_saveMacros;

// STATIC: 0x00BEAF44
uint32_t CGUIMacros::m_state;

// STATIC: 0x00BEAF48
const char* CGUIMacros::m_macroRunning;

// STATIC: 0x00BEAF4C
MACRONODE* CGUIMacros::m_macroButton;

// STATIC: 0x00BEAF50
uint32_t CGUIMacros::m_numMacros[NUM_MACRO_SETS];

// STATIC: 0x00BEAF58
static uint32_t s_maxMacroID[NUM_MACRO_SETS];

// STATIC: 0x00A0F82C
static const uint32_t s_maxMacros[NUM_MACRO_SETS] = { MAX_ACCOUNT_MACROS, MAX_CHARACTER_MACROS };

// STATIC: 0x00A0F834
static const uint32_t s_macroIDBase[NUM_MACRO_SETS] = { 0, 0x1000000 };

// STATIC: 0x00BEAF90
TSGrowableArray<char*> s_macroIcons;

// STATIC: 0x00BEAFA0
TSGrowableArray<char*> s_macroItemIcons;

// STATIC: 0x00BEAF60
static uint16_t s_initCounter;

// STATIC: 0x00BEAF64
static uint32_t s_pendingLoads;

// Inferred names: the high word of the load callback's parameter, below it s_initCounter.
static const uint32_t MACRO_LOAD_ACCOUNT = 0x10000;
static const uint32_t MACRO_LOAD_CHARACTER = 0x20000;
static const uint32_t MACRO_LOAD_MASK = 0xFFFF0000;

// VERIFY: 395f9dc1 auto
// OFFSET: 0x00564AB0
int32_t CGUIMacros::GetMacroIndexByID(uint32_t id) {
    for (int32_t i = 0; i < static_cast<int32_t>(sizeof(CGUIMacros::m_sortedMacros) / sizeof(CGUIMacros::m_sortedMacros[0])); i++) {
        if (CGUIMacros::m_sortedMacros[i] == id) {
            return i;
        }
    }

    return -1;
}

// VERIFY: 3cc88c82 auto
// OFFSET: 0x005660E0
void MACRONODE::IncrementActionBarCount() {
    if (this->dynamic && !this->actionBarCount) {
        s_dynamicMacros.LinkToTail(this);
    }

    this->actionBarCount++;
}

// VERIFY: 462f140c manual
// OFFSET: 0x00566110
void MACRONODE::DecrementActionBarCount() {
    STORM_ASSERT(actionBarCount > 0);

    this->actionBarCount--;

    if (this->dynamic && !this->actionBarCount) {
        s_dynamicMacros.UnlinkNode(this);
    }
}

// VERIFY: 83d22513 auto
// OFFSET: 0x00566160
void CGUIMacros::UpdateMacroSpells() {
    for (MACRONODE* macro = s_macros.m_fulllist.Head(); macro; macro = s_macros.m_fulllist.Next(macro)) {
        if (macro->spellID < 0 && macro->FindSpellID()) {
            CGActionBar::UpdateMacro(macro->id);
        }
    }
}

// VERIFY: 27651ef3 auto
// OFFSET: 0x00566620
int32_t CGUIMacros::GetSortedIndexByName(const char* name) {
    MACRONODE* macro = CGUIMacros::FindMacro(name);

    if (!macro) {
        return -1;
    }

    for (int32_t i = 0; i < NUM_SORTED_MACRO_SLOTS; i++) {
        if (CGUIMacros::m_sortedMacros[i] == macro->id) {
            return i;
        }
    }

    return -1;
}

// VERIFY: e9bab52e manual
// OFFSET: 0x00566660
void CGUIMacros::UpdateDynamicMacros() {
    for (MACRONODE* macro = s_dynamicMacros.Head(); macro; macro = s_dynamicMacros.Next(macro)) {
        if (macro->FindSpellID()) {
            CGActionBar::UpdateMacro(macro->id);
        }
    }
}

// VERIFY: 67f7b9f9 manual
// OFFSET: 0x00566A70
MACRONODE* CGUIMacros::GetMacroByIndex(uint32_t index) {
    if (index < sizeof(CGUIMacros::m_sortedMacros) / sizeof(CGUIMacros::m_sortedMacros[0])) {
        return CGUIMacros::GetMacroByID(CGUIMacros::m_sortedMacros[index]);
    }

    return nullptr;
}

// VERIFY: 01debf71 auto
// OFFSET: 0x00566AA0
MACRONODE* CGUIMacros::GetMacroByID(uint32_t id) {
    return s_macros.Ptr(id, HASHKEY_NONE());
}

// VERIFY: 7fa1863e auto
// OFFSET: 0x00566DC0
void CGUIMacros::RunMacro(int32_t id, const char* button) {
    CGUIMacros::RunMacro(CGUIMacros::GetMacroByID(id), button);
}

// VERIFY: 1c1a9d37 manual
// OFFSET: 0x00566AC0
void CGUIMacros::GetFullIconPath(uint32_t id, char* buffer, uint32_t size) {
    *buffer = 0;
    MACRONODE* macro = CGUIMacros::GetMacroByID(id);

    if (!macro) {
        return;
    }

    if (macro->dynamic && !macro->actionBarCount) {
        macro->FindSpellID();
    }

    if (!SStrCmp(macro->icon, "INV_Misc_QuestionMark", STORM_MAX_STR)) {
        if (macro->itemID) {
            WOWGUID none = WOWGUID();
            ItemStats_C* stats = g_itemDBCache.GetRecord(macro->itemID, none, nullptr, nullptr, false);
            int32_t displayId = stats ? stats->m_displayId : 0;
            CGItem_C::GetInventoryArtPath(buffer, size, displayId);
            return;
        }

        if (macro->spellID) {
            SpellRec spell;

            if (g_spellDB.GetRecord(macro->spellID, &spell)) {
                int32_t iconId = spell.m_spellIconID;

                if (spell.m_activeIconID) {
                    CGUnit_C* unit = static_cast<CGUnit_C*>(ClntObjMgrObjectPtr(macro->spellFlags ? CGPetInfo::GetPet(0) : ClntObjMgrGetActivePlayer(), TYPE_UNIT, __FILE__, __LINE__));

                    if (unit) {
                        uint32_t count = unit->GetAuraCount();

                        for (uint32_t i = 0; i < count; i++) {
                            if (unit->GetAuraSpellId(i) == spell.m_ID && (unit->GetAuraFlags(i) & AURA_FLAG_CANCELABLE)) {
                                iconId = spell.m_activeIconID;
                                break;
                            }
                        }
                    }
                }

                SpellIconRec* icon = g_spellIconDB.GetRecord(iconId);

                if (icon) {
                    SStrCopy(buffer, icon->m_textureFilename, size);
                    return;
                }
            }
        }
    }

    SStrPrintf(buffer, size, "%s%s", s_macroIconPath, macro->icon);
}

// VERIFY: ee9d285c manual
// OFFSET: 0x00566330
MACRONODE* CGUIMacros::FindMacro(const char* name) {
    if (!name || !*name) {
        return nullptr;
    }

    for (MACRONODE* macro = s_macros.m_fulllist.Head(); macro; macro = s_macros.m_fulllist.Next(macro)) {
        if (!SStrCmpI(name, macro->name, STORM_MAX_STR)) {
            return macro;
        }
    }

    return nullptr;
}

// VERIFY: ebb01234 auto
// OFFSET: 0x0050F4D0
bool CGUIMacros::IsActionAllowed(uint32_t action) {
    return !CGUIMacros::m_macroButton || ((1 << action) & CGUIMacros::m_state);
}

// VERIFY: 2f0aa8c8 auto
// OFFSET: 0x00565AD0
void CGUIMacros::RemoveDynamicMacro(MACRONODE* macro) {
    s_dynamicMacros.UnlinkNode(macro);
}

// VERIFY: 4406f3d1 auto
// OFFSET: 0x00566140
void CGUIMacros::Initialize() {
    do {
        s_initCounter++;
    } while (!s_initCounter);

    InitializeMacroOptions();
    CGUIMacros::LoadIcons();
}

// VERIFY: 7d331447 auto
// OFFSET: 0x00567FD0
void CGUIMacros::LoadMacros() {
    STORM_ASSERT(s_initCounter);

    s_pendingLoads = MACRO_LOAD_ACCOUNT | MACRO_LOAD_CHARACTER;
    LoadAccountData(ACCOUNT_DATA_TYPE::ACCOUNT_DATA_GLOBAL_MACROS, CGUIMacros::LoadMacrosCallback, reinterpret_cast<void*>(static_cast<uintptr_t>(s_initCounter | MACRO_LOAD_ACCOUNT)));
    LoadAccountData(ACCOUNT_DATA_TYPE::ACCOUNT_DATA_CHARACTER_MACROS, CGUIMacros::LoadMacrosCallback, reinterpret_cast<void*>(static_cast<uintptr_t>(s_initCounter | MACRO_LOAD_CHARACTER)));
}

// VERIFY: 1a2a9c35 auto
// OFFSET: 0x00564A20
static int32_t QSortIcons(const void* a, const void* b) {
    STORM_ASSERT(a);
    STORM_ASSERT(b);

    const char* nameB = *static_cast<char* const*>(b);
    const char* nameA = *static_cast<char* const*>(a);

    if (!SStrCmp(nameA, "INV_Misc_QuestionMark", STORM_MAX_STR)) {
        return -1;
    }

    if (!SStrCmp(nameB, "INV_Misc_QuestionMark", STORM_MAX_STR)) {
        return 1;
    }

    return SStrCmpI(nameA, nameB, STORM_MAX_STR);
}

// VERIFY: 2e63df8f auto
// OFFSET: 0x00564A80
static int32_t QSortMacrosByName(const void* a, const void* b) {
    STORM_ASSERT(a);
    STORM_ASSERT(b);

    return SStrCmpI((*static_cast<MACRONODE* const*>(a))->name, (*static_cast<MACRONODE* const*>(b))->name, STORM_MAX_STR);
}

// VERIFY: b423fecf manual
// OFFSET: 0x00565550
static void AddMacroIcon(const char* fileName) {
    char* ext = SStrChrR(const_cast<char*>(fileName), '.');

    if (!ext) {
        return;
    }

    if (!SStrCmpI(ext, ".blp", STORM_MAX_STR) || !SStrCmpI(ext, ".tga", STORM_MAX_STR)) {
        char* name = SStrDupA(fileName, __FILE__, __LINE__);
        name[ext - fileName] = '\0';
        *s_macroIcons.New() = name;
    }
}

// VERIFY: f420fc9d manual
// OFFSET: 0x005655C0
static void AddMacroItemIcon(const char* fileName) {
    char* ext = SStrChrR(const_cast<char*>(fileName), '.');

    if (!ext) {
        return;
    }

    if (!SStrCmpI(ext, ".blp", STORM_MAX_STR) || !SStrCmpI(ext, ".tga", STORM_MAX_STR)) {
        char* name = SStrDupA(fileName, __FILE__, __LINE__);
        name[ext - fileName] = '\0';
        *s_macroItemIcons.New() = name;
    }
}

// VERIFY: ae9495e2 auto
// OFFSET: 0x00565630
static int32_t IconListArchiveCallback(const char* fileName, void* param) {
    const char* name = fileName + SStrLen(s_macroIconPath);

    if (!SStrCmpI(name, "Ability_", SStrLen("Ability_")) || !SStrCmpI(name, "Spell_", SStrLen("Spell_"))) {
        AddMacroIcon(name);
    }

    if (!SStrCmpI(name, "INV_", SStrLen("INV_"))) {
        AddMacroItemIcon(name);
    }

    return 1;
}

// VERIFY: f321e4f2 auto
// OFFSET: 0x005656B0
static int32_t IconListDirectoryCallback(OS_FILE_DATA& data, void* param) {
    if (data.flags & OS_FILE_ATTRIBUTE_DIRECTORY) {
        return 0;
    }

    char name[260];

    if (!SStrCmpI(data.fileName, "Ability_", SStrLen("Ability_")) || !SStrCmpI(data.fileName, "Spell_", SStrLen("Spell_"))) {
        SStrCopy(name, data.fileName, sizeof(name));

        for (char* dot = SStrChr(name, '.'); dot && *dot; dot = SStrChr(dot + 1, '.')) {
            if (!SStrCmpI(dot, ".bz", STORM_MAX_STR)) {
                *dot = '\0';
                break;
            }
        }

        AddMacroIcon(name);
    }

    if (!SStrCmpI(data.fileName, "INV_", SStrLen("INV_"))) {
        SStrCopy(name, data.fileName, sizeof(name));

        for (char* dot = SStrChr(name, '.'); dot && *dot; dot = SStrChr(dot + 1, '.')) {
            if (!SStrCmpI(dot, ".bz", STORM_MAX_STR)) {
                *dot = '\0';
                break;
            }
        }

        AddMacroItemIcon(name);
    }

    return 0;
}

// VERIFY: 53ef5430 auto
// OFFSET: 0x00565810
static int32_t IconListCustomCallback(OS_FILE_DATA& data, void* param) {
    if (!(data.flags & OS_FILE_ATTRIBUTE_DIRECTORY)) {
        AddMacroIcon(data.fileName);
        AddMacroItemIcon(data.fileName);
    }

    return 0;
}

// VERIFY: d515d51e manual
// OFFSET: 0x00565840
void CGUIMacros::LoadIcons() {
    s_macroIcons.m_chunk = 256;
    s_macroItemIcons.m_chunk = 256;
    *s_macroIcons.New() = SStrDupA("INV_Misc_QuestionMark", __FILE__, __LINE__);
    *s_macroItemIcons.New() = SStrDupA("INV_Misc_QuestionMark", __FILE__, __LINE__);

    ListInterfaceArchive(s_macroIconPath, IconListArchiveCallback, nullptr);

    char path[260];
    SStrPrintf(path, sizeof(path), "%s%s", SFile::GetDataPath(), s_macroIconPath);
    OsFileList(path, "*", IconListDirectoryCallback, nullptr, 0);
    OsFileList(s_macroIconPath, "*", IconListCustomCallback, nullptr, 0);

    qsort(s_macroIcons.m_data, s_macroIcons.Count(), sizeof(char*), QSortIcons);
    qsort(s_macroItemIcons.m_data, s_macroItemIcons.Count(), sizeof(char*), QSortIcons);

    uint32_t count = s_macroIcons.Count();
    uint32_t i = count - 1;

    if (count != 1) {
        do {
            char* next = s_macroIcons.m_data[i];
            i--;

            if (!SStrCmpI(s_macroIcons.m_data[i], next, STORM_MAX_STR)) {
                SMemFree(s_macroIcons.m_data[i], __FILE__, __LINE__, 0);
                count--;

                if (i < count) {
                    memmove(&s_macroIcons.m_data[i], &s_macroIcons.m_data[i + 1], sizeof(char*) * (count - i));
                }
            }
        } while (i);

        if (count != s_macroIcons.Count()) {
            s_macroIcons.SetCount(count);
        }
    }

    count = s_macroItemIcons.Count();
    i = count - 1;

    if (count != 1) {
        do {
            char* next = s_macroItemIcons.m_data[i];
            i--;

            if (!SStrCmpI(s_macroItemIcons.m_data[i], next, STORM_MAX_STR)) {
                SMemFree(s_macroItemIcons.m_data[i], __FILE__, __LINE__, 0);
                count--;

                if (i < count) {
                    memmove(&s_macroItemIcons.m_data[i], &s_macroItemIcons.m_data[i + 1], sizeof(char*) * (count - i));
                }
            }
        } while (i);

        if (count != s_macroItemIcons.Count()) {
            s_macroItemIcons.SetCount(count);
        }
    }
}

struct MacroSlashCommand {
    const char* m_token;
    size_t m_length;
    MacroCommand::TYPE m_type;
};

// VERIFY: 899df668 manual
// OFFSET: 0x00565B30
MACRONODE::~MACRONODE() {
}

// VERIFY: 3c4c57e8 auto
// OFFSET: 0x00565BA0
MACRONODE::MACRONODE() {
    this->name[0] = '\0';
    this->icon[0] = '\0';
    this->body[0] = '\0';
    this->actionBarCount = 0;
    this->spellID = 0;
    this->itemID = 0;
    this->spellFlags = 0;
    this->showTooltip = 0;
    this->dynamic = 0;
    this->target = WOWGUID();
}

// VERIFY: 31c32426 auto
// OFFSET: 0x00565C20
uint32_t GetNumMacroIcons() {
    if (!s_macroIcons.m_count) {
        CGUIMacros::LoadIcons();
    }

    return s_macroIcons.m_count;
}

// VERIFY: e04b7c4d manual
// OFFSET: 0x00565C40
int32_t MACRONODE::Parse() {
    lua_State* L = FrameScript_GetContext();
    this->showTooltip = 0;
    this->dynamic = 0;
    this->commands.SetCount(0);

    const char* cursor = this->body;
    const char* end = this->body + SStrLen(this->body);
    MacroSubstring line = { nullptr, nullptr };
    MacroSubstring command = { nullptr, nullptr };
    MacroSubstring args = { nullptr, nullptr };

    while (cursor < end) {
        MacroCommand::TYPE type = MacroCommand::NONE;
        line.SetText(cursor, end, '\n', &cursor);
        cursor++;
        command.SetText(line.m_start, line.m_end, ' ', &args.m_start);

        if (*command.m_start == '/') {
            // STATIC: 0x00ACE300
            static MacroSlashCommand s_slashCommands[] = {
                { "SLASH_CAST", SStrLen("SLASH_CAST"), MacroCommand::CAST_OR_USE },
                { "SLASH_CASTRANDOM", SStrLen("SLASH_CASTRANDOM"), MacroCommand::CAST_OR_USE_RANDOM },
                { "SLASH_CASTSEQUENCE", SStrLen("SLASH_CASTSEQUENCE"), MacroCommand::CAST_SEQUENCE },
                { "SLASH_USE", SStrLen("SLASH_USE"), MacroCommand::CAST_OR_USE },
                { "SLASH_USERANDOM", SStrLen("SLASH_USERANDOM"), MacroCommand::CAST_OR_USE_RANDOM },
                { "SLASH_EQUIP", SStrLen("SLASH_EQUIP"), MacroCommand::EQUIP },
                { "SLASH_EQUIP_TO_SLOT", SStrLen("SLASH_EQUIP_TO_SLOT"), MacroCommand::EQUIP_TO_SLOT },
            };

            for (uint32_t i = 0; !type && i < sizeof(s_slashCommands) / sizeof(s_slashCommands[0]); i++) {
                MacroSlashCommand& slash = s_slashCommands[i];

                for (int32_t n = 1; n <= 9; n++) {
                    char name[256];
                    memcpy(name, slash.m_token, slash.m_length);
                    name[slash.m_length] = static_cast<char>('0' + n);
                    name[slash.m_length + 1] = '\0';

                    lua_pushstring(L, name);
                    lua_rawget(L, LUA_GLOBALSINDEX);
                    const char* text = lua_tostring(L, -1);
                    lua_pop(L, 1);

                    if (!text || !*text) {
                        break;
                    }

                    if (static_cast<size_t>(command.m_end - command.m_start) == SStrLen(text) && !SStrCmpUTF8I(command.m_start, text, SStrLenUTF8(text))) {
                        type = slash.m_type;
                        break;
                    }
                }
            }

            if (!type) {
                continue;
            }
        } else {
            if (*command.m_start != '#' || static_cast<size_t>(command.m_end - command.m_start) < 5 || SStrCmp(command.m_start, "#show", 5)) {
                continue;
            }

            if (static_cast<size_t>(command.m_end - command.m_start) >= 12 && !SStrCmp(command.m_start + 5, "tooltip", 7)) {
                this->showTooltip = 1;
            }

            type = MacroCommand::SHOW;
        }

        args.SetText(args.m_start, line.m_end, '\0', nullptr);

        if (args.m_end == args.m_start) {
            continue;
        }

        if (args == "none") {
            break;
        }

        const char* c = args.m_start;

        if (type == MacroCommand::CAST_SEQUENCE || *c == '[') {
            this->dynamic = 1;
        } else {
            if (type == MacroCommand::EQUIP_TO_SLOT && c < args.m_end) {
                while (*c >= '0' && *c <= '9') {
                    if (++c >= args.m_end) {
                        break;
                    }
                }

                while (c < args.m_end && *c == ' ') {
                    c++;
                }
            }

            if (*c >= '0' && *c <= '9') {
                this->dynamic = 1;
            }
        }

        MacroCommand* entry = this->commands.New();
        entry->m_type = type;
        entry->m_text = args;

        if (type == MacroCommand::SHOW || !this->dynamic) {
            break;
        }
    }

    if (this->dynamic && static_cast<int32_t>(this->actionBarCount) > 0) {
        s_dynamicMacros.LinkToTail(this);
    } else {
        s_dynamicMacros.UnlinkNode(this);
    }

    return this->FindSpellID();
}

// VERIFY: 2141c271 auto
// OFFSET: 0x005661C0
void CGUIMacros::CountActionBarSlots(MACRONODE* macro) {
    macro->actionBarCount = 0;
    CGUIMacros::RemoveDynamicMacro(macro);

    for (uint32_t slot = 0; slot < CGActionBar::NUM_ACTION_SLOTS; slot++) {
        uint32_t action = CGActionBar::m_slotActions[slot];
        uint32_t id = action && (action & CGActionBar::ACTION_MASK::ACTION_MASK_TAG) == CGActionBar::ACTION_TAG::ACTION_TAG_MACRO ? action & CGActionBar::ACTION_MASK::ACTION_MASK_MACRO_ID : 0;

        if (id == macro->id) {
            if (macro->dynamic && !macro->actionBarCount) {
                s_dynamicMacros.LinkToTail(macro);
            }

            macro->actionBarCount++;
        }
    }
}

// VERIFY: f206167d manual
// OFFSET: 0x00566240
void CGUIMacros::SortMacros() {
    memset(CGUIMacros::m_sortedMacros, 0, sizeof(CGUIMacros::m_sortedMacros));
    MACRONODE** sorted = static_cast<MACRONODE**>(alloca(sizeof(MACRONODE*) * MAX_ACCOUNT_MACROS));

    for (uint32_t type = 0; type < NUM_MACRO_SETS; type++) {
        MACRONODE** out = sorted;

        for (MACRONODE* macro = s_macros.m_fulllist.Head(); macro; macro = s_macros.m_fulllist.Next(macro)) {
            if (macro->type == type) {
                *out++ = macro;
            }
        }

        qsort(sorted, CGUIMacros::m_numMacros[type], sizeof(MACRONODE*), QSortMacrosByName);

        for (uint32_t i = 0; i < CGUIMacros::m_numMacros[type]; i++) {
            CGUIMacros::m_sortedMacros[type * MAX_ACCOUNT_MACROS + i] = sorted[i]->id;
        }
    }

    FrameScript_SignalEvent(SCRIPT_EVENT_UPDATE_MACROS, nullptr);
}

// VERIFY: 18506b38 auto
// OFFSET: 0x005663A0
int32_t CGUIMacros::SetMacroBody(MACRONODE* macro, const char* body) {
    SStrCopy(macro->body, body, sizeof(macro->body));
    char* cursor = macro->body;
    int32_t chars;

    for (uint32_t i = 0; sgetu8(reinterpret_cast<const uint8_t*>(cursor), &chars) != SUNI_END_OF_STRING && i < 256; i++) {
        cursor += chars;
    }

    *cursor = '\0';

    return macro->Parse();
}

// VERIFY: 8cfe58b9 auto
// OFFSET: 0x00566CD0
void CGUIMacros::EditMacro(uint32_t id, const char* name, const char* icon, const char* body) {
    HASHKEY_NONE key;
    MACRONODE* macro = s_macros.Ptr(id, key);

    if (!macro) {
        return;
    }

    if (name) {
        SStrCopy(macro->name, name, sizeof(macro->name));
    }

    if (icon) {
        SStrCopy(macro->icon, icon, sizeof(macro->icon));
    }

    if (body) {
        CGUIMacros::SetMacroBody(macro, body);
    }

    CGUIMacros::m_saveMacros = 1;
    CGUIMacros::SortMacros();
    CGActionBar::UpdateMacro(id);
}

// VERIFY: e32ab7eb auto
// OFFSET: 0x00566D50
void CGUIMacros::DeleteMacro(uint32_t id) {
    HASHKEY_NONE key;
    MACRONODE* macro = s_macros.Ptr(id, key);

    if (!macro) {
        return;
    }

    CGUIMacros::m_numMacros[macro->type]--;
    s_macros.Delete(macro);
    CGUIMacros::m_saveMacros = 1;
    CGActionBar::RemoveMacroActions(id);
    CGUIMacros::SortMacros();
}

// VERIFY: 781ecbc4 manual
// OFFSET: 0x00567520
void CGUIMacros::CheckActionBar() {
    for (MACRONODE* macro = s_macros.m_fulllist.Head(); macro; macro = s_macros.m_fulllist.Next(macro)) {
        macro->actionBarCount = 0;
        s_dynamicMacros.UnlinkNode(macro);
    }

    for (uint32_t i = 0; i < CGActionBar::NUM_ACTION_SLOTS; i++) {
        uint32_t action = CGActionBar::m_slotActions[i];

        if (action && (action & CGActionBar::ACTION_MASK::ACTION_MASK_TAG) == CGActionBar::ACTION_TAG::ACTION_TAG_MACRO) {
            uint32_t id = action & CGActionBar::ACTION_MASK::ACTION_MASK_MACRO_ID;

            if (id) {
                MACRONODE* macro = CGUIMacros::GetMacroByID(id);

                if (macro) {
                    macro->IncrementActionBarCount();
                }
            }
        }
    }
}

// VERIFY: 7e2f0778 manual
// OFFSET: 0x00567C10
void CGUIMacros::LoadMacrosCallback(HOSFILE localFile, HOSFILE cacheFile, void* param) {
    uint32_t value = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(param));

    if (static_cast<uint16_t>(value) != s_initCounter) {
        return;
    }

    uint32_t flag = value & MACRO_LOAD_MASK;

    if (!(flag & s_pendingLoads)) {
        return;
    }

    s_pendingLoads &= ~flag;
    uint32_t type = (flag >> 16) - 1;

    for (MACRONODE* macro = s_macros.m_fulllist.Head(); macro; ) {
        if (macro->type == type) {
            macro = s_macros.DeleteNode(macro);
        } else {
            macro = s_macros.m_fulllist.Next(macro);
        }
    }

    CGUIMacros::m_numMacros[type] = 0;
    s_maxMacroID[type] = s_macroIDBase[type];

    if (cacheFile != HOSFILE_INVALID) {
        uint32_t fileSize = static_cast<uint32_t>(OsGetFileSize(cacheFile));

        if (fileSize) {
            char* buffer = static_cast<char*>(alloca(fileSize + 1));
            uint32_t bytesRead;

            if (OsReadFile(cacheFile, buffer, fileSize, &bytesRead)) {
                STORM_ASSERT(bytesRead == fileSize);
                buffer[bytesRead] = '\0';

                MACRONODE* current = nullptr;
                const char* cursor = buffer;
                char body[1024];
                char line[1024];
                char token[1024];

                do {
                    SStrTokenize(&cursor, line, sizeof(line), "\r\n", nullptr);

                    if (!line[0]) {
                        continue;
                    }

                    if (current) {
                        if (SStrCmpI(line, "END", STORM_MAX_STR)) {
                            if (SStrLen(line)) {
                                SStrPack(body, line, sizeof(body));
                                SStrPack(body, "\n", sizeof(body));
                            }
                        } else {
                            CGUIMacros::SetMacroBody(current, body);
                            current = nullptr;
                        }

                        continue;
                    }

                    const char* tokens = line;
                    SStrTokenize(&tokens, token, sizeof(token), " ", nullptr);

                    // Both sets are capped at the account limit while loading.
                    if (SStrCmpI(token, "MACRO", STORM_MAX_STR) || CGUIMacros::m_numMacros[type] >= MAX_ACCOUNT_MACROS) {
                        continue;
                    }

                    SStrTokenize(&tokens, token, sizeof(token), " ", nullptr);
                    uint32_t id = SStrToInt(token);

                    if (!id || CGUIMacros::GetMacroByID(id)) {
                        continue;
                    }

                    if (id < s_macroIDBase[type]) {
                        id += s_macroIDBase[type];
                    }

                    if (id > s_maxMacroID[type]) {
                        s_maxMacroID[type] = id;
                    }

                    SStrTokenize(&tokens, token, sizeof(token), " \"\r\n", nullptr);

                    if (!token[0]) {
                        continue;
                    }

                    CGUIMacros::m_numMacros[type]++;
                    token[63] = '\0';

                    current = s_macros.New(id, HASHKEY_NONE(), 0, 0);
                    current->id = id;
                    current->type = type;
                    SStrCopy(current->name, token, sizeof(current->name));
                    body[0] = '\0';

                    SStrTokenize(&tokens, token, sizeof(token), " \"\r\n", nullptr);

                    if (token[0]) {
                        token[255] = '\0';
                        SStrCopy(current->icon, token, sizeof(current->icon));
                    }
                } while (cursor && *cursor);
            }
        }
    }

    CGUIMacros::SortMacros();
    CGUIMacros::UpdateMacroSpells();
    CGUIMacros::CheckActionBar();

    if (CGGameUI::s_inWorld) {
        FrameScript_SignalEvent(SCRIPT_EVENT_ACTIONBAR_SLOT_CHANGED, "%d", 0);
    }
}

// VERIFY: 1545e138 manual
// OFFSET: 0x00564D70
const char* GetMacroIcon(uint32_t index) {
    if (index >= s_macroIcons.m_count) {
        return nullptr;
    }

    return s_macroIcons.m_data[index];
}

// VERIFY: 4487aa80 manual
// OFFSET: 0x00564D90
const char* GetMacroItemIcon(uint32_t index) {
    if (index >= s_macroItemIcons.m_count) {
        return nullptr;
    }

    return s_macroItemIcons.m_data[index];
}

// VERIFY: 436ee2a2 auto
// OFFSET: 0x00564DB0
void CGUIMacros::RunMacro(MACRONODE* macro, const char* button) {
    MACRONODE* savedMacro = CGUIMacros::m_macroButton;
    const char* savedButton = CGUIMacros::m_macroRunning;

    if (!CGGameUI::CanPerformAction(UI_ACTION::UI_ACTION_RUN_MACRO) || !macro) {
        return;
    }

    if (!CGUIMacros::m_macroButton) {
        CGUIMacros::m_state = 0xFFFFFFFF;
    }

    CGUIMacros::m_macroButton = macro;
    CGUIMacros::m_macroRunning = button;
    const char* text = macro->body;

    if (text) {
        do {
            if (!*text || !CGUIMacros::m_macroButton) {
                break;
            }

            char line[1024];
            SStrTokenize(&text, line, sizeof(line), "\r\n", nullptr);

            if (line[0] && line[0] != '-' && line[0] != '#') {
                FrameScript_SignalEvent(SCRIPT_EVENT_EXECUTE_CHAT_LINE, "%s", line);
            }
        } while (text);
    }

    if (CGGameUI::CanPerformAction(UI_ACTION::UI_ACTION_RUN_MACRO)) {
        CGUIMacros::m_macroButton = savedMacro;
        CGUIMacros::m_macroRunning = savedButton;
    }
}

// VERIFY: a7a6a7f6 manual
// OFFSET: 0x005650C0
int32_t MACRONODE::FindSpellID() {
    MacroSubstring text = { nullptr, nullptr };
    MacroSubstring target = { nullptr, nullptr };
    int32_t itemId = 0;
    int32_t spellId = 0;
    uint32_t count = this->commands.Count();

    if (count) {
        uint32_t index;

        for (index = 0; index < count; index++) {
            MacroCommand& command = this->commands.m_data[index];
            text.m_start = command.m_text.m_start;
            text.m_end = command.m_text.m_end;

            if (*text.m_start != '[') {
                break;
            }

            if (EvaluateMacroOptions(text.m_start, text.m_end, &text, &target) && text.m_end != text.m_start) {
                break;
            }
        }

        if (index < count) {
            MacroCommand::TYPE type = this->commands.m_data[index].m_type;

            if (type == MacroCommand::CAST_OR_USE_RANDOM) {
                text.SetText(text.m_start, text.m_end, ',', nullptr);
            } else if (type == MacroCommand::CAST_SEQUENCE) {
                MacroQueryCastSequence(&text);
            } else if (type == MacroCommand::EQUIP_TO_SLOT && text.m_start < text.m_end) {
                while (*text.m_start >= '0' && *text.m_start <= '9') {
                    if (++text.m_start >= text.m_end) {
                        break;
                    }
                }

                while (text.m_start < text.m_end && *text.m_start == ' ') {
                    text.m_start++;
                }
            }

            if (*text.m_start < '0' || *text.m_start > '9') {
                char name[1024];
                text.GetText(name, sizeof(name));
                itemId = GetItemIDByName(name);

                if (itemId) {
                    spellId = 0;
                } else {
                    MacroCommand::TYPE commandType = this->commands.m_data[index].m_type;

                    if (commandType != MacroCommand::EQUIP && commandType != MacroCommand::EQUIP_TO_SLOT) {
                        spellId = GetSpellIdByName(name, &this->spellFlags);
                    }
                }

                if (!itemId && !spellId) {
                    spellId = -1;
                }
            } else {
                MacroSubstring first = { nullptr, nullptr };
                MacroSubstring second = { nullptr, nullptr };
                first.SetText(text.m_start, text.m_end, ' ', nullptr);
                second.SetText(first.m_end, text.m_end, '\0', nullptr);
                CGBag_C* bag = nullptr;
                int32_t slot;
                int32_t maxSlot;

                if (second.m_end == second.m_start) {
                    slot = first.ToNumber() - 1;
                    maxSlot = 22;
                    CGPlayer_C* player = static_cast<CGPlayer_C*>(ClntObjMgrObjectPtr(ClntObjMgrGetActivePlayer(), TYPE_PLAYER, __FILE__, __LINE__));

                    if (player) {
                        bag = &player->m_bag;
                    }
                } else {
                    int32_t bagIndex = first.ToNumber() - 1;
                    slot = second.ToNumber() - 1;

                    if (bagIndex == -1) {
                        slot += 23;
                        maxSlot = 38;
                        CGPlayer_C* player = static_cast<CGPlayer_C*>(ClntObjMgrObjectPtr(ClntObjMgrGetActivePlayer(), TYPE_PLAYER, __FILE__, __LINE__));

                        if (player) {
                            bag = &player->m_bag;
                        }
                    } else if (bagIndex >= 0 && bagIndex < NUM_BAG_SLOTS) {
                        CGObject_C* container = ClntObjMgrObjectPtr(GetBagAtIndex(bagIndex), TYPE_CONTAINER, __FILE__, __LINE__);

                        if (container) {
                            bag = container->GetBag();

                            if (bag) {
                                maxSlot = bag->m_numSlots - 1;
                            }
                        }
                    }
                }

                CGItem_C* item = (bag && slot >= 0 && slot <= maxSlot) ? bag->GetItemPointer(slot) : nullptr;

                if (item) {
                    itemId = item->m_obj->m_entryID;
                    spellId = 0;
                } else {
                    spellId = -1;
                }
            }
        }
    }

    WOWGUID guid = WOWGUID();

    if (target.m_end != target.m_start) {
        char token[256];
        target.GetText(token, sizeof(token));
        Script_GetGUIDFromToken(token, guid, false);
    }

    if (itemId != this->itemID || spellId != this->spellID || guid != this->target) {
        this->spellID = spellId;
        this->itemID = itemId;
        this->target = guid;
        return 1;
    }

    return 0;
}

// VERIFY: 4415731b manual
// OFFSET: 0x00566530
void CGUIMacros::Shutdown() {
    s_initCounter++;
    STORM_ASSERT(!m_saveMacros);

    s_dynamicMacros.UnlinkAll();
    s_macros.Clear();

    for (uint32_t i = s_macroIcons.Count(); i; i--) {
        SMemFree(s_macroIcons.m_data[i - 1], __FILE__, __LINE__, 0);
    }

    s_macroIcons.Clear();

    for (uint32_t i = s_macroItemIcons.Count(); i; i--) {
        SMemFree(s_macroItemIcons.m_data[i - 1], __FILE__, __LINE__, 0);
    }

    s_macroItemIcons.Clear();
    CGUIMacros::m_numMacros[0] = 0;
    CGUIMacros::m_numMacros[1] = 0;
    s_macroConditions.Clear();
}

// VERIFY: 55fecf8f auto
// OFFSET: 0x005668F0
void CGUIMacros::SaveMacrosCallback(HOSFILE localFile, HOSFILE cacheFile, void* param) {
    if (cacheFile == HOSFILE_INVALID) {
        return;
    }

    uint32_t set = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(param));
    uint32_t written = 0;

    for (uint32_t i = 0; i < CGUIMacros::m_numMacros[set]; i++) {
        MACRONODE* node = CGUIMacros::GetMacroByID(CGUIMacros::m_sortedMacros[MAX_ACCOUNT_MACROS * set + i]);
        STORM_ASSERT(node);
        char text[1536];
        SStrPrintf(text, sizeof(text), "MACRO %d \"%s\" %s\r\n", node->id, node->name, node->icon);
        const char* body = node->body;

        while (body && *body) {
            char line[1024];
            SStrTokenize(&body, line, sizeof(line), "\r\n", nullptr);

            if (line[0]) {
                SStrPack(text, line, sizeof(text));
                SStrPack(text, "\r\n", sizeof(text));
            }
        }

        SStrPack(text, "END\r\n", sizeof(text));
        OsWriteFile(cacheFile, text, SStrLen(text), &written);
    }
}

// VERIFY: 67e45d3d auto
// OFFSET: 0x00566A30
void CGUIMacros::SaveMacros() {
    if (!CGUIMacros::m_saveMacros) {
        return;
    }

    CGUIMacros::m_saveMacros = 0;
    SaveAccountData(ACCOUNT_DATA_TYPE::ACCOUNT_DATA_GLOBAL_MACROS, CGUIMacros::SaveMacrosCallback, nullptr);
    SaveAccountData(ACCOUNT_DATA_TYPE::ACCOUNT_DATA_CHARACTER_MACROS, CGUIMacros::SaveMacrosCallback, reinterpret_cast<void*>(1));
}

// VERIFY: 9cd8630d manual
// OFFSET: 0x00568020
uint32_t CGUIMacros::CreateMacro(const char* name, const char* icon, const char* body, int32_t perCharacter) {
    if (!name || !*name) {
        return 0;
    }

    uint32_t type = perCharacter ? MACRO_SET_CHARACTER : MACRO_SET_ACCOUNT;

    if (CGUIMacros::m_numMacros[type] >= s_maxMacros[type]) {
        return 0;
    }

    uint32_t id = ++s_maxMacroID[type];
    STORM_ASSERT(!CGUIMacros::GetMacroByID(id)); // 12213: "!m_macros.Ptr(id, HASHKEY_NONE())"
    HASHKEY_NONE key;
    MACRONODE* macro = s_macros.New(id, key, 0, 0);
    macro->id = id;
    macro->type = type;
    SStrCopy(macro->name, name, sizeof(macro->name));

    if (icon) {
        SStrCopy(macro->icon, icon, sizeof(macro->icon));
    }

    if (body) {
        CGUIMacros::SetMacroBody(macro, body);
    }

    CGUIMacros::m_numMacros[type]++;
    CGUIMacros::m_saveMacros = 1;
    CGUIMacros::SortMacros();
    CGUIMacros::CountActionBarSlots(macro);

    if (macro->itemID > 0 || macro->spellID > 0) {
        CGActionBar::UpdateMacro(macro->id);
    }

    return id;
}

// VERIFY: 1e57ffdd auto
// OFFSET: 0x00564900
void MacroQueryCastSequence(MacroSubstring* text) {
    lua_State* L = FrameScript_GetContext();
    lua_taintexpected++;
    const char* savedTaint = lua_tainted;

    if (lua_taintexpected && !lua_taintedclosure) {
        lua_tainted = nullptr;
    }

    lua_rawgeti(L, LUA_REGISTRYINDEX, FrameScript_GetErrorHandlerReference());
    lua_pushstring(L, "QueryCastSequence");
    lua_rawget(L, LUA_GLOBALSINDEX);
    lua_pushlstring(L, text->m_start, text->m_end - text->m_start);

    if (lua_pcall(L, 1, 3, -3)) {
        lua_settop(L, -3);
    } else {
        const char* spell = lua_tolstring(L, -2, nullptr);
        const char* item = lua_tolstring(L, -1, nullptr);

        if (spell) {
            text->SetText(spell, spell + SStrLen(spell), 0, nullptr);
        } else if (item) {
            text->SetText(item, item + SStrLen(item), 0, nullptr);
        }

        lua_settop(L, -5);
    }

    if (lua_taintexpected && !lua_taintedclosure) {
        lua_tainted = savedTaint;
    }

    if (--lua_taintexpected <= 0) {
        lua_taintexpected = 0;
    }
}

// VERIFY: 3dacc7a5 auto
// OFFSET: 0x00564B90
static int32_t Script_StopMacro(lua_State* L) {
    if (CGGameUI::CanPerformAction(UI_ACTION::UI_ACTION_RUN_MACRO)) {
        CGUIMacros::m_macroButton = nullptr;
        CGUIMacros::m_macroRunning = nullptr;
    }

    return 0;
}

// VERIFY: ca803391 auto
// OFFSET: 0x00564C70
static int32_t Script_GetRunningMacroButton(lua_State* L) {
    lua_pushstring(L, CGUIMacros::m_macroRunning);
    return 1;
}

// VERIFY: a3632573 manual
// OFFSET: 0x00564BB0
static int32_t Script_GetNumMacros(lua_State* L) {
    lua_pushnumber(L, CGUIMacros::m_numMacros[0]);
    lua_pushnumber(L, CGUIMacros::m_numMacros[1]);
    return 2;
}

// VERIFY: c78f099b auto
// OFFSET: 0x00564C10
static int32_t Script_GetRunningMacro(lua_State* L) {
    uint32_t id;

    if (CGUIMacros::m_macroButton && (id = CGUIMacros::m_macroButton->id)) {
        lua_pushnumber(L, CGUIMacros::GetMacroIndexByID(id) + 1);
        return 1;
    }

    lua_pushnil(L);
    return 1;
}

// VERIFY: 5ba8c11b manual
// OFFSET: 0x00566DF0
static MACRONODE* GetMacroFromLua(lua_State* L) {
    if (lua_isnumber(L, 1)) {
        uint32_t index = static_cast<uint32_t>(lua_tonumber(L, 1)) - 1;

        if (index < NUM_SORTED_MACRO_SLOTS) {
            return CGUIMacros::GetMacroByID(CGUIMacros::m_sortedMacros[index]);
        }
    } else if (lua_isstring(L, 1)) {
        return CGUIMacros::FindMacro(lua_tolstring(L, 1, nullptr));
    }

    return nullptr;
}

// VERIFY: 2e567c78 auto
// OFFSET: 0x00567320
static int32_t Script_SetMacroSpell(lua_State* L) {
    if (!lua_isstring(L, 2)) {
        luaL_error(L, "Usage: SetMacroSpell(macro, spell [,target])");
        return 0;
    }

    MACRONODE* macro = GetMacroFromLua(L);

    if (!macro) {
        return 0;
    }

    int32_t spellId = GetSpellIdByName(lua_tolstring(L, 2, nullptr), &macro->spellFlags);

    if (!spellId) {
        spellId = -1;
    }

    WOWGUID target = { 0 };
    Script_GetGUIDFromToken(lua_tolstring(L, 3, nullptr), target, false);

    if (macro->itemID > 0 || spellId != macro->spellID || target != macro->target) {
        macro->target = target;
        macro->itemID = 0;
        macro->spellID = spellId;
        CGActionBar::UpdateMacro(macro->id);
    }

    if (macro->dynamic) {
        macro->dynamic = 0;
        CGUIMacros::RemoveDynamicMacro(macro);
    }

    if (spellId > 0) {
        lua_pushnumber(L, 1.0);
    } else {
        lua_pushnil(L);
    }

    return 1;
}

// VERIFY: 90bfdb92 auto
// OFFSET: 0x00567450
static int32_t Script_GetMacroSpell(lua_State* L) {
    MACRONODE* macro = GetMacroFromLua(L);

    if (!macro) {
        return 0;
    }

    SpellRec spell;

    if (g_spellDB.GetRecord(macro->spellID, &spell)) {
        lua_pushstring(L, spell.m_name_lang);
        lua_pushstring(L, spell.m_nameSubtext_lang);
    } else {
        lua_pushnil(L);
        lua_pushnil(L);
    }

    return 2;
}

// VERIFY: cbd63495 auto
// OFFSET: 0x00564AE0
static int32_t Script_SecureCmdOptionParse(lua_State* L) {
    const char* options = lua_tolstring(L, 1, nullptr);

    if (!options) {
        luaL_error(L, "Usage: SecureCmdOptionParse(\"options\")");
        return 0;
    }

    MacroSubstring result = { nullptr, nullptr };
    MacroSubstring target = { nullptr, nullptr };

    if (!EvaluateMacroOptions(options, options + SStrLen(options), &result, &target)) {
        return 0;
    }

    lua_pushlstring(L, result.m_start, result.m_end - result.m_start);

    if (target.m_end == target.m_start) {
        lua_pushnil(L);
    } else {
        lua_pushlstring(L, target.m_start, target.m_end - target.m_start);
    }

    return 2;
}

// VERIFY: 2de408c7 auto
// OFFSET: 0x00564E90
static int32_t Script_GetMacroIconInfo(lua_State* L) {
    if (!lua_isnumber(L, 1)) {
        luaL_error(L, "Usage: GetMacroIconInfo(index)");
        return 0;
    }

    uint32_t index = static_cast<uint32_t>(lua_tonumber(L, 1)) - 1;
    const char* icon;

    if (index < s_macroIcons.m_count && (icon = s_macroIcons.m_data[index]) && *icon) {
        char texture[260];
        SStrPrintf(texture, sizeof(texture), "%s%s", s_macroIconPath, icon);
        lua_pushstring(L, texture);
        return 1;
    }

    lua_pushstring(L, "");
    return 1;
}

// VERIFY: 7c42f7b9 auto
// OFFSET: 0x00564F60
static int32_t Script_GetMacroItemIconInfo(lua_State* L) {
    if (!lua_isnumber(L, 1)) {
        luaL_error(L, "Usage: GetMacroItemIconInfo(index)");
        return 0;
    }

    uint32_t index = static_cast<uint32_t>(lua_tonumber(L, 1)) - 1;
    const char* icon;

    if (index < s_macroItemIcons.m_count && (icon = s_macroItemIcons.m_data[index]) && *icon) {
        char texture[260];
        SStrPrintf(texture, sizeof(texture), "%s%s", s_macroIconPath, icon);
        lua_pushstring(L, texture);
        return 1;
    }

    lua_pushstring(L, "");
    return 1;
}

// VERIFY: fa3f6068 auto
// OFFSET: 0x00566400
static int32_t Script_RunMacroText(lua_State* L) {
    if (!lua_isstring(L, 1)) {
        luaL_error(L, "Usage: RunMacroText(\"text\" [, \"button\"])");
        return 0;
    }

    MACRONODE macro;
    SStrCopy(macro.body, lua_tolstring(L, 1, nullptr), sizeof(macro.body));
    CGUIMacros::RunMacro(&macro, lua_tolstring(L, 2, nullptr));
    return 0;
}

// VERIFY: 23abff1e manual
// OFFSET: 0x00566490
static int32_t Script_GetNumMacroIcons(lua_State* L) {
    if (!s_macroIcons.m_count) {
        CGUIMacros::LoadIcons();
    }

    lua_pushnumber(L, s_macroIcons.m_count);
    return 1;
}

// VERIFY: 5f8cee6e manual
// OFFSET: 0x005664E0
static int32_t Script_GetNumMacroItemIcons(lua_State* L) {
    if (!s_macroItemIcons.m_count) {
        CGUIMacros::LoadIcons();
    }

    lua_pushnumber(L, s_macroItemIcons.m_count);
    return 1;
}

// VERIFY: bec93d83 auto
// OFFSET: 0x005666A0
static int32_t Script_GetMacroIndexByName(lua_State* L) {
    if (!lua_isstring(L, 1)) {
        luaL_error(L, "Usage: GetMacroIndexByName(name)");
        return 0;
    }

    lua_pushnumber(L, CGUIMacros::GetSortedIndexByName(lua_tolstring(L, 1, nullptr)) + 1);
    return 1;
}

// VERIFY: 4afcfcfa auto
// OFFSET: 0x00566E80
static int32_t Script_RunMacro(lua_State* L) {
    MACRONODE* macro = GetMacroFromLua(L);

    if (macro) {
        CGUIMacros::RunMacro(macro, lua_tolstring(L, 2, nullptr));
    }

    return 0;
}

// VERIFY: 618b5785 auto
// OFFSET: 0x00566EB0
static int32_t Script_GetMacroInfo(lua_State* L) {
    MACRONODE* macro = GetMacroFromLua(L);

    if (!macro) {
        return 0;
    }

    lua_pushstring(L, macro->name);
    char texture[260];
    CGUIMacros::GetFullIconPath(macro->id, texture, sizeof(texture));

    if (texture[0]) {
        lua_pushstring(L, texture);
    } else {
        lua_pushnil(L);
    }

    lua_pushstring(L, macro->body);
    return 3;
}

// VERIFY: d7423f73 manual
// OFFSET: 0x00566F40
static int32_t Script_GetMacroBody(lua_State* L) {
    MACRONODE* macro = GetMacroFromLua(L);

    if (!macro) {
        return 0;
    }

    lua_pushstring(L, macro->body);
    return 1;
}

// VERIFY: 83e2ca27 auto
// OFFSET: 0x00566F70
static int32_t Script_DeleteMacro(lua_State* L) {
    if (CGGameUI::CanPerformAction(UI_ACTION::UI_ACTION_EDIT_MACRO)) {
        MACRONODE* macro = GetMacroFromLua(L);

        if (macro) {
            CGUIMacros::DeleteMacro(macro->id);
        }
    }

    return 0;
}

// VERIFY: 5b5c7cba manual
// OFFSET: 0x00566FA0
static int32_t Script_EditMacro(lua_State* L) {
    if (!CGGameUI::CanPerformAction(UI_ACTION::UI_ACTION_EDIT_MACRO)) {
        return 0;
    }

    uint32_t id = 0;
    MACRONODE* macro = GetMacroFromLua(L);

    if (macro) {
        id = macro->id;

        if (id) {
            const char* name = nullptr;
            const char* icon = nullptr;
            const char* body = nullptr;

            if (lua_isstring(L, 2)) {
                name = lua_tolstring(L, 2, nullptr);
            }

            if (lua_isnumber(L, 3)) {
                double index = lua_tonumber(L, 3);

                if (!s_macroIcons.m_count) {
                    CGUIMacros::LoadIcons();
                }

                if (static_cast<uint32_t>(index - 1.0) < s_macroIcons.m_count) {
                    icon = GetMacroIcon(static_cast<uint32_t>(index - 1.0));
                }
            }

            if (lua_isstring(L, 4)) {
                body = lua_tolstring(L, 4, nullptr);
            }

            CGUIMacros::EditMacro(id, name, icon, body);
        } else {
            id = 0;
        }
    }

    int32_t index;

    for (index = 0; CGUIMacros::m_sortedMacros[index] != id; ) {
        if (++index >= NUM_SORTED_MACRO_SLOTS) {
            index = -1;
            break;
        }
    }

    lua_pushnumber(L, index + 1);
    return 1;
}

// VERIFY: 8a7babb3 auto
// OFFSET: 0x005670D0
static int32_t Script_SetMacroItem(lua_State* L) {
    if (!lua_isstring(L, 2)) {
        luaL_error(L, "Usage: SetMacroItem(macro, item [,target])");
        return 0;
    }

    MACRONODE* macro = GetMacroFromLua(L);

    if (!macro) {
        return 0;
    }

    int32_t itemId = GetItemIDByName(lua_tolstring(L, 2, nullptr));
    WOWGUID target = { 0 };
    Script_GetGUIDFromToken(lua_tolstring(L, 3, nullptr), target, false);

    if (macro->spellID > 0 || itemId != macro->itemID || target != macro->target) {
        macro->target = target;
        macro->itemID = itemId;
        macro->spellID = (itemId != 0) - 1;
        CGActionBar::UpdateMacro(macro->id);
    }

    if (macro->dynamic) {
        macro->dynamic = 0;
        CGUIMacros::RemoveDynamicMacro(macro);
    }

    if (itemId > 0) {
        lua_pushnumber(L, 1.0);
    } else {
        lua_pushnil(L);
    }

    return 1;
}

// VERIFY: 0f420647 manual
// OFFSET: 0x00567200
static int32_t Script_GetMacroItem(lua_State* L) {
    MACRONODE* macro = GetMacroFromLua(L);

    if (!macro) {
        return 0;
    }

    WOWGUID none = WOWGUID();
    ItemStats_C* stats = g_itemDBCache.GetRecord(macro->itemID, none, nullptr, nullptr, false);

    if (!stats) {
        return 0;
    }

    char name[1024];
    CGPlayer_C* player = ClntObjMgrGetActivePlayerObj();

    if (player) {
        CGItem_C* item = player->m_bag.FindItemOfType(macro->itemID, BAG_SEARCH_NONE);

        if (item) {
            lua_pushstring(L, item->GetFullItemName(name, sizeof(name)));
            lua_pushstring(L, CGTooltip::GetItemHyperlinkString(item));
            return 2;
        }
    }

    lua_pushstring(L, CGItem_C::BuildItemName(name, sizeof(name), macro->itemID, 0));
    lua_pushstring(L, CGTooltip::GetItemHyperlinkString(macro->itemID, stats->m_quality, 0, 0, 0));
    return 2;
}

// VERIFY: 0a84a578 auto
// OFFSET: 0x005674F0
static int32_t Script_PickupMacro(lua_State* L) {
    if (CGGameUI::CanPerformAction(UI_ACTION::UI_ACTION_ACTION_MANIPULATION)) {
        MACRONODE* macro = GetMacroFromLua(L);

        if (macro) {
            CGGameUI::SetCursorMacro(macro->id);
        }
    }

    return 0;
}

// VERIFY: c8955690 manual
// OFFSET: 0x00568160
static int32_t Script_CreateMacro(lua_State* L) {
    if (!lua_isstring(L, 1) || !lua_isnumber(L, 2)) {
        luaL_error(L, "Usage: CreateMacro(name, iconIndex, body, perCharacter)");
        return 0;
    }

    if (!CGGameUI::CanPerformAction(UI_ACTION::UI_ACTION_EDIT_MACRO)) {
        return 0;
    }

    const char* name = lua_tolstring(L, 1, nullptr);
    const char* icon = nullptr;

    if (!name || !*name) {
        luaL_error(L, "CreateMacro() failed, no name specified");
        return 0;
    }

    uint32_t index = static_cast<uint32_t>(lua_tonumber(L, 2)) - 1;

    if (index < GetNumMacroIcons()) {
        icon = GetMacroIcon(index);
    }

    const char* body = lua_isstring(L, 3) ? lua_tolstring(L, 3, nullptr) : nullptr;
    uint32_t id = CGUIMacros::CreateMacro(name, icon, body, StringToBOOL(L, 4, 0));

    if (!id) {
        luaL_error(L, "CreateMacro() failed, already have %d macros", MAX_ACCOUNT_MACROS);
        return 0;
    }

    lua_pushnumber(L, CGUIMacros::GetMacroIndexByID(id) + 1);
    return 1;
}

// STATIC: 0x00ACE1F0
static FrameScript_Method s_ScriptFunctions[] = {
    { "SecureCmdOptionParse", &Script_SecureCmdOptionParse },
    { "RunMacro", &Script_RunMacro },
    { "RunMacroText", &Script_RunMacroText },
    { "StopMacro", &Script_StopMacro },
    { "CreateMacro", &Script_CreateMacro },
    { "GetNumMacros", &Script_GetNumMacros },
    { "GetMacroInfo", &Script_GetMacroInfo },
    { "GetMacroBody", &Script_GetMacroBody },
    { "DeleteMacro", &Script_DeleteMacro },
    { "EditMacro", &Script_EditMacro },
    { "SetMacroItem", &Script_SetMacroItem },
    { "GetMacroItem", &Script_GetMacroItem },
    { "SetMacroSpell", &Script_SetMacroSpell },
    { "GetMacroSpell", &Script_GetMacroSpell },
    { "GetNumMacroIcons", &Script_GetNumMacroIcons },
    { "GetNumMacroItemIcons", &Script_GetNumMacroItemIcons },
    { "GetMacroIconInfo", &Script_GetMacroIconInfo },
    { "GetMacroItemIconInfo", &Script_GetMacroItemIconInfo },
    { "PickupMacro", &Script_PickupMacro },
    { "GetMacroIndexByName", &Script_GetMacroIndexByName },
    { "GetRunningMacro", &Script_GetRunningMacro },
    { "GetRunningMacroButton", &Script_GetRunningMacroButton },
};

// VERIFY: 72f0afdb auto
// OFFSET: 0x00564C90
void UIMacrosRegisterScriptFunctions() {
    for (uint32_t i = 0; i < sizeof(s_ScriptFunctions) / sizeof(s_ScriptFunctions[0]); i++) {
        FrameScript_RegisterFunction(s_ScriptFunctions[i].name, s_ScriptFunctions[i].method);
    }
}

// VERIFY: bb01b596 auto
// OFFSET: 0x00564CC0
void UIMacrosUnegisterScriptFunctions() {
    for (uint32_t i = 0; i < sizeof(s_ScriptFunctions) / sizeof(s_ScriptFunctions[0]); i++) {
        FrameScript_UnregisterFunction(s_ScriptFunctions[i].name);
    }
}
