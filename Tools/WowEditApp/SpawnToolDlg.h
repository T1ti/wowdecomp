#ifndef TOOLS_WOWEDITAPP_SPAWNTOOLDLG_H
#define TOOLS_WOWEDITAPP_SPAWNTOOLDLG_H

// WowEdit application: the Spawn Tool (port; see WowEditApp.h), after Blizzard's ("Spawn Tool", the third button of
// WoWEdit's main toolbar): the server's spawns of the open map as a tree, and how they show in the world. A window of
// its own (it can be maximized), owned by the frame, out until closed; the frame shows and hides it (Spawning > Spawn
// Tool). From the top:
//
//   Filter: [names, wildcards assumed]                                   [Filter]
//   [x Show Empty Regions] [x Snap Camera On Select]                     [Snap Camera]
//   [Check All] [Uncheck All]                                [Expand All] [Collapse All]
//   + [x] region                     (SpawnTree.h: how regions, folders and groups are made from the database)
//       + [x] folder
//           + [x] Drakkari Deathknight (2) Standing 000     a spawn group, opened to its spawns when it has several
//   N spawns in M groups
//   [Edit Selection] [Copy In Place] [Delete Selection] [Undo]
//   [Add Region] [Add Folder] [Add Group] [Add Point]
//   [Force Live Update] [Respawn] [Add Location] [Add Squad]
//   Left-click in world action: (o) None ( ) Move ( ) Copy ( ) Face
//   [ ] Show Aggro Radius               [ ] Show Spawn Models
//   [ ] Show Call For Help Radius       [ ] Show Models in Empty Locations
//   [ ] Show Paths                      [ ] Show Area Trigger Shapes
//   [ ] Lock Unselected (Ctrl + Shift…) [ ] Snap To Water
//   [ ] Show Region Threshold Popout        [Dynamic Tags]
//   [Wiki] [History] [Validate]
//
// The window is the Spawn Tool's (CSpawnTool, EditTools.h): out while the tool is up, which puts the other tools down;
// closing it puts the tool down. It opens on the region the camera is in. The checked spawns are drawn in the world
// near the camera (WowEditSpawns.h), as their models with Show Spawn Models (on at first), the selected ones with their
// orientation and names. Snap Camera (or selecting, with Snap Camera On Select, or a middle click on an entry) brings
// the camera to the selection's first spawn. Show Paths draws the selected creatures' waypoint paths. Edit Selection
// opens a spawn's row (creature or gameobject) in the row editor.
//
// Selection: the editor's (WowEditSelection.h), the one a left click in the world sets, is the selection here. A click
// on a spawn selects it (Shift adds or takes it out), a click on the ground or the sky clears it; choosing a group or
// a spawn in the tree selects its spawns, a region or a folder none. The tree follows the clicks: it opens to the
// clicked spawn's entry (its group's, for a whole group), without the camera snap; with spawns of several entries
// selected, or of none the filter shows, no entry is.
//
// The world click actions act on the selection where a click lands on the ground, in place of clearing it; a click
// on a spawn still selects it, and with spawns selected the selection is cleared from the tree (a region) or with the
// action None. Move: the selection goes there, the first selected spawn to the point, the others keeping their places
// around it, each on the ground near its height; their rows are written at once (position_x, _y, _z; the facing,
// the area columns and a creature's waypoints stay as they are). Each move is a step of the editor's undo stack
// (Edit > Undo, Ctrl+Z, or the tool's Undo button while the next step is a spawn edit), which writes the rows back.
// Moves, their undoing and redoing, and Edit Selection's saves go to the change log (ChangeLog.h).
//
// Dragging, whatever the click action: the middle button held over the world drags the selection along the ground
// under the cursor (WowEditPickCursorGround: the terrain, a WMO's floor, a model's collision, where a creature can stand,
// never behind the wall the cursor is on; where there is none they stay), the first selected spawn under the cursor and
// the others keeping their places around it, each on the ground near its height; the wheel turned meanwhile turns them,
// 15 degrees a notch (1 with Shift), about the first one. The wheel alone over a selected spawn turns them in place
// too, until it stops for a moment. The spawns move in the world as they are dragged, and their rows are written once
// the button is let go or the wheel stops (the position, and when turned the facing, "orientation", and a game
// object's rotation, "rotation0" to "rotation3", turned with it when it is a unit quaternion), as one undo step.
// Losing the focus while the button is held puts them back.
//
// History: the selected spawns' change log (HistoryDlg.h). Validate (ValidationDlg.h) checks the selected spawns, or
// with none the checked ones:
//   - errors: no template; spawnMask or phaseMask 0 (spawned in no difficulty, seen in no phase); no display, or one
//     without a model file; a waypoint path without waypoints
//   - warnings: under the ground (a surface over it and none under it: or in a cave whose building the editor has
//     not loaded); a creature over 4 yards above the ground, unless it flies (TrinityCore's creature_movement_override and
//     creature_template_movement Flight, where the database has them); waypoint movement without a path; a game
//     object's rotation that is not a unit quaternion; a spawn of the same entry standing in the same place in the
//     same region (a duplicate row)
// The ground is checked within the spawns' draw range of the camera (WOWEDIT_SPAWN_DRAW_RANGE), where the world's
// buildings and models are loaded: farther, a spawn on a building's floor would look floating. The others are counted.
//
// Not there yet (shown disabled, as the editor's other pending commands): the edits of the tree (regions, folders and
// groups are made from the database, not kept: see SpawnTree.h), copying and deleting, the live server (Force Live
// Update, Respawn), the Copy and Face actions, the radii, area triggers, Wiki and the rest.

