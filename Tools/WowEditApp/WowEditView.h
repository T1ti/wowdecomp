#ifndef TOOLS_WOWEDITAPP_WOWEDITVIEW_H
#define TOOLS_WOWEDITAPP_WOWEDITVIEW_H

// WowEdit application: the view, home of the engine's 3D window (port; see WowEditApp.h).
//
// The engine creates its device window as a child of this view (GxSetHostWindow) and keeps its own window procedure:
// size changes reset the device, and the engine reads its input from the messages, as for the game's window. The view
// sizes the child to its client area and subclasses it (CDeviceWnd) for what an editor window needs on top:
//   - the Windows arrow cursor (the device shows the game's cursor, which the editor does not load), hidden while the
//     right mouse button turns the camera;
//   - the keyboard focus on a click;
//   - the engine's active state following the keyboard focus. The engine takes it from WM_ACTIVATE, which only a
//     top-level window gets: the child passes its focus changes on as WM_ACTIVATE, so keys held when a control bar
//     takes the focus are released, and the camera stops turning.

#include "StdAfx.h"

class CDeviceWnd : public CWnd {
    protected:
    afx_msg BOOL OnSetCursor(CWnd* window, UINT hitTest, UINT message);
    afx_msg int OnMouseActivate(CWnd* desktop, UINT hitTest, UINT message);
    afx_msg void OnSetFocus(CWnd* oldWindow);
    afx_msg void OnKillFocus(CWnd* newWindow);
    DECLARE_MESSAGE_MAP()
};

class CWowEditView : public CView {
    DECLARE_DYNCREATE(CWowEditView)

    public:
    CWowEditView();

    // Subclasses the engine's device window (nullptr: the view's child) once it exists, and again if the device makes
    // a new one.
    void AttachDeviceWindow(HWND child = nullptr);

    protected:
    BOOL PreCreateWindow(CREATESTRUCT& cs) override;
    void OnDraw(CDC* dc) override;

    afx_msg BOOL OnEraseBkgnd(CDC* dc);
    afx_msg void OnSize(UINT type, int cx, int cy);
    afx_msg void OnSetFocus(CWnd* oldWindow);
    afx_msg void OnParentNotify(UINT message, LPARAM lparam);
    DECLARE_MESSAGE_MAP()

    private:
    CDeviceWnd m_device;
};

#endif
