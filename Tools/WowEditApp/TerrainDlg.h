#ifndef TOOLS_WOWEDITAPP_TERRAINDLG_H
#define TOOLS_WOWEDITAPP_TERRAINDLG_H

// WowEdit application: the Terrain window (port; see MainFrm.h), after WoWEdit's: a tool window owned by the frame,
// out while the terrain tools are (the frame shows and hides it, CMainFrame::UpdateToolWindows). It holds the brush
// modes, as icons that wrap with the window's width, and the brush's strength, size (the radius, in yards) and falloff
// (the inner circle, as a fraction of the radius) sliders. Closing it puts the terrain tools down.
//
// WoWEdit's "Use Tablet Pressure" boxes are there, disabled: no tablet support yet. The brush only previews for now,
// so the mode and the strength are kept for the terrain edits to come (WowEditBrushSettings).

#include "StdAfx.h"
#include <vector>

class CTerrainDlg : public CDialog {
    public:
    CTerrainDlg();

    bool Create(CWnd* owner);
    // The first time it comes out: at the top right of the owner's client area.
    void Place();
    // Follows the brush when it changes elsewhere.
    void Refresh();

    protected:
    BOOL OnInitDialog() override;
    void OnOK() override;
    void OnCancel() override;
    afx_msg void OnSize(UINT type, int cx, int cy);
    afx_msg void OnGetMinMaxInfo(MINMAXINFO* info);
    afx_msg void OnHScroll(UINT code, UINT position, CScrollBar* scrollBar);
    afx_msg void OnModeChanged(NMHDR* header, LRESULT* result);
    afx_msg void OnSizeValueKillFocus();
    DECLARE_MESSAGE_MAP()

    private:
    struct Child {
        HWND window;
        CRect rect;
    };

    void ApplySizeValue();
    void UpdateSizeValue();
    void ReturnFocusToView();

    CListCtrl m_modes;
    CImageList m_modeIcons;
    std::vector<Child> m_children;
    CSize m_initialClient;
    CSize m_minimumSize;
    bool m_placed;
    bool m_refreshing;
};

#endif