#include "StdAfx.h"
#include <cstdint>
#include <string>
#include <vector>
#include "SpawnTree.h"

struct WowEditDrag;

// A spawn moved: from where to where, and turned (by a drag's wheel): its facing, and a game object's rotation (x y z
// w) when it has one (a unit quaternion).
struct SpawnMove {
    SPAWNTYPE type;
    uint32_t guid;
    float from[3];
    float to[3];
    bool turned = false;
    bool rotated = false;
    float fromFacing = 0.0f;
    float toFacing = 0.0f;
    float fromRotation[4] = {};
    float toRotation[4] = {};
};

class CSpawnToolDlg : public CDialog {
    public:
    CSpawnToolDlg();

    // The spawns' rows written to where they were moved (or back, 'back'), and the spawns of the map moved with them.
    // The moves written; with a failure, the reason in 'error'.
    // 'tool': what the change log says made it.
    std::vector<SpawnMove> WriteMoves(const std::vector<SpawnMove>& moves, bool back, const char* tool,
        std::string& error);

    bool Create(CWnd* owner);
    // The first time it comes out: at the right of the owner's client area.
    void Place();
    // Once per frame while it is out: follows the map that is open.
    void Refresh();

    protected:
    BOOL OnInitDialog() override;
    BOOL PreTranslateMessage(MSG* message) override;
    void OnOK() override;
    void OnCancel() override;
    afx_msg void OnShowWindow(BOOL show, UINT status);
    afx_msg void OnGetMinMaxInfo(MINMAXINFO* info);
    afx_msg void OnFilter();
    afx_msg void OnShowEmpty();
    afx_msg void OnSnapCamera();
    afx_msg void OnCheckAll();
    afx_msg void OnUncheckAll();
    afx_msg void OnExpandAll();
    afx_msg void OnCollapseAll();
    afx_msg void OnEditSelection();
    afx_msg void OnShowPaths();
    afx_msg void OnShowModels();
    afx_msg void OnAction();
    afx_msg void OnUndo();
    afx_msg void OnHistory();
    afx_msg void OnValidate();
    afx_msg void OnItemExpanding(NMHDR* header, LRESULT* result);
    afx_msg void OnTreeClick(NMHDR* header, LRESULT* result);
    afx_msg void OnTreeKeyDown(NMHDR* header, LRESULT* result);
    afx_msg LRESULT OnCheckToggled(WPARAM item, LPARAM);
    afx_msg void OnSelChanged(NMHDR* header, LRESULT* result);
    afx_msg void OnTreeDblClick(NMHDR* header, LRESULT* result);
    DECLARE_MESSAGE_MAP()

