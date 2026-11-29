#ifndef TOOLS_WOWEDITAPP_CONTROLBARS_H
#define TOOLS_WOWEDITAPP_CONTROLBARS_H

// WowEdit application: the control bars (port; see MainFrm.h), dialog bars from WowEdit.rc.
//
// Their buttons carry command ids, so MFC routes their clicks to the document and keeps their checked state from the
// document's ON_UPDATE_COMMAND_UI handlers at idle time. The sliders are the bars' own: they edit the terrain brush
// and the render distances directly, and follow them at idle time when changed elsewhere. After a click the keyboard
// goes back to the view, so the camera keys keep working.

#include "StdAfx.h"

class CWowEditBar : public CDialogBar {
    protected:
    BOOL OnCommand(WPARAM wparam, LPARAM lparam) override;
    void ReturnFocusToView();
    static void SetSlider(CWnd* parent, int id, int position);
    static bool IsDragging(CWnd* parent, int id);
};

// Along the bottom: the view toggles (WowEditViewToggles.h). Buttons only.
class CViewBar : public CWowEditBar {
};

// The terrain tools: the brush and area painting, the brush radius and inner circle.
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
