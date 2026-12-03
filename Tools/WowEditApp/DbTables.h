#ifndef TOOLS_WOWEDITAPP_DBTABLES_H
#define TOOLS_WOWEDITAPP_DBTABLES_H

// WowEdit application: what the editor windows know of the tables beyond their columns (which the server gives,
// Tools/DbObject/DbObject.h): a row's name, which columns refer to other tables' rows, and which list window shows
// a table. One place for every window: a list shows a reference's name, the record editor offers Pick... on it, and
// any tool picks a row of any table through WowEditPickRecord.
//
// - A row's name (WowEditGetDisplay): an SQL expression over the table's bare column names, as a list's reference
//   column and the record editor show it ("Immolate (Rank 2)"). Tables not listed in DbTables.cpp get the first text
//   column with "name" in its name (the enUS one of a localized string), else the first text column, else none (the
//   ID alone).
// - References (WowEditFindReference): a column holding another table's key. The DBC files declare none (no foreign
//   keys either in the database: rows may refer to rows that are not there, which show as missing); they are listed
//   in DbTables.cpp from the column names and the client's lookups of them.
// - Enumerated columns (WowEditFindEnum): a column whose values have readable names (DbEnumNames.h), which the record
//   editor shows beside the number.
// - List windows (WowEditShowList, WowEditPickRecord): a table with a list window of its own (CSpellListDlg for
//   Spell...) uses it; any other table gets the generic list (CDbListDlg: the ID and the row's name).

#include "StdAfx.h"
#include <cstdint>
#include <string>
#include "Tools/DbObject/DbObject.h"

// The table's name for captions ("Spell", "Creature Display Info"); its SQL name when it has no other.
CString WowEditGetTableTitle(int32_t database, const std::string& table);
// The row's name as an SQL expression over the table's bare columns; empty when the table has nothing to show.
std::string WowEditGetDisplay(const DbTable& table);
// The table a column refers to (its key), or null. Spell's effectTriggerSpell_1 refers to Spell.
const char* WowEditFindReference(int32_t database, const std::string& table, const std::string& column);

// A column that refers to its table only for some values of another column of its row: Spell's effectItemType_1
// holds an item for effect_1's create-item effects, a mask for the others. That column ("effect_1") and its values.
struct DbReferenceCondition {
    std::string column;
    const int32_t* values;
    int32_t count;
};
// False when the column refers to its table whatever its row holds (or refers to none).
bool WowEditFindReferenceCondition(int32_t database, const std::string& table, const std::string& column,
    DbReferenceCondition& condition);
bool DbReferenceConditionHolds(const DbReferenceCondition& condition, int64_t value);
// Whether the record's column refers to its table as the row stands: it has a reference, and its condition, if any,
// holds (a condition column the table lacks: it does not).
bool WowEditReferenceApplies(int32_t database, const DbRecord& record, size_t column);

struct DbEnum;
// The readable names of an enumerated column's values (DbEnumNames.h), or null. Spell's effect_1: SPELL_EFFECT.
const DbEnum* WowEditFindEnum(int32_t database, const std::string& table, const std::string& column);

// The table's list window, to browse and edit its rows (modeless; one per table: a second ask brings it to the front).
// With the DBC files as the data source, offers Project Settings > Database instead.
void WowEditShowList(CWnd* owner, int32_t database, const std::string& table);
// For another tool: the table's list window, modal, "Selecting for <selectingFor>", opened on 'id' when it is not 0.
// True when a row was chosen (id set; 0 for Select None), false on Cancel.
bool WowEditPickRecord(CWnd* parent, int32_t database, const std::string& table, const CString& selectingFor,
    int64_t& id);

#endif
