#include "StdAfx.h"
#include "WowEditApp.h"
#include "MainFrm.h"
#include "WowEditDoc.h"
#include "WowEditView.h"
#include "DatabaseDlgs.h"
#include "WowEdit/Source/App/WowEditEngine.h"
#include "WowEdit/Source/App/WowEditSettings.h"

// See WowEditApp.h.

CWowEditApp theApp;

BEGIN_MESSAGE_MAP(CWowEditApp, CWinApp)
    ON_COMMAND(ID_APP_ABOUT, &CWowEditApp::OnAppAbout)
END_MESSAGE_MAP()

CWowEditApp::CWowEditApp() {
    this->m_engineRunning = false;
}

BOOL CWowEditApp::InitInstance() {
    INITCOMMONCONTROLSEX controls = { sizeof(controls), ICC_WIN95_CLASSES | ICC_BAR_CLASSES | ICC_LISTVIEW_CLASSES };
    InitCommonControlsEx(&controls);
    CWinApp::InitInstance();

    // WowEdit.ini also holds the application's own settings (window placement, control bars).
    WowEditLoadSettings();
    free(const_cast<TCHAR*>(this->m_pszProfileName));
    this->m_pszProfileName = _tcsdup(WowEditGetSettings().m_iniPath);

    this->AddDocTemplate(new CSingleDocTemplate(IDR_MAINFRAME, RUNTIME_CLASS(CWowEditDoc), RUNTIME_CLASS(CMainFrame), RUNTIME_CLASS(CWowEditView)));

    // The engine reads the command line itself (-datadir...), so MFC's is not parsed.
    this->OnFileNew();

    if (!this->m_pMainWnd) {
        return FALSE;
    }

    static_cast<CMainFrame*>(this->m_pMainWnd)->RestorePlacement(this->m_nCmdShow);
    this->m_pMainWnd->UpdateWindow();
    return TRUE;
}

static int RunEngine(void* param) {
    return WowEditEngineRun(*static_cast<const WowEditHost*>(param));
}

// The engine's main loop instead of MFC's, on the engine fiber (WowEditAppMain.cpp): it pumps every window's
// messages, MFC's included.
int CWowEditApp::Run() {
    WowEditHost host = {};
    host.viewWindow = this->GetView()->GetSafeHwnd();
    host.param = this;
    host.sessionCreated = OnSessionCreated;
    host.sessionDestroying = OnSessionDestroying;
    host.preTranslateMessage = OnPreTranslateMessage;
    host.idle = OnEngineIdle;
    host.confirmClose = OnConfirmClose;

    this->m_engineRunning = true;
    const int result = WowEditRunOnEngineFiber(RunEngine, &host);
    this->m_engineRunning = false;

    // The frame asked to save before closing the engine (CMainFrame::OnClose).
    if (this->m_pMainWnd) {
        this->m_pMainWnd->DestroyWindow();
    }

    this->ExitInstance();
    return result;
}

CWowEditDoc* CWowEditApp::GetDocument() {
    CFrameWnd* frame = static_cast<CFrameWnd*>(this->m_pMainWnd);
    return frame ? static_cast<CWowEditDoc*>(frame->GetActiveDocument()) : nullptr;
}

CWowEditView* CWowEditApp::GetView() {
    CFrameWnd* frame = static_cast<CFrameWnd*>(this->m_pMainWnd);
    return frame ? static_cast<CWowEditView*>(frame->GetActiveView()) : nullptr;
}

bool CWowEditApp::IsEngineRunning() const {
    return this->m_engineRunning;
}

void CWowEditApp::OnSessionCreated(CWowEditSession& session, void* param) {
    CWowEditApp* app = static_cast<CWowEditApp*>(param);
    app->GetView()->AttachDeviceWindow();
    app->GetDocument()->AttachSession(&session);

    // The data tables' question or check, once, after this callback (DatabaseDlgs.h).
    static bool asked = false;

    if (!asked && app->m_pMainWnd) {
        asked = true;
        app->m_pMainWnd->PostMessage(WM_WOWEDIT_DATABASE_STARTUP);
    }
}

void CWowEditApp::OnSessionDestroying(CWowEditSession& session, void* param) {
    static_cast<CWowEditApp*>(param)->GetDocument()->AttachSession(nullptr);
}

int32_t CWowEditApp::OnPreTranslateMessage(void* message, void* param) {
    return static_cast<CWowEditApp*>(param)->PreTranslateMessage(static_cast<MSG*>(message));
}

// MFC's idle work once per frame: the command UI of the menus' accelerators and the control bars (OnIdle(0)), then
// the temporary handle maps (OnIdle(1)); and the frame rate in the status bar.
void CWowEditApp::OnEngineIdle(void* param) {
    CWowEditApp* app = static_cast<CWowEditApp*>(param);
    app->OnIdle(0);
    app->OnIdle(1);

    if (CMainFrame* frame = static_cast<CMainFrame*>(app->m_pMainWnd)) {
        frame->CountFrame();
        frame->UpdateToolWindows();
    }
}

// A close the engine got itself: the frame asks to save, then closes the engine.
int32_t CWowEditApp::OnConfirmClose(void* param) {
    CWnd* frame = static_cast<CWowEditApp*>(param)->m_pMainWnd;

    if (frame) {
        frame->PostMessage(WM_CLOSE);
        return 0;
    }

    return 1;
}

// ---- About

class CAboutDlg : public CDialog {
    public:
    CAboutDlg() : CDialog(IDD_ABOUTBOX) {
    }
};

void CWowEditApp::OnAppAbout() {
    CAboutDlg dialog;
    dialog.DoModal();
}
