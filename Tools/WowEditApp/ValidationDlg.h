#ifndef TOOLS_WOWEDITAPP_VALIDATIONDLG_H
#define TOOLS_WOWEDITAPP_VALIDATIONDLG_H

// WowEdit application: Validate, after Blizzard's tools (a Validate button beside History in their editors, a split
// button with a drop-down in their lists; apart from saving, which some of those editors have as well): checks of the
// data that the database takes but the game would not, with the problems found listed in a window of their own.
//
// The checks every table's rows get (WowEditValidateRows, WowEditValidateRecord):
//   - a reference (DbTables.h) to a row its table does not have (0, and -1 as some columns have it, refer to none)
//   - an enumerated value (DbEnums.h) without a name: not one the client knows
// A tool adds its own (the Spawn Tool's spawns: SpawnToolDlg.h).
//
// The Validation window is modeless, beside the tool that asked (owned by it, closed with it): one per tool, filled
// again at each Validate. Double-clicking a problem gives it back to the tool, which shows its row (a list selects it,
// an editor its field, the Spawn Tool its spawn). A column header sorts by it (again: the other way); Ctrl+A selects
// every problem, Ctrl+C copies the selected ones (tab-separated).

#include "StdAfx.h"
#include <cstdint>
#include <functional>
#include <string>
#include <vector>
#include "Tools/DbObject/DbObject.h"

enum VALIDATIONSEVERITY : uint8_t {
    VALIDATION_ERROR, // the game cannot use it
    VALIDATION_WARNING, // likely a mistake
};

struct ValidationIssue {
    VALIDATIONSEVERITY severity;
    CString row; // "Spell 133", "creature 79864: Stormwind City Guard"
    CString column; // empty: the row
    CString problem;
    int64_t key; // the row's
    int32_t columnIndex; // the table's column, or -1
    uint32_t tag; // the tool's (the Spawn Tool: the spawn type)
};

// The checks of a table's rows by their keys.
bool WowEditValidateRows(MySqlConnection& connection, int32_t database, const DbTable& table,
    const std::vector<int64_t>& keys, std::vector<ValidationIssue>& issues, std::string& error);
// The same of a row as it is being edited (its values not saved yet).
bool WowEditValidateRecord(MySqlConnection& connection, int32_t database, const DbRecord& record,
    std::vector<ValidationIssue>& issues, std::string& error);
// "Spell 133".
CString WowEditRowName(int32_t database, const std::string& table, int64_t key);

class CValidationDlg : public CDialog {
    public:
    typedef std::function<void(const ValidationIssue&)> Activate;

    // The problems found in 'checked' rows ('what': "Spell", "3 spawns"), in the owner's Validation window; 'note'
    // after the count (what could not be checked).
    static void Show(CWnd* owner, const CString& what, std::vector<ValidationIssue>&& issues, size_t checked,
        Activate activate, const CString& note = CString());

    protected:
    void OnCancel() override;
    void OnOK() override;
    void PostNcDestroy() override;
    afx_msg void OnSize(UINT type, int cx, int cy);
    afx_msg void OnActivateIssue(NMHDR* header, LRESULT* result);
    afx_msg void OnListKeyDown(NMHDR* header, LRESULT* result);
    afx_msg void OnListColumnClick(NMHDR* header, LRESULT* result);
    DECLARE_MESSAGE_MAP()

    private:
    CValidationDlg();
    void Fill(const CString& what, std::vector<ValidationIssue>&& issues, size_t checked, Activate activate,
        const CString& note);
    void Sort();

    HWND m_owner = nullptr;
    CListCtrl m_list;
    std::vector<ValidationIssue> m_issues; // each list line's item data is its index here
    int m_sortColumn = -1; // -1: as found (by row, then column)
    bool m_sortAscending = true;
    Activate m_activate;
};

#endif
