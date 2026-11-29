#ifndef TOOLS_WOWEDITAPP_CONTROLBARS_H
#define TOOLS_WOWEDITAPP_CONTROLBARS_H

// WowEdit application: the control bars (port; see MainFrm.h).
//
// The three toolbars are WoWEdit's: the main toolbar along the top, the tools down the left and the display toggles
// along the bottom (CWowEditToolBar, from a table of buttons). The two dialog bars from WowEdit.rc hold the sliders:
// the terrain brush and the render distances.
//
// Every button carries a command id, so MFC routes its clicks to the document and keeps its checked and enabled
// state from the document's ON_UPDATE_COMMAND_UI handlers at idle time; a button without a handler (ID_PENDING_*) is
// disabled. The sliders are the bars' own: they edit the terrain brush and the render distances directly, and follow
// them at idle time when changed elsewhere. After a click the keyboard goes back to the view, so the camera keys keep
// working.

#include "StdAfx.h"

// An icon of res/ToolbarIcons.png by its key in WoWEdit.GUI's UIButtons.xaml ("Button1" is 1): the image index in the
// list LoadToolbarIcons makes. Keys 1 to 31, 99 are the first row, 97, 33 to 62, 98 the second, 63 to 89 the third.
constexpr int WowEditIcon(int key) {
    return key == 99 ? 31 : key == 97 ? 32 : key == 98 ? 63 : key <= 31 ? key - 1 : key <= 62 ? key + 0 : key + 1;
}

// The toolbar icons at size x size pixels, with their alpha.
bool LoadToolbarIcons(CImageList& images, int size);

struct WowEditToolButton {
    // 0 for a separator.
    UINT id;
    // WowEditIcon(key).
    int image;
    // TBBS_CHECKBOX for a toggle, BTNS_WHOLEDROPDOWN for a menu.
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

// The terrain brush: its radius and inner circle.
class CToolPaletteBar : public CWowEditBar {
    public:
    void Initialize();
    void OnUpdateCmdUI(CFrameWnd* target, BOOL disableIfNoHandler) override;

    protected:
    afx_msg void OnHScroll(UINT code, UINT position, CScrollBar* scrollBar);
    DECLARE_MESSAGE_MAP()

    private:
    void UpdateTexts();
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
};

#endif
