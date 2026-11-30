#ifndef TOOLS_WOWEDITAPP_WORLDDLG_H
#define TOOLS_WOWEDITAPP_WORLDDLG_H

// WowEdit application: the World window (port; see WowEditApp.h), after WoWEdit's World tool ("Show the world tool",
// the first button of its main toolbar): the maps of the project (Map.dbc), from which one opens. A tool window owned
// by the frame, out until closed; the frame shows and hides it (Project > World Tool, Ctrl+O).
//
// The map that is open stays selected. Opening another asks to save the project's edits first (the document's
// SaveModified).

#include "StdAfx.h"
#include <cstdint>
#include <vector>

class CWorldDlg : public CDialog {
    public:
    CWorldDlg();

    bool Create(CWnd* owner);
    // The first time it comes out: at the top left of the owner's client area.
    void Place();
    // Follows the map that is open.
    void Refresh();

    protected:
    BOOL OnInitDialog() override;
    void OnOK() override;
    void OnCancel() override;
    afx_msg void OnSize(UINT type, int cx, int cy);
    afx_msg void OnGetMinMaxInfo(MINMAXINFO* info);
    afx_msg void OnDblClickList(NMHDR* header, LRESULT* result);
    DECLARE_MESSAGE_MAP()

    private:
    struct Child {
        HWND window;
        CRect rect;
    };

    void FillList();
    int FindItem(int32_t mapId);

    CListCtrl m_list;
    std::vector<Child> m_children;
    CSize m_initialClient;
    CSize m_minimumSize;
    int32_t m_shownMapId;
    bool m_filled;
    bool m_placed;
};

#endif
