#ifndef TOOLS_WOWEDITAPP_HISTORYDLG_H
#define TOOLS_WOWEDITAPP_HISTORYDLG_H

// WowEdit application: the History window, the change log (ChangeLog.h) of some rows: a list's selected rows (its
// whole table with none), a record editor's row, the Spawn Tool's selected spawns. The latest change first, a line
// per changed column: when, who, what (added, changed, deleted), the row, the column, its value before and after, and
// the tool that made it; This Session Only keeps this editor run's. An added or deleted row is one line, its values
// as JSON (ChangeLog.h). Ctrl+C copies the selected lines whole (tab-separated, values not cut). Modal.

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
    DECLARE_MESSAGE_MAP()

    private:
    void Fill();

    CString m_caption;
    std::vector<HistoryTarget> m_targets;
    std::vector<HistoryEntry> m_entries; // as listed
    CListCtrl m_list;
    CSize m_minimumSize;
};

#endif
