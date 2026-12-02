#include "StdAfx.h"
#include "SpellListDlg.h"
#include "DatabaseDlgs.h"
#include "SpellEnumNames.h"
#include "WoW/Source/Object/Types.h"
#include "WowEdit/Source/App/WowEditSettings.h"

// See SpellListDlg.h.

// The schools as the client names them (SPELL_SCHOOL<n>_CAP); schoolMask has bit n for school n.
static const char* const s_schoolNames[NUM_SPELL_SCHOOLS] = {
    "Physical",
    "Holy",
    "Fire",
    "Nature",
    "Frost",
    "Shadow",
    "Arcane",
};

// The three effect columns of an array ("effect" gives effect_0, effect_1, effect_2).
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

// "SCHOOL_DAMAGE (2)", for each name but NONE (0): any of the effect columns equal to it.
static std::vector<DbListChoice> EnumChoices(const SpellEnumName* names, int32_t count, size_t prefix,
    const std::vector<std::string>& columns) {
    std::vector<DbListChoice> choices;

    for (int32_t i = 0; i < count; i++) {
        if (!names[i].value) {
            continue;
        }

        CString text;
        text.Format(_T("%hs (%d)"), names[i].name + prefix, names[i].value);
        choices.push_back(DbListChoice{ text, DbAnyEquals(columns, names[i].value) });
    }

    return choices;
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

    for (int32_t i = 0; i < NUM_SPELL_SCHOOLS; i++) {
        schools += ", IF(" + mask + " & " + std::to_string(1 << i) + ", '" + s_schoolNames[i] + "', NULL)";
    }

    schools += ")";
    this->AddColumn(_T("School"), schools, 46);
    this->AddReferenceColumn(connection, _T("Cast Time"), "castingTimeIndex", 44);
    this->AddReferenceColumn(connection, _T("Icon"), "spellIconID", 100);

    // School: the spells of a school, alone or with others.
    std::vector<DbListChoice> choices;

    for (int32_t i = 0; i < NUM_SPELL_SCHOOLS; i++) {
        choices.push_back(DbListChoice{ Utf8ToCString(s_schoolNames[i]), DbFlags(mask, 1ull << i, DBFLAGMATCH_ANY) });
    }

    this->AddChoiceFilter(_T("School:"), choices, 60);

    // Class Set: the sets the spells use, named after the classes using them (ChrClasses.spellClassSet); a set no
    // class uses (pets, items) by its number.
    choices.clear();
    const std::string classSet = table.Qualify("spellClassSet");
    MySqlResult result;
    const bool named = connection.Query("SELECT s.v, (SELECT GROUP_CONCAT(name_lang_enUS SEPARATOR ', ') FROM ChrClasses "
                                        "WHERE spellClassSet = s.v) FROM (SELECT DISTINCT spellClassSet AS v FROM Spell) "
                                        "s ORDER BY s.v",
        result);

    if (named || connection.Query("SELECT DISTINCT spellClassSet FROM Spell ORDER BY 1", result)) {
        while (result.Next()) {
            const int64_t set = _strtoi64(result.GetField(0) ? result.GetField(0) : "0", nullptr, 10);
            const char* classes = named ? result.GetField(1) : nullptr;
            CString text;

            if (classes && *classes) {
                text.Format(_T("%s (%lld)"), static_cast<LPCTSTR>(Utf8ToCString(classes)), set);
            } else {
                text.Format(_T("%lld"), set);
            }

            choices.push_back(DbListChoice{ text, DbEquals(classSet, set) });
        }
    }

    result.Free();
    this->AddChoiceFilter(_T("Class Set:"), choices, 76);

    this->AddChoiceFilter(_T("Effect:"),
        EnumChoices(g_spellEffectNames, NUM_SPELL_EFFECT_NAMES, strlen("SPELL_EFFECT_"), EffectColumns(table, "effect")),
        104);
    this->AddChoiceFilter(_T("Aura:"),
        EnumChoices(g_spellAuraNames, NUM_SPELL_AURA_NAMES, strlen("SPELL_AURA_"), EffectColumns(table, "effectAura")),
        104);
    return true;
}
