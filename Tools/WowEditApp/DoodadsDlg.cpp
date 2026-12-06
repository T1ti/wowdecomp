#include "StdAfx.h"
#include "DoodadsDlg.h"
#include "resource.h"
#include "WowEditApp.h"
#include "WowEditDoc.h"
#include "WowEditView.h"
#include "WowEdit/Source/App/WowEditDoodads.h"

// See DoodadsDlg.h.

static bool HasSession() {
    CWowEditDoc* document = theApp.GetDocument();
    return document && document->GetSession();
}

// The cursor is over the 3D view itself, not over a toolbar, a menu or a tool window in front of it: elsewhere the
// status bar is MFC's (the buttons' prompts).
static bool IsCursorOverView(CWnd* view) {
    POINT point;

    if (!view || !view->GetSafeHwnd() || !GetCursorPos(&point)) {
        return false;
    }

    const HWND window = ::WindowFromPoint(point);
    return window && (window == view->GetSafeHwnd() || ::IsChild(view->GetSafeHwnd(), window));
}

CDoodadsDlg::CDoodadsDlg() {
    this->m_placed = false;
}

bool CDoodadsDlg::Create(CWnd* owner) {
    return CDialog::Create(IDD_DOODADS_TOOL, owner) != FALSE;
}

void CDoodadsDlg::Place() {
    if (this->m_placed || !this->GetOwner()) {
        return;
    }

    CRect owner;
    this->GetOwner()->GetClientRect(&owner);
    this->GetOwner()->ClientToScreen(&owner);

    CRect window;
    this->GetWindowRect(&window);
    const int margin = 24;
    this->SetWindowPos(nullptr, owner.right - window.Width() - margin, owner.top + margin * 4, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
    this->m_placed = true;
}

void CDoodadsDlg::Refresh() {
    if (!this->GetSafeHwnd() || !HasSession()) {
        return;
    }

    this->UpdateMouseOver();
}

// The status bar's first pane, set only when its text changes (it is checked each frame).
void CDoodadsDlg::UpdateMouseOver() {
    CFrameWnd* frame = dynamic_cast<CFrameWnd*>(this->GetOwner());
    CStatusBar* bar = frame ? dynamic_cast<CStatusBar*>(frame->GetMessageBar()) : nullptr;

    if (!bar || !IsCursorOverView(theApp.GetView())) {
        return;
    }

    CString text;
    WowEditMouseOver info;

    if (!WowEditGetMouseOver(info)) {
        text = _T("Mouse over: nothing");
    } else if (!info.m2) {
        text.Format(_T("Mouse over: %s (groups %u)"), static_cast<LPCTSTR>(CString(info.path)), info.groups);
    } else if (!info.skinLoaded) {
        text.Format(_T("Mouse over: %s (%.4g%%) (loading)"), static_cast<LPCTSTR>(CString(info.path)), info.scale * 100.0f);
    } else {
        text.Format(_T("Mouse over: %s (%.4g%%) (batches %u, faces %u)"), static_cast<LPCTSTR>(CString(info.path)),
                    info.scale * 100.0f, info.batches, info.faces);
    }

    if (bar->GetPaneText(0) != text) {
        frame->SetMessageText(text);
    }
}

// Enter: nothing to apply.
void CDoodadsDlg::OnOK() {
    this->ReturnFocusToView();
}

// Esc or the close button: puts the tool down, which hides the window.
void CDoodadsDlg::OnCancel() {
    if (CWowEditDoc* document = theApp.GetDocument()) {
        document->GetDoodadsTool().SetUp(false);
    }

    this->ShowWindow(SW_HIDE);

    if (CFrameWnd* frame = dynamic_cast<CFrameWnd*>(this->GetOwner())) {
        frame->SetMessageText(AFX_IDS_IDLEMESSAGE);
    }
}

// The keyboard back to the 3D view, so the camera keys keep working.
void CDoodadsDlg::ReturnFocusToView() {
    if (CWowEditView* view = theApp.GetView()) {
        view->SetFocus();
    }
}
