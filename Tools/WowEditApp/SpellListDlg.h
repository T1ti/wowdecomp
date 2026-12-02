#ifndef TOOLS_WOWEDITAPP_SPELLLISTDLG_H
#define TOOLS_WOWEDITAPP_SPELLLISTDLG_H

// WowEdit application: the Spell list (Spells > Spells, the Spells button of the main toolbar), the list window
// (DbListDlg.h) of the DBC database's Spell table:
//   - columns: the ID, the name and rank (both searched by the filter text), the level, the schools, the class set
//     and the cast time (by name, or the number with Show IDs Only for Foreign Keys)
//   - filters: School (any of the spell's schools), Class Set, Effect and Aura (any of the three effects), by their
//     readable names (DbEnumNames.h), and the level range
// A spell's editor is the generic one (every column, DbRecordDlg.h) until the Spell editor is written; the preview
// waits for Spell Visual Preview. The names shown are the enUS ones.

#include "DbListDlg.h"

class CSpellListDlg : public CDbListDlg {
    public:
    CSpellListDlg();

    protected:
    bool OnInitList(MySqlConnection& connection, const DbTable& table, std::string& error) override;
};

#endif
