#include "StdAfx.h"
#include "SpawnToolDlg.h"
#include <algorithm>
#include <shellapi.h>
#include <windowsx.h>
#include <cmath>
#include <unordered_map>
#include "ChangeLog.h"
#include "ControlBars.h"
#include "DatabaseDlgs.h"
#include "HistoryDlg.h"
#include "ValidationDlg.h"
#include "DbAccess.h"
#include "DbRecordDlg.h"
#include "resource.h"
#include "WowEditApp.h"
#include "WowEditDoc.h"
#include "Engine/Source/Tempest/C3Vector.h"
#include "Tools/DbObject/DbQuery.h"
#include "WowEdit/Source/App/WowEditModels.h"
#include "WowEdit/Source/App/WowEditSelection.h"
#include "WowEdit/Source/App/WowEditSession.h"
#include "WowEdit/Source/App/WowEditUndo.h"
#include "WowEdit/Source/App/WowEditSettings.h"
#include "WowEdit/Source/App/WowEditSpawns.h"
#include "WowEdit/Source/App/WowEditWorldView.h"

// See SpawnToolDlg.h.

// The tree's icons: the toolbar sheet's (res/ToolbarIcons.png) and the shell's folder.
static const int TREE_ICON_SIZE = 16;
static const int ICON_REGION = 24; // a landscape, as Blizzard's regions have
static const int ICON_CREATURE = 4; // one creature (the creature preview's)
static const int ICON_GAMEOBJECT = 41; // one object: a crate (the doodad preview's)
static const int ICON_CREATURE_GROUP = 5; // a group of several: another figure
static const int ICON_GAMEOBJECT_GROUP = 61; // a stack of boxes

// A check box clicked: the tree toggles it after the click's notification, so the change is read after.
static const UINT WM_SPAWN_CHECK_TOGGLED = WM_APP + 1;

// Paths are drawn for this many selected creatures at most.
static const size_t MAX_PATHS = 64;

// What the tool does not do yet.
static const UINT s_pendingControls[] = {
    IDC_SPAWN_COPY, IDC_SPAWN_DELETE, IDC_SPAWN_ADD_REGION, IDC_SPAWN_ADD_FOLDER, IDC_SPAWN_ADD_GROUP,
    IDC_SPAWN_ADD_POINT, IDC_SPAWN_LIVE_UPDATE, IDC_SPAWN_RESPAWN, IDC_SPAWN_ADD_LOCATION, IDC_SPAWN_ADD_SQUAD,
    IDC_SPAWN_ACTION_COPY, IDC_SPAWN_ACTION_FACE, IDC_SPAWN_SHOW_AGGRO,
    IDC_SPAWN_SHOW_CALL_FOR_HELP, IDC_SPAWN_LOCK_UNSELECTED, IDC_SPAWN_SHOW_REGION_THRESHOLD,
    IDC_SPAWN_SHOW_EMPTY_MODELS, IDC_SPAWN_SHOW_AREA_TRIGGERS, IDC_SPAWN_SNAP_TO_WATER,
    IDC_SPAWN_DYNAMIC_TAGS, IDC_SPAWN_WIKI,
};

BEGIN_MESSAGE_MAP(CSpawnToolDlg, CDialog)
    ON_WM_SHOWWINDOW()
    ON_WM_GETMINMAXINFO()
    ON_BN_CLICKED(IDC_SPAWN_FILTER_APPLY, &CSpawnToolDlg::OnFilter)
    ON_BN_CLICKED(IDC_SPAWN_SHOW_EMPTY, &CSpawnToolDlg::OnShowEmpty)
    ON_BN_CLICKED(IDC_SPAWN_SNAP, &CSpawnToolDlg::OnSnapCamera)
    ON_BN_CLICKED(IDC_SPAWN_CHECK_ALL, &CSpawnToolDlg::OnCheckAll)
    ON_BN_CLICKED(IDC_SPAWN_UNCHECK_ALL, &CSpawnToolDlg::OnUncheckAll)
    ON_BN_CLICKED(IDC_SPAWN_EXPAND_ALL, &CSpawnToolDlg::OnExpandAll)
    ON_BN_CLICKED(IDC_SPAWN_COLLAPSE_ALL, &CSpawnToolDlg::OnCollapseAll)
    ON_BN_CLICKED(IDC_SPAWN_EDIT, &CSpawnToolDlg::OnEditSelection)
    ON_BN_CLICKED(IDC_SPAWN_HISTORY, &CSpawnToolDlg::OnHistory)
    ON_BN_CLICKED(IDC_SPAWN_VALIDATE, &CSpawnToolDlg::OnValidate)
    ON_BN_CLICKED(IDC_SPAWN_SHOW_PATHS, &CSpawnToolDlg::OnShowPaths)
    ON_BN_CLICKED(IDC_SPAWN_SHOW_SPAWN_MODELS, &CSpawnToolDlg::OnShowModels)
    ON_BN_CLICKED(IDC_SPAWN_ACTION_NONE, &CSpawnToolDlg::OnAction)
    ON_BN_CLICKED(IDC_SPAWN_ACTION_MOVE, &CSpawnToolDlg::OnAction)
    ON_BN_CLICKED(IDC_SPAWN_UNDO, &CSpawnToolDlg::OnUndo)
    ON_NOTIFY(TVN_ITEMEXPANDING, IDC_SPAWN_TREE, &CSpawnToolDlg::OnItemExpanding)
    ON_NOTIFY(NM_CLICK, IDC_SPAWN_TREE, &CSpawnToolDlg::OnTreeClick)
    ON_NOTIFY(TVN_KEYDOWN, IDC_SPAWN_TREE, &CSpawnToolDlg::OnTreeKeyDown)
    ON_MESSAGE(WM_SPAWN_CHECK_TOGGLED, &CSpawnToolDlg::OnCheckToggled)
    ON_NOTIFY(TVN_SELCHANGED, IDC_SPAWN_TREE, &CSpawnToolDlg::OnSelChanged)
    ON_NOTIFY(NM_DBLCLK, IDC_SPAWN_TREE, &CSpawnToolDlg::OnTreeDblClick)
END_MESSAGE_MAP()

CSpawnToolDlg::CSpawnToolDlg() {
    this->m_triedMapId = -1;
    this->m_placed = false;
    this->m_updating = false;
    this->m_selectionSerial = 0;
    this->m_folderImage = 0;
    this->m_minimumSize = CSize(0, 0);
}

bool CSpawnToolDlg::Create(CWnd* owner) {
    return CDialog::Create(IDD_SPAWN_TOOL, owner) != FALSE;
}

BOOL CSpawnToolDlg::OnInitDialog() {
    CDialog::OnInitDialog();

    this->m_tree.SubclassDlgItem(IDC_SPAWN_TREE, this);
    // Set after the control is made, so it builds its check box images (TVS_CHECKBOXES).
    this->m_tree.ModifyStyle(0, TVS_CHECKBOXES);

    if (LoadToolbarIcons(this->m_images, TREE_ICON_SIZE)) {
        SHSTOCKICONINFO folder = {};
        folder.cbSize = sizeof(folder);

        if (SUCCEEDED(SHGetStockIconInfo(SIID_FOLDER, SHGSI_ICON | SHGSI_SMALLICON, &folder))) {
            this->m_folderImage = this->m_images.Add(folder.hIcon);
            DestroyIcon(folder.hIcon);
        }

        this->m_tree.SetImageList(&this->m_images, TVSIL_NORMAL);
    }

    this->CheckRadioButton(IDC_SPAWN_ACTION_NONE, IDC_SPAWN_ACTION_FACE, IDC_SPAWN_ACTION_NONE);
    this->CheckDlgButton(IDC_SPAWN_SHOW_SPAWN_MODELS, WowEditGetSpawnModels() ? BST_CHECKED : BST_UNCHECKED);
    // Paths on by default: a selected creature shows where it walks.
    this->CheckDlgButton(IDC_SPAWN_SHOW_PATHS, BST_CHECKED);

    for (UINT id : s_pendingControls) {
        this->GetDlgItem(id)->EnableWindow(FALSE);
    }

    this->GetDlgItem(IDC_SPAWN_EDIT)->EnableWindow(FALSE);
    this->GetDlgItem(IDC_SPAWN_UNDO)->EnableWindow(FALSE);

    CRect window;
    this->GetWindowRect(&window);
    this->m_minimumSize = window.Size();
    this->SetUpLayout();
    return TRUE;
}

