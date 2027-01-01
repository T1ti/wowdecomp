#ifndef TOOLS_WOWEDITAPP_EDITTOOLS_H
#define TOOLS_WOWEDITAPP_EDITTOOLS_H

// WowEdit application: the editor's tools and view settings as MFC command targets (port; see WowEditApp.h).
//
// An MFC WoWEdit has no need for a command dispatcher of its own (the Warcraft III World Editor's CCommander, which
// OsGui's single menu callback called for): MFC routes every command and its update through the view, the document
// and the frame. So each tool is a CCmdTarget with its own message map, and the document hands them the commands it
// gets (CWowEditDoc::OnCmdMsg) once the editor session exists; before that no handler answers, and MFC shows the
// commands disabled.
//
//   CViewSettings   the View menu and bottom toolbar: the view toggles (WowEdit/Source/App/WowEditViewToggles.h),
//                   the in-game view, the time of day, the movement keys.
//   CTerrainTool    the terrain brush (WowEdit/Source/WowEditTerrain.h), with the Terrain window (TerrainDlg.h).
//   CAreaTool       Area List: painting chunk area overrides, with the Area IDs overlay out.
//   CHolesTool      Holes and Impassable Terrain (WowEdit/Source/App/WowEditChunkEdits.h), with their window
//   CImpassableTool (ChunkToolDlg.h); Impassable Terrain brings out the grid and the impassable chunks overlay.
//   CSpawnTool      the Spawn Tool: the server's spawns, with the Spawn Tool window (SpawnToolDlg.h).
//   CPathingTool    the Pathing Tool: the server's pathing data (PM4), with its window (PathingDlg.h).
//   CDoodadsTool    the Doodads tool, with its window (DoodadsDlg.h): the doodad under the cursor in the status bar.
//
// The tools (CEditTool) are the modes of the toolbars: one up at a time, which the document sees to. Each one up owns
// the left click in the world (a stroke, a paint, a spawn picked): making them exclusive keeps a click to one meaning,
// and a tool's window comes out and goes away with it, as the Terrain window with the brush (MainFrm.h).

#include "StdAfx.h"

class CWowEditDoc;

class CViewSettings : public CCmdTarget {
    protected:
    afx_msg void OnViewToggle(UINT id);
    afx_msg void OnUpdateViewToggle(CCmdUI* cmdUI);
    afx_msg void OnViewGame();
    afx_msg void OnUpdateViewGame(CCmdUI* cmdUI);
    afx_msg void OnTime(UINT id);
    afx_msg void OnUpdateTime(CCmdUI* cmdUI);
    afx_msg void OnViewAzerty();
    afx_msg void OnUpdateViewAzerty(CCmdUI* cmdUI);
    DECLARE_MESSAGE_MAP()
};

class CEditTool : public CCmdTarget {
    public:
    explicit CEditTool(CWowEditDoc& document) : m_document(document) {
    }

    virtual bool IsUp() = 0;
    virtual void SetUp(bool up) = 0;
    // An exclusive tool puts the others down when it is picked up, and is put down by them and by Esc.
    virtual bool IsExclusive() {
        return true;
    }

    protected:
    virtual bool CanUse() {
        return true;
    }

    // The tool's button and menu item: picks it up, putting the other tools down, or puts it down.
    void Toggle();
    void Update(CCmdUI* cmdUI);

    CWowEditDoc& m_document;
};

class CTerrainTool : public CEditTool {
    public:
    using CEditTool::CEditTool;

    bool IsUp() override;
    void SetUp(bool up) override;

    protected:
    afx_msg void OnToolBrush();
    afx_msg void OnUpdateToolBrush(CCmdUI* cmdUI);
    DECLARE_MESSAGE_MAP()
};

class CAreaTool : public CEditTool {
    public:
    using CEditTool::CEditTool;

    bool IsUp() override;
    void SetUp(bool up) override;

    protected:
    bool CanUse() override;
    afx_msg void OnToolAreaPaint();
    afx_msg void OnUpdateToolAreaPaint(CCmdUI* cmdUI);
    DECLARE_MESSAGE_MAP()

    private:
    bool m_overlayWasOn = false;
};

// The Holes and Impassable Terrain tools (Terrain > Holes, Terrain > Impassable Terrain, and their tools bar buttons):
// up while the editor's chunk tool is theirs (WowEditTerrainSetChunkTool). Shift+drag sets, Ctrl+drag clears; the frame
// brings out their window, the brush size, while one is up (CMainFrame::UpdateToolWindows).
class CChunkTool : public CEditTool {
    public:
    CChunkTool(CWowEditDoc& document, int32_t tool) : CEditTool(document), m_tool(tool) {
    }

    bool IsUp() override;
    void SetUp(bool up) override;

    protected:
    bool CanUse() override;

    int32_t m_tool; // WOWEDITCHUNKTOOL
};

class CHolesTool : public CChunkTool {
    public:
    explicit CHolesTool(CWowEditDoc& document);

