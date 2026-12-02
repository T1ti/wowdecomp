#include "StdAfx.h"
#include "SpellListDlg.h"
#include "DatabaseDlgs.h"
#include "DbEnumNames.h"
#include "WowEdit/Source/App/WowEditSettings.h"

// See SpellListDlg.h.

// The three columns of an effect array ("effect" gives effect_0, effect_1, effect_2).
static std::vector<std::string> EffectColumns(const DbTable& table, const char* name) {
    std::vector<std::string> columns;

    for (int32_t i = 0; i < 3; i++) {
        const std::string column = std::string(name) + "_" + std::to_string(i);

        if (table.FindColumn(column) >= 0) {
            columns.push_back(table.Qualify(column));
        }
    }

    return columns;
}

CSpellListDlg::CSpellListDlg() : CDbListDlg(WOWEDITDATABASE_DBC, "Spell") {
}

bool CSpellListDlg::OnInitList(MySqlConnection& connection, const DbTable& table, std::string& error) {
    this->AddTableColumn(_T("Name"), "name_lang_enUS", 140, LVCFMT_LEFT, true);
    this->AddTableColumn(_T("Rank"), "nameSubtext_lang_enUS", 56, LVCFMT_LEFT, true);
    this->AddTableColumn(_T("Level"), "spellLevel", 26, LVCFMT_RIGHT);

    // The schools of the mask, by name.
    const std::string mask = table.Qualify("schoolMask");
    std::string schools = "CONCAT_WS(', '";
    std::vector<DbListChoice> schoolChoices;

    for (int32_t i = 0; i < g_spellSchoolNames.count; i++) {
        const DbEnumValue& school = g_spellSchoolNames.values[i];
        const std::string bit = std::to_string(1ll << school.value);
        schools += ", IF(" + mask + " & " + bit + ", '" + school.text + "', NULL)";
        // The spells of a school, alone or with others.
        schoolChoices.push_back(
            DbListChoice{ Utf8ToCString(school.text), DbFlags(mask, 1ull << school.value, DBFLAGMATCH_ANY) });
    }

    schools += ")";
    this->AddColumn(_T("School"), schools, 46);
    this->AddEnumColumn(_T("Class Set"), "spellClassSet", g_spellClassSetNames, 50);
    this->AddReferenceColumn(connection, _T("Cast Time"), "castingTimeIndex", 44);

    this->AddChoiceFilter(_T("School:"), schoolChoices, 56);
    // Generic (0) is a set of its own.
    this->AddChoiceFilter(_T("Class Set:"),
        DbEnumChoices(g_spellClassSetNames, { table.Qualify("spellClassSet") }, false), 70);
    this->AddChoiceFilter(_T("Effect:"), DbEnumChoices(g_spellEffectNames, EffectColumns(table, "effect")), 98);
    this->AddChoiceFilter(_T("Aura:"), DbEnumChoices(g_spellAuraNames, EffectColumns(table, "effectAura")), 98);
    this->AddRangeFilter(_T("Level:"), table.Qualify("spellLevel"), 60);
    return true;
}
