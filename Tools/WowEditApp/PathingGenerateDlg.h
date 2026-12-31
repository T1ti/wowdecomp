#ifndef TOOLS_WOWEDITAPP_PATHINGGENERATEDLG_H
#define TOOLS_WOWEDITAPP_PATHINGGENERATEDLG_H

// WowEdit application: the Pathing Tool's Generate PM4 (port addition).
//
// Makes the pathing files of the open map in the project's folder, from the project's files as they are saved and the
// game's: MakePathing.exe (WoW/Tools/MakePathing), next to WowEdit64.exe, does the work (ToolRunDlg.h). Of the whole
// map only the tiles that have changed are made. The list shows the tool's settings and constants, which it prints itself
// (MakePathing -c), in the version chosen. docs/MakePathing.md.
//
// Which models a destructible building breaks into is in no file of the map: the server's game object names the row of
// DestructibleModelData.dbc. Before the tool runs, those of the server's database go into <map>.buildings beside the
// tiles, where it reads them (WoW/Tools/MakePathing/PathBuildings.h). Without the database the last file stays.

#include "StdAfx.h"
#include <cstdint>
#include "ToolRunDlg.h"

class CPathingGenerateDlg : public CToolRunDlg {
    public:
    // map: its directory; the tile: under the camera
    CPathingGenerateDlg(int32_t mapId, const CString& map, int32_t tileX, int32_t tileY, CWnd* parent);

    static bool IsAvailable();
    // Whether files may have changed
    bool HasRun() const {
        return this->m_hasRun;
    }

    protected:
    BOOL OnInitDialog() override;
    void OnOK() override;
    void OnRunning(bool running) override;
    void OnDone(bool cancelled, DWORD exitCode) override;

    afx_msg void OnVersionChanged();
    DECLARE_MESSAGE_MAP()

    private:
    // MakePathing's -v and what is chosen
    CString GetVersionArgument();
    void FillSettings();
    // <map>.buildings, in the project; what came of it for the log
    CString WriteBuildings(const CString& project);

    CListCtrl m_settings;
    int32_t m_mapId;
    CString m_map;
    int32_t m_tileX;
    int32_t m_tileY;
    bool m_hasRun = false;
};

#endif
