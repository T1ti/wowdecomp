#ifndef TOOLS_WOWEDITAPP_DOODADSDLG_H
#define TOOLS_WOWEDITAPP_DOODADSDLG_H

// WowEdit application: the Doodads tool window (port addition; see MainFrm.h): a tool window owned by the frame, out
// while the Doodads tool is up (CDoodadsTool, CMainFrame::UpdateToolWindows). No doodad tools in it yet. While it is
// out, the status bar tells what is under the cursor in the 3D view (WowEdit/Source/App/WowEditDoodads.h):
//   Mouse over: World/Generic/Human/Passive Doodads/Crates/Crate01.m2 (100%) (batches 2, faces 7741)
// an M2 doodad with its scale and its skin profile's batches and triangles, or a WMO with its group count. Closing the
// window puts the tool down. WoWEdit's own doodad tools are not known.

#include "StdAfx.h"

class CDoodadsDlg : public CDialog {
    public:
    CDoodadsDlg();

    bool Create(CWnd* owner);
    // The first time it comes out: at the top right of the owner's client area.
    void Place();
    // Once per engine frame while it is out: the status bar's mouse over.
    void Refresh();

    protected:
    void OnOK() override;
    void OnCancel() override;

    private:
    void UpdateMouseOver();
    void ReturnFocusToView();

    bool m_placed;
};

#endif
