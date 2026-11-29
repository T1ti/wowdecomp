#ifndef TOOLS_WOWEDITAPP_MAPDLG_H
#define TOOLS_WOWEDITAPP_MAPDLG_H

// WowEdit application: File > Open Map, the maps of Map.dbc (port; see WowEditApp.h).

#include "StdAfx.h"
#include <cstdint>

class CMapDlg : public CDialog {
    public:
    explicit CMapDlg(int32_t currentMapId, CWnd* parent = nullptr);

    // The map chosen, -1 for none.
    int32_t GetMapId() const;

    protected:
    BOOL OnInitDialog() override;
    void OnOK() override;
    void DoDataExchange(CDataExchange* dx) override;

    afx_msg void OnDblClickList(NMHDR* header, LRESULT* result);
    DECLARE_MESSAGE_MAP()

    private:
    CListCtrl m_list;
    int32_t m_currentMapId;
    int32_t m_mapId;
};

#endif
