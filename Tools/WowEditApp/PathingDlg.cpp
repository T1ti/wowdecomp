#include "StdAfx.h"
#include "PathingDlg.h"
#include "PathingGenerateDlg.h"
#include "resource.h"
#include "WowEditApp.h"
#include "WowEditDoc.h"
#include "WowEditView.h"
#include "WoW/Common/MapDefs.h"
#include "WoW/Source/Object/GameObject.h"
#include "WowEdit/Source/App/WowEditMapSession.h"
#include "WowEdit/Source/App/WowEditPathing.h"
#include "WowEdit/Source/App/WowEditWorldView.h"

// See PathingDlg.h.

static const ULONGLONG INFO_INTERVAL = 500; // ms between two refreshes of the information box

// resource.h has a checkbox for each layer (WOWEDITPATHINGLAYER) and three for each group (WOWEDITPATHINGGROUP; the last
// two only where there are polygons), consecutive and in their order.
static_assert(IDC_PATHING_CONTACT_LINES - IDC_PATHING_M2 == NUM_WOWEDITPATHINGLAYERS - 1, "layer checkboxes out of order");
static_assert(IDC_PATHING_ALL_CONTACTS - IDC_PATHING_ALL_M2 == NUM_WOWEDITPATHINGGROUPS - 1, "group checkboxes out of order");
static_assert(IDC_PATHING_FILL_TERRAIN - IDC_PATHING_FILL_M2 == WOWEDITPATHINGGROUP_TERRAIN, "Fill checkboxes out of order");
static_assert(IDC_PATHING_OUTLINES_TERRAIN - IDC_PATHING_OUTLINES_M2 == WOWEDITPATHINGGROUP_TERRAIN, "Outlines checkboxes out of order");

// The building states offered; -1 all
static const struct {
    int32_t state;
    const TCHAR* name;
} s_states[] = {
    { DESTRUCTIBLE_STATE_INTACT, _T("Intact") },
    { DESTRUCTIBLE_STATE_DAMAGED, _T("Damaged") },
    { DESTRUCTIBLE_STATE_DESTROYED, _T("Destroyed") },
    { DESTRUCTIBLE_STATE_REBUILDING, _T("Rebuilding") },
    { -1, _T("All states, overlapping") },
};

static bool HasSession() {
    CWowEditDoc* document = theApp.GetDocument();
    return document && document->GetSession();
}

static void SetCheck(CWnd* dialog, int id, int state) {
    CButton* check = static_cast<CButton*>(dialog->GetDlgItem(id));

    if (check && check->GetCheck() != state) {
        check->SetCheck(state);
    }
}

// Of a group's layers: all, none or some
static int GetGroupCheck(WOWEDITPATHINGGROUP group) {
    bool isAny = false;
    bool isAll = true;

    for (int32_t layer = 0; layer < NUM_WOWEDITPATHINGLAYERS; layer++) {
        if (WowEditGetPathingLayerGroup(layer) == group) {
            const bool on = WowEditGetPathingLayer(layer);
            isAny |= on;
            isAll &= on;
        }
    }

    return isAll ? BST_CHECKED : isAny ? BST_INDETERMINATE : BST_UNCHECKED;
}

BEGIN_MESSAGE_MAP(CPathingDlg, CDialog)
    ON_WM_CTLCOLOR()
    ON_CONTROL_RANGE(BN_CLICKED, IDC_PATHING_M2, IDC_PATHING_CLASSIC, &CPathingDlg::OnCheckClicked)
    ON_CBN_SELCHANGE(IDC_PATHING_STATE, &CPathingDlg::OnStateChanged)
    ON_BN_CLICKED(IDC_PATHING_GENERATE, &CPathingDlg::OnGenerate)
END_MESSAGE_MAP()

CPathingDlg::CPathingDlg() {
    this->m_placed = false;
    this->m_infoTime = 0;
}

