#ifndef TOOLS_WOWEDITAPP_CONTROLBARS_H
#define TOOLS_WOWEDITAPP_CONTROLBARS_H

// WowEdit application: the control bars (port; see MainFrm.h).
//
// The three toolbars are WoWEdit's: the main toolbar along the top, the tools down the left and the display toggles
// along the bottom (CWowEditToolBar, from a table of buttons). The dialog bar from WowEdit.rc holds the render
// distance sliders.
//
// Every button carries a command id, so MFC routes its clicks to the document and keeps its checked and enabled
// state from the document's ON_UPDATE_COMMAND_UI handlers at idle time; a button without a handler (ID_PENDING_*) is
// disabled. The sliders are the bar's own: they edit the render distances directly, and follow them at idle time
// when changed elsewhere. After a click the keyboard goes back to the view, so the camera keys keep working.

#include "StdAfx.h"

// The toolbar icons at size x size pixels, with their alpha.
bool LoadToolbarIcons(CImageList& images, int size);

struct WowEditToolButton {
    // 0 for a separator.
    UINT id;
    // The icon: its index in res/ToolbarIcons.png, 32 to a row.
    int image;
    // TBBS_CHECKBOX for a toggle.
    UINT style;
};

class CWowEditToolBar : public CToolBar {
    public:
    bool Create(CFrameWnd* frame, UINT barId, DWORD alignment, const TCHAR* title, CImageList& images, const WowEditToolButton* buttons, int count);
};

class CWowEditBar : public CDialogBar {
    protected:
    BOOL OnCommand(WPARAM wparam, LPARAM lparam) override;
    void ReturnFocusToView();
    static void SetSlider(CWnd* parent, int id, int position);
    static bool IsDragging(CWnd* parent, int id);
};

// The render distances (WowEditRenderDistance.h).
class CDistanceBar : public CWowEditBar {
    public:
    void Initialize();
    void OnUpdateCmdUI(CFrameWnd* target, BOOL disableIfNoHandler) override;

    protected:
    afx_msg void OnHScroll(UINT code, UINT position, CScrollBar* scrollBar);
    DECLARE_MESSAGE_MAP()

    private:
    void UpdateText(int distance, float value);
    void UpdateQualityText(int quality);
};

#endif
