#include "StdAfx.h"
#include "DbTables.h"
#include <memory>
#include "DbAccess.h"
#include "DbEnumNames.h"
#include "DbListDlg.h"
#include "DatabaseDlgs.h"
#include "MainFrm.h"
#include "SpellListDlg.h"
#include "WoW/Source/Magic/MagicClient/SpellEnums.h"
#include "WowEdit/Source/App/WowEditSettings.h"

// See DbTables.h.

static bool EqualsNoCase(const std::string& a, const char* b) {
    return !_stricmp(a.c_str(), b);
}

// ---- Titles and row names

struct DbTableInfo {
    int32_t database;
    const char* table;
    const char* title; // null: the table's name
    const char* display; // over the table's bare columns; null: guessed (WowEditGetDisplay)
};

// The tables whose name or row name is not what the guess gives. Spell's is Blizzard's way of naming a spell in their
// lists ("Immolate 2 (Immolate II)": the name, then the rank in brackets).
static const DbTableInfo s_tables[] = {
    { WOWEDITDATABASE_DBC, "Spell", nullptr,
        "CONCAT(name_lang_enUS, IF(nameSubtext_lang_enUS <> '', CONCAT(' (', nameSubtext_lang_enUS, ')'), ''))" },
    { WOWEDITDATABASE_DBC, "SpellCastTimes", "Spell Cast Times", "CONCAT(base, ' ms')" },
    { WOWEDITDATABASE_DBC, "SpellDuration", "Spell Duration", "CONCAT(duration, ' ms')" },
    { WOWEDITDATABASE_DBC, "SpellRadius", "Spell Radius", "CONCAT(radius, ' yd')" },
    { WOWEDITDATABASE_DBC, "SpellRange", "Spell Range", "displayName_lang_enUS" },
    // The icon's file name without its folder (Interface\Icons\).
    { WOWEDITDATABASE_DBC, "SpellIcon", "Spell Icon", "SUBSTRING_INDEX(textureFilename, '\\\\', -1)" },
    { WOWEDITDATABASE_DBC, "SpellRuneCost", "Spell Rune Cost",
        "CONCAT(blood, ' blood, ', unholy, ' unholy, ', frost, ' frost')" },
    { WOWEDITDATABASE_DBC, "SpellVisual", "Spell Visual", nullptr },
    { WOWEDITDATABASE_DBC, "ItemClass", "Item Class", nullptr },
};

static const DbTableInfo* FindInfo(int32_t database, const std::string& table) {
    for (const DbTableInfo& info : s_tables) {
        if (info.database == database && EqualsNoCase(table, info.table)) {
            return &info;
        }
    }

    return nullptr;
}

CString WowEditGetTableTitle(int32_t database, const std::string& table) {
    const DbTableInfo* info = FindInfo(database, table);
    return Utf8ToCString(info && info->title ? info->title : table);
}

static bool ContainsNoCase(const std::string& text, const char* part) {
    std::string lower(text);

    for (char& c : lower) {
        c = static_cast<char>(tolower(static_cast<unsigned char>(c)));
    }

    return lower.find(part) != std::string::npos;
}

static bool EndsWith(const std::string& text, const char* end) {
    const size_t length = strlen(end);
    return text.size() >= length && !text.compare(text.size() - length, length, end);
}

std::string WowEditGetDisplay(const DbTable& table) {
    // The database's tables are told apart by name alone here: the DBC database's are the ones listed.
    for (const DbTableInfo& info : s_tables) {
        if (EqualsNoCase(table.GetName(), info.table) && info.display) {
            return info.display;
        }
    }

    // A text column naming the row: a "name" one (the enUS of a localized one), else the first text column.
    int32_t named = -1;
    int32_t text = -1;

    for (size_t i = 0; i < table.GetNumColumns(); i++) {
        const DbColumn& column = table.GetColumn(i);

        if (column.type != DBCOLUMN_TEXT) {
            continue;
        }

        const bool localized = column.name.find('_') != std::string::npos;

        if (localized && !EndsWith(column.name, "_enUS")) {
            continue;
        }

        if (text < 0) {
            text = static_cast<int32_t>(i);
        }

        if (named < 0 && ContainsNoCase(column.name, "name")) {
            named = static_cast<int32_t>(i);
        }
    }

    const int32_t chosen = named >= 0 ? named : text;

    if (chosen < 0) {
        return std::string();
    }

    std::string expression;
    MySqlConnection::AppendIdentifier(expression, table.GetColumn(chosen).name.c_str());
    return expression;
}

// ---- References

struct DbReference {
    int32_t database;
    const char* table;
    const char* column; // a trailing '#' stands for an array's index (effectTriggerSpell_0.._2)
    const char* target;
    // Null, or the column whose value says whether this one refers ('#': the same index), and those values.
    const char* when = nullptr;
    const int32_t* whenValues = nullptr;
    int32_t whenCount = 0;
};