bool CPathingDlg::Create(CWnd* owner) {
    return CDialog::Create(IDD_PATHING_TOOL, owner) != FALSE;
}

BOOL CPathingDlg::OnInitDialog() {
    CDialog::OnInitDialog();

    for (int32_t layer = 0; layer < NUM_WOWEDITPATHINGLAYERS; layer++) {
        const CImVector color = WowEditGetPathingLayerColor(layer);
        this->m_brushes[layer].CreateSolidBrush(RGB(color.r, color.g, color.b));
    }

    CComboBox* states = static_cast<CComboBox*>(this->GetDlgItem(IDC_PATHING_STATE));

    for (const auto& state : s_states) {
        const int item = states->AddString(state.name);
        states->SetItemData(item, static_cast<DWORD_PTR>(static_cast<intptr_t>(state.state)));
    }

    this->UpdateControls();
    return TRUE;
}

void CPathingDlg::Place() {
    if (this->m_placed || !this->GetOwner()) {
        return;
    }

    CRect owner;
    this->GetOwner()->GetClientRect(&owner);
    this->GetOwner()->ClientToScreen(&owner);

    CRect window;
    this->GetWindowRect(&window);
    const int margin = 24;
    this->SetWindowPos(nullptr, owner.right - window.Width() - margin, owner.top + margin * 4, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
    this->m_placed = true;
}

void CPathingDlg::Refresh() {
    if (!this->GetSafeHwnd() || !HasSession()) {
        return;
    }

    this->UpdateControls();

    const ULONGLONG now = GetTickCount64();

    if (now - this->m_infoTime >= INFO_INTERVAL) {
        this->m_infoTime = now;
        this->UpdateInfo();
    }
}

// The checkboxes and lists from the view's settings.
void CPathingDlg::UpdateControls() {
    for (int32_t layer = 0; layer < NUM_WOWEDITPATHINGLAYERS; layer++) {
        SetCheck(this, IDC_PATHING_M2 + layer, WowEditGetPathingLayer(layer) ? BST_CHECKED : BST_UNCHECKED);
    }

    for (int32_t i = 0; i < NUM_WOWEDITPATHINGGROUPS; i++) {
        const WOWEDITPATHINGGROUP group = static_cast<WOWEDITPATHINGGROUP>(i);
        SetCheck(this, IDC_PATHING_ALL_M2 + i, GetGroupCheck(group));
        SetCheck(this, IDC_PATHING_FILL_M2 + i, WowEditGetPathingFill(group) ? BST_CHECKED : BST_UNCHECKED);
        SetCheck(this, IDC_PATHING_OUTLINES_M2 + i, WowEditGetPathingOutlines(group) ? BST_CHECKED : BST_UNCHECKED);
    }

    // Grayed while its program is not next to the editor.
    CWnd* generate = this->GetDlgItem(IDC_PATHING_GENERATE);
    const bool available = CPathingGenerateDlg::IsAvailable();

    if ((generate->IsWindowEnabled() != FALSE) != available) {
        generate->EnableWindow(available);
        generate->SetWindowText(available ? _T("&Generate PM4...") : _T("Generate PM4: MakePathing.exe is not next to the editor"));
    }

    SetCheck(this, IDC_PATHING_THROUGH, WowEditGetPathingThrough() ? BST_CHECKED : BST_UNCHECKED);
    SetCheck(this, IDC_PATHING_CULL, WowEditGetPathingCull() ? BST_CHECKED : BST_UNCHECKED);

    // The classic view does not use the layers' checkboxes.
    const bool classic = WowEditGetPathingClassic();
    SetCheck(this, IDC_PATHING_CLASSIC, classic ? BST_CHECKED : BST_UNCHECKED);

    for (int id = IDC_PATHING_M2; id <= IDC_PATHING_THROUGH; id++) {
        CWnd* control = this->GetDlgItem(id);

        if (control && (control->IsWindowEnabled() != FALSE) == classic) {
            control->EnableWindow(!classic);
        }
    }

    CComboBox* states = static_cast<CComboBox*>(this->GetDlgItem(IDC_PATHING_STATE));

    if (!states->GetDroppedState()) {
        const int32_t state = WowEditGetPathingBuildingState();
        int item = -1;

        for (int i = 0; i < states->GetCount(); i++) {
            if (static_cast<int32_t>(static_cast<intptr_t>(states->GetItemData(i))) == state) {
                item = i;
                break;
            }
        }

        if (states->GetCurSel() != item) {
            states->SetCurSel(item);
        }
    }
}

// A layer's checkbox has the layer's color behind it.
HBRUSH CPathingDlg::OnCtlColor(CDC* dc, CWnd* control, UINT type) {
    const int32_t layer = control->GetDlgCtrlID() - IDC_PATHING_M2;

    if (type == CTLCOLOR_STATIC && layer >= 0 && layer < NUM_WOWEDITPATHINGLAYERS) {
        const CImVector color = WowEditGetPathingLayerColor(layer);
        dc->SetBkColor(RGB(color.r, color.g, color.b));
        return this->m_brushes[layer];
    }

    return CDialog::OnCtlColor(dc, control, type);
}

void CPathingDlg::OnCheckClicked(UINT id) {
    if (HasSession()) {
        const bool on = static_cast<CButton*>(this->GetDlgItem(id))->GetCheck() == BST_CHECKED;

        if (id == IDC_PATHING_THROUGH) {
            WowEditSetPathingThrough(on);
        } else if (id == IDC_PATHING_CULL) {
            WowEditSetPathingCull(on);
        } else if (id == IDC_PATHING_CLASSIC) {
            WowEditSetPathingClassic(on);
        } else if (id >= IDC_PATHING_OUTLINES_M2) {
            WowEditSetPathingOutlines(static_cast<WOWEDITPATHINGGROUP>(id - IDC_PATHING_OUTLINES_M2), on);
        } else if (id >= IDC_PATHING_FILL_M2) {
            WowEditSetPathingFill(static_cast<WOWEDITPATHINGGROUP>(id - IDC_PATHING_FILL_M2), on);
        } else if (id >= IDC_PATHING_ALL_M2) {
            // Not switched by the click itself: all on, and off when they are
            const WOWEDITPATHINGGROUP group = static_cast<WOWEDITPATHINGGROUP>(id - IDC_PATHING_ALL_M2);
            WowEditSetPathingGroup(group, GetGroupCheck(group) != BST_CHECKED);
        } else {
            WowEditSetPathingLayer(static_cast<int32_t>(id - IDC_PATHING_M2), on);
        }
    }

    this->UpdateControls();
    this->ReturnFocusToView();
}

void CPathingDlg::OnStateChanged() {
    CComboBox* states = static_cast<CComboBox*>(this->GetDlgItem(IDC_PATHING_STATE));
    const int item = states->GetCurSel();

    if (HasSession() && item >= 0) {
        WowEditSetPathingBuildingState(static_cast<int32_t>(static_cast<intptr_t>(states->GetItemData(item))));
    }

    this->ReturnFocusToView();
}

// The files are made from the project as it is saved. The view reads them again when it is on.
void CPathingDlg::OnGenerate() {
    if (!HasSession() || !theApp.GetDocument()->AskToSave(_T("in the pathing"))) {
        return;
    }

    const int32_t mapId = theApp.GetDocument()->GetMapId();
    CString map;

    for (uint32_t i = 0; i < CWowEditMapSession::GetMapCount(); i++) {
        const WowEditMapInfo info = CWowEditMapSession::GetMapInfo(i);

        if (info.id == mapId) {
            map = info.directory;
        }
    }

    const uint32_t tile = WowEditWorldGetCameraTile();
    CPathingGenerateDlg dialog(mapId, map, tile % MAP_AREAS_PER_AXIS, tile / MAP_AREAS_PER_AXIS, AfxGetMainWnd());
    dialog.DoModal();

    if (dialog.HasRun() && WowEditGetPathing()) {
        WowEditSetPathing(false);
        WowEditSetPathing(true);
    }

    this->ReturnFocusToView();
}

// What the tile under the camera holds, and the tiles in view.
void CPathingDlg::UpdateInfo() {
    const WowEditPathingInfo& info = WowEditGetPathingInfo();
    CString text;
    CString line;

    if (!WowEditGetPathing()) {
        text += _T("The Pathing view is off (Display bar: View Pathing).\r\n\r\n");
    } else if (info.tileX < 0 || info.tileY < 0) {
        text += _T("The camera is outside the map's tiles.\r\n\r\n");
    } else {
        line.Format(_T("Tile %d, %d\r\n%hs\r\n"), info.tileX, info.tileY, info.path);
        text += line;

        if (!info.read) {
            text += _T("Not read yet.\r\n");
        } else if (!info.found) {
            text += _T("No PM4 file for this tile.\r\n");
        } else {
            line.Format(_T("Floors: %u, portals: %u, ground contacts: %u, terrain cells: %u\r\n"), info.floors, info.portals, info.contacts,
                info.terrainCells);
            text += line;

            if (info.chunksWaiting) {
                line.Format(_T("  %u ADT chunks not loaded yet: their cells are not on the ground yet\r\n"), info.chunksWaiting);
                text += line;
            }

            line.Format(_T("Size: %u by %u yards, %u high (MSHD)\r\n"), info.header[2], info.header[0], info.header[1]);
            text += line;
        }

        line.Format(_T("\r\nIn view: %u tiles, %u floors, %u portals, %u terrain cells\r\n"), info.tilesInView, info.floorsInView,
            info.portalsInView, info.terrainCellsInView);
        text += line;
        line.Format(_T("Drawn: %u of %u parts (the others out of view), %u draw calls, %u triangles, %u lines\r\n\r\n"), info.partsDrawn,
            info.partsInView, info.drawCalls, info.trianglesDrawn, info.linesDrawn);
        text += line;

        if (info.found) {
            text += _T("On this tile, by layer:\r\n");

            for (int32_t layer = 0; layer < NUM_WOWEDITPATHINGLAYERS; layer++) {
                CString name;
                CString group;
                this->GetDlgItemText(IDC_PATHING_M2 + layer, name);
                this->GetDlgItemText(IDC_PATHING_ALL_M2 + WowEditGetPathingLayerGroup(layer), group);

                if (!layer || WowEditGetPathingLayerGroup(layer) != WowEditGetPathingLayerGroup(layer - 1)) {
                    text += group + _T("\r\n");
                }

                line.Format(_T("  %s: %u\r\n"), name.GetString(), info.layerCounts[layer]);
                text += line;
            }
        }
    }

    CString current;
    this->GetDlgItemText(IDC_PATHING_INFO, current);

    if (current != text) {
        // Keep the box scrolled where it was.
        CEdit* edit = static_cast<CEdit*>(this->GetDlgItem(IDC_PATHING_INFO));
        const int first = edit->GetFirstVisibleLine();
        edit->SetWindowText(text);
        edit->LineScroll(first);
    }
}

// Enter: nothing to apply.
void CPathingDlg::OnOK() {
    this->ReturnFocusToView();
}

// Esc or the close button: puts the tool down, which hides the window.
void CPathingDlg::OnCancel() {
    if (CWowEditDoc* document = theApp.GetDocument()) {
        document->GetPathingTool().SetUp(false);
    }

    this->ShowWindow(SW_HIDE);
}

// The keyboard back to the 3D view, so the camera keys keep working.
void CPathingDlg::ReturnFocusToView() {
    if (CWowEditView* view = theApp.GetView()) {
        view->SetFocus();
    }
}