    private:
    enum NODE : uint32_t {
        NODE_REGION = 1,
        NODE_FOLDER = 2,
        NODE_GROUP = 3,
        NODE_SPAWN = 4,
    };

    static LPARAM MakeNode(NODE kind, uint32_t index) {
        return static_cast<LPARAM>((static_cast<uint32_t>(kind) << 28) | index);
    }
    static NODE NodeKind(LPARAM node) {
        return static_cast<NODE>(static_cast<uint32_t>(node) >> 28);
    }
    static uint32_t NodeIndex(LPARAM node) {
        return static_cast<uint32_t>(node) & 0x0FFFFFFF;
    }

    void SetUpLayout();
    void LoadMap(int32_t mapId);
    void ApplyFilter();
    void FillTree();
    void InsertChildren(HTREEITEM item);
    HTREEITEM InsertNode(HTREEITEM parent, NODE kind, uint32_t index);
    CString NodeText(NODE kind, uint32_t index) const;
    bool HasChildren(NODE kind, uint32_t index) const;
    // The spawns under a node, matching the filter.
    void CollectSpawns(LPARAM node, std::vector<uint32_t>& spawns) const;
    bool IsChecked(NODE kind, uint32_t index) const;
    void SetShown(LPARAM node, bool shown);
    // The tree's check boxes from the spawns' state, for the items inserted.
    void UpdateChecks(HTREEITEM first);
    void ExpandAll(HTREEITEM first);
    void PushPoints();
    // The tree's entry chosen: its spawns become the selection.
    void SelectFromTree();
    // The selection's spawns (m_selected), from the editor's.
    void ReadSelection();
    // The tree's entry for the selection, opened to and chosen (without the camera snap).
    void FollowSelection();
    HTREEITEM FindChild(HTREEITEM parent, LPARAM node);
    HTREEITEM OpenTo(uint32_t spawn, bool group);
    // What the selection shows: its paths, the Edit button.
    void ShowSelection();
    // The world click action's ground clicks (WowEditSetGroundClicks), on while the tool is out with Move chosen.
    void UpdateGroundClicks();
    // Move: the selection to a point on the ground.
    void MoveSelection(const float* point);
    // The drag (WowEditGetDrag): begun, shown as it goes, written when let go, put back when cancelled.
    void UpdateDrag();
    void BeginDrag();
    void ShowDrag(const WowEditDrag& drag);
    void EndDrag(bool keep);
    // The Undo button: while the editor's next undo step is a spawn edit.
    void UpdateUndoButton();
    void SnapCamera();
    // One spawn selected, the tree opened to it and the camera on it.
    void SelectSpawn(uint32_t index);
    // The region the camera is in, opened and selected (the camera stays).
    void SelectCameraRegion();
    void ShowStatus(const CString& text);

    CTreeCtrl m_tree;
    CImageList m_images;
    SpawnTree m_spawns;
    std::vector<bool> m_groupMatches;
    std::vector<uint32_t> m_selected; // the selected spawns
    // The drag's spawns (their indices, first the one under the cursor) and their moves; where the first one goes and
    // the turn, as last shown.
    std::vector<uint32_t> m_dragSpawns;
    std::vector<SpawnMove> m_dragMoves;
    float m_dragAnchor[3];
    float m_dragShownAnchor[3];
    float m_dragShownTurn;
    bool m_dragging = false;
    uint32_t m_selectionSerial; // the editor's selection as last read (WowEditGetSelectionSerial)
    std::string m_pattern;
    CString m_treeStatus; // the tree's counts
    CSize m_minimumSize;
    int m_folderImage;
    int32_t m_triedMapId;
    bool m_placed;
    bool m_updating; // the tree's selection being reset, not chosen
};

#endif
