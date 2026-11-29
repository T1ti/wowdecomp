#ifndef TOOLS_WOWEDITAPP_MAINFRM_H
#define TOOLS_WOWEDITAPP_MAINFRM_H

// WowEdit application: the main frame (port; see WowEditApp.h), laid out as Blizzard's WoWEdit: the menu bar (Project,
// Edit, View, Terrain, World, Spawning, State Control, Text, Spells, Items, Misc, Help), three docked toolbars (the
// main toolbar along the top, the tools down the left, the display toggles along the bottom) and the status bar. The
// menus and accelerators come from WowEdit.rc, the buttons from the tables in MainFrm.cpp. The Brush Settings and
// Render Distance bars dock on the right, hidden until asked for. The bar layout and the window placement are kept
// in WowEdit.ini.
//
// WoWEdit's toolbars are plain MFC toolbars (CToolBar, with grippers): their grip is a raised bar under the classic
// Windows look of 2010 screenshots and a column of dots under the visual styles of later Windows, as here.

#include "StdAfx.h"
#include "ControlBars.h"

class CMainFrame : public CFrameWnd {
    DECLARE_DYNCREATE(CMainFrame)

    public:
    CMainFrame();

    BOOL PreCreateWindow(CREATESTRUCT& cs) override;
    BOOL OnCmdMsg(UINT id, int code, void* extra, AFX_CMDHANDLERINFO* handlerInfo) override;
    void RestorePlacement(int showCommand);
    // Once per engine frame (CWowEditApp's idle): the frame rate in the status bar.
    void CountFrame();

    protected:
    afx_msg int OnCreate(LPCREATESTRUCT createStruct);
    afx_msg void OnClose();
    afx_msg void OnTimeOfDay();
    afx_msg void OnUpdateTimeOfDay(CCmdUI* cmdUI);
    afx_msg void OnToolBarDropDown(NMHDR* header, LRESULT* result);
    DECLARE_MESSAGE_MAP()

    private:
    void SavePlacement();
    void ShowTimeOfDayMenu(const CPoint& screen);

    CImageList m_icons;
    CStatusBar m_statusBar;
    CWowEditToolBar m_mainToolBar;
    CWowEditToolBar m_toolsToolBar;
    CWowEditToolBar m_displayToolBar;
    CToolPaletteBar m_toolPalette;
    CDistanceBar m_distanceBar;

    ULONGLONG m_fpsStart;
    uint32_t m_fpsFrames;
};

#endif
