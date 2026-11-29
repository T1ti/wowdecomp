#include "StdAfx.h"
#include "MainFrm.h"
#include <cstdio>
#include "WowEditApp.h"
#include "WowEditDoc.h"
#include "WowEdit/Source/App/WowEditEngine.h"
#include "WowEdit/Source/App/WowEditSession.h"

// See MainFrm.h.

static const TCHAR* const BAR_STATE_SECTION = _T("WowEdit Bars");
static const TCHAR* const PLACEMENT_SECTION = _T("WowEdit Window");
static const TCHAR* const PLACEMENT_KEY = _T("Placement");

static const int TOOLBAR_ICON_SIZE = 32;

static const UINT s_indicators[] = {
    ID_SEPARATOR,
    ID_INDICATOR_FPS,
};

// ---- The toolbars, after WoWEdit's of the Wrath of the Lich King era (the icons: res/README.md). The buttons this
// editor does not have yet are there, disabled (ID_PENDING_*).

#define BUTTON(id, key) { id, WowEditIcon(key), 0 }
#define TOGGLE(id, key) { id, WowEditIcon(key), TBBS_CHECKBOX }
#define SEPARATOR { 0, 0, 0 }

static const WowEditToolButton s_mainButtons[] = {
    BUTTON(ID_FILE_OPEN_MAP, 1),
    BUTTON(ID_PENDING_GOTO, 2),
    SEPARATOR,
    BUTTON(ID_PENDING_CREATURES, 5),
    BUTTON(ID_PENDING_TEXT, 7),
    BUTTON(ID_PENDING_OBJECT_INFO, 8),
    BUTTON(ID_PENDING_SPELL_VISUALS, 9),
    SEPARATOR,
    BUTTON(ID_PENDING_LIGHTING, 11),
    { ID_VIEW_TIME_OF_DAY, WowEditIcon(14), BTNS_WHOLEDROPDOWN },
    SEPARATOR,
    BUTTON(ID_PENDING_MODEL_VIEWER, 12),
    SEPARATOR,
    BUTTON(ID_PENDING_MISC, 13),
    BUTTON(ID_PENDING_ZONE_MUSIC, 44),
    BUTTON(ID_PENDING_PATHS, 17),
    BUTTON(ID_PENDING_WEATHER, 10),
};

static const WowEditToolButton s_toolsButtons[] = {
    BUTTON(ID_TOOL_NONE, 21),
    BUTTON(ID_PENDING_SELECT, 23),
    SEPARATOR,
    TOGGLE(ID_TOOL_BRUSH, 25),
    BUTTON(ID_PENDING_FLATTEN, 26),
    BUTTON(ID_EDIT_COPY, 27),
    BUTTON(ID_EDIT_PASTE, 28),
    BUTTON(ID_EDIT_CUT, 29),
    BUTTON(ID_PENDING_IMPASSABLE, 30),
    SEPARATOR,
    BUTTON(ID_PENDING_TEXTURE_PAINT, 97),
    BUTTON(ID_PENDING_LAYERS, 33),
    BUTTON(ID_PENDING_LAYER_VIEW, 34),
    BUTTON(ID_PENDING_HOLES, 35),
    BUTTON(ID_PENDING_GROUND_CLUTTER, 37),
    BUTTON(ID_PENDING_TAXI, 38),
    SEPARATOR,
    BUTTON(ID_PENDING_DOODADS, 41),
    BUTTON(ID_PENDING_WMOS, 61),
    TOGGLE(ID_TOOL_AREA_PAINT, 43),
    BUTTON(ID_PENDING_SOUND_EMITTERS, 44),
    BUTTON(ID_PENDING_LIGHTS, 46),
    BUTTON(ID_PENDING_CONDITIONS, 48),
    BUTTON(ID_PENDING_LIQUIDS, 49),
};

