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
// It opens on the region the camera is in. The checked spawns are drawn in the world near the camera (WowEditSpawns.h), the selected ones highlighted with their
// names. Snap Camera (or selecting, with Snap Camera On Select, or a middle click on an entry) brings the camera to the selection's first spawn. Show
// Paths draws the selected creatures' waypoint paths. Edit Selection opens a spawn's row (creature or gameobject) in
// the row editor.
//
// Not there yet (shown disabled, as the editor's other pending commands): the edits of the tree (regions, folders and
// groups are made from the database, not kept: see SpawnTree.h), copying, deleting and undo, the live server
// (Force Live Update, Respawn), the world click actions but None, the radii, models, area triggers and the rest.

#include "StdAfx.h"
#include <cstdint>
#include <string>
#include <vector>
#include "SpawnTree.h"

class CSpawnToolDlg : public CDialog {
    public:
    CSpawnToolDlg();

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
    void UpdateSelection();
    void SnapCamera();
    // The region the camera is in, opened and selected (the camera stays).
    void SelectCameraRegion();
    void ShowStatus(const CString& text);

    CTreeCtrl m_tree;
    CImageList m_images;
    SpawnTree m_spawns;
    std::vector<bool> m_groupMatches;
    std::vector<uint32_t> m_selected; // the selected node's spawns
    std::string m_pattern;
    CSize m_minimumSize;
    int m_folderImage;
    int32_t m_triedMapId;
    bool m_placed;
    bool m_updating; // the tree's selection being reset, not chosen
};

#endif
