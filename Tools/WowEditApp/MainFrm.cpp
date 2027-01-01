#include "StdAfx.h"
#include "MainFrm.h"
#include <cstdio>
#include "WowEditApp.h"
#include "WowEditDoc.h"
#include "DatabaseDlgs.h"
#include "DbTables.h"
#include "WowEdit/Source/App/WowEditEngine.h"
#include "WowEdit/Source/App/WowEditSettings.h"
#include "WowEdit/Source/App/WowEditSession.h"
#include "WowEdit/Source/WowEditTerrain.h"

// See MainFrm.h.

static const TCHAR* const BAR_STATE_SECTION = _T("WowEdit Bars");
static const TCHAR* const PLACEMENT_SECTION = _T("WowEdit Window");
static const TCHAR* const PLACEMENT_KEY = _T("Placement");

static const int TOOLBAR_ICON_SIZE = 32;

static const UINT s_indicators[] = {
    ID_SEPARATOR,
    ID_INDICATOR_FPS,
    ID_INDICATOR_NUM,
};

// ---- The toolbars, as WoWEdit's of Data 4.0.0 (2010). The icons are res/ToolbarIcons.png's, by their index (32 to a
// row; res/README.md): where the sheet has no icon for a WoWEdit button, a placeholder stands in (noted). The
// buttons this editor does not have yet are there, disabled (ID_PENDING_*).

#define BUTTON(id, image) { id, image, 0 }
#define TOGGLE(id, image) { id, image, TBBS_CHECKBOX }
#define SEPARATOR { 0, 0, 0 }

static const WowEditToolButton s_mainButtons[] = {
    BUTTON(ID_VIEW_WORLD_TOOL, 0),
    BUTTON(ID_PENDING_MINIMAP_VIEW, 1),
    SEPARATOR,
    TOGGLE(ID_VIEW_SPAWN_TOOL, 4),
    BUTTON(ID_LIST_SPELLS, 6),
    BUTTON(ID_PENDING_UNKNOWN1, 39),    // A blue face; placeholder icon.
    BUTTON(ID_PENDING_QUESTS, 7),
    BUTTON(ID_PENDING_UNKNOWN2, 8),
    SEPARATOR,
    BUTTON(ID_PENDING_LIGHTING, 10),
    BUTTON(ID_VIEW_TIME_OF_DAY, 13),
    SEPARATOR,
    BUTTON(ID_PENDING_UNKNOWN3, 11),
    SEPARATOR,
    BUTTON(ID_PENDING_UNKNOWN4, 50),
    BUTTON(ID_PENDING_MISC, 12),
    BUTTON(ID_PENDING_ZONE_MUSIC, 44),
    BUTTON(ID_PENDING_FLIGHT_PATHS, 16),
    TOGGLE(ID_TOOL_PATHING, 91),        // A map with paths: the Pathing Tool (port's meaning; icon from WoWEdit 1.9.0).
    BUTTON(ID_PENDING_UNKNOWN6, 92),    // A download arrow over the ground (icon from WoWEdit 1.9.0), not identified.
};

static const WowEditToolButton s_toolsButtons[] = {
    BUTTON(ID_TOOL_NONE, 20),
    TOGGLE(ID_TOOL_LOCATION_INFO, 22),
    SEPARATOR,
    TOGGLE(ID_TOOL_BRUSH, 24),
    BUTTON(ID_PENDING_GRADE, 25),
    BUTTON(ID_PENDING_TERRAIN_COPY, 26),
    BUTTON(ID_PENDING_TERRAIN_PASTE, 27),
    TOGGLE(ID_TOOL_HOLES, 28),
    TOGGLE(ID_TOOL_IMPASSABLE, 29),
    SEPARATOR,
    BUTTON(ID_PENDING_TEXTURE_TOOLS, 32),
    BUTTON(ID_PENDING_LAYER_ALPHAS, 33),
    BUTTON(ID_PENDING_SHOW_LAYERS, 34),
    BUTTON(ID_PENDING_MULTIPLE_CHUNKS, 35),
    BUTTON(ID_PENDING_GROUND_EFFECTS, 37),
    TOGGLE(ID_TOOL_FLIGHT_BOUNDS, 38),
    SEPARATOR,
    TOGGLE(ID_TOOL_DOODADS, 41),        // The crate: the Doodads tool (port's meaning; was the TEST doodad preview).
    BUTTON(ID_PENDING_UNKNOWN7, 41),    // A second crate.
    SEPARATOR,
    TOGGLE(ID_TOOL_AREA_PAINT, 42),
    BUTTON(ID_PENDING_SOUND_POINTS, 44),
    BUTTON(ID_PENDING_LIGHTS, 46),
    BUTTON(ID_PENDING_UNKNOWN8, 48),
    BUTTON(ID_PENDING_LIQUIDS, 49),
};

