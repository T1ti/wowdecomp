#include "StdAfx.h"
#include "MainFrm.h"
#include "WowEditApp.h"
#include "WowEdit/Source/App/WowEditEngine.h"

// See MainFrm.h.

static const TCHAR* const BAR_STATE_SECTION = _T("WowEdit Bars");
static const TCHAR* const PLACEMENT_SECTION = _T("WowEdit Window");
static const TCHAR* const PLACEMENT_KEY = _T("Placement");

static const UINT s_indicators[] = {
    ID_SEPARATOR,
};

IMPLEMENT_DYNCREATE(CMainFrame, CFrameWnd)

BEGIN_MESSAGE_MAP(CMainFrame, CFrameWnd)
    ON_WM_CREATE()
    ON_WM_CLOSE()
    ON_COMMAND_EX(ID_VIEW_VIEW_BAR, &CFrameWnd::OnBarCheck)
    ON_UPDATE_COMMAND_UI(ID_VIEW_VIEW_BAR, &CFrameWnd::OnUpdateControlBarMenu)
    ON_COMMAND_EX(ID_VIEW_TOOL_PALETTE, &CFrameWnd::OnBarCheck)
    ON_UPDATE_COMMAND_UI(ID_VIEW_TOOL_PALETTE, &CFrameWnd::OnUpdateControlBarMenu)
    ON_COMMAND_EX(ID_VIEW_DISTANCE_BAR, &CFrameWnd::OnBarCheck)
    ON_UPDATE_COMMAND_UI(ID_VIEW_DISTANCE_BAR, &CFrameWnd::OnUpdateControlBarMenu)
END_MESSAGE_MAP()

CMainFrame::CMainFrame() {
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

    if (!this->m_statusBar.Create(this) || !this->m_statusBar.SetIndicators(s_indicators, sizeof(s_indicators) / sizeof(s_indicators[0]))) {
        return -1;
    }

    const DWORD barStyle = CBRS_TOOLTIPS | CBRS_FLYBY | CBRS_SIZE_FIXED;

    if (!this->m_viewBar.Create(this, IDD_VIEW_BAR, CBRS_BOTTOM | barStyle, ID_VIEW_VIEW_BAR) ||
        !this->m_toolPalette.Create(this, IDD_TOOL_PALETTE, CBRS_RIGHT | barStyle, ID_VIEW_TOOL_PALETTE) ||
        !this->m_distanceBar.Create(this, IDD_DISTANCE_BAR, CBRS_RIGHT | barStyle, ID_VIEW_DISTANCE_BAR)) {
        return -1;
    }

    this->m_viewBar.SetWindowText(_T("View"));
    this->m_toolPalette.SetWindowText(_T("Tool Palette"));
    this->m_distanceBar.SetWindowText(_T("Render Distance"));
    this->m_toolPalette.Initialize();
    this->m_distanceBar.Initialize();

    this->EnableDocking(CBRS_ALIGN_ANY);
    this->m_viewBar.EnableDocking(CBRS_ALIGN_TOP | CBRS_ALIGN_BOTTOM);
    this->m_toolPalette.EnableDocking(CBRS_ALIGN_LEFT | CBRS_ALIGN_RIGHT);
    this->m_distanceBar.EnableDocking(CBRS_ALIGN_LEFT | CBRS_ALIGN_RIGHT);
    this->DockControlBar(&this->m_viewBar, AFX_IDW_DOCKBAR_BOTTOM);
    this->DockControlBar(&this->m_toolPalette, AFX_IDW_DOCKBAR_RIGHT);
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