// The tree takes what the window grows by; the rows of buttons share the width.
void CSpawnToolDlg::SetUpLayout() {
    this->EnableDynamicLayout(TRUE);
    CMFCDynamicLayout* layout = this->GetDynamicLayout();

    if (!layout || !layout->Create(this)) {
        return;
    }

    const auto none = CMFCDynamicLayout::MoveNone();
    const auto right = CMFCDynamicLayout::MoveHorizontal(100);
    const auto down = CMFCDynamicLayout::MoveVertical(100);
    const auto keep = CMFCDynamicLayout::SizeNone();
    const auto wide = CMFCDynamicLayout::SizeHorizontal(100);

    layout->AddItem(IDC_SPAWN_FILTER_LABEL, none, keep);
    layout->AddItem(IDC_SPAWN_FILTER, none, wide);
    layout->AddItem(IDC_SPAWN_FILTER_APPLY, right, keep);
    layout->AddItem(IDC_SPAWN_SHOW_EMPTY, none, keep);
    layout->AddItem(IDC_SPAWN_SNAP_ON_SELECT, none, keep);
    layout->AddItem(IDC_SPAWN_SNAP, right, keep);
    layout->AddItem(IDC_SPAWN_CHECK_ALL, none, keep);
    layout->AddItem(IDC_SPAWN_UNCHECK_ALL, none, keep);
    layout->AddItem(IDC_SPAWN_EXPAND_ALL, right, keep);
    layout->AddItem(IDC_SPAWN_COLLAPSE_ALL, right, keep);
    layout->AddItem(IDC_SPAWN_TREE, none, CMFCDynamicLayout::SizeHorizontalAndVertical(100, 100));
    layout->AddItem(IDC_SPAWN_STATUS, down, wide);

    // Four buttons a row, each a quarter of the width.
    const UINT rows[3][4] = {
        { IDC_SPAWN_EDIT, IDC_SPAWN_COPY, IDC_SPAWN_DELETE, IDC_SPAWN_UNDO },
        { IDC_SPAWN_ADD_REGION, IDC_SPAWN_ADD_FOLDER, IDC_SPAWN_ADD_GROUP, IDC_SPAWN_ADD_POINT },
        { IDC_SPAWN_LIVE_UPDATE, IDC_SPAWN_RESPAWN, IDC_SPAWN_ADD_LOCATION, IDC_SPAWN_ADD_SQUAD },
    };

    for (const auto& row : rows) {
        for (int column = 0; column < 4; column++) {
            layout->AddItem(row[column], CMFCDynamicLayout::MoveHorizontalAndVertical(25 * column, 100),
                CMFCDynamicLayout::SizeHorizontal(25));
        }
    }

    layout->AddItem(IDC_SPAWN_ACTION_LABEL, down, wide);
    const UINT actions[4] = { IDC_SPAWN_ACTION_NONE, IDC_SPAWN_ACTION_MOVE, IDC_SPAWN_ACTION_COPY, IDC_SPAWN_ACTION_FACE };

    for (int column = 0; column < 4; column++) {
        layout->AddItem(actions[column], CMFCDynamicLayout::MoveHorizontalAndVertical(25 * column, 100), keep);
    }

    // Two columns of check boxes: the second follows the middle.
    const UINT left[] = { IDC_SPAWN_SHOW_AGGRO, IDC_SPAWN_SHOW_CALL_FOR_HELP, IDC_SPAWN_SHOW_PATHS,
        IDC_SPAWN_LOCK_UNSELECTED, IDC_SPAWN_SHOW_REGION_THRESHOLD, IDC_SPAWN_WIKI, IDC_SPAWN_HISTORY,
        IDC_SPAWN_VALIDATE };
    const UINT middle[] = { IDC_SPAWN_SHOW_SPAWN_MODELS, IDC_SPAWN_SHOW_EMPTY_MODELS, IDC_SPAWN_SHOW_AREA_TRIGGERS,
        IDC_SPAWN_SNAP_TO_WATER, IDC_SPAWN_DYNAMIC_TAGS };

    for (UINT id : left) {
        layout->AddItem(id, down, keep);
    }

    for (UINT id : middle) {
        layout->AddItem(id, CMFCDynamicLayout::MoveHorizontalAndVertical(50, 100), keep);
    }
}

