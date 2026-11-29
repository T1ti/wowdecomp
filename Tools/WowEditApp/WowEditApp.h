#ifndef TOOLS_WOWEDITAPP_WOWEDITAPP_H
#define TOOLS_WOWEDITAPP_WOWEDITAPP_H

// WowEdit application: the MFC application around the editor core (port; WowEdit/Source/App/WowEditEngine.h).
//
// A single-document application: the document is the open map (CWowEditDoc, wrapping the editor session), the view
// (CWowEditView) holds the engine's device window, the frame (CMainFrame) carries the menus, the status bar and the
// control bars. InitInstance creates them; Run hands the main loop to the engine (WowEditEngineRun), which pumps the
// application's messages too and calls back for MFC's message translation and idle processing.

#include "StdAfx.h"
#include "resource.h"

class CWowEditDoc;
class CWowEditSession;
class CWowEditView;

class CWowEditApp : public CWinApp {
    public:
    CWowEditApp();

    BOOL InitInstance() override;
    int Run() override;

    CWowEditDoc* GetDocument();
    CWowEditView* GetView();
    bool IsEngineRunning() const;

    afx_msg void OnAppAbout();
    DECLARE_MESSAGE_MAP()

    private:
    static void OnSessionCreated(CWowEditSession& session, void* param);
    static void OnSessionDestroying(CWowEditSession& session, void* param);
    static int32_t OnPreTranslateMessage(void* message, void* param);
    static void OnEngineIdle(void* param);
    static int32_t OnConfirmClose(void* param);
    static void OnSetViewportCursor(bool looking, void* param);

    bool m_engineRunning;
};

extern CWowEditApp theApp;

// WowEditAppMain.cpp: runs the function on a fiber with the engine's stack and floating-point state.
int WowEditRunOnEngineFiber(int (*function)(void* param), void* param);

#endif