// The display toggles, in the order of WoWEdit's bottom toolbar (grid, layer count, fog, doodads, WMOs, compass,
// shadows, sunlight, water, sea level, death plane, impathable, sky, wireframe, doodads wireframe, animations,
// terrain, pathing), with this editor's own toggles beside their kin.
static const WowEditToolButton s_displayButtons[] = {
    TOGGLE(ID_VIEW_GAME, 51),
    SEPARATOR,
    BUTTON(ID_PENDING_CAMERA_KEYS, 52),
    TOGGLE(ID_VIEW_AZERTY, 53),
    SEPARATOR,
    TOGGLE(ID_VIEW_GRID, 54),
    TOGGLE(ID_VIEW_AREAS, 71),
    BUTTON(ID_PENDING_LAYER_COUNT, 56),
    TOGGLE(ID_VIEW_FOG, 59),
    TOGGLE(ID_VIEW_DETAIL_DOODADS, 60),
    TOGGLE(ID_VIEW_DOODADS, 61),
    TOGGLE(ID_VIEW_WMOS, 62),
    BUTTON(ID_PENDING_COMPASS, 63),
    TOGGLE(ID_VIEW_SHADOWS, 12),
    BUTTON(ID_PENDING_SUNLIGHT, 11),
    TOGGLE(ID_VIEW_PARTICULATES, 65),
    TOGGLE(ID_VIEW_WATER, 73),
    BUTTON(ID_PENDING_SEA_LEVEL, 67),
    BUTTON(ID_PENDING_DEATH_PLANE, 75),
    TOGGLE(ID_VIEW_SLOPES, 76),
    TOGGLE(ID_VIEW_SKY, 77),
    TOGGLE(ID_VIEW_WIREFRAME, 78),
    BUTTON(ID_PENDING_DOODAD_WIREFRAME, 79),
    TOGGLE(ID_VIEW_NORMALS, 57),
    TOGGLE(ID_VIEW_COLLISION, 80),
    TOGGLE(ID_VIEW_MARKERS, 64),
    BUTTON(ID_PENDING_ANIMATIONS, 81),
    TOGGLE(ID_VIEW_TERRAIN, 83),
    BUTTON(ID_PENDING_PATHING, 84),
    SEPARATOR,
    BUTTON(ID_PENDING_UNKNOWN1, 85),
    BUTTON(ID_PENDING_UNKNOWN2, 86),
    BUTTON(ID_PENDING_UNKNOWN3, 87),
    BUTTON(ID_PENDING_UNKNOWN4, 88),
    BUTTON(ID_PENDING_UNKNOWN5, 89),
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
    ON_COMMAND_EX(ID_VIEW_TOOL_PALETTE, &CFrameWnd::OnBarCheck)
    ON_UPDATE_COMMAND_UI(ID_VIEW_TOOL_PALETTE, &CFrameWnd::OnUpdateControlBarMenu)
    ON_COMMAND_EX(ID_VIEW_DISTANCE_BAR, &CFrameWnd::OnBarCheck)
    ON_UPDATE_COMMAND_UI(ID_VIEW_DISTANCE_BAR, &CFrameWnd::OnUpdateControlBarMenu)
    ON_COMMAND(ID_VIEW_TIME_OF_DAY, &CMainFrame::OnTimeOfDay)
    ON_UPDATE_COMMAND_UI(ID_VIEW_TIME_OF_DAY, &CMainFrame::OnUpdateTimeOfDay)
    ON_NOTIFY(TBN_DROPDOWN, AFX_IDW_TOOLBAR, &CMainFrame::OnToolBarDropDown)
END_MESSAGE_MAP()

CMainFrame::CMainFrame() {
    this->m_fpsStart = 0;
    this->m_fpsFrames = 0;
}

BOOL CMainFrame::PreCreateWindow(CREATESTRUCT& cs) {
    if (!CFrameWnd::PreCreateWindow(cs)) {
        return FALSE;
    }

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

    if (!this->m_toolPalette.Create(this, IDD_TOOL_PALETTE, CBRS_RIGHT | barStyle, ID_VIEW_TOOL_PALETTE) ||
        !this->m_distanceBar.Create(this, IDD_DISTANCE_BAR, CBRS_RIGHT | barStyle, ID_VIEW_DISTANCE_BAR)) {
        return -1;
    }

    this->m_toolPalette.SetWindowText(_T("Brush Settings"));
    this->m_distanceBar.SetWindowText(_T("Render Distance"));
    this->m_toolPalette.Initialize();
    this->m_distanceBar.Initialize();
    this->m_toolPalette.EnableDocking(CBRS_ALIGN_LEFT | CBRS_ALIGN_RIGHT);
    this->m_distanceBar.EnableDocking(CBRS_ALIGN_LEFT | CBRS_ALIGN_RIGHT);

    this->DockControlBar(&this->m_mainToolBar, AFX_IDW_DOCKBAR_TOP);
    this->DockControlBar(&this->m_toolsToolBar, AFX_IDW_DOCKBAR_LEFT);
    this->DockControlBar(&this->m_displayToolBar, AFX_IDW_DOCKBAR_BOTTOM);
    this->DockControlBar(&this->m_toolPalette, AFX_IDW_DOCKBAR_RIGHT);
    this->DockControlBar(&this->m_distanceBar, AFX_IDW_DOCKBAR_RIGHT);
    this->ShowControlBar(&this->m_toolPalette, FALSE, FALSE);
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

BOOL CMainFrame::OnCmdMsg(UINT id, int code, void* extra, AFX_CMDHANDLERINFO* handlerInfo) {
    const BOOL handled = CFrameWnd::OnCmdMsg(id, code, extra, handlerInfo);

    // Picking up the terrain brush brings out its settings.
    if (handled && code == CN_COMMAND && !handlerInfo && id == ID_TOOL_BRUSH) {
        CWowEditDoc* document = theApp.GetDocument();
        bool enabled = false;
        bool checked = false;

        if (document && document->GetSession()) {
            document->GetSession()->GetCommandStatus(static_cast<int32_t>(id - ID_WOWEDIT_FIRST), &enabled, &checked);
        }

        if (checked && !this->m_toolPalette.IsVisible()) {
            this->ShowControlBar(&this->m_toolPalette, TRUE, TRUE);
        }
    }

    return handled;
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

// ---- Time of day: a drop-down button on the main toolbar, the same commands as View > Time of Day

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
    CPoint cursor;
    GetCursorPos(&cursor);
    this->ShowTimeOfDayMenu(cursor);
}

void CMainFrame::OnUpdateTimeOfDay(CCmdUI* cmdUI) {
    CWowEditDoc* document = theApp.GetDocument();
    cmdUI->Enable(document && document->GetSession());
}

void CMainFrame::OnToolBarDropDown(NMHDR* header, LRESULT* result) {
    const NMTOOLBAR* toolbar = reinterpret_cast<const NMTOOLBAR*>(header);
    *result = TBDDRET_DEFAULT;

    if (toolbar->iItem != ID_VIEW_TIME_OF_DAY) {
        return;
    }

    CRect button;
    this->m_mainToolBar.GetToolBarCtrl().GetRect(toolbar->iItem, &button);
    this->m_mainToolBar.ClientToScreen(&button);
    this->ShowTimeOfDayMenu(CPoint(button.left, button.bottom));
}
