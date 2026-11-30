#include "StdAfx.h"
#include "WorldDlg.h"
#include "resource.h"
#include "WowEditApp.h"
#include "WowEditDoc.h"
#include "WowEdit/Source/App/WowEditMapSession.h"

// See WorldDlg.h.

enum MAPLISTCOLUMN {
    MAPLISTCOLUMN_ID = 0,
    MAPLISTCOLUMN_NAME = 1,
    MAPLISTCOLUMN_DIRECTORY = 2,
};

BEGIN_MESSAGE_MAP(CWorldDlg, CDialog)
    ON_WM_SIZE()
    ON_WM_GETMINMAXINFO()
    ON_NOTIFY(NM_DBLCLK, IDC_MAP_LIST, &CWorldDlg::OnDblClickList)
END_MESSAGE_MAP()

CWorldDlg::CWorldDlg() {
    this->m_shownMapId = -1;
    this->m_filled = false;
    this->m_placed = false;
}

bool CWorldDlg::Create(CWnd* owner) {
    return CDialog::Create(IDD_WORLD_TOOL, owner) != FALSE;
}

BOOL CWorldDlg::OnInitDialog() {
    CDialog::OnInitDialog();

    this->m_list.SubclassDlgItem(IDC_MAP_LIST, this);
    this->m_list.SetExtendedStyle(LVS_EX_FULLROWSELECT | LVS_EX_GRIDLINES | LVS_EX_DOUBLEBUFFER);
    this->m_list.InsertColumn(MAPLISTCOLUMN_ID, _T("ID"), LVCFMT_RIGHT, 50);
    this->m_list.InsertColumn(MAPLISTCOLUMN_NAME, _T("Name"), LVCFMT_LEFT, 200);
    this->m_list.InsertColumn(MAPLISTCOLUMN_DIRECTORY, _T("Directory"), LVCFMT_LEFT, 160);

    // The layout the window grows from.
    CRect client;
    this->GetClientRect(&client);
    this->m_initialClient = client.Size();

    CRect window;
    this->GetWindowRect(&window);
    this->m_minimumSize = window.Size();

    for (CWnd* child = this->GetWindow(GW_CHILD); child; child = child->GetWindow(GW_HWNDNEXT)) {
        Child entry;
        entry.window = child->GetSafeHwnd();
        child->GetWindowRect(&entry.rect);
        this->ScreenToClient(&entry.rect);
        this->m_children.push_back(entry);
    }

    return TRUE;
}

void CWorldDlg::Place() {
    if (this->m_placed || !this->GetOwner()) {
        return;
    }

    CRect owner;
    this->GetOwner()->GetClientRect(&owner);
    this->GetOwner()->ClientToScreen(&owner);

    const int margin = 24;
    this->SetWindowPos(nullptr, owner.left + margin * 4, owner.top + margin * 4, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
    this->m_placed = true;
}

// The maps are Map.dbc's, there once the engine has read the client database.
void CWorldDlg::FillList() {
    const uint32_t count = CWowEditMapSession::GetMapCount();

    if (this->m_filled || !count) {
        return;
    }

    for (uint32_t i = 0; i < count; i++) {
        const WowEditMapInfo info = CWowEditMapSession::GetMapInfo(i);
        CString id;
        id.Format(_T("%d"), info.id);

        const int item = this->m_list.InsertItem(static_cast<int>(i), id);
        this->m_list.SetItemText(item, MAPLISTCOLUMN_NAME, info.name);
        this->m_list.SetItemText(item, MAPLISTCOLUMN_DIRECTORY, info.directory);
        this->m_list.SetItemData(item, static_cast<DWORD_PTR>(static_cast<uint32_t>(info.id)));
    }

    this->m_filled = true;
    this->m_shownMapId = -1;
}

int CWorldDlg::FindItem(int32_t mapId) {
    for (int i = 0; i < this->m_list.GetItemCount(); i++) {
        if (static_cast<int32_t>(static_cast<uint32_t>(this->m_list.GetItemData(i))) == mapId) {
            return i;
        }
    }

    return -1;
}

void CWorldDlg::Refresh() {
    if (!this->GetSafeHwnd()) {
        return;
    }

    this->FillList();

    CWowEditDoc* document = theApp.GetDocument();
    const int32_t mapId = document ? document->GetMapId() : -1;

    if (mapId == this->m_shownMapId) {
        return;
    }

    // The map that opened, selected and in sight.
    this->m_shownMapId = mapId;
    const int item = this->FindItem(mapId);

    if (item >= 0) {
        this->m_list.SetItemState(item, LVIS_SELECTED | LVIS_FOCUSED, LVIS_SELECTED | LVIS_FOCUSED);
        this->m_list.EnsureVisible(item, FALSE);
    }
}

// Open, Enter or a double click: the selected map.
void CWorldDlg::OnOK() {
    const int item = this->m_list.GetNextItem(-1, LVNI_SELECTED);
    CWowEditDoc* document = theApp.GetDocument();

    if (item < 0 || !document) {
        return;
    }

    const int32_t mapId = static_cast<int32_t>(static_cast<uint32_t>(this->m_list.GetItemData(item)));

    if (mapId != document->GetMapId()) {
        document->ChangeMap(mapId);
    }

    // The selection goes back to the map that is open, whether this one opened or not.
    this->m_shownMapId = -1;
    this->Refresh();
}

// Esc or the close button: hides it (the frame keeps it for the next time).
void CWorldDlg::OnCancel() {
    this->ShowWindow(SW_HIDE);
}

void CWorldDlg::OnDblClickList(NMHDR* header, LRESULT* result) {
    *result = 0;
    this->OnOK();
}

void CWorldDlg::OnSize(UINT type, int cx, int cy) {
    CDialog::OnSize(type, cx, cy);

    if (this->m_children.empty() || type == SIZE_MINIMIZED) {
        return;
    }

    // The list takes the room; the button keeps to the bottom right.
    const int dx = cx - this->m_initialClient.cx;
    const int dy = cy - this->m_initialClient.cy;
    HDWP positions = BeginDeferWindowPos(static_cast<int>(this->m_children.size()));

    for (const Child& child : this->m_children) {
        CRect rect = child.rect;

        if (::GetDlgCtrlID(child.window) == IDC_MAP_LIST) {
            rect.right += dx;
            rect.bottom += dy;
        } else {
            rect.OffsetRect(dx, dy);
        }

        if (positions) {
            positions = DeferWindowPos(positions, child.window, nullptr, rect.left, rect.top, rect.Width(), rect.Height(), SWP_NOZORDER | SWP_NOACTIVATE);
        }
    }

    if (positions) {
        EndDeferWindowPos(positions);
    }
}

void CWorldDlg::OnGetMinMaxInfo(MINMAXINFO* info) {
    CDialog::OnGetMinMaxInfo(info);

    if (this->m_minimumSize.cx > 0) {
        info->ptMinTrackSize.x = this->m_minimumSize.cx * 2 / 3;
        info->ptMinTrackSize.y = this->m_minimumSize.cy / 2;
    }
}
