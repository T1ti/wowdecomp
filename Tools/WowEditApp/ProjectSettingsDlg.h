#ifndef TOOLS_WOWEDITAPP_PROJECTSETTINGSDLG_H
#define TOOLS_WOWEDITAPP_PROJECTSETTINGSDLG_H

// WowEdit application: the Project Settings window (port; see WowEditApp.h). A tool window owned by the frame, out
// until closed (Project > Project Settings), with the editor's settings, applied as they change and kept in
// WowEdit.ini (WowEditSettings.h, WowEditRenderDistance.h). Two tabs:
// General:
//   Paths:   the client's data (read at start, so a change applies at the next start) and the editor project's
//            folder, where saved files go in the client's layout.
//   Terrain: whole ADT tiles around the camera's, each drawn whole or not at all, and how many tiles out; off, the
//            game's square the view distance gives.
//   Objects: the doodads' fade distance scale, and the view distance, within which the WMOs load (shared with the
//            Render Distance bar).
//   Performance: the client's terrain occlusion culling, and the texture limit: at most 8000 textures a frame, under
//                the driver's, the farthest terrain left out (WowEditRenderDistance.h).
// Database:
//   Data tables: DBC files only, or the databases (WowEditGetDataSource); the rest of the page needs the databases.
//   The MySQL/MariaDB connections, the DBC database (the client tables) and the emulator's world database: server,
//   port, database, user and password, each applied when its box loses focus, and a connection test.
//   The MySQL client library, empty to search (Tools/MySqlClient/MySqlClient.h).
//   DBC tables: Import Client DBCs into the DBC database, Export to Project (DatabaseDlgs.h).
// It follows the settings at idle time when they change elsewhere.

#include "StdAfx.h"

class CProjectSettingsDlg : public CDialog {
    public:
    bool Create(CWnd* owner);
    // The first time it comes out: at the top right of the owner's client area.
    void Place();
    void Refresh();
    void ShowDatabasePage();

    protected:
    BOOL OnInitDialog() override;
    void OnOK() override;
    void OnCancel() override;
    afx_msg void OnHScroll(UINT code, UINT position, CScrollBar* scrollBar);
    afx_msg void OnWholeTiles();
    afx_msg void OnTerrainOcclusion();
    afx_msg void OnPortalCulling();
    afx_msg void OnTextureLimit();
    afx_msg void OnDataPathChanged();
    afx_msg void OnProjectPathChanged();
    afx_msg void OnBrowseDataPath();
    afx_msg void OnBrowseProjectPath();
    afx_msg void OnLiveReloadChanged();
    afx_msg void OnTabChanged(NMHDR* header, LRESULT* result);
    afx_msg void OnDatabaseChanged(UINT id);
    afx_msg void OnDataSource(UINT id);
    afx_msg void OnTestDatabase(UINT id);
    afx_msg LRESULT OnDatabaseTested(WPARAM, LPARAM result);
    afx_msg void OnClientLibraryChanged();
    afx_msg void OnBrowseClientLibrary();
    afx_msg void OnImportDbcs();
    afx_msg void OnExportDbcs();
    afx_msg void OnFastImport();
    DECLARE_MESSAGE_MAP()

    private:
    void UpdateText(int setting, float value);
    void UpdatePathsNote();
    bool Browse(int edit);
    void ShowPage(int page);
    void FitPage();
    void LoadDatabase(int database);
    // Applies the box with the focus (a click on a button does not take it away first in every case).
    void ApplyFocusedBox();
    void UpdateDatabaseControls();

    bool m_placed = false;
    int m_page = 0;
};

#endif
