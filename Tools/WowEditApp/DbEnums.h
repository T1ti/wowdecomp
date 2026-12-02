#ifndef TOOLS_WOWEDITAPP_DBENUMS_H
#define TOOLS_WOWEDITAPP_DBENUMS_H

// WowEdit application: readable names for the values of enumerated columns, beside the code's enums. A spell effect
// is SPELL_EFFECT_SCHOOL_DAMAGE in the code and "School Damage" in the editor, as Blizzard's tools named them (their
// SpellEffectNames table of the early clients; the EnumeratedString table of later ones, generated from such names).
//
// A DbEnum is a list of { value, text }, written with the code's enumerators so the two cannot drift apart
// (DbEnumNames.h has them). The list windows show such a column by its names (CDbListDlg::AddEnumColumn: an SQL CASE,
// or the number with Show IDs Only for Foreign Keys), filter by them (DbEnumChoices), and the record editor shows the
// name of an enumerated field's value (DbTables.h: WowEditFindEnum).

#include "StdAfx.h"
#include <cstdint>
#include <string>
#include <vector>
#include "DbListDlg.h"

struct DbEnumValue {
    int64_t value;
    const char* text; // readable, enUS
};

struct DbEnum {
    const char* name; // the code's enum, "SPELL_EFFECT"
    const DbEnumValue* values;
    int32_t count;
};

// The value's text; null when the enum has no such value.
const char* DbEnumFind(const DbEnum& values, int64_t value);
// The value's text for a list or an editor: the name, or the number for a value without one.
CString DbEnumText(const DbEnum& values, int64_t value);
// An SQL expression giving the text of 'expression' (a CASE over the values; a value without a name gives its number).
std::string DbEnumCase(const DbEnum& values, const std::string& expression);
// A filter's choices, in name order: any of the expressions equal to the value. 'skipZero': leaves out the value 0
// (NONE: the filter's own -NONE- stands for no filter).
std::vector<DbListChoice> DbEnumChoices(const DbEnum& values, const std::vector<std::string>& expressions,
    bool skipZero = true);

#endif
