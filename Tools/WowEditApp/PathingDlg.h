#ifndef TOOLS_WOWEDITAPP_PATHINGDLG_H
#define TOOLS_WOWEDITAPP_PATHINGDLG_H

// WowEdit application: the Pathing Tool window (port; see MainFrm.h): a tool window owned by the frame, out while the
// Pathing Tool is up (CPathingTool, CMainFrame::UpdateToolWindows). It switches the Pathing view's layers
// (WowEdit/Source/App/WowEditPathing.h), a checkbox each on the color the layer is drawn in, by group: the M2 and WMO
// floors, the links, the path graph, the terrain cells and the ground contacts. Each group has a checkbox for all of its
// layers and, where there are polygons, for their fills and outlines. It also picks the destructible building state
// drawn, switches to the classic view (WoWEdit 1.9.0's look, which has no layers to switch), and shows what the tile under the camera holds (WowEditGetPathingInfo, about twice a second). Its Generate PM4 button makes the map's files (PathingGenerateDlg.h).
// Closing the window puts the tool down. WoWEdit's own window for pathing is not known.

#include "StdAfx.h"
#include <cstdint>
#include "WowEdit/Source/App/WowEditPathing.h"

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
    afx_msg HBRUSH OnCtlColor(CDC* dc, CWnd* control, UINT type);
    afx_msg void OnCheckClicked(UINT id);
    afx_msg void OnStateChanged();
    afx_msg void OnGenerate();
    DECLARE_MESSAGE_MAP()

    private:
    void UpdateControls();
    void UpdateInfo();
    void ReturnFocusToView();

    bool m_placed;
    CBrush m_brushes[NUM_WOWEDITPATHINGLAYERS];
    ULONGLONG m_infoTime;
};

#endif