// The view toggles. The keyboard pair's second button is this editor's AZERTY toggle; the view toggles WoWEdit's bar
// does not have (area IDs, particulates, normals, WMO collision, markers) are in View > Display only. Game view is
// this editor's own button, with the camera icon; WoWEdit's first button, the green eye, is See-Through WMOs.
static const WowEditToolButton s_displayButtons[] = {
    TOGGLE(ID_VIEW_GAME, 71),
    TOGGLE(ID_VIEW_SEE_THROUGH_WMOS, 51),
    SEPARATOR,
    BUTTON(ID_PENDING_UNKNOWN9, 52),
    TOGGLE(ID_VIEW_AZERTY, 53),
    SEPARATOR,
    TOGGLE(ID_VIEW_GRID, 54),
    TOGGLE(ID_VIEW_LAYER_COUNT, 56),
    TOGGLE(ID_VIEW_FOG, 59),
    TOGGLE(ID_VIEW_DOODADS, 61),
    TOGGLE(ID_VIEW_WMOS, 62),
    TOGGLE(ID_VIEW_COLLISION, 63),      // Of WoWEdit's later versions (2014 on).
    BUTTON(ID_PENDING_COMPASS, 64),
    TOGGLE(ID_VIEW_SHADOWS, 11),
    TOGGLE(ID_VIEW_SUN, 10),
    TOGGLE(ID_VIEW_WATER, 67),
    BUTTON(ID_PENDING_UNKNOWN10, 57),   // A green square; placeholder icon.
    BUTTON(ID_PENDING_SEA_LEVEL, 68),
    TOGGLE(ID_VIEW_DEATH_PLANE, 76),
    BUTTON(ID_PENDING_UNKNOWN11, 39),   // A blue grid; placeholder icon.
    TOGGLE(ID_VIEW_SLOPES, 77),
    TOGGLE(ID_VIEW_SKY, 78),
    TOGGLE(ID_VIEW_WIREFRAME, 79),
    TOGGLE(ID_VIEW_DOODAD_WIREFRAME, 80),
    BUTTON(ID_PENDING_UNKNOWN12, 81),
    BUTTON(ID_PENDING_CREATURE_DISPLAY, 4),
    TOGGLE(ID_VIEW_TAXI_PATHS, 17),
    TOGGLE(ID_VIEW_ANIMATIONS, 82),
    BUTTON(ID_PENDING_IDLE, 83),
    TOGGLE(ID_VIEW_TERRAIN, 24),
    TOGGLE(ID_VIEW_PATHING, 86),
    TOGGLE(ID_VIEW_DETAIL_DOODADS, 87),
    TOGGLE(ID_VIEW_SPECULAR, 88),
    BUTTON(ID_PENDING_UNKNOWN13, 89),
    BUTTON(ID_PENDING_UNKNOWN14, 90),
};

#undef BUTTON
#undef TOGGLE
#undef SEPARATOR

#define COUNT(array) static_cast<int>(sizeof(array) / sizeof(array[0]))

IMPLEMENT_DYNCREATE(CMainFrame, CFrameWnd)

