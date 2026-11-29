#ifndef TOOLS_WOWEDITAPP_MAINFRM_H
#define TOOLS_WOWEDITAPP_MAINFRM_H

// WowEdit application: the main frame (port; see WowEditApp.h). The menus and accelerators come from WowEdit.rc; the
// control bars are dialog bars docked around the view: the View bar along the bottom, like WoWEdit's bottom toolbar,
// the Tool Palette and the Render Distance bar on the right. Their layout and the window placement are kept in
// WowEdit.ini.

#include "StdAfx.h"
#include "ControlBars.h"

class CMainFrame : public CFrameWnd {
    DECLARE_DYNCREATE(CMainFrame)

    public:
    CMainFrame();

    BOOL PreCreateWindow(CREATESTRUCT& cs) override;
    void RestorePlacement(int showCommand);

    protected:
    afx_msg int OnCreate(LPCREATESTRUCT createStruct);
    afx_msg void OnClose();
    DECLARE_MESSAGE_MAP()

    private:
    void SavePlacement();

    CStatusBar m_statusBar;
    CViewBar m_viewBar;
    CToolPaletteBar m_toolPalette;
    CDistanceBar m_distanceBar;
};

#endif