void CSpawnToolDlg::Place() {
    if (this->m_placed || !this->GetOwner()) {
        return;
    }

    CRect owner;
    this->GetOwner()->GetClientRect(&owner);
    this->GetOwner()->ClientToScreen(&owner);

    CRect window;
    this->GetWindowRect(&window);

    const int margin = 24;
    this->SetWindowPos(nullptr, owner.right - window.Width() - margin * 3, owner.top + margin * 3, 0, 0,
        SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
    this->m_placed = true;
}

void CSpawnToolDlg::OnGetMinMaxInfo(MINMAXINFO* info) {
    CDialog::OnGetMinMaxInfo(info);

    // As narrow as it was made; shorter by some of the tree.
    if (this->m_minimumSize.cx) {
        info->ptMinTrackSize.x = this->m_minimumSize.cx;
        info->ptMinTrackSize.y = this->m_minimumSize.cy * 3 / 4;
    }
}

// A middle click on an entry: selected, and the camera brought to it.
BOOL CSpawnToolDlg::PreTranslateMessage(MSG* message) {
    if (message->message == WM_MBUTTONDOWN && message->hwnd == this->m_tree.GetSafeHwnd()) {
        const CPoint point(GET_X_LPARAM(message->lParam), GET_Y_LPARAM(message->lParam));
        UINT flags = 0;
        const HTREEITEM item = this->m_tree.HitTest(point, &flags);

        if (item && (flags & TVHT_ONITEM)) {
            this->m_tree.SelectItem(item);
            this->SnapCamera();
            return TRUE;
        }
    }

    return CDialog::PreTranslateMessage(message);
}

// Enter: the Filter button is the default.
void CSpawnToolDlg::OnOK() {
    this->OnFilter();
}

// Esc or the close button: the tool put down, and the window with it.
void CSpawnToolDlg::OnCancel() {
    if (CWowEditDoc* document = theApp.GetDocument()) {
        document->GetSpawnTool().SetUp(false);
    }

    this->ShowWindow(SW_HIDE);
}

void CSpawnToolDlg::OnShowWindow(BOOL show, UINT status) {
    CDialog::OnShowWindow(show, status);

    if (!show) {
        WowEditSetGroundClicks(false);
        WowEditSetDragOn(false);
        this->EndDrag(false);
        WowEditTakeDrag();
        WowEditClearSpawnPoints();
        return;
    }

    this->UpdateGroundClicks();
    WowEditSetDragOn(true);

    // Shown again: the settings may have changed since a map failed to load.
    this->m_triedMapId = -1;

    if (this->m_spawns.GetMapId() >= 0) {
        this->PushPoints();
        this->SelectCameraRegion();
    }
}

void CSpawnToolDlg::ShowStatus(const CString& text) {
    this->SetDlgItemText(IDC_SPAWN_STATUS, text);
}

// ---- Loading

void CSpawnToolDlg::Refresh() {
    if (!this->GetSafeHwnd()) {
        return;
    }

    CWowEditDoc* document = theApp.GetDocument();
    const int32_t mapId = document ? document->GetMapId() : -1;

    if (mapId != this->m_spawns.GetMapId() && mapId != this->m_triedMapId) {
        this->LoadMap(mapId);
    }

    // A click in the world changed the selection.
    if (WowEditGetSelectionSerial() != this->m_selectionSerial) {
        this->ReadSelection();
        this->FollowSelection();
        this->ShowSelection();
    }

    float point[3];

    while (WowEditTakeGroundClick(point)) {
        this->MoveSelection(point);
    }

    this->UpdateDrag();
    this->UpdateUndoButton();
}

void CSpawnToolDlg::LoadMap(int32_t mapId) {
    // The spawns dragged are the old map's: their rows were not written.
    this->m_dragging = false;
    this->m_dragSpawns.clear();
    this->m_dragMoves.clear();
    this->m_triedMapId = mapId;
    this->m_treeStatus.Empty();
    this->m_spawns.Clear();
    WowEditClearSpawnPoints();
    this->ReadSelection();
    this->m_tree.DeleteAllItems();

    if (mapId < 0) {
        this->ShowStatus(_T("Open a map to see its spawns."));
        return;
    }

    if (WowEditGetDataSource() != WOWEDITDATASOURCE_DATABASE) {
        this->ShowStatus(_T("The spawns are in the emulator database: set it up in Project Settings > Database."));
        return;
    }

    // Painted now: reading a continent's spawns and the areas under them takes a few seconds.
    CString reading;
    reading.Format(_T("Reading the spawns of %s..."), static_cast<LPCTSTR>(Utf8ToCString(WowEditGetMapName(mapId))));
    this->ShowStatus(reading);
    this->UpdateWindow();

    CWaitCursor wait;
    std::string error;
    const bool loaded = WowEditDbRun(WOWEDITDATABASE_EMULATOR, DBACCESS_READ, error,
        [&](MySqlConnection& connection, std::string& failure) {
            return this->m_spawns.Load(connection, mapId, failure);
        });

    if (!loaded) {
        this->m_spawns.Clear();
        this->ShowStatus(_T("The spawns could not be read: ") + Utf8ToCString(error));
        return;
    }

    this->ApplyFilter();
    this->FillTree();
    this->PushPoints();
    this->SelectCameraRegion();
}

void CSpawnToolDlg::SelectCameraRegion() {
    float camera[3];
    WowEditWorldGetCameraPosition(camera);
    const int32_t region = this->m_spawns.FindRegionAt(camera[0], camera[1]);

    if (region < 0) {
        return;
    }

    const LPARAM node = MakeNode(NODE_REGION, static_cast<uint32_t>(region));

    for (HTREEITEM item = this->m_tree.GetRootItem(); item; item = this->m_tree.GetNextSiblingItem(item)) {
        if (static_cast<LPARAM>(this->m_tree.GetItemData(item)) == node) {
            // Selected without the selection's camera snap.
            this->m_updating = true;
            this->m_tree.Expand(item, TVE_EXPAND);
            this->m_tree.SelectItem(item);
            this->m_tree.SelectSetFirstVisible(item);
            this->m_updating = false;
            this->SelectFromTree();
            return;
        }
    }
}

// ---- The filter

void CSpawnToolDlg::OnFilter() {
    CString pattern;
    this->GetDlgItemText(IDC_SPAWN_FILTER, pattern);
    this->m_pattern = CStringToUtf8(pattern.Trim());
    this->ApplyFilter();
    this->FillTree();
}

void CSpawnToolDlg::OnShowEmpty() {
    this->FillTree();
}

static bool IsNumber(const std::string& text) {
    if (text.empty()) {
        return false;
    }

    for (char c : text) {
        if (c < '0' || c > '9') {
            return false;
        }
    }

    return true;
}

// A group shows when the filter is in its name, a spawn's name, its folder's or its region's, or is a spawn's GUID.
void CSpawnToolDlg::ApplyFilter() {
    const SpawnTree& tree = this->m_spawns;
    const std::string& pattern = this->m_pattern;
    const bool guid = IsNumber(pattern);
    this->m_groupMatches.assign(tree.groups.size(), pattern.empty());

    if (pattern.empty()) {
        return;
    }

    std::vector<bool> regions(tree.regions.size());
    std::vector<bool> folders(tree.folders.size());

    for (size_t i = 0; i < tree.regions.size(); i++) {
        regions[i] = SpawnMatch(tree.regions[i].name, pattern);
    }

    for (size_t i = 0; i < tree.folders.size(); i++) {
        folders[i] = SpawnMatch(tree.folders[i].name, pattern);
    }

    for (size_t g = 0; g < tree.groups.size(); g++) {
        const SpawnGroup& group = tree.groups[g];
        bool match = regions[group.region] || (group.folder >= 0 && folders[group.folder])
            || SpawnMatch(group.name, pattern);

        for (size_t i = 0; i < group.spawns.size() && !match; i++) {
            const Spawn& spawn = tree.spawns[group.spawns[i]];
            match = SpawnMatch(spawn.name, pattern) || (guid && std::to_string(spawn.guid) == pattern);
        }

        this->m_groupMatches[g] = match;
    }
}

// ---- The tree (filled as it is opened: a map has tens of thousands of groups)

bool CSpawnToolDlg::HasChildren(NODE kind, uint32_t index) const {
    const SpawnTree& tree = this->m_spawns;

    switch (kind) {
        case NODE_REGION: {
            const SpawnRegion& region = tree.regions[index];

            for (uint32_t folder : region.folders) {
                if (this->HasChildren(NODE_FOLDER, folder)) {
                    return true;
                }
            }

            for (uint32_t group : region.groups) {
                if (this->m_groupMatches[group]) {
                    return true;
                }
            }

            return false;
        }
        case NODE_FOLDER:
            for (uint32_t group : tree.folders[index].groups) {
                if (this->m_groupMatches[group]) {
                    return true;
                }
            }

            return false;
        case NODE_GROUP:
            return tree.groups[index].spawns.size() > 1;
        default:
            return false;
    }
}

CString CSpawnToolDlg::NodeText(NODE kind, uint32_t index) const {
    const SpawnTree& tree = this->m_spawns;

    switch (kind) {
        case NODE_REGION:
            return Utf8ToCString(tree.regions[index].name);
        case NODE_FOLDER:
            return Utf8ToCString(tree.folders[index].name);
        case NODE_GROUP:
            return Utf8ToCString(tree.groups[index].name);
        default: {
            const Spawn& spawn = tree.spawns[index];
            CString text;
            text.Format(_T(" - %s %u"), spawn.type == SPAWNTYPE_CREATURE ? _T("creature") : _T("gameobject"),
                spawn.guid);
            return Utf8ToCString(spawn.name) + text;
        }
    }
}

HTREEITEM CSpawnToolDlg::InsertNode(HTREEITEM parent, NODE kind, uint32_t index) {
    int image = ICON_REGION;

    if (kind == NODE_FOLDER) {
        image = this->m_folderImage;
    } else if (kind == NODE_GROUP || kind == NODE_SPAWN) {
        // A group of several apart from a single spawn (a group of one, or a group's spawn).
        const uint32_t spawn = kind == NODE_GROUP ? this->m_spawns.groups[index].spawns.front() : index;
        const bool several = kind == NODE_GROUP && this->m_spawns.groups[index].spawns.size() > 1;
        const bool creature = this->m_spawns.spawns[spawn].type == SPAWNTYPE_CREATURE;
        image = several ? (creature ? ICON_CREATURE_GROUP : ICON_GAMEOBJECT_GROUP)
                        : (creature ? ICON_CREATURE : ICON_GAMEOBJECT);
    }

    const CString text = this->NodeText(kind, index);
    TVINSERTSTRUCT insert = {};
    insert.hParent = parent;
    insert.hInsertAfter = TVI_LAST;
    insert.item.mask = TVIF_TEXT | TVIF_PARAM | TVIF_CHILDREN | TVIF_IMAGE | TVIF_SELECTEDIMAGE;
    insert.item.pszText = const_cast<LPTSTR>(static_cast<LPCTSTR>(text));
    insert.item.lParam = MakeNode(kind, index);
    insert.item.cChildren = this->HasChildren(kind, index) ? 1 : 0;
    insert.item.iImage = image;
    insert.item.iSelectedImage = image;
    return this->m_tree.InsertItem(&insert);
}

void CSpawnToolDlg::InsertChildren(HTREEITEM item) {
    const LPARAM node = static_cast<LPARAM>(this->m_tree.GetItemData(item));
    const uint32_t index = NodeIndex(node);
    const SpawnTree& tree = this->m_spawns;

    switch (NodeKind(node)) {
        case NODE_REGION:
            for (uint32_t folder : tree.regions[index].folders) {
                if (this->HasChildren(NODE_FOLDER, folder)) {
                    this->InsertNode(item, NODE_FOLDER, folder);
                }
            }

            for (uint32_t group : tree.regions[index].groups) {
                if (this->m_groupMatches[group]) {
                    this->InsertNode(item, NODE_GROUP, group);
                }
            }

            break;
        case NODE_FOLDER:
            for (uint32_t group : tree.folders[index].groups) {
                if (this->m_groupMatches[group]) {
                    this->InsertNode(item, NODE_GROUP, group);
                }
            }

            break;
        case NODE_GROUP:
            for (uint32_t spawn : tree.groups[index].spawns) {
                this->InsertNode(item, NODE_SPAWN, spawn);
            }

            break;
        default:
            break;
    }

    this->UpdateChecks(this->m_tree.GetChildItem(item));
}

void CSpawnToolDlg::FillTree() {
    const SpawnTree& tree = this->m_spawns;
    const bool showEmpty = this->IsDlgButtonChecked(IDC_SPAWN_SHOW_EMPTY) == BST_CHECKED;

    this->m_tree.SetRedraw(FALSE);
    this->m_updating = true;
    this->m_tree.DeleteAllItems();
    this->m_updating = false;

    for (uint32_t r = 0; r < tree.regions.size(); r++) {
        if (showEmpty || this->HasChildren(NODE_REGION, r)) {
            this->InsertNode(TVI_ROOT, NODE_REGION, r);
        }
    }

    this->UpdateChecks(this->m_tree.GetRootItem());
    // The selection stays: its entry shows again if the filter shows it.
    this->FollowSelection();
    this->m_tree.SetRedraw(TRUE);
    this->m_tree.Invalidate();
    this->ShowSelection();

    size_t groups = 0;
    size_t spawns = 0;

    for (size_t g = 0; g < tree.groups.size(); g++) {
        if (this->m_groupMatches[g]) {
            groups++;
            spawns += tree.groups[g].spawns.size();
        }
    }

    CString status;

    if (this->m_pattern.empty()) {
        status.Format(_T("%zu spawns in %zu groups, %zu regions"), spawns, groups, tree.regions.size());
    } else {
        status.Format(_T("%zu spawns in %zu groups match (of %zu spawns)"), spawns, groups, tree.spawns.size());
    }

    this->m_treeStatus = status;
    this->ShowStatus(status);
}

void CSpawnToolDlg::OnItemExpanding(NMHDR* header, LRESULT* result) {
    const NMTREEVIEW* view = reinterpret_cast<NMTREEVIEW*>(header);
    *result = 0;

    if (view->action == TVE_EXPAND && !this->m_tree.GetChildItem(view->itemNew.hItem)) {
        this->InsertChildren(view->itemNew.hItem);
    }
}

void CSpawnToolDlg::ExpandAll(HTREEITEM item) {
    for (; item; item = this->m_tree.GetNextSiblingItem(item)) {
        const LPARAM node = static_cast<LPARAM>(this->m_tree.GetItemData(item));

        // Regions and folders, not the groups' spawns.
        if (NodeKind(node) == NODE_REGION || NodeKind(node) == NODE_FOLDER) {
            this->m_tree.Expand(item, TVE_EXPAND);
            this->ExpandAll(this->m_tree.GetChildItem(item));
        }
    }
}

void CSpawnToolDlg::OnExpandAll() {
    CWaitCursor wait;
    this->m_tree.SetRedraw(FALSE);
    this->ExpandAll(this->m_tree.GetRootItem());
    this->m_tree.SetRedraw(TRUE);
    this->m_tree.Invalidate();
}

void CSpawnToolDlg::OnCollapseAll() {
    this->m_tree.SetRedraw(FALSE);

    for (HTREEITEM item = this->m_tree.GetRootItem(); item; item = this->m_tree.GetNextSiblingItem(item)) {
        this->m_tree.Expand(item, TVE_COLLAPSE);
    }

    this->m_tree.SetRedraw(TRUE);
    this->m_tree.Invalidate();
}

// ---- Check boxes: which spawns are drawn in the world

void CSpawnToolDlg::CollectSpawns(LPARAM node, std::vector<uint32_t>& spawns) const {
    const SpawnTree& tree = this->m_spawns;
    const uint32_t index = NodeIndex(node);

    switch (NodeKind(node)) {
        case NODE_REGION:
            for (uint32_t folder : tree.regions[index].folders) {
                this->CollectSpawns(MakeNode(NODE_FOLDER, folder), spawns);
            }

            for (uint32_t group : tree.regions[index].groups) {
                if (this->m_groupMatches[group]) {
                    this->CollectSpawns(MakeNode(NODE_GROUP, group), spawns);
                }
            }

            break;
        case NODE_FOLDER:
            for (uint32_t group : tree.folders[index].groups) {
                if (this->m_groupMatches[group]) {
                    this->CollectSpawns(MakeNode(NODE_GROUP, group), spawns);
                }
            }

            break;
        case NODE_GROUP:
            spawns.insert(spawns.end(), tree.groups[index].spawns.begin(), tree.groups[index].spawns.end());
            break;
        case NODE_SPAWN:
            spawns.push_back(index);
            break;
    }
}

bool CSpawnToolDlg::IsChecked(NODE kind, uint32_t index) const {
    std::vector<uint32_t> spawns;
    this->CollectSpawns(MakeNode(kind, index), spawns);

    for (uint32_t spawn : spawns) {
        if (!this->m_spawns.spawns[spawn].shown) {
            return false;
        }
    }

    return true;
}

void CSpawnToolDlg::UpdateChecks(HTREEITEM item) {
    const bool updating = this->m_updating;
    this->m_updating = true;

    for (; item; item = this->m_tree.GetNextSiblingItem(item)) {
        const LPARAM node = static_cast<LPARAM>(this->m_tree.GetItemData(item));
        const bool checked = this->IsChecked(NodeKind(node), NodeIndex(node));

        if ((this->m_tree.GetCheck(item) != FALSE) != checked) {
            this->m_tree.SetCheck(item, checked);
        }

        this->UpdateChecks(this->m_tree.GetChildItem(item));
    }

    this->m_updating = updating;
}

static uint8_t SpawnFlags(bool shown) {
    return static_cast<uint8_t>(shown ? WOWEDITSPAWN_SHOWN : 0);
}

void CSpawnToolDlg::SetShown(LPARAM node, bool shown) {
    std::vector<uint32_t> spawns;
    this->CollectSpawns(node, spawns);

    for (uint32_t index : spawns) {
        Spawn& spawn = this->m_spawns.spawns[index];
        spawn.shown = shown;
        WowEditSetSpawnFlags(index, SpawnFlags(shown));
    }
}

void CSpawnToolDlg::OnTreeClick(NMHDR* header, LRESULT* result) {
    *result = 0;
    CPoint point;
    GetCursorPos(&point);
    this->m_tree.ScreenToClient(&point);
    UINT flags = 0;
    const HTREEITEM item = this->m_tree.HitTest(point, &flags);

    if (item && (flags & TVHT_ONITEMSTATEICON)) {
        this->PostMessage(WM_SPAWN_CHECK_TOGGLED, reinterpret_cast<WPARAM>(item));
    }
}

// Space toggles the selected item's check box, as a click does.
void CSpawnToolDlg::OnTreeKeyDown(NMHDR* header, LRESULT* result) {
    const NMTVKEYDOWN* key = reinterpret_cast<NMTVKEYDOWN*>(header);
    *result = 0;

    if (key->wVKey == VK_SPACE) {
        if (const HTREEITEM item = this->m_tree.GetSelectedItem()) {
            this->PostMessage(WM_SPAWN_CHECK_TOGGLED, reinterpret_cast<WPARAM>(item));
        }
    }
}

// The item's box as the tree left it: its spawns shown or not, and the boxes above and below it to match.
LRESULT CSpawnToolDlg::OnCheckToggled(WPARAM item, LPARAM) {
    const HTREEITEM toggled = reinterpret_cast<HTREEITEM>(item);
    this->SetShown(static_cast<LPARAM>(this->m_tree.GetItemData(toggled)), this->m_tree.GetCheck(toggled) != FALSE);
    this->UpdateChecks(this->m_tree.GetRootItem());
    return 0;
}

void CSpawnToolDlg::OnCheckAll() {
    for (HTREEITEM item = this->m_tree.GetRootItem(); item; item = this->m_tree.GetNextSiblingItem(item)) {
        this->SetShown(static_cast<LPARAM>(this->m_tree.GetItemData(item)), true);
    }

    this->UpdateChecks(this->m_tree.GetRootItem());
}

void CSpawnToolDlg::OnUncheckAll() {
    for (HTREEITEM item = this->m_tree.GetRootItem(); item; item = this->m_tree.GetNextSiblingItem(item)) {
        this->SetShown(static_cast<LPARAM>(this->m_tree.GetItemData(item)), false);
    }

    this->UpdateChecks(this->m_tree.GetRootItem());
}

// ---- The world: the spawns drawn, the selection, the camera

void CSpawnToolDlg::PushPoints() {
    const SpawnTree& tree = this->m_spawns;
    std::vector<WowEditSpawnPoint> points(tree.spawns.size());

    for (size_t i = 0; i < tree.spawns.size(); i++) {
        const Spawn& spawn = tree.spawns[i];
        WowEditSpawnPoint& point = points[i];
        point.guid = spawn.guid;
        point.x = spawn.x;
        point.y = spawn.y;
        point.z = spawn.z;
        point.facing = spawn.facing;
        std::copy(spawn.rotation, spawn.rotation + 4, point.rotation);
        point.scale = spawn.scale;
        point.displayId = spawn.displayId;
        point.kind = spawn.type == SPAWNTYPE_CREATURE ? WOWEDITSPAWN_CREATURE : WOWEDITSPAWN_GAMEOBJECT;
        point.flags = SpawnFlags(spawn.shown);
        point.name = spawn.name.c_str();
    }

    // The points given again take the spawns out of the selection.
    WowEditSetSpawnPoints(tree.GetMapId(), points.data(), static_cast<uint32_t>(points.size()));
    this->ReadSelection();
    this->ShowSelection();
}

// A group's or a spawn's spawns (a region's or a folder's are too many to select).
void CSpawnToolDlg::SelectFromTree() {
    const HTREEITEM item = this->m_tree.GetSelectedItem();
    const LPARAM node = item ? static_cast<LPARAM>(this->m_tree.GetItemData(item)) : 0;
    const NODE kind = item ? NodeKind(node) : NODE_REGION;
    std::vector<uint32_t> spawns;

    if (item && (kind == NODE_GROUP || kind == NODE_SPAWN)) {
        this->CollectSpawns(node, spawns);
    }

    // A region chosen with nothing selected leaves the rest of the editor's selection (map objects) as it is.
    if (spawns != this->m_selected) {
        WowEditSelectSpawns(spawns.data(), static_cast<uint32_t>(spawns.size()));
        this->ReadSelection();
    }

    this->ShowSelection();
}

void CSpawnToolDlg::ReadSelection() {
    this->m_selectionSerial = WowEditGetSelectionSerial();
    this->m_selected.clear();

    for (uint32_t i = 0; i < WowEditGetSelectionCount(); i++) {
        const WowEditSelectEntry* entry = WowEditGetSelection(i);

        if (!(entry->kind & WOWEDITSELECT_SPAWNS) || entry->mapId != this->m_spawns.GetMapId()) {
            continue;
        }

        const SPAWNTYPE type = entry->kind == WOWEDITSELECT_GAMEOBJECT ? SPAWNTYPE_GAMEOBJECT : SPAWNTYPE_CREATURE;
        const int32_t index = this->m_spawns.Find(type, entry->id);

        if (index >= 0) {
            this->m_selected.push_back(static_cast<uint32_t>(index));
        }
    }
}

// The root's items for a null parent.
HTREEITEM CSpawnToolDlg::FindChild(HTREEITEM parent, LPARAM node) {
    HTREEITEM item = parent ? this->m_tree.GetChildItem(parent) : this->m_tree.GetRootItem();

    for (; item; item = this->m_tree.GetNextSiblingItem(item)) {
        if (static_cast<LPARAM>(this->m_tree.GetItemData(item)) == node) {
            return item;
        }
    }

    return nullptr;
}

// The spawn's entry (its group's, with 'group'), its region, folder and group opened to it; null when the filter
// hides it.
HTREEITEM CSpawnToolDlg::OpenTo(uint32_t spawn, bool group) {
    const SpawnTree& tree = this->m_spawns;
    const uint32_t groupIndex = tree.spawns[spawn].group;

    if (groupIndex >= tree.groups.size() || !this->m_groupMatches[groupIndex]) {
        return nullptr;
    }

    const SpawnGroup& spawnGroup = tree.groups[groupIndex];
    const LPARAM path[3] = {
        MakeNode(NODE_REGION, spawnGroup.region),
        spawnGroup.folder >= 0 ? MakeNode(NODE_FOLDER, static_cast<uint32_t>(spawnGroup.folder)) : 0,
        MakeNode(NODE_GROUP, groupIndex),
    };
    HTREEITEM item = nullptr;

    for (LPARAM node : path) {
        if (!node) {
            continue;
        }

        // Filled as it is opened (OnItemExpanding), here before.
        if (item) {
            if (!this->m_tree.GetChildItem(item)) {
                this->InsertChildren(item);
            }

            this->m_tree.Expand(item, TVE_EXPAND);
        }

        item = this->FindChild(item, node);

        if (!item) {
            return nullptr;
        }
    }

    if (group || spawnGroup.spawns.size() == 1) {
        return item;
    }

    if (!this->m_tree.GetChildItem(item)) {
        this->InsertChildren(item);
    }

    this->m_tree.Expand(item, TVE_EXPAND);
    return this->FindChild(item, MakeNode(NODE_SPAWN, spawn));
}

void CSpawnToolDlg::FollowSelection() {
    const SpawnTree& tree = this->m_spawns;
    const HTREEITEM current = this->m_tree.GetSelectedItem();
    const NODE currentKind = current ? NodeKind(static_cast<LPARAM>(this->m_tree.GetItemData(current))) : NODE_REGION;
    HTREEITEM item = nullptr;

    if (this->m_selected.empty()) {
        // A region or a folder chosen selects no spawn: it stays.
        if (currentKind == NODE_REGION || currentKind == NODE_FOLDER) {
            return;
        }
    } else if (this->m_selected.size() == 1) {
        item = this->OpenTo(this->m_selected.front(), false);
    } else {
        // A whole group: its entry.
        const uint32_t group = tree.spawns[this->m_selected.front()].group;
        std::vector<uint32_t> selected = this->m_selected;
        std::vector<uint32_t> spawns = tree.groups[group].spawns;
        std::sort(selected.begin(), selected.end());
        std::sort(spawns.begin(), spawns.end());

        if (selected == spawns) {
            item = this->OpenTo(this->m_selected.front(), true);
        }
    }

    if (item == current) {
        return;
    }

    this->m_updating = true;
    this->m_tree.SelectItem(item);

    if (item) {
        this->m_tree.EnsureVisible(item);
    }

    this->m_updating = false;
}

// The selected spawns highlighted in the world are the engine's to draw (WowEditSpawns.h); here their paths.
void CSpawnToolDlg::ShowSelection() {
    const SpawnTree& tree = this->m_spawns;
    WowEditClearSpawnPaths();
    this->GetDlgItem(IDC_SPAWN_EDIT)->EnableWindow(this->m_selected.size() == 1);

    // Spawns of several entries selected: the count, in place of the tree's.
    if (this->m_selected.size() > 1 && !this->m_tree.GetSelectedItem()) {
        CString status;
        status.Format(_T("%zu spawns selected"), this->m_selected.size());
        this->ShowStatus(status);
    } else if (!this->m_treeStatus.IsEmpty()) {
        this->ShowStatus(this->m_treeStatus);
    }

    if (this->IsDlgButtonChecked(IDC_SPAWN_SHOW_PATHS) != BST_CHECKED) {
        return;
    }

    // The selected creatures' waypoints (creature_addon.path_id), in order.
    std::string error;
    WowEditDbRun(WOWEDITDATABASE_EMULATOR, DBACCESS_READ, error, [&](MySqlConnection& connection, std::string& failure) {
        const DbTable* waypoints = WowEditDbGetTable(WOWEDITDATABASE_EMULATOR, "waypoint_data", failure);

        if (!waypoints) {
            return false;
        }

        size_t drawn = 0;

        for (uint32_t index : this->m_selected) {
            const Spawn& spawn = tree.spawns[index];

            if (!spawn.pathId || drawn++ >= MAX_PATHS) {
                continue;
            }

            DbQuery query(*waypoints);
            query.AddColumn(waypoints->Qualify("position_x"));
            query.AddColumn(waypoints->Qualify("position_y"));
            query.AddColumn(waypoints->Qualify("position_z"));
            query.AddCondition(DbEquals(waypoints->Qualify("id"), spawn.pathId));
            query.SetOrder(waypoints->Qualify("point"), false);

            DbRows rows;

            if (!query.Run(connection, rows, failure)) {
                return false;
            }

            std::vector<C3Vector> path;

            for (size_t row = 0; row < rows.GetNumRows(); row++) {
                path.emplace_back(strtof(rows.Get(row, 0), nullptr), strtof(rows.Get(row, 1), nullptr),
                    strtof(rows.Get(row, 2), nullptr));
            }

            WowEditAddSpawnPath(path.data(), static_cast<uint32_t>(path.size()));
        }

        return true;
    });

    if (!error.empty()) {
        this->ShowStatus(_T("The paths could not be read: ") + Utf8ToCString(error));
    }
}

void CSpawnToolDlg::OnSelChanged(NMHDR* header, LRESULT* result) {
    *result = 0;

    if (this->m_updating) {
        return;
    }

    this->SelectFromTree();

    if (this->IsDlgButtonChecked(IDC_SPAWN_SNAP_ON_SELECT) == BST_CHECKED) {
        this->SnapCamera();
    }
}

void CSpawnToolDlg::OnShowPaths() {
    this->ShowSelection();
}

void CSpawnToolDlg::OnShowModels() {
    WowEditSetSpawnModels(this->IsDlgButtonChecked(IDC_SPAWN_SHOW_SPAWN_MODELS) == BST_CHECKED);
}

// ---- The world click actions

void CSpawnToolDlg::UpdateGroundClicks() {
    WowEditSetGroundClicks(this->IsWindowVisible() && this->IsDlgButtonChecked(IDC_SPAWN_ACTION_MOVE) == BST_CHECKED);
}

void CSpawnToolDlg::OnAction() {
    this->UpdateGroundClicks();
}

// A move of spawns, undone and redone by writing their rows back and again.
class CSpawnMoveUndo : public CWowEditUndoable {
    public:
    CSpawnMoveUndo(CSpawnToolDlg& tool, std::vector<SpawnMove>&& moves) : m_tool(tool), m_moves(std::move(moves)) {
    }

    const char* GetName() override {
        return this->m_moves.size() == 1 ? "Move Spawn" : "Move Spawns";
    }

    void Undo() override {
        this->Write(true);
    }

    void Redo() override {
        this->Write(false);
    }

    private:
    void Write(bool back) {
        std::string error;
        this->m_tool.WriteMoves(this->m_moves, back, back ? "Spawn Tool: Undo Move" : "Spawn Tool: Redo Move", error);

        if (!error.empty()) {
            WowEditDbReport(&this->m_tool, back ? _T("Undoing the move") : _T("Redoing the move"), error);
        }
    }

    CSpawnToolDlg& m_tool;
    std::vector<SpawnMove> m_moves;
};

static CWowEditSession* Session() {
    CWowEditDoc* document = theApp.GetDocument();
    return document ? document->GetSession() : nullptr;
}

std::vector<SpawnMove> CSpawnToolDlg::WriteMoves(const std::vector<SpawnMove>& moves, bool back, const char* tool,
    std::string& error) {
    std::vector<SpawnMove> written;
    CWowEditChange change(tool);
    static const char* const columns[3] = { "position_x", "position_y", "position_z" };

    WowEditDbRun(WOWEDITDATABASE_EMULATOR, DBACCESS_WRITE, error, [&](MySqlConnection& connection, std::string& failure) {
        for (const SpawnMove& move : moves) {
            const char* tableName = move.type == SPAWNTYPE_CREATURE ? "creature" : "gameobject";
            const DbTable* table = WowEditDbGetTable(WOWEDITDATABASE_EMULATOR, tableName, failure);

            if (!table) {
                return false;
            }

            DbRecord record(*table);

            if (!record.Load(connection, move.guid, failure)) {
                if (failure.empty()) {
                    failure = std::string(tableName) + " " + std::to_string(move.guid) + " is not in the database any more.";
                }

                return false;
            }

            const float* position = back ? move.from : move.to;
            const float facing = back ? move.fromFacing : move.toFacing;
            const float* rotation = back ? move.fromRotation : move.toRotation;
            const auto setColumn = [&](const char* name, float number) {
                char value[32];
                snprintf(value, sizeof(value), "%.9g", number);
                const int32_t column = table->FindColumn(name);
                return column >= 0 && record.SetValue(static_cast<size_t>(column), value, failure);
            };

            for (int i = 0; i < 3; i++) {
                if (!setColumn(columns[i], position[i])) {
                    return false;
                }
            }

            if (move.turned && !setColumn("orientation", facing)) {
                return false;
            }

            if (move.turned && move.rotated) {
                static const char* const rotationColumns[4] = { "rotation0", "rotation1", "rotation2", "rotation3" };

                for (int i = 0; i < 4; i++) {
                    if (!setColumn(rotationColumns[i], rotation[i])) {
                        return false;
                    }
                }
            }

            // The position logged as one change ("position": "x, y, z"), as a move changes it whole; the facing and
            // rotation as their columns.
            std::vector<DbChange> changes;
            record.GetChanges(changes);
            std::string oldPosition;
            std::string newPosition;
            bool moved = false;

            for (int i = 0; i < 3; i++) {
                const size_t column = static_cast<size_t>(table->FindColumn(columns[i]));
                oldPosition += (i ? ", " : "") + record.GetSavedValue(column);
                newPosition += (i ? ", " : "") + record.GetValue(column);
            }

            changes.erase(std::remove_if(changes.begin(), changes.end(),
                              [&](const DbChange& changed) {
                                  const std::string& name = table->GetColumn(changed.column).name;
                                  const bool position = name == columns[0] || name == columns[1] || name == columns[2];
                                  moved |= position;
                                  return position;
                              }),
                changes.end());

            if (!record.Update(connection, failure)) {
                return false;
            }

            if (moved) {
                change.AddNamed(WOWEDITDATABASE_EMULATOR, *table, move.guid, "position", oldPosition, newPosition);
            }

            if (!changes.empty()) {
                change.Add(WOWEDITDATABASE_EMULATOR, *table, move.guid, CHANGEACTION_CHANGE, changes);
            }
            written.push_back(move);

            // On the map read: moved in the tree and the world.
            const int32_t index = this->m_spawns.Find(move.type, move.guid);

            if (index >= 0) {
                Spawn& spawn = this->m_spawns.spawns[index];
                spawn.x = position[0];
                spawn.y = position[1];
                spawn.z = position[2];

                if (move.turned) {
                    spawn.facing = facing;

                    if (move.rotated) {
                        std::copy(rotation, rotation + 4, spawn.rotation);
                    }
                }

                WowEditMoveSpawnPoint(static_cast<uint32_t>(index), spawn.x, spawn.y, spawn.z, spawn.facing, move.rotated ? spawn.rotation : nullptr);
            }
        }

        return true;
    });

    change.Write(this);
    return written;
}

// The first selected spawn to the point; the others keep their places around it, each on the ground near its height
// (or at its height where there is none).
void CSpawnToolDlg::MoveSelection(const float* point) {
    CWowEditSession* session = Session();

    if (!session) {
        return;
    }

    if (this->m_selected.empty()) {
        this->ShowStatus(_T("Move: select the spawns to move, then click where they go."));
        return;
    }

    const Spawn& anchor = this->m_spawns.spawns[this->m_selected.front()];
    std::vector<SpawnMove> moves;

    for (uint32_t index : this->m_selected) {
        const Spawn& spawn = this->m_spawns.spawns[index];
        SpawnMove move;
        move.type = spawn.type;
        move.guid = spawn.guid;
        move.from[0] = spawn.x;
        move.from[1] = spawn.y;
        move.from[2] = spawn.z;
        move.to[0] = point[0] + (spawn.x - anchor.x);
        move.to[1] = point[1] + (spawn.y - anchor.y);
        move.to[2] = point[2] + (spawn.z - anchor.z);

        if (index != this->m_selected.front()) {
            float ground;

            if (WowEditGetGroundNear(move.to[0], move.to[1], move.to[2], &ground)) {
                move.to[2] = ground;
            }
        }

        moves.push_back(move);
    }

    std::string error;
    std::vector<SpawnMove> written = this->WriteMoves(moves, false, "Spawn Tool: Move", error);
    const size_t count = written.size();

    // What was written undoes, a failure part way included.
    if (count) {
        session->AddUndo(new CSpawnMoveUndo(*this, std::move(written)));
    }

    if (!error.empty()) {
        WowEditDbReport(this, _T("Moving the spawns"), error);
        return;
    }

    CString status;
    status.Format(count == 1 ? _T("Moved %zu spawn") : _T("Moved %zu spawns"), count);
    this->ShowStatus(status);
}

// ---- The drag

static const float TWO_PI = 6.2831853f;

// Within [0, 2 pi), as the server keeps an orientation.
static float WrapFacing(float facing) {
    facing = fmodf(facing, TWO_PI);
    return facing < 0.0f ? facing + TWO_PI : facing;
}

// A game object's rotation the client draws it with (WowEditSpawns.h): a unit quaternion.
static bool IsUnitRotation(const float* q) {
    return fabsf(q[0] * q[0] + q[1] * q[1] + q[2] * q[2] + q[3] * q[3] - 1.0f) < 0.01f;
}

// q turned by 'angle' about the world's up axis: the turn's quaternion (0, 0, sin, cos of half the angle) times q.
static void TurnRotation(const float* q, float angle, float* out) {
    const float s = sinf(angle * 0.5f);
    const float c = cosf(angle * 0.5f);
    out[0] = c * q[0] - s * q[1];
    out[1] = c * q[1] + s * q[0];
    out[2] = c * q[2] + s * q[3];
    out[3] = c * q[3] - s * q[2];
}

void CSpawnToolDlg::UpdateDrag() {
    const WowEditDrag& drag = WowEditGetDrag();

    if (!drag.active) {
        return;
    }

    if (!this->m_dragging) {
        // Nothing selected: the drag does nothing, and is taken once it ends.
        if (this->m_selected.empty()) {
            if (drag.released || drag.cancelled) {
                WowEditTakeDrag();
            } else {
                this->ShowStatus(_T("Drag: select the spawns to drag first."));
            }

            return;
        }

        this->BeginDrag();
    }

    if (drag.cancelled) {
        this->EndDrag(false);
        WowEditTakeDrag();
        return;
    }

    this->ShowDrag(drag);

    if (drag.released) {
        this->EndDrag(true);
        WowEditTakeDrag();
    }
}

void CSpawnToolDlg::BeginDrag() {
    this->m_dragging = true;
    this->m_dragSpawns = this->m_selected;
    this->m_dragMoves.clear();

    for (uint32_t index : this->m_dragSpawns) {
        const Spawn& spawn = this->m_spawns.spawns[index];
        SpawnMove move;
        move.type = spawn.type;
        move.guid = spawn.guid;
        move.from[0] = move.to[0] = spawn.x;
        move.from[1] = move.to[1] = spawn.y;
        move.from[2] = move.to[2] = spawn.z;
        move.fromFacing = move.toFacing = spawn.facing;
        move.rotated = spawn.type == SPAWNTYPE_GAMEOBJECT && IsUnitRotation(spawn.rotation);
        std::copy(spawn.rotation, spawn.rotation + 4, move.fromRotation);
        std::copy(spawn.rotation, spawn.rotation + 4, move.toRotation);
        this->m_dragMoves.push_back(move);
    }

    std::copy(this->m_dragMoves.front().from, this->m_dragMoves.front().from + 3, this->m_dragAnchor);
    std::copy(this->m_dragAnchor, this->m_dragAnchor + 3, this->m_dragShownAnchor);
    this->m_dragShownTurn = 0.0f;
    this->ShowStatus(WowEditGetDrag().held ? _T("Dragging: let go of the middle button to place, turn the wheel to turn (Shift: finer).") : _T("Turning: the wheel turns (Shift: finer), kept once it stops; hold the middle button to drag."));
}

// The first spawn on the ground under the cursor (where it last was over the sky), the others around it turned by the
// wheel, each on the ground near its height.
void CSpawnToolDlg::ShowDrag(const WowEditDrag& drag) {
    if (drag.moved && drag.hasGround) {
        this->m_dragAnchor[0] = drag.ground.x;
        this->m_dragAnchor[1] = drag.ground.y;
        this->m_dragAnchor[2] = drag.ground.z;
    }

    if (std::equal(this->m_dragAnchor, this->m_dragAnchor + 3, this->m_dragShownAnchor) && drag.turn == this->m_dragShownTurn) {
        return;
    }

    std::copy(this->m_dragAnchor, this->m_dragAnchor + 3, this->m_dragShownAnchor);
    this->m_dragShownTurn = drag.turn;
    const SpawnMove& first = this->m_dragMoves.front();
    const float c = cosf(drag.turn);
    const float s = sinf(drag.turn);

    for (size_t i = 0; i < this->m_dragMoves.size(); i++) {
        SpawnMove& move = this->m_dragMoves[i];
        const float dx = move.from[0] - first.from[0];
        const float dy = move.from[1] - first.from[1];
        move.to[0] = this->m_dragAnchor[0] + dx * c - dy * s;
        move.to[1] = this->m_dragAnchor[1] + dx * s + dy * c;
        move.to[2] = this->m_dragAnchor[2] + (move.from[2] - first.from[2]);

        if (i) {
            float ground;

            if (WowEditGetGroundNear(move.to[0], move.to[1], move.to[2], &ground)) {
                move.to[2] = ground;
            }
        }

        move.turned = drag.turn != 0.0f;
        move.toFacing = move.turned ? WrapFacing(move.fromFacing + drag.turn) : move.fromFacing;

        if (move.rotated) {
            TurnRotation(move.fromRotation, drag.turn, move.toRotation);
        }

        WowEditMoveSpawnPoint(this->m_dragSpawns[i], move.to[0], move.to[1], move.to[2], move.toFacing, move.rotated ? move.toRotation : nullptr);
    }
}

// Kept: the rows written, as one undo step; or the spawns put back where they were.
void CSpawnToolDlg::EndDrag(bool keep) {
    if (!this->m_dragging) {
        return;
    }

    this->m_dragging = false;
    std::vector<SpawnMove> moves;

    for (size_t i = 0; i < this->m_dragMoves.size(); i++) {
        const SpawnMove& move = this->m_dragMoves[i];

        if (keep && (move.turned || !std::equal(move.from, move.from + 3, move.to))) {
            moves.push_back(move);
        } else {
            WowEditMoveSpawnPoint(this->m_dragSpawns[i], move.from[0], move.from[1], move.from[2], move.fromFacing, move.rotated ? move.fromRotation : nullptr);
        }
    }

    this->m_dragSpawns.clear();
    this->m_dragMoves.clear();

    if (!keep) {
        this->ShowStatus(_T("Drag cancelled."));
        return;
    }

    CWowEditSession* session = Session();

    if (moves.empty() || !session) {
        this->ShowStatus(_T(""));
        return;
    }

    std::string error;
    std::vector<SpawnMove> written = this->WriteMoves(moves, false, "Spawn Tool: Drag", error);
    const size_t count = written.size();

    if (count) {
        session->AddUndo(new CSpawnMoveUndo(*this, std::move(written)));
    }

    if (!error.empty()) {
        // Those not written back where their rows say.
        for (size_t i = count; i < moves.size(); i++) {
            const int32_t index = this->m_spawns.Find(moves[i].type, moves[i].guid);

            if (index >= 0) {
                const Spawn& spawn = this->m_spawns.spawns[index];
                WowEditMoveSpawnPoint(static_cast<uint32_t>(index), spawn.x, spawn.y, spawn.z, spawn.facing, moves[i].rotated ? spawn.rotation : nullptr);
            }
        }

        WowEditDbReport(this, _T("Dragging the spawns"), error);
        return;
    }

    CString status;
    status.Format(count == 1 ? _T("Moved %zu spawn") : _T("Moved %zu spawns"), count);
    this->ShowStatus(status);
}

void CSpawnToolDlg::UpdateUndoButton() {
    CWowEditSession* session = Session();
    const bool spawnEdit = session && dynamic_cast<CSpawnMoveUndo*>(session->GetNextUndo()) != nullptr;
    CWnd* button = this->GetDlgItem(IDC_SPAWN_UNDO);

    if ((button->IsWindowEnabled() != FALSE) != spawnEdit) {
        button->EnableWindow(spawnEdit);
    }
}

// The editor's Undo, as Edit > Undo runs it.
void CSpawnToolDlg::OnUndo() {
    if (CWnd* frame = AfxGetMainWnd()) {
        frame->SendMessage(WM_COMMAND, ID_EDIT_UNDO);
    }
}

// To the selection's first spawn (a region's or a folder's first, for those).
void CSpawnToolDlg::SnapCamera() {
    std::vector<uint32_t> spawns = this->m_selected;
    const HTREEITEM item = this->m_tree.GetSelectedItem();

    if (spawns.empty() && item) {
        this->CollectSpawns(static_cast<LPARAM>(this->m_tree.GetItemData(item)), spawns);
    }

    if (spawns.empty()) {
        return;
    }

    const Spawn& spawn = this->m_spawns.spawns[spawns.front()];
    WowEditWorldLookAt(C3Vector(spawn.x, spawn.y, spawn.z));
}

void CSpawnToolDlg::OnSnapCamera() {
    this->SnapCamera();
}

// ---- Editing

// One spawn's row (creature or gameobject), in the row editor.
void CSpawnToolDlg::OnEditSelection() {
    if (this->m_selected.size() != 1) {
        return;
    }

    const uint32_t index = this->m_selected.front();
    Spawn& spawn = this->m_spawns.spawns[index];
    const char* tableName = spawn.type == SPAWNTYPE_CREATURE ? "creature" : "gameobject";
    std::string error;
    const DbTable* table = WowEditDbGetTable(WOWEDITDATABASE_EMULATOR, tableName, error);

    if (!table) {
        WowEditDbReport(this, _T("Reading the spawn"), error);
        return;
    }

    DbRecord record(*table);
    const bool loaded = WowEditDbRun(WOWEDITDATABASE_EMULATOR, DBACCESS_READ, error,
        [&](MySqlConnection& connection, std::string& failure) { return record.Load(connection, spawn.guid, failure); });

    if (!loaded) {
        WowEditDbReport(this, _T("Reading the spawn"), error);
        return;
    }

    CDbRecordDlg editor(this, WOWEDITDATABASE_EMULATOR, record, false);

    if (editor.DoModal() != IDOK) {
        return;
    }

    // Saved: where it stands now. A change of map or entry shows once the map is read again.
    spawn.x = static_cast<float>(record.GetFloat("position_x"));
    spawn.y = static_cast<float>(record.GetFloat("position_y"));
    spawn.z = static_cast<float>(record.GetFloat("position_z"));
    spawn.facing = static_cast<float>(record.GetFloat("orientation"));
    WowEditMoveSpawnPoint(index, spawn.x, spawn.y, spawn.z, spawn.facing);
}

// ---- History and Validate

void CSpawnToolDlg::OnHistory() {
    HistoryTarget creatures = { WOWEDITDATABASE_EMULATOR, "creature", {} };
    HistoryTarget gameObjects = { WOWEDITDATABASE_EMULATOR, "gameobject", {} };

    for (uint32_t index : this->m_selected) {
        const Spawn& spawn = this->m_spawns.spawns[index];
        (spawn.type == SPAWNTYPE_CREATURE ? creatures : gameObjects).keys.push_back(spawn.guid);
    }

    if (creatures.keys.empty() && gameObjects.keys.empty()) {
        this->ShowStatus(_T("History: select the spawns to show the changes of."));
        return;
    }

    std::vector<HistoryTarget> targets;

    for (const HistoryTarget* target : { &creatures, &gameObjects }) {
        if (!target->keys.empty()) {
            targets.push_back(*target);
        }
    }

    CString caption;

    if (this->m_selected.size() == 1) {
        const Spawn& spawn = this->m_spawns.spawns[this->m_selected.front()];
        caption.Format(_T("%s %u: %s"), spawn.type == SPAWNTYPE_CREATURE ? _T("creature") : _T("gameobject"), spawn.guid,
            static_cast<LPCTSTR>(Utf8ToCString(spawn.name)));
    } else {
        caption.Format(_T("%u spawns"), static_cast<uint32_t>(this->m_selected.size()));
    }

    CHistoryDlg history(this, caption, targets);
    history.DoModal();
}

void CSpawnToolDlg::SelectSpawn(uint32_t index) {
    WowEditSelectSpawns(&index, 1);
    this->ReadSelection();
    this->FollowSelection();
    this->ShowSelection();
    this->SnapCamera();
}

// What the server takes, from the spawns' rows.
struct SpawnRowFacts {
    bool found = false;
    bool template_ = false;
    int64_t spawnMask = 1;
    int64_t phaseMask = 1;
    int64_t movementType = 0;
    int64_t pathId = 0;
    int64_t waypoints = 0;
    bool flies = false; // creature_movement_override or creature_template_movement Flight
    double rotation[4] = {};
};

// A creature over this much above the ground is said (a flyer may be).
static const float FLOATING_HEIGHT = 4.0f;
// Spawns of the same entry nearer than this stand in the same place.
static const float DUPLICATE_DISTANCE = 0.5f;

void CSpawnToolDlg::OnValidate() {
    if (this->m_spawns.GetMapId() < 0) {
        return;
    }

    // The selection, or the checked spawns.
    std::vector<uint32_t> spawns = this->m_selected;
    const bool selection = !spawns.empty();

    if (!selection) {
        for (uint32_t i = 0; i < this->m_spawns.spawns.size(); i++) {
            if (this->m_spawns.spawns[i].shown) {
                spawns.push_back(i);
            }
        }
    }

    if (spawns.empty()) {
        this->ShowStatus(_T("Validate: select or check the spawns to check."));
        return;
    }

    CWaitCursor wait;
    std::unordered_map<uint64_t, SpawnRowFacts> facts; // by type << 32 | guid
    std::vector<ValidationIssue> issues;
    std::string error;

    const bool read = WowEditDbRun(WOWEDITDATABASE_EMULATOR, DBACCESS_READ, error, [&](MySqlConnection& connection,
                                                                                        std::string& failure) {
        // Whether a creature flies, where the server's tables say (TrinityCore's movement tables; older ones have none).
        std::string flight = "0";
        std::string flightJoins;
        std::string missing;
        const DbTable* override = WowEditDbGetTable(WOWEDITDATABASE_EMULATOR, "creature_movement_override", missing);
        const DbTable* movement = WowEditDbGetTable(WOWEDITDATABASE_EMULATOR, "creature_template_movement", missing);

        if (override && override->FindColumn("Flight") >= 0) {
            flightJoins += " LEFT JOIN creature_movement_override o ON o.SpawnId = c.guid";
            flight = "o.Flight";
        }

        if (movement && movement->FindColumn("Flight") >= 0) {
            flightJoins += " LEFT JOIN creature_template_movement m ON m.CreatureId = c.id";
            flight = flight == "0" ? std::string("m.Flight") : "COALESCE(" + flight + ", m.Flight)";
        }

        for (int type = 0; type < 2; type++) {
            std::vector<int64_t> guids;

            for (uint32_t index : spawns) {
                if (this->m_spawns.spawns[index].type == type) {
                    guids.push_back(this->m_spawns.spawns[index].guid);
                }
            }

            // The tables' own checks (their references).
            const char* tableName = type == SPAWNTYPE_CREATURE ? "creature" : "gameobject";
            const DbTable* table = WowEditDbGetTable(WOWEDITDATABASE_EMULATOR, tableName, failure);

            const size_t first = issues.size();

            if (!table || !WowEditValidateRows(connection, WOWEDITDATABASE_EMULATOR, *table, guids, issues, failure)) {
                return false;
            }

            for (size_t i = first; i < issues.size(); i++) {
                issues[i].tag = static_cast<uint32_t>(type);
            }

            static const size_t BATCH = 1000;

            for (size_t start = 0; start < guids.size(); start += BATCH) {
                std::string list;

                for (size_t i = start; i < guids.size() && i < start + BATCH; i++) {
                    list += (i != start ? "," : "") + std::to_string(guids[i]);
                }

                const std::string sql = type == SPAWNTYPE_CREATURE
                    ? "SELECT c.guid, t.entry IS NOT NULL, c.spawnMask, c.phaseMask, c.MovementType, "
                      "COALESCE(a.path_id, 0), (SELECT COUNT(*) FROM waypoint_data w WHERE w.id = a.path_id), 0, 0, 0, 0, "
                      "COALESCE(" + flight + ", 0) FROM creature c LEFT JOIN creature_template t ON t.entry = c.id "
                      "LEFT JOIN creature_addon a ON a.guid = c.guid" + flightJoins + " WHERE c.guid IN (" + list + ")"
                    : "SELECT g.guid, t.entry IS NOT NULL, g.spawnMask, g.phaseMask, 0, 0, 0, g.rotation0, g.rotation1, "
                      "g.rotation2, g.rotation3, 0 FROM gameobject g LEFT JOIN gameobject_template t ON t.entry = g.id "
                      "WHERE g.guid IN (" + list + ")";
                MySqlResult result;

                if (!connection.Query(sql, result)) {
                    failure = connection.GetError();
                    return false;
                }

                while (result.Next()) {
                    auto number = [&](uint32_t field) {
                        const char* text = result.GetField(field);
                        return text ? _strtoi64(text, nullptr, 10) : 0;
                    };

                    SpawnRowFacts row;
                    row.found = true;
                    row.template_ = number(1) != 0;
                    row.spawnMask = number(2);
                    row.phaseMask = number(3);
                    row.movementType = number(4);
                    row.pathId = number(5);
                    row.waypoints = number(6);
                    row.flies = number(11) != 0;

                    for (int i = 0; i < 4; i++) {
                        const char* text = result.GetField(7 + i);
                        row.rotation[i] = text ? atof(text) : 0.0;
                    }

                    facts[(static_cast<uint64_t>(type) << 32) | static_cast<uint64_t>(number(0))] = row;
                }
            }
        }

        return true;
    });

    if (!read) {
        WowEditDbReport(this, _T("The spawns could not be validated:"), error);
        return;
    }

    // The map's spawns by entry and place, for the duplicates.
    std::unordered_map<uint64_t, std::vector<uint32_t>> cells;
    auto cellKey = [](const Spawn& spawn, int dx, int dy) {
        const int64_t x = static_cast<int64_t>(std::floor(spawn.x)) + dx;
        const int64_t y = static_cast<int64_t>(std::floor(spawn.y)) + dy;
        return (static_cast<uint64_t>(spawn.entry) * 0x9E3779B97F4A7C15ull) ^ (static_cast<uint64_t>(spawn.type) << 63)
            ^ (static_cast<uint64_t>(x & 0xFFFFF) << 20) ^ static_cast<uint64_t>(y & 0xFFFFF);
    };

    for (uint32_t i = 0; i < this->m_spawns.spawns.size(); i++) {
        cells[cellKey(this->m_spawns.spawns[i], 0, 0)].push_back(i);
    }

    // The ground where the world around is loaded (its models and buildings too): near the camera, where the spawns
    // are drawn. Farther, a spawn on a building's floor would look floating over the terrain.
    float camera[3];
    WowEditWorldGetCameraPosition(camera);
    size_t groundUnchecked = 0;

    for (uint32_t index : spawns) {
        const Spawn& spawn = this->m_spawns.spawns[index];
        const bool creature = spawn.type == SPAWNTYPE_CREATURE;
        ValidationIssue issue;
        issue.row.Format(_T("%s %u: %s"), creature ? _T("creature") : _T("gameobject"), spawn.guid,
            static_cast<LPCTSTR>(Utf8ToCString(spawn.name)));
        issue.key = spawn.guid;
        issue.columnIndex = -1;
        issue.tag = spawn.type;

        auto add = [&](VALIDATIONSEVERITY severity, const TCHAR* column, const CString& problem) {
            issue.severity = severity;
            issue.column = column;
            issue.problem = problem;
            issues.push_back(issue);
        };

        CString problem;
        const auto found = facts.find((static_cast<uint64_t>(spawn.type) << 32) | spawn.guid);

        if (found == facts.end()) {
            add(VALIDATION_ERROR, _T(""), _T("The row is not in the database any more."));
            continue;
        }

        const SpawnRowFacts& row = found->second;

        if (!row.template_) {
            problem.Format(_T("No %s %u: the server does not spawn it."),
                creature ? _T("creature_template") : _T("gameobject_template"), spawn.entry);
            add(VALIDATION_ERROR, _T("id"), problem);
        }

        if (!row.spawnMask) {
            add(VALIDATION_ERROR, _T("spawnMask"), _T("0: it spawns in no difficulty."));
        }

        if (!row.phaseMask) {
            add(VALIDATION_ERROR, _T("phaseMask"), _T("0: it is in no phase, no player sees it."));
        }

        if (spawn.displayId <= 0) {
            add(VALIDATION_ERROR, creature ? _T("modelid") : _T(""), _T("No display: nothing shows."));
        } else if (creature ? !WowEditCreatureModelExists(spawn.displayId)
                            : !WowEditGameObjectModelExists(spawn.displayId)) {
            problem.Format(_T("Display %d has no model file."), spawn.displayId);
            add(VALIDATION_ERROR, creature ? _T("modelid") : _T(""), problem);
        }

        if (creature && row.pathId && !row.waypoints) {
            problem.Format(_T("Its path %lld has no waypoints (waypoint_data)."), row.pathId);
            add(VALIDATION_ERROR, _T("path_id"), problem);
        } else if (creature && row.movementType == 2 && !row.pathId) {
            add(VALIDATION_WARNING, _T("MovementType"), _T("Waypoint movement, but no path (creature_addon.path_id)."));
        }

        if (!creature) {
            const double length = row.rotation[0] * row.rotation[0] + row.rotation[1] * row.rotation[1]
                + row.rotation[2] * row.rotation[2] + row.rotation[3] * row.rotation[3];

            if (std::fabs(length - 1.0) > 0.01) {
                problem.Format(_T("Not a unit quaternion (length %.3f): the object is drawn scaled or not at all."),
                    std::sqrt(length));
                add(VALIDATION_WARNING, _T("rotation0-3"), problem);
            }
        }

        // The ground, near the camera.
        const float dx = spawn.x - camera[0];
        const float dy = spawn.y - camera[1];
        float below = 0.0f;
        float above = 0.0f;
        const bool nearby = dx * dx + dy * dy <= WOWEDIT_SPAWN_DRAW_RANGE * WOWEDIT_SPAWN_DRAW_RANGE;
        const bool hasBelow = nearby && WowEditGetGroundBetween(spawn.x, spawn.y, spawn.z + 0.5f, spawn.z - 500.0f, &below);
        const bool hasAbove = nearby && !hasBelow
            && WowEditGetGroundBetween(spawn.x, spawn.y, spawn.z + 500.0f, spawn.z + 0.5f, &above);

        if (!hasBelow && !hasAbove) {
            groundUnchecked++;
        } else if (!hasBelow) {
            problem.Format(_T("Under the ground? A surface %.1f yards over it and none loaded under it (or a cave the ")
                           _T("editor has not loaded)."),
                above - spawn.z);
            add(VALIDATION_WARNING, _T("position_z"), problem);
        } else if (creature && !row.flies && spawn.z - below > FLOATING_HEIGHT) {
            problem.Format(_T("%.1f yards above the ground (fine for a swimmer)."), spawn.z - below);
            add(VALIDATION_WARNING, _T("position_z"), problem);
        }

        // A duplicate: another spawn of the entry in the same place and region.
        for (int dx = -1; dx <= 1; dx++) {
            for (int dy = -1; dy <= 1; dy++) {
                const auto cell = cells.find(cellKey(spawn, dx, dy));

                if (cell == cells.end()) {
                    continue;
                }

                for (uint32_t other : cell->second) {
                    const Spawn& neighbour = this->m_spawns.spawns[other];

                    if (other == index || neighbour.type != spawn.type || neighbour.entry != spawn.entry
                        || this->m_spawns.groups[neighbour.group].region != this->m_spawns.groups[spawn.group].region) {
                        continue;
                    }

                    const float distance = std::sqrt((neighbour.x - spawn.x) * (neighbour.x - spawn.x)
                        + (neighbour.y - spawn.y) * (neighbour.y - spawn.y) + (neighbour.z - spawn.z) * (neighbour.z - spawn.z));

                    if (distance < DUPLICATE_DISTANCE) {
                        problem.Format(_T("Stands where %s %u stands (the same entry): a duplicate?"),
                            creature ? _T("creature") : _T("gameobject"), neighbour.guid);
                        add(VALIDATION_WARNING, _T("position"), problem);
                    }
                }
            }
        }
    }

    CString what;
    what.Format(selection ? (spawns.size() == 1 ? _T("%u selected spawn") : _T("%u selected spawns"))
                          : (spawns.size() == 1 ? _T("%u checked spawn") : _T("%u checked spawns")),
        static_cast<uint32_t>(spawns.size()));
    CString note;

    if (groundUnchecked) {
        note.Format(_T("Ground not checked for %u (farther than %.0f yards from the camera)."),
            static_cast<uint32_t>(groundUnchecked), WOWEDIT_SPAWN_DRAW_RANGE);
    }

    CValidationDlg::Show(this, what, std::move(issues), spawns.size(), [this](const ValidationIssue& issue) {
        const int32_t index = this->m_spawns.Find(static_cast<SPAWNTYPE>(issue.tag), static_cast<uint32_t>(issue.key));

        if (index >= 0) {
            this->SelectSpawn(static_cast<uint32_t>(index));
        }
    }, note);
}

void CSpawnToolDlg::OnTreeDblClick(NMHDR* header, LRESULT* result) {
    *result = 0;
    const HTREEITEM item = this->m_tree.GetSelectedItem();

    // A spawn, or a group of one: its row. Others open and close as the tree's own double click does.
    if (item && !this->m_tree.ItemHasChildren(item) && this->m_selected.size() == 1) {
        this->OnEditSelection();
        *result = 1;
    }
}