BEGIN_MESSAGE_MAP(CMainFrame, CFrameWnd)
    ON_WM_CREATE()
    ON_WM_CLOSE()
    ON_COMMAND_EX(ID_VIEW_TOOLS_TOOLBAR, &CFrameWnd::OnBarCheck)
    ON_UPDATE_COMMAND_UI(ID_VIEW_TOOLS_TOOLBAR, &CFrameWnd::OnUpdateControlBarMenu)
    ON_COMMAND_EX(ID_VIEW_DISPLAY_TOOLBAR, &CFrameWnd::OnBarCheck)
    ON_UPDATE_COMMAND_UI(ID_VIEW_DISPLAY_TOOLBAR, &CFrameWnd::OnUpdateControlBarMenu)
    ON_COMMAND_EX(ID_VIEW_DISTANCE_BAR, &CFrameWnd::OnBarCheck)
    ON_UPDATE_COMMAND_UI(ID_VIEW_DISTANCE_BAR, &CFrameWnd::OnUpdateControlBarMenu)
    ON_COMMAND(ID_VIEW_WORLD_TOOL, &CMainFrame::OnViewWorldTool)
    ON_UPDATE_COMMAND_UI(ID_VIEW_WORLD_TOOL, &CMainFrame::OnUpdateViewWorldTool)
    ON_COMMAND(ID_VIEW_PROJECT_SETTINGS, &CMainFrame::OnViewProjectSettings)
    ON_UPDATE_COMMAND_UI(ID_VIEW_PROJECT_SETTINGS, &CMainFrame::OnUpdateViewProjectSettings)
    ON_MESSAGE(WM_WOWEDIT_DATABASE_STARTUP, &CMainFrame::OnDatabaseStartup)
    ON_MESSAGE(WM_WOWEDIT_DATABASE_TEST, &CMainFrame::OnDatabaseTested)
    ON_COMMAND(ID_VIEW_TIME_OF_DAY, &CMainFrame::OnTimeOfDay)
    ON_COMMAND(ID_LIST_SPELLS, &CMainFrame::OnListSpells)
    ON_UPDATE_COMMAND_UI(ID_VIEW_TIME_OF_DAY, &CMainFrame::OnUpdateTimeOfDay)
END_MESSAGE_MAP()

CMainFrame::CMainFrame() {
    this->m_fpsStart = 0;
    this->m_fpsFrames = 0;
}

BOOL CMainFrame::PreCreateWindow(CREATESTRUCT& cs) {
    if (!CFrameWnd::PreCreateWindow(cs)) {
        return FALSE;
    }

    // WoWEdit's title order, the application then the project: "World Of Warcraft Editor - Data 4.0.0" (MFC puts the
    // document first under the Windows shell).
    cs.style &= ~FWS_PREFIXTITLE;

    // Until a placement is saved: 1600 x 900, centered.
    cs.cx = 1600;
    cs.cy = 900;
    cs.x = (GetSystemMetrics(SM_CXSCREEN) - cs.cx) / 2;
    cs.y = (GetSystemMetrics(SM_CYSCREEN) - cs.cy) / 2;
    return TRUE;
}