    protected:
    afx_msg void OnToolHoles();
    afx_msg void OnUpdateToolHoles(CCmdUI* cmdUI);
    DECLARE_MESSAGE_MAP()
};

// Impassable Terrain brings out the grid and the impassable chunks overlay while it is up, and leaves them as it found
// them.
class CImpassableTool : public CChunkTool {
    public:
    explicit CImpassableTool(CWowEditDoc& document);

    void SetUp(bool up) override;

    protected:
    afx_msg void OnToolImpassable();
    afx_msg void OnUpdateToolImpassable(CCmdUI* cmdUI);
    DECLARE_MESSAGE_MAP()

    private:
    bool m_gridWasOn = false;
    int32_t m_overlayWas = 0;
};

// The Spawn Tool, the main toolbar's third button (Spawning > Spawn Tool): up while its window is out. Left clicks
// select the spawns (WowEditSetToolSelectKinds; WowEditSpawns.h), which the window's tree follows; putting it down
// takes them out of the selection and the spawns out of the world.
class CSpawnTool : public CEditTool {
    public:
    using CEditTool::CEditTool;

    bool IsUp() override;
    void SetUp(bool up) override;

    protected:
    afx_msg void OnToolSpawn();
    afx_msg void OnUpdateToolSpawn(CCmdUI* cmdUI);
    DECLARE_MESSAGE_MAP()

    private:
    bool m_up = false;
};

// Location Info, the cursor mode: left clicks select any map object (WowEditSetCursorMode). Not exclusive: it stays
// on while the other tools are picked up and put down.
class CLocationInfoTool : public CEditTool {
    public:
    using CEditTool::CEditTool;

    bool IsUp() override;
    void SetUp(bool up) override;
    bool IsExclusive() override {
        return false;
    }

    protected:
    bool CanUse() override;
    afx_msg void OnToolLocationInfo();
    afx_msg void OnUpdateToolLocationInfo(CCmdUI* cmdUI);
    DECLARE_MESSAGE_MAP()
};

// Flight Bounds: shows the tiles' flight bounds (WowEditSetFlightBounds) while it is up.
class CFlightBoundsTool : public CEditTool {
    public:
    using CEditTool::CEditTool;

    bool IsUp() override;
    void SetUp(bool up) override;

    protected:
    bool CanUse() override;
    afx_msg void OnToolFlightBounds();
    afx_msg void OnUpdateToolFlightBounds(CCmdUI* cmdUI);
    DECLARE_MESSAGE_MAP()
};

// The Pathing Tool (World > Pathing Tool, the main toolbar's map button, right of the flight paths): up while its
// window is out (PathingDlg.h). It turns the Pathing view on while it is up and leaves it as it found it when put down.
// The view has a color for each layer while it is up, or the classic look of the Display bar's button with its checkbox.
// Not exclusive: it takes no clicks, so it stays up with the other tools.
class CPathingTool : public CEditTool {
    public:
    using CEditTool::CEditTool;

    bool IsUp() override;
    void SetUp(bool up) override;
    bool IsExclusive() override {
        return false;
    }

    protected:
    bool CanUse() override;
    afx_msg void OnToolPathing();
    afx_msg void OnUpdateToolPathing(CCmdUI* cmdUI);
    DECLARE_MESSAGE_MAP()

    private:
    bool m_up = false;
    bool m_viewWasOn = false;
    bool m_classic = false; // the window's Classic view, kept while the tool is down
};

// The Doodads tool (Spawning > Doodads, the tools bar's crate, which was the TEST doodad preview's): up while its
// window is out (DoodadsDlg.h). Port addition: WoWEdit's doodad tools are not known yet, and the window has none yet.
// While it is up, the map object under the cursor is picked each frame (WowEdit/Source/App/WowEditDoodads.h) for the
// status bar. Exclusive: placing doodads will take the left click.
class CDoodadsTool : public CEditTool {
    public:
    using CEditTool::CEditTool;

    bool IsUp() override;
    void SetUp(bool up) override;

    protected:
    bool CanUse() override;
    afx_msg void OnToolDoodads();
    afx_msg void OnUpdateToolDoodads(CCmdUI* cmdUI);
    DECLARE_MESSAGE_MAP()
};

// TEST: Spawning > Creature and Doodad Placement Preview (WowEditPlacement.h): asks for the asset, then the
// preview follows the terrain cursor while the tool is up.
class CPlacementPreviewTool : public CEditTool {
    public:
    using CEditTool::CEditTool;

    bool IsUp() override;
    void SetUp(bool up) override;

    protected:
    bool CanUse() override;
    afx_msg void OnPreviewCreature();
    afx_msg void OnPreviewDoodad();
    afx_msg void OnUpdatePreview(CCmdUI* cmdUI);
    DECLARE_MESSAGE_MAP()

    private:
    void OpenPreview(bool creature);
};

#endif
