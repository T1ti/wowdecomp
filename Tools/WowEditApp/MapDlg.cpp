#include "StdAfx.h"
#include "MapDlg.h"
#include "resource.h"
#include "WowEdit/Source/App/WowEditMapSession.h"

// See MapDlg.h.

enum MAPLISTCOLUMN {
    MAPLISTCOLUMN_ID = 0,
    MAPLISTCOLUMN_NAME = 1,
    MAPLISTCOLUMN_DIRECTORY = 2,
};

BEGIN_MESSAGE_MAP(CMapDlg, CDialog)
    ON_NOTIFY(NM_DBLCLK, IDC_MAP_LIST, &CMapDlg::OnDblClickList)
END_MESSAGE_MAP()

CMapDlg::CMapDlg(int32_t currentMapId, CWnd* parent) : CDialog(IDD_OPEN_MAP, parent) {
    this->m_currentMapId = currentMapId;
    this->m_mapId = -1;
}

int32_t CMapDlg::GetMapId() const {
    return this->m_mapId;
}

void CMapDlg::DoDataExchange(CDataExchange* dx) {
    CDialog::DoDataExchange(dx);
    DDX_Control(dx, IDC_MAP_LIST, this->m_list);
}

BOOL CMapDlg::OnInitDialog() {
    CDialog::OnInitDialog();

    this->m_list.SetExtendedStyle(LVS_EX_FULLROWSELECT | LVS_EX_GRIDLINES);
    this->m_list.InsertColumn(MAPLISTCOLUMN_ID, _T("ID"), LVCFMT_RIGHT, 50);
    this->m_list.InsertColumn(MAPLISTCOLUMN_NAME, _T("Name"), LVCFMT_LEFT, 200);
    this->m_list.InsertColumn(MAPLISTCOLUMN_DIRECTORY, _T("Directory"), LVCFMT_LEFT, 180);

    const uint32_t count = CWowEditMapSession::GetMapCount();
    int current = -1;

    for (uint32_t i = 0; i < count; i++) {
        const WowEditMapInfo info = CWowEditMapSession::GetMapInfo(i);
        CString id;
        id.Format(_T("%d"), info.id);

        const int item = this->m_list.InsertItem(static_cast<int>(i), id);
        this->m_list.SetItemText(item, MAPLISTCOLUMN_NAME, info.name);
        this->m_list.SetItemText(item, MAPLISTCOLUMN_DIRECTORY, info.directory);
        this->m_list.SetItemData(item, static_cast<DWORD_PTR>(static_cast<uint32_t>(info.id)));

        if (info.id == this->m_currentMapId) {
            current = item;
        }
    }

    if (current >= 0) {
        this->m_list.SetItemState(current, LVIS_SELECTED | LVIS_FOCUSED, LVIS_SELECTED | LVIS_FOCUSED);
        this->m_list.EnsureVisible(current, FALSE);
    }

    this->m_list.SetFocus();
    return FALSE;
}

void CMapDlg::OnOK() {
    const int item = this->m_list.GetNextItem(-1, LVNI_SELECTED);

    if (item < 0) {
        return;
    }

    this->m_mapId = static_cast<int32_t>(static_cast<uint32_t>(this->m_list.GetItemData(item)));
    CDialog::OnOK();
}

void CMapDlg::OnDblClickList(NMHDR* header, LRESULT* result) {
    *result = 0;
    this->OnOK();
}