int CMainFrame::OnCreate(LPCREATESTRUCT createStruct) {
    if (CFrameWnd::OnCreate(createStruct) == -1) {
        return -1;
    }

    if (!LoadToolbarIcons(this->m_icons, TOOLBAR_ICON_SIZE)) {
        return -1;
    }

    if (!this->m_statusBar.Create(this) || !this->m_statusBar.SetIndicators(s_indicators, COUNT(s_indicators))) {
        return -1;
    }

    this->EnableDocking(CBRS_ALIGN_ANY);

    if (!this->m_mainToolBar.Create(this, AFX_IDW_TOOLBAR, CBRS_TOP, _T("Main"), this->m_icons, s_mainButtons, COUNT(s_mainButtons)) ||
        !this->m_toolsToolBar.Create(this, ID_VIEW_TOOLS_TOOLBAR, CBRS_LEFT, _T("Tools"), this->m_icons, s_toolsButtons, COUNT(s_toolsButtons)) ||
        !this->m_displayToolBar.Create(this, ID_VIEW_DISPLAY_TOOLBAR, CBRS_BOTTOM, _T("Display"), this->m_icons, s_displayButtons, COUNT(s_displayButtons))) {
        return -1;
    }

    const DWORD barStyle = CBRS_TOOLTIPS | CBRS_FLYBY | CBRS_SIZE_FIXED;

    if (!this->m_distanceBar.Create(this, IDD_DISTANCE_BAR, CBRS_RIGHT | barStyle, ID_VIEW_DISTANCE_BAR)) {
        return -1;
    }

    this->m_distanceBar.SetWindowText(_T("Render Distance"));
    this->m_distanceBar.Initialize();
    this->m_distanceBar.EnableDocking(CBRS_ALIGN_LEFT | CBRS_ALIGN_RIGHT);

    this->DockControlBar(&this->m_mainToolBar, AFX_IDW_DOCKBAR_TOP);
    this->DockControlBar(&this->m_toolsToolBar, AFX_IDW_DOCKBAR_LEFT);
    this->DockControlBar(&this->m_displayToolBar, AFX_IDW_DOCKBAR_BOTTOM);
    this->DockControlBar(&this->m_distanceBar, AFX_IDW_DOCKBAR_RIGHT);
    this->ShowControlBar(&this->m_distanceBar, FALSE, FALSE);

    // A saved layout, unless it names a control bar this frame does not have (written by another set of bars).
    CDockState state;
    state.LoadState(BAR_STATE_SECTION);
    bool known = state.m_arrBarInfo.GetSize() != 0;

    for (INT_PTR i = 0; i < state.m_arrBarInfo.GetSize(); i++) {
        const UINT id = static_cast<CControlBarInfo*>(state.m_arrBarInfo[i])->m_nBarID;
        const bool dockBar = id >= AFX_IDW_DOCKBAR_TOP && id <= AFX_IDW_DOCKBAR_FLOAT;

        if (id >= AFX_IDW_CONTROLBAR_FIRST && id <= AFX_IDW_CONTROLBAR_LAST && !dockBar && !this->GetControlBar(id)) {
            known = false;
        }
    }

    if (known) {
        this->SetDockState(state);
    }

    return 0;
}

void CMainFrame::RestorePlacement(int showCommand) {
    WINDOWPLACEMENT* placement = nullptr;
    UINT size = 0;

    if (AfxGetApp()->GetProfileBinary(PLACEMENT_SECTION, PLACEMENT_KEY, reinterpret_cast<LPBYTE*>(&placement), &size) && size == sizeof(WINDOWPLACEMENT)) {
        placement->length = sizeof(WINDOWPLACEMENT);

        if (placement->showCmd == SW_SHOWMINIMIZED) {
            placement->showCmd = SW_SHOWNORMAL;
        }

        this->SetWindowPlacement(placement);
    } else {
        this->ShowWindow(showCommand);
    }

    delete[] reinterpret_cast<BYTE*>(placement);
}

void CMainFrame::SavePlacement() {
    WINDOWPLACEMENT placement = { sizeof(placement) };

    if (this->GetWindowPlacement(&placement)) {
        AfxGetApp()->WriteProfileBinary(PLACEMENT_SECTION, PLACEMENT_KEY, reinterpret_cast<LPBYTE>(&placement), sizeof(placement));
    }

    this->SaveBarState(BAR_STATE_SECTION);
}

// The close box, File > Exit, or a close the engine got: ask to save, then close the engine at the end of its frame.
// CWowEditApp::Run destroys the frame once the engine has shut down.
void CMainFrame::OnClose() {
    CDocument* document = this->GetActiveDocument();

    if (document && !document->SaveModified()) {
        return;
    }

    this->SavePlacement();

    if (theApp.IsEngineRunning()) {
        WowEditEngineClose();
        return;
    }

    CFrameWnd::OnClose();
}