// The effects whose effectItemType is the item they make (Enchant Item: the scroll an enchantment onto vellum makes);
// for others (auras above all) the column is a mask or a script's value.
static const int32_t s_createItemEffects[] = {
    SPELL_EFFECT_CREATE_ITEM,
    SPELL_EFFECT_SUMMON_CHANGE_ITEM,
    SPELL_EFFECT_ENCHANT_ITEM,
    SPELL_EFFECT_CREATE_RANDOM_ITEM,
    SPELL_EFFECT_CREATE_MANA_GEM,
    SPELL_EFFECT_CREATE_ITEM_2,
};

// From the column names and the client's lookups of them (the DBC files declare no references). Spell first.
static const DbReference s_references[] = {
    { WOWEDITDATABASE_DBC, "Spell", "category", "SpellCategory" },
    { WOWEDITDATABASE_DBC, "Spell", "dispelType", "SpellDispelType" },
    { WOWEDITDATABASE_DBC, "Spell", "mechanic", "SpellMechanic" },
    { WOWEDITDATABASE_DBC, "Spell", "requiresSpellFocus", "SpellFocusObject" },
    { WOWEDITDATABASE_DBC, "Spell", "casterAuraSpell", "Spell" },
    { WOWEDITDATABASE_DBC, "Spell", "targetAuraSpell", "Spell" },
    { WOWEDITDATABASE_DBC, "Spell", "excludeCasterAuraSpell", "Spell" },
    { WOWEDITDATABASE_DBC, "Spell", "excludeTargetAuraSpell", "Spell" },
    { WOWEDITDATABASE_DBC, "Spell", "castingTimeIndex", "SpellCastTimes" },
    { WOWEDITDATABASE_DBC, "Spell", "durationIndex", "SpellDuration" },
    { WOWEDITDATABASE_DBC, "Spell", "rangeIndex", "SpellRange" },
    { WOWEDITDATABASE_DBC, "Spell", "modalNextSpell", "Spell" },
    { WOWEDITDATABASE_DBC, "Spell", "totem_#", "Item" },
    { WOWEDITDATABASE_DBC, "Spell", "reagent_#", "Item" },
    { WOWEDITDATABASE_DBC, "Spell", "equippedItemClass", "ItemClass" },
    { WOWEDITDATABASE_DBC, "Spell", "effectMechanic_#", "SpellMechanic" },
    { WOWEDITDATABASE_DBC, "Spell", "effectRadiusIndex_#", "SpellRadius" },
    { WOWEDITDATABASE_DBC, "Spell", "effectItemType_#", "Item", "effect_#", s_createItemEffects,
        static_cast<int32_t>(_countof(s_createItemEffects)) },
    { WOWEDITDATABASE_DBC, "Spell", "effectTriggerSpell_#", "Spell" },
    { WOWEDITDATABASE_DBC, "Spell", "spellVisualID_#", "SpellVisual" },
    { WOWEDITDATABASE_DBC, "Spell", "spellIconID", "SpellIcon" },
    { WOWEDITDATABASE_DBC, "Spell", "activeIconID", "SpellIcon" },
    { WOWEDITDATABASE_DBC, "Spell", "startRecoveryCategory", "SpellCategory" },
    { WOWEDITDATABASE_DBC, "Spell", "minFactionID", "Faction" },
    { WOWEDITDATABASE_DBC, "Spell", "requiredTotemCategoryID_#", "TotemCategory" },
    { WOWEDITDATABASE_DBC, "Spell", "requiredAreasID", "AreaGroup" },
    { WOWEDITDATABASE_DBC, "Spell", "runeCostID", "SpellRuneCost" },
    { WOWEDITDATABASE_DBC, "Spell", "spellMissileID", "SpellMissile" },
    { WOWEDITDATABASE_DBC, "Spell", "powerDisplayID", "PowerDisplay" },
    { WOWEDITDATABASE_DBC, "Spell", "descriptionVariablesID", "SpellDescriptionVariables" },
    { WOWEDITDATABASE_DBC, "Spell", "difficulty", "SpellDifficulty" },
};

// The column against a reference's name: exact, or its '#' an array index.
static bool MatchesColumn(const char* pattern, const std::string& column) {
    const size_t length = strlen(pattern);

    if (length && pattern[length - 1] == '#') {
        if (column.size() < length || _strnicmp(column.c_str(), pattern, length - 1)) {
            return false;
        }

        for (size_t i = length - 1; i < column.size(); i++) {
            if (!isdigit(static_cast<unsigned char>(column[i]))) {
                return false;
            }
        }

        return true;
    }

    return EqualsNoCase(column, pattern);
}

static const DbReference* FindReference(int32_t database, const std::string& table, const std::string& column) {
    for (const DbReference& reference : s_references) {
        if (reference.database == database && EqualsNoCase(table, reference.table)
            && MatchesColumn(reference.column, column)) {
            return &reference;
        }
    }

    return nullptr;
}

const char* WowEditFindReference(int32_t database, const std::string& table, const std::string& column) {
    const DbReference* reference = FindReference(database, table, column);
    return reference ? reference->target : nullptr;
}

