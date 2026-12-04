#ifndef TOOLS_WOWEDITAPP_CHUNKTOOLDLG_H
#define TOOLS_WOWEDITAPP_CHUNKTOOLDLG_H

// WowEdit application: the Holes and Impassable Terrain window (port; see MainFrm.h): a tool window owned by the frame,
// out while one of the two tools is up (CMainFrame::UpdateToolWindows), with the tool's name as its caption, a line on
// how to use it and its brush size (the radius, in yards: a slider and a box to type it in). Each tool keeps its own
// size (WowEditTerrainSetChunkBrushRadius). Closing the window puts the tool down. WoWEdit's own windows for these tools
// are not known.

#include "StdAfx.h"
#include <cstdint>

class CChunkToolDlg : public CDialog {
    public:
    CChunkToolDlg();

    bool Create(CWnd* owner);
    // The first time it comes out: at the top right of the owner's client area.
    void Place();
    // The tool it is the window of (WOWEDITCHUNKTOOL): its caption, help line and size.
    void SetTool(int32_t tool);
    // Follows the size when it changes elsewhere.
    void Refresh();

    protected:
    BOOL OnInitDialog() override;
    void OnOK() override;
    void OnCancel() override;
    afx_msg void OnHScroll(UINT code, UINT position, CScrollBar* scrollBar);
    afx_msg void OnSizeValueKillFocus();
    DECLARE_MESSAGE_MAP()

    private:
    void ApplySizeValue();
    void UpdateSizeValue();
    void ReturnFocusToView();

    int32_t m_tool;
    bool m_placed;
};

#endif