// Once per engine frame: the Terrain window is out while the terrain tools are, the Spawn Tool while it is up.
void CMainFrame::UpdateToolWindows() {
    if (this->m_worldDlg.GetSafeHwnd() && this->m_worldDlg.IsWindowVisible()) {
        this->m_worldDlg.Refresh();
    }

    if (this->m_projectSettingsDlg.GetSafeHwnd() && this->m_projectSettingsDlg.IsWindowVisible()) {
        this->m_projectSettingsDlg.Refresh();
    }

    CWowEditDoc* document = theApp.GetDocument();
    const bool session = document && document->GetSession();
    this->UpdateSpawnTool(session && document->GetSpawnTool().IsUp());
    this->UpdatePathingTool(session && document->GetPathingTool().IsUp());
    this->UpdateDoodadsTool(session && document->GetDoodadsTool().IsUp());

    this->UpdateChunkTool(session ? WowEditTerrainGetChunkTool() : WOWEDITCHUNKTOOL_NONE);

    const bool checked = session && document->GetTerrainTool().IsUp();

    if (!this->m_terrainDlg.GetSafeHwnd() && (!checked || !this->m_terrainDlg.Create(this))) {
        return;
    }

    if (checked != (this->m_terrainDlg.IsWindowVisible() != FALSE)) {
        if (checked) {
            this->m_terrainDlg.Place();
        }

        this->m_terrainDlg.ShowWindow(checked ? SW_SHOWNOACTIVATE : SW_HIDE);
    }

    if (checked) {
        this->m_terrainDlg.Refresh();
    }
}

// ---- The Holes and Impassable Terrain window (ChunkToolDlg.h), out while one of the two tools is up

void CMainFrame::UpdateChunkTool(int32_t tool) {
    const bool up = tool != WOWEDITCHUNKTOOL_NONE;

    if (!this->m_chunkDlg.GetSafeHwnd() && (!up || !this->m_chunkDlg.Create(this))) {
        return;
    }

    if (up) {
        this->m_chunkDlg.SetTool(tool);
    }

    if (up != (this->m_chunkDlg.IsWindowVisible() != FALSE)) {
        if (up) {
            this->m_chunkDlg.Place();
        }

        this->m_chunkDlg.ShowWindow(up ? SW_SHOWNOACTIVATE : SW_HIDE);
    }

    if (up) {
        this->m_chunkDlg.Refresh();
    }
}

// ---- The Pathing Tool window (PathingDlg.h), out while its tool is up (CPathingTool)

void CMainFrame::UpdatePathingTool(bool up) {
    if (!this->m_pathingDlg.GetSafeHwnd() && (!up || !this->m_pathingDlg.Create(this))) {
        return;
    }

    if (up != (this->m_pathingDlg.IsWindowVisible() != FALSE)) {
        if (up) {
            this->m_pathingDlg.Place();
        }

        this->m_pathingDlg.ShowWindow(up ? SW_SHOWNOACTIVATE : SW_HIDE);
    }

    if (up) {
        this->m_pathingDlg.Refresh();
    }
}

// ---- The Doodads tool window (DoodadsDlg.h), out while its tool is up (CDoodadsTool)

void CMainFrame::UpdateDoodadsTool(bool up) {
    if (!this->m_doodadsDlg.GetSafeHwnd() && (!up || !this->m_doodadsDlg.Create(this))) {
        return;
    }

    if (up != (this->m_doodadsDlg.IsWindowVisible() != FALSE)) {
        if (up) {
            this->m_doodadsDlg.Place();
        }

        this->m_doodadsDlg.ShowWindow(up ? SW_SHOWNOACTIVATE : SW_HIDE);

        // Put down: the status bar back to its idle message.
        if (!up) {
            this->SetMessageText(AFX_IDS_IDLEMESSAGE);
        }
    }

    if (up) {
        this->m_doodadsDlg.Refresh();
    }
}

// ---- The World window: Project > World Tool (Ctrl+O), the first button of the main toolbar