bool WowEditFindReferenceCondition(int32_t database, const std::string& table, const std::string& column,
    DbReferenceCondition& condition) {
    const DbReference* reference = FindReference(database, table, column);

    if (!reference || !reference->when) {
        return false;
    }

    condition.column = reference->when;

    // effectItemType_1's '#' is effect_1's.
    if (!condition.column.empty() && condition.column.back() == '#') {
        condition.column.pop_back();
        condition.column += column.substr(strlen(reference->column) - 1);
    }

    condition.values = reference->whenValues;
    condition.count = reference->whenCount;
    return true;
}

bool DbReferenceConditionHolds(const DbReferenceCondition& condition, int64_t value) {
    for (int32_t i = 0; i < condition.count; i++) {
        if (condition.values[i] == value) {
            return true;
        }
    }

    return false;
}

bool WowEditReferenceApplies(int32_t database, const DbRecord& record, size_t column) {
    const DbTable& table = record.GetTable();
    const std::string& name = table.GetColumn(column).name;

    if (!WowEditFindReference(database, table.GetName(), name)) {
        return false;
    }

    DbReferenceCondition condition;

    if (!WowEditFindReferenceCondition(database, table.GetName(), name, condition)) {
        return true;
    }

    const int32_t when = table.FindColumn(condition.column);
    return when >= 0 && !record.IsNull(when)
        && DbReferenceConditionHolds(condition, _strtoi64(record.GetValue(when).c_str(), nullptr, 10));
}

// ---- Enumerated columns

struct DbEnumColumn {
    int32_t database;
    const char* table;
    const char* column; // '#' as in s_references
    const DbEnum* values;
};

static const DbEnumColumn s_enumColumns[] = {
    { WOWEDITDATABASE_DBC, "Spell", "effect_#", &g_spellEffectNames },
    { WOWEDITDATABASE_DBC, "Spell", "effectAura_#", &g_spellAuraNames },
    { WOWEDITDATABASE_DBC, "Spell", "spellClassSet", &g_spellClassSetNames },
    { WOWEDITDATABASE_DBC, "ChrClasses", "spellClassSet", &g_spellClassSetNames },
};

const DbEnum* WowEditFindEnum(int32_t database, const std::string& table, const std::string& column) {
    for (const DbEnumColumn& entry : s_enumColumns) {
        if (entry.database == database && EqualsNoCase(table, entry.table) && MatchesColumn(entry.column, column)) {
            return entry.values;
        }
    }

    return nullptr;
}

// ---- List windows

typedef CDbListDlg* (*CreateListFunction)();

struct DbListWindow {
    int32_t database;
    const char* table;
    CreateListFunction create;
};

static CDbListDlg* CreateSpellList() {
    return new CSpellListDlg();
}

// The tables with a list window of their own; the others get the generic one.
static const DbListWindow s_listWindows[] = {
    { WOWEDITDATABASE_DBC, "Spell", &CreateSpellList },
};

static CDbListDlg* CreateList(int32_t database, const std::string& table) {
    for (const DbListWindow& window : s_listWindows) {
        if (window.database == database && EqualsNoCase(table, window.table)) {
            return window.create();
        }
    }

    return new CDbListDlg(database, table);
}

// The data tables are in the databases only: with the DBC files as the source, say so and offer the settings.
static bool CheckDataSource(CWnd* owner) {
    if (WowEditGetDataSource() == WOWEDITDATASOURCE_DATABASE) {
        return true;
    }

    const int answer = owner->MessageBox(
        _T("The data tables are edited in the databases (MySQL or MariaDB), and the editor uses the DBC files only.\n\n")
        _T("Open Project Settings > Database to set them up?"),
        _T("WowEdit"), MB_YESNO | MB_ICONINFORMATION);

    if (answer == IDYES) {
        if (CMainFrame* frame = DYNAMIC_DOWNCAST(CMainFrame, AfxGetMainWnd())) {
            frame->ShowDatabaseSettings();
        }
    }

    return false;
}

void WowEditShowList(CWnd* owner, int32_t database, const std::string& table) {
    if (CDbListDlg* open = CDbListDlg::FindBrowser(database, table)) {
        if (open->IsIconic()) {
            open->ShowWindow(SW_RESTORE);
        }

        open->SetForegroundWindow();
        return;
    }

    if (!CheckDataSource(owner)) {
        return;
    }

    CDbListDlg* list = CreateList(database, table);

    // Deleted when closed (CDbListDlg::PostNcDestroy), or here if it never opened.
    if (!list->CreateBrowser(owner)) {
        delete list;
    }
}

bool WowEditPickRecord(CWnd* parent, int32_t database, const std::string& table, const CString& selectingFor,
    int64_t& id) {
    if (!CheckDataSource(parent)) {
        return false;
    }

    std::unique_ptr<CDbListDlg> list(CreateList(database, table));
    return list->Select(parent, selectingFor, id);
}
