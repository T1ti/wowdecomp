#include "StdAfx.h"
#include "PathingDlg.h"
#include "PathingGenerateDlg.h"
#include "resource.h"
#include "WowEditApp.h"
#include "WowEditDoc.h"
#include "WowEditView.h"
#include "WoW/Common/MapDefs.h"
#include "WowEdit/Source/App/WowEditMapSession.h"
#include "WowEdit/Source/App/WowEditPathing.h"
#include "WowEdit/Source/App/WowEditWorldView.h"

// See PathingDlg.h.

static const ULONGLONG INFO_INTERVAL = 500; // ms between two refreshes of the information box

// The layer checkboxes, in WOWEDITPATHINGLAYER order (resource.h keeps them consecutive), then Fills and Outlines.
static_assert(IDC_PATHING_TERRAIN_OBJECT - IDC_PATHING_FLOORS_M2 == NUM_WOWEDITPATHINGLAYERS - 1, "layer checkboxes out of order");
static_assert(IDC_PATHING_FILL == IDC_PATHING_FLOORS_M2 + NUM_WOWEDITPATHINGLAYERS, "Fills after the layers");
static_assert(IDC_PATHING_OUTLINES == IDC_PATHING_FILL + 1, "Outlines after Fills");

// The building states offered: -1 all, 0 intact, 1..3 the MDBH alternatives.
static const struct {
    int32_t state;
    const TCHAR* name;
} s_states[] = {
    { 0, _T("0: intact") },
    { 1, _T("1: alternative 1") },
    { 2, _T("2: alternative 2") },
    { 3, _T("3: alternative 3") },
    { -1, _T("All states, overlapping") },
};

static bool HasSession() {
    CWowEditDoc* document = theApp.GetDocument();
    return document && document->GetSession();
}

static void SetCheck(CWnd* dialog, int id, bool on) {
    CButton* check = static_cast<CButton*>(dialog->GetDlgItem(id));

    if ((check->GetCheck() == BST_CHECKED) != on) {
        check->SetCheck(on ? BST_CHECKED : BST_UNCHECKED);
    }
}

BEGIN_MESSAGE_MAP(CPathingDlg, CDialog)
    ON_CONTROL_RANGE(BN_CLICKED, IDC_PATHING_FLOORS_M2, IDC_PATHING_OUTLINES, &CPathingDlg::OnLayerClicked)
    ON_CBN_SELCHANGE(IDC_PATHING_PORTAL_STYLE, &CPathingDlg::OnPortalStyleChanged)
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

    CComboBox* style = static_cast<CComboBox*>(this->GetDlgItem(IDC_PATHING_PORTAL_STYLE));
    style->AddString(_T("Rectangles"));
    style->AddString(_T("Rectangles and planes"));

    CComboBox* states = static_cast<CComboBox*>(this->GetDlgItem(IDC_PATHING_STATE));

    for (const auto& state : s_states) {
        const int item = states->AddString(state.name);
        states->SetItemData(item, static_cast<DWORD_PTR>(static_cast<intptr_t>(state.state)));
    }

    this->GetDlgItem(IDC_PATHING_GENERATE)->EnableWindow(CPathingGenerateDlg::IsAvailable());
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
        SetCheck(this, IDC_PATHING_FLOORS_M2 + layer, WowEditGetPathingLayer(layer));
    }

    SetCheck(this, IDC_PATHING_FILL, WowEditGetPathingFill());
    SetCheck(this, IDC_PATHING_OUTLINES, WowEditGetPathingOutlines());

    CComboBox* style = static_cast<CComboBox*>(this->GetDlgItem(IDC_PATHING_PORTAL_STYLE));
    const int styleItem = WowEditGetPathingPortalPlanes() ? 1 : 0;

    if (style->GetCurSel() != styleItem && !style->GetDroppedState()) {
        style->SetCurSel(styleItem);
    }

    style->EnableWindow(WowEditGetPathingLayer(WOWEDITPATHINGLAYER_PORTALS) ? TRUE : FALSE);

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

