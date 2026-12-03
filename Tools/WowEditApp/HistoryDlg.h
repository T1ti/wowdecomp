#ifndef TOOLS_WOWEDITAPP_HISTORYDLG_H
#define TOOLS_WOWEDITAPP_HISTORYDLG_H

// WowEdit application: the History window, the change log (ChangeLog.h) of some rows: a list's selected rows (its
// whole table with none), a record editor's row, the Spawn Tool's selected spawns. The latest change first, a line
// per changed column: when, who, what (added, changed, deleted), the row, the column, its value before and after, and
// the tool that made it; This Session Only keeps this editor run's. An added or deleted row is one line, its values
// as JSON (ChangeLog.h). A column header sorts by it (again: the other way). Modal.
//
// Below, the selected line's values: each column of an added or deleted row (one line for a change), and beside them
// the selected value whole, as the list cuts long text. Ctrl+A selects every line, Ctrl+C copies the selected ones
// (tab-separated, values whole).

#include "StdAfx.h"
#include <vector>
#include "ChangeLog.h"

class CHistoryDlg : public CDialog {
    public:
    CHistoryDlg(CWnd* parent, const CString& caption, const std::vector<HistoryTarget>& targets);

    protected:
    BOOL OnInitDialog() override;
    afx_msg void OnSize(UINT type, int cx, int cy);
    afx_msg void OnGetMinMaxInfo(MINMAXINFO* info);
    afx_msg void OnSessionOnly();
    afx_msg void OnListKeyDown(NMHDR* header, LRESULT* result);
    afx_msg void OnListColumnClick(NMHDR* header, LRESULT* result);
    afx_msg void OnListItemChanged(NMHDR* header, LRESULT* result);
    afx_msg void OnValuesItemChanged(NMHDR* header, LRESULT* result);
    DECLARE_MESSAGE_MAP()

    private:
    void Fill();
    void Sort();
    void ShowEntry();
    void ShowValue();
    void Copy();

    CString m_caption;
    std::vector<HistoryTarget> m_targets;
    std::vector<HistoryEntry> m_entries; // each list line's item data is its index here
    CListCtrl m_list;
    CListCtrl m_values; // the selected entry's
    HWND m_value = nullptr; // the selected value, whole
    // m_values' lines: a column's value before and after (an add has none before, a delete none after).
    struct Shown {
        std::string column;
        bool hasOld;
        bool oldNull;
        std::string oldValue;
        bool hasNew;
        bool newNull;
        std::string newValue;
    };
    std::vector<Shown> m_shown;
    int m_sortColumn = 0;
    bool m_sortAscending = false; // the latest first
    CSize m_minimumSize;
};

#endif
