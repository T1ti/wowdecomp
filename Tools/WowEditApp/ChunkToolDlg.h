#ifndef TOOLS_WOWEDITAPP_CHUNKTOOLDLG_H
#define TOOLS_WOWEDITAPP_CHUNKTOOLDLG_H

// WowEdit application: the Holes and Impassable Terrain window (port; see MainFrm.h): a tool window owned by the frame,
// out while one of the two tools is up (CMainFrame::UpdateToolWindows), with the tool's name as its caption, a line on
// how to use it, a Brush checkbox, for Holes a Hole lines checkbox (the holes' lines drawn on the terrain, shared by
// every use of the tool: WowEditTerrainSetHoleLines) and the brush size (the radius, in yards: a slider and a box to
// type it in). Each
// tool keeps its own brush setting and size (WowEditTerrainSetChunkBrushOn, WowEditTerrainSetChunkBrushRadius); with
// the brush off a click toggles one hole or chunk, and the size is greyed. Closing the window puts the tool down. WoWEdit's own windows for these tools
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
    // Follows the brush setting and size when they change elsewhere.
    void Refresh();

    protected:
    BOOL OnInitDialog() override;
    void OnOK() override;
    void OnCancel() override;
    afx_msg void OnHScroll(UINT code, UINT position, CScrollBar* scrollBar);
    afx_msg void OnSizeValueKillFocus();
    afx_msg void OnBrushClicked();
    afx_msg void OnHoleLinesClicked();
    DECLARE_MESSAGE_MAP()

    private:
    void ApplySizeValue();
    void UpdateSizeValue();
    void ReturnFocusToView();
    // The checkbox, the help line and the size controls' state from the tool's brush setting.
    void UpdateBrush();

    int32_t m_tool;
    bool m_placed;
};

#endif