void CPathingDlg::OnLayerClicked(UINT id) {
    if (HasSession()) {
        const bool on = static_cast<CButton*>(this->GetDlgItem(id))->GetCheck() == BST_CHECKED;

        if (id == IDC_PATHING_FILL) {
            WowEditSetPathingFill(on);
        } else if (id == IDC_PATHING_OUTLINES) {
            WowEditSetPathingOutlines(on);
        } else {
            WowEditSetPathingLayer(static_cast<int32_t>(id - IDC_PATHING_FLOORS_M2), on);
        }
    }

    this->UpdateControls();
    this->ReturnFocusToView();
}

void CPathingDlg::OnPortalStyleChanged() {
    if (HasSession()) {
        WowEditSetPathingPortalPlanes(static_cast<CComboBox*>(this->GetDlgItem(IDC_PATHING_PORTAL_STYLE))->GetCurSel() == 1);
    }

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
    CPathingGenerateDlg dialog(map, tile % MAP_AREAS_PER_AXIS, tile / MAP_AREAS_PER_AXIS, AfxGetMainWnd());
    dialog.DoModal();

    if (dialog.HasRun() && WowEditGetPathing()) {
        WowEditSetPathing(false);
        WowEditSetPathing(true);
    }

    this->ReturnFocusToView();
}

// What the tile under the camera holds, the tiles in view, and the colors' legend.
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
            line.Format(_T("Floors: %u (%u linked to a neighboring tile, %u under WMO liquid)\r\n"), info.floors, info.neighborLinks,
                        info.underLiquidFloors);
            text += line;
            line.Format(_T("Portals: %u\r\n"), info.portals);
            text += line;
            line.Format(_T("Terrain cells: %u (walkable %u, steep %u, liquid %u, under objects %u)\r\n"), info.terrainCells,
                info.terrainCellsByKind[0], info.terrainCellsByKind[1], info.terrainCellsByKind[2], info.terrainCellsByKind[3]);
            text += line;

            if (info.chunksWaiting) {
                line.Format(_T("  %u ADT chunks not loaded yet: their cells are not on the ground yet\r\n"), info.chunksWaiting);
                text += line;
            }

            line.Format(_T("Ground contacts (MPRL): %u\r\n"), info.contacts);
            text += line;
            line.Format(_T("Size: %u by %u yards, %u high (MSHD)\r\n"), info.header[2], info.header[0], info.header[1]);
            text += line;
        }

        line.Format(_T("\r\nIn view: %u tiles, %u floors, %u portals, %u terrain cells\r\n"), info.tilesInView, info.floorsInView,
            info.portalsInView, info.terrainCellsInView);
        text += line;
        line.Format(_T("Drawn: %u of %u parts (the others out of view), %u draw calls, %u triangles, %u lines\r\n\r\n"), info.partsDrawn,
            info.partsInView, info.drawCalls, info.trianglesDrawn, info.linesDrawn);
        text += line;
    }

    text += _T("Floors (MSUR class):\r\n")
            _T("  blue: M2 doodads (3)\r\n")
            _T("  yellow / orange: WMO indoor groups (0x10 / 0x11)\r\n")
            _T("  green / magenta: WMO outdoor groups (0x12 / 0x13)\r\n")
            _T("  violet: under WMO liquid (0x14 / 0x15)\r\n")
            _T("  white outline: linked to a neighboring tile\r\n")
            _T("Portals (MSLK flags):\r\n")
            _T("  red: edge partly shared, or a step down (0x02)\r\n")
            _T("  blue: a step up (0x08)\r\n")
            _T("  pale cyan: target edge not collinear (0x04)\r\n")
            _T("Terrain cells (MPRR):\r\n")
            _T("  pale green: walkable; red: too steep (53 degrees, per 2-cell square)\r\n")
            _T("  blue: liquid; dark blue: liquid with an object in it\r\n")
            _T("  amber: under an object; cyan: liquid under an object\r\n")
            _T("Ground contacts (MPRL):\r\n")
            _T("  yellow tick, line to its floor (orange: inside the floor)\r\n")
            _T("Path graph (MSCN): pale lines, floor point to portal points\r\n");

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
