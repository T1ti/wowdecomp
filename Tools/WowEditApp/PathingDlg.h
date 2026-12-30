#ifndef TOOLS_WOWEDITAPP_PATHINGDLG_H
#define TOOLS_WOWEDITAPP_PATHINGDLG_H

// WowEdit application: the Pathing Tool window (port; see MainFrm.h): a tool window owned by the frame, out while the
// Pathing Tool is up (CPathingTool, CMainFrame::UpdateToolWindows). It switches the Pathing view's layers
// (WowEdit/Source/App/WowEditPathing.h: the M2 and WMO floors, the portals, the path graph, the ground contacts, the
// terrain cells by kind, the fills and the outlines), the portal style (rectangles, or rectangles and planes) and the
// destructible building state drawn, and shows what the tile under the camera holds (WowEditGetPathingInfo, about
// twice a second) with the colors' legend. Its Generate PM4 button makes the map's files (PathingGenerateDlg.h).
// Closing the window puts the tool down. WoWEdit's own window for pathing is not known.

#include "StdAfx.h"
#include <cstdint>

class CPathingDlg : public CDialog {
    public:
    CPathingDlg();

    bool Create(CWnd* owner);
    // The first time it comes out: at the top right of the owner's client area.
    void Place();
    // Follows the settings when they change elsewhere (the console commands) and refreshes the information.
    void Refresh();

    protected:
    BOOL OnInitDialog() override;
    void OnOK() override;
    void OnCancel() override;
    afx_msg void OnLayerClicked(UINT id);
    afx_msg void OnPortalStyleChanged();
    afx_msg void OnStateChanged();
    afx_msg void OnGenerate();
    DECLARE_MESSAGE_MAP()

    private:
    void UpdateControls();
    void UpdateInfo();
    void ReturnFocusToView();

    bool m_placed;
    ULONGLONG m_infoTime;
};

#endif
