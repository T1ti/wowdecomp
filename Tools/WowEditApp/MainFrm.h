#ifndef TOOLS_WOWEDITAPP_MAINFRM_H
#define TOOLS_WOWEDITAPP_MAINFRM_H

// WowEdit application: the main frame (port; see WowEditApp.h), laid out as Blizzard's WoWEdit: the menu bar (Project,
// Edit, View, Terrain, World, Spawning, State Control, Text, Spells, Items, Misc, Help), three docked toolbars (the
// main toolbar along the top, the tools down the left, the display toggles along the bottom) and the status bar. The
// menus and accelerators come from WowEdit.rc, the buttons from the tables in MainFrm.cpp. The Render Distance bar
// docks on the right, hidden until asked for; the Terrain window (TerrainDlg.h) is out while the terrain tools are, the
// Holes and Impassable Terrain window (ChunkToolDlg.h) while one of those tools is, the
// Spawn Tool (SpawnToolDlg.h) while its tool is (CSpawnTool), the Pathing Tool (PathingDlg.h) while its tool is
// (CPathingTool), the Doodads tool (DoodadsDlg.h) while its tool is (CDoodadsTool), the World window (WorldDlg.h) until closed. The bar
// layout and the window placement are kept in WowEdit.ini. The data tables' list windows (Spells > Spells...) are DbTables.h's.
//
// WoWEdit's toolbars are plain MFC toolbars (CToolBar, with grippers): their grip is a raised bar under the classic
// Windows look of 2010 screenshots and a column of dots under the visual styles of later Windows, as here.

#include "StdAfx.h"
#include "ChunkToolDlg.h"
#include "ControlBars.h"
#include "DoodadsDlg.h"
#include "PathingDlg.h"
#include "TerrainDlg.h"
#include "ProjectSettingsDlg.h"
#include "SpawnToolDlg.h"
#include "WorldDlg.h"

class CMainFrame : public CFrameWnd {
    DECLARE_DYNCREATE(CMainFrame)

    public:
    CMainFrame();

    BOOL PreCreateWindow(CREATESTRUCT& cs) override;
    void RestorePlacement(int showCommand);
    // Once per engine frame (CWowEditApp's idle): the frame rate in the status bar.
    void CountFrame();
    // Once per engine frame: the tool windows follow their tools.
    void UpdateToolWindows();
    // Project Settings, out on its Database page.
    void ShowDatabaseSettings();

    protected:
    afx_msg int OnCreate(LPCREATESTRUCT createStruct);
    afx_msg void OnClose();
    afx_msg void OnTimeOfDay();
    afx_msg void OnViewWorldTool();
    afx_msg void OnUpdateViewWorldTool(CCmdUI* cmdUI);
    afx_msg void OnViewProjectSettings();
    afx_msg void OnUpdateViewProjectSettings(CCmdUI* cmdUI);
    afx_msg void OnUpdateTimeOfDay(CCmdUI* cmdUI);
    afx_msg void OnListSpells();
    afx_msg LRESULT OnDatabaseStartup(WPARAM, LPARAM);
    afx_msg LRESULT OnDatabaseTested(WPARAM, LPARAM result);
    DECLARE_MESSAGE_MAP()

    private:
    void SavePlacement();
    void UpdateSpawnTool(bool up);
    void UpdateChunkTool(int32_t tool);
    void UpdatePathingTool(bool up);
    void UpdateDoodadsTool(bool up);
    void ShowTimeOfDayMenu(const CPoint& screen);

    CImageList m_icons;
    CStatusBar m_statusBar;
    CWowEditToolBar m_mainToolBar;
    CWowEditToolBar m_toolsToolBar;
    CWowEditToolBar m_displayToolBar;
    CTerrainDlg m_terrainDlg;
    CChunkToolDlg m_chunkDlg;
    CWorldDlg m_worldDlg;
    CSpawnToolDlg m_spawnDlg;
    CPathingDlg m_pathingDlg;
    CDoodadsDlg m_doodadsDlg;
    CProjectSettingsDlg m_projectSettingsDlg;
    CDistanceBar m_distanceBar;

    ULONGLONG m_fpsStart;
    uint32_t m_fpsFrames;
};

#endif