void CMainFrame::OnViewWorldTool() {
    if (!this->m_worldDlg.GetSafeHwnd() && !this->m_worldDlg.Create(this)) {
        return;
    }

    if (this->m_worldDlg.IsWindowVisible()) {
        this->m_worldDlg.ShowWindow(SW_HIDE);
        return;
    }

    this->m_worldDlg.Place();
    this->m_worldDlg.Refresh();
    this->m_worldDlg.ShowWindow(SW_SHOW);
}

void CMainFrame::OnUpdateViewWorldTool(CCmdUI* cmdUI) {
    CWowEditDoc* document = theApp.GetDocument();
    cmdUI->Enable(document && document->GetSession());
    cmdUI->SetCheck(this->m_worldDlg.GetSafeHwnd() && this->m_worldDlg.IsWindowVisible());
}

// ---- The Spawn Tool: Spawning > Spawn Tool, the main toolbar's third button (CSpawnTool)

// Out, in front, when the tool is picked up; put away when it is put down (another tool picked up, Esc).
void CMainFrame::UpdateSpawnTool(bool up) {
    if (!this->m_spawnDlg.GetSafeHwnd() && (!up || !this->m_spawnDlg.Create(this))) {
        return;
    }

    if (up != (this->m_spawnDlg.IsWindowVisible() != FALSE)) {
        if (up) {
            this->m_spawnDlg.Place();
        }

        this->m_spawnDlg.ShowWindow(up ? SW_SHOW : SW_HIDE);
    }

    if (up) {
        this->m_spawnDlg.Refresh();
    }
}

// ---- The Project Settings window: Project > Project Settings

void CMainFrame::OnViewProjectSettings() {
    if (!this->m_projectSettingsDlg.GetSafeHwnd() && !this->m_projectSettingsDlg.Create(this)) {
        return;
    }

    if (this->m_projectSettingsDlg.IsWindowVisible()) {
        this->m_projectSettingsDlg.ShowWindow(SW_HIDE);
        return;
    }

    this->m_projectSettingsDlg.Place();
    this->m_projectSettingsDlg.Refresh();
    this->m_projectSettingsDlg.ShowWindow(SW_SHOW);
}

void CMainFrame::ShowDatabaseSettings() {
    if (!this->m_projectSettingsDlg.GetSafeHwnd() && !this->m_projectSettingsDlg.Create(this)) {
        return;
    }

    this->m_projectSettingsDlg.Place();
    this->m_projectSettingsDlg.Refresh();
    this->m_projectSettingsDlg.ShowDatabasePage();
    this->m_projectSettingsDlg.ShowWindow(SW_SHOW);
    this->m_projectSettingsDlg.SetForegroundWindow();
}

// Once the first session is up (CWowEditApp::OnSessionCreated): the first start asks where the data tables come
// from; with the databases, their connection is checked (on a worker thread: OnDatabaseTested).
LRESULT CMainFrame::OnDatabaseStartup(WPARAM, LPARAM) {
    switch (WowEditGetDataSource()) {
    case WOWEDITDATASOURCE_UNSET: {
        CDatabaseSetupDlg setup(this);
        setup.DoModal();

        if (setup.GetResult() == CDatabaseSetupDlg::RESULT_DATABASES) {
            WowEditSetDataSource(WOWEDITDATASOURCE_DATABASE);
            this->ShowDatabaseSettings();
        } else if (setup.GetResult() == CDatabaseSetupDlg::RESULT_FILES) {
            WowEditSetDataSource(WOWEDITDATASOURCE_FILES);
        }

        break;
    }
    case WOWEDITDATASOURCE_DATABASE:
        WowEditTestDatabase(WOWEDITDATABASE_DBC, this->GetSafeHwnd());
        break;
    default:
        break;
    }

    return 0;
}

