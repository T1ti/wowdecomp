#include "StdAfx.h"
#include "WowEditView.h"
#include "WowEdit/Source/App/WowEditWorldView.h"

// See WowEditView.h.

// ---- CDeviceWnd

BEGIN_MESSAGE_MAP(CDeviceWnd, CWnd)
    ON_WM_SETCURSOR()
    ON_WM_MOUSEACTIVATE()
    ON_WM_SETFOCUS()
    ON_WM_KILLFOCUS()
END_MESSAGE_MAP()

BOOL CDeviceWnd::OnSetCursor(CWnd* window, UINT hitTest, UINT message) {
    if (hitTest == HTCLIENT) {
        ::SetCursor(WowEditWorldIsLooking() ? nullptr : ::LoadCursor(nullptr, IDC_ARROW));
        return TRUE;
    }

    return CWnd::OnSetCursor(window, hitTest, message);
}

int CDeviceWnd::OnMouseActivate(CWnd* desktop, UINT hitTest, UINT message) {
    if (::GetFocus() != this->m_hWnd) {
        this->SetFocus();
    }

    return MA_ACTIVATE;
}

void CDeviceWnd::OnSetFocus(CWnd* oldWindow) {
    this->Default();
    this->SendMessage(WM_ACTIVATE, MAKEWPARAM(WA_ACTIVE, 0), 0);
}

void CDeviceWnd::OnKillFocus(CWnd* newWindow) {
    this->Default();
    this->SendMessage(WM_ACTIVATE, MAKEWPARAM(WA_INACTIVE, 0), 0);
}

// ---- CWowEditView

IMPLEMENT_DYNCREATE(CWowEditView, CView)

BEGIN_MESSAGE_MAP(CWowEditView, CView)
    ON_WM_ERASEBKGND()
    ON_WM_SIZE()
    ON_WM_SETFOCUS()
    ON_WM_PARENTNOTIFY()
END_MESSAGE_MAP()

CWowEditView::CWowEditView() {
}

BOOL CWowEditView::PreCreateWindow(CREATESTRUCT& cs) {
    if (!CView::PreCreateWindow(cs)) {
        return FALSE;
    }

    cs.style |= WS_CLIPCHILDREN | WS_CLIPSIBLINGS;
    cs.dwExStyle &= ~WS_EX_CLIENTEDGE;
    cs.lpszClass = AfxRegisterWndClass(CS_DBLCLKS, ::LoadCursor(nullptr, IDC_ARROW), static_cast<HBRUSH>(::GetStockObject(BLACK_BRUSH)));
    return TRUE;
}

void CWowEditView::OnDraw(CDC* dc) {
}

// Black until the device window covers the view.
BOOL CWowEditView::OnEraseBkgnd(CDC* dc) {
    if (this->m_device.m_hWnd) {
        return TRUE;
    }

    return CView::OnEraseBkgnd(dc);
}

void CWowEditView::AttachDeviceWindow(HWND child) {
    if (!child) {
        child = ::GetWindow(this->m_hWnd, GW_CHILD);
    }

    if (!child || child == this->m_device.m_hWnd) {
        return;
    }

    if (this->m_device.m_hWnd) {
        this->m_device.UnsubclassWindow();
    }

    this->m_device.SubclassWindow(child);

    CRect client;
    this->GetClientRect(&client);
    this->m_device.MoveWindow(&client);
    this->m_device.SetFocus();
}

// The device makes its window in ConsoleDeviceInitialize, and a new one when its format needs it.
void CWowEditView::OnParentNotify(UINT message, LPARAM lparam) {
    CView::OnParentNotify(message, lparam);

    if (LOWORD(message) == WM_CREATE) {
        this->AttachDeviceWindow(reinterpret_cast<HWND>(lparam));
    }
}

void CWowEditView::OnSize(UINT type, int cx, int cy) {
    CView::OnSize(type, cx, cy);

    if (this->m_device.m_hWnd && cx > 0 && cy > 0) {
        this->m_device.MoveWindow(0, 0, cx, cy);
    }
}

void CWowEditView::OnSetFocus(CWnd* oldWindow) {
    if (this->m_device.m_hWnd) {
        this->m_device.SetFocus();
        return;
    }

    CView::OnSetFocus(oldWindow);
}