LRESULT CMainFrame::OnDatabaseTested(WPARAM, LPARAM result) {
    DatabaseTestResult* test = reinterpret_cast<DatabaseTestResult*>(result);

    if (test->ok && test->ready) {
        this->SetMessageText(Utf8ToCString("DBC database: " + test->text));
    } else if (test->ok) {
        // Reachable, but empty, incomplete or made by older definitions: the import is the next step.
        const CString message = _T("The DBC database needs an import:\n\n") + Utf8ToCString(test->text)
            + _T("\n\nOpen Project Settings > Database?");

        if (this->MessageBox(message, _T("WowEdit"), MB_YESNO | MB_ICONINFORMATION) == IDYES) {
            this->ShowDatabaseSettings();
        }
    } else {
        const CString message = _T("The DBC database cannot be reached:\n\n") + Utf8ToCString(test->text)
            + _T("\n\nOpen Project Settings > Database?");

        if (this->MessageBox(message, _T("WowEdit"), MB_YESNO | MB_ICONWARNING) == IDYES) {
            this->ShowDatabaseSettings();
        }
    }

    delete test;
    return 0;
}

// ---- The data tables' list windows (DbListDlg.h)

void CMainFrame::OnListSpells() {
    WowEditShowList(this, WOWEDITDATABASE_DBC, "Spell");
}

void CMainFrame::OnUpdateViewProjectSettings(CCmdUI* cmdUI) {
    CWowEditDoc* document = theApp.GetDocument();
    cmdUI->Enable(document && document->GetSession());
    cmdUI->SetCheck(this->m_projectSettingsDlg.GetSafeHwnd() && this->m_projectSettingsDlg.IsWindowVisible());
}

void CMainFrame::CountFrame() {
    const ULONGLONG now = GetTickCount64();
    this->m_fpsFrames++;

    if (!this->m_fpsStart) {
        this->m_fpsStart = now;
        return;
    }

    const ULONGLONG elapsed = now - this->m_fpsStart;

    if (elapsed >= 1000) {
        TCHAR text[32];
        _stprintf_s(text, _T("FPS: %.1f"), this->m_fpsFrames * 1000.0 / static_cast<double>(elapsed));
        this->m_statusBar.SetPaneText(1, text);
        this->m_fpsStart = now;
        this->m_fpsFrames = 0;
    }
}

// ---- Time of day: a button on the main toolbar that drops the same commands as View > Time of Day. A plain button:
// CToolBar sizes the bar from the button size alone, so a drop-down button's arrow would push the last button out.

void CMainFrame::ShowTimeOfDayMenu(const CPoint& screen) {
    CMenu menu;

    if (!menu.CreatePopupMenu()) {
        return;
    }

    menu.AppendMenu(MF_STRING, ID_TIME_DAWN, _T("&Dawn (6:00)"));
    menu.AppendMenu(MF_STRING, ID_TIME_NOON, _T("&Noon (12:00)"));
    menu.AppendMenu(MF_STRING, ID_TIME_DUSK, _T("D&usk (19:00)"));
    menu.AppendMenu(MF_STRING, ID_TIME_MIDNIGHT, _T("&Midnight (0:00)"));

    // The frame updates the items' states (OnInitMenuPopup) and routes the choice to the document.
    menu.TrackPopupMenu(TPM_LEFTALIGN | TPM_TOPALIGN | TPM_LEFTBUTTON, screen.x, screen.y, this);
}

void CMainFrame::OnTimeOfDay() {
    // Under the button when clicked from the toolbar, else at the cursor.
    CPoint at;
    GetCursorPos(&at);
    const int index = this->m_mainToolBar.CommandToIndex(ID_VIEW_TIME_OF_DAY);

    if (index >= 0 && this->m_mainToolBar.IsWindowVisible()) {
        CRect button;
        this->m_mainToolBar.GetItemRect(index, &button);
        this->m_mainToolBar.ClientToScreen(&button);

        if (button.PtInRect(at)) {
            at = CPoint(button.left, button.bottom);
        }
    }

    this->ShowTimeOfDayMenu(at);
}

void CMainFrame::OnUpdateTimeOfDay(CCmdUI* cmdUI) {
    CWowEditDoc* document = theApp.GetDocument();
    cmdUI->Enable(document && document->GetSession());
}
