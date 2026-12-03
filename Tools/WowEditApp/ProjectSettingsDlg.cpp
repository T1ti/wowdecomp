#include "StdAfx.h"
#include "ProjectSettingsDlg.h"
#include <cstdio>
#include <shlobj.h>
#include "DatabaseDlgs.h"
#include "DbAccess.h"
#include "resource.h"
#include "WowEditApp.h"
#include "WowEditDoc.h"
#include "WowEditView.h"
#include "WowEdit/Source/App/WowEditRenderDistance.h"
#include "WowEdit/Source/App/WowEditSettings.h"
#include "WowEdit/Source/App/WowEditViewToggles.h"
#include "Engine/Source/BlizzardCore/SFile2-Core.h"

// See ProjectSettingsDlg.h.

struct SettingSlider {
    int distance; // WOWEDITDISTANCE
    int slider;
    int text;
};

static const SettingSlider s_sliders[] = {
    { WOWEDITDISTANCE_TERRAIN_TILES, IDC_TERRAIN_TILES, IDC_TERRAIN_TILES_TEXT },
    { WOWEDITDISTANCE_DOODADS, IDC_DOODAD_DISTANCE, IDC_DOODAD_DISTANCE_TEXT },
    { WOWEDITDISTANCE_VIEW, IDC_OBJECT_VIEW_DISTANCE, IDC_OBJECT_VIEW_DISTANCE_TEXT },
};

static const int NUM_SLIDERS = sizeof(s_sliders) / sizeof(s_sliders[0]);

enum SETTINGSPAGE {
    SETTINGSPAGE_GENERAL,
    SETTINGSPAGE_DATABASE,
};

// A database's boxes, from its HOST id (resource.h).
enum DATABASEFIELD {
    DATABASEFIELD_HOST,
    DATABASEFIELD_PORT,
    DATABASEFIELD_NAME,
    DATABASEFIELD_USER,
    DATABASEFIELD_PASSWORD,
    NUM_DATABASEFIELDS
};

static const int s_databaseHosts[NUM_WOWEDITDATABASES] = { IDC_DBC_HOST, IDC_EMULATOR_HOST, IDC_EDITOR_HOST };
static const int s_databaseTests[NUM_WOWEDITDATABASES] = { IDC_DBC_TEST, IDC_EMULATOR_TEST, IDC_EDITOR_TEST };
static const int s_databaseStatus[NUM_WOWEDITDATABASES] = { IDC_DBC_STATUS, IDC_EMULATOR_STATUS, IDC_EDITOR_STATUS };

static bool IsDatabaseBox(int id) {
    return (id >= IDC_DBC_HOST && id <= IDC_EMULATOR_PASSWORD) || (id >= IDC_EDITOR_HOST && id <= IDC_EDITOR_PASSWORD);
}

BEGIN_MESSAGE_MAP(CProjectSettingsDlg, CDialog)
    ON_WM_HSCROLL()
    ON_BN_CLICKED(IDC_WHOLE_TILES, &CProjectSettingsDlg::OnWholeTiles)
    ON_BN_CLICKED(IDC_TERRAIN_OCCLUSION, &CProjectSettingsDlg::OnTerrainOcclusion)
    ON_BN_CLICKED(IDC_PORTAL_CULLING, &CProjectSettingsDlg::OnPortalCulling)
    ON_BN_CLICKED(IDC_TEXTURE_LIMIT, &CProjectSettingsDlg::OnTextureLimit)
    ON_EN_KILLFOCUS(IDC_DATA_PATH, &CProjectSettingsDlg::OnDataPathChanged)
    ON_EN_KILLFOCUS(IDC_PROJECT_PATH, &CProjectSettingsDlg::OnProjectPathChanged)
    ON_BN_CLICKED(IDC_DATA_PATH_BROWSE, &CProjectSettingsDlg::OnBrowseDataPath)
    ON_BN_CLICKED(IDC_PROJECT_PATH_BROWSE, &CProjectSettingsDlg::OnBrowseProjectPath)
    ON_BN_CLICKED(IDC_LIVE_RELOAD, &CProjectSettingsDlg::OnLiveReloadChanged)
    ON_NOTIFY(TCN_SELCHANGE, IDC_SETTINGS_TABS, &CProjectSettingsDlg::OnTabChanged)
    ON_CONTROL_RANGE(EN_KILLFOCUS, IDC_DBC_HOST, IDC_EMULATOR_PASSWORD, &CProjectSettingsDlg::OnDatabaseChanged)
    ON_CONTROL_RANGE(EN_KILLFOCUS, IDC_EDITOR_HOST, IDC_EDITOR_PASSWORD, &CProjectSettingsDlg::OnDatabaseChanged)
    ON_CONTROL_RANGE(BN_CLICKED, IDC_DATA_SOURCE_FILES, IDC_DATA_SOURCE_DATABASE, &CProjectSettingsDlg::OnDataSource)
    ON_CONTROL_RANGE(BN_CLICKED, IDC_DBC_TEST, IDC_EMULATOR_TEST, &CProjectSettingsDlg::OnTestDatabase)
    ON_CONTROL_RANGE(BN_CLICKED, IDC_EDITOR_TEST, IDC_EDITOR_TEST, &CProjectSettingsDlg::OnTestDatabase)
    ON_MESSAGE(WM_WOWEDIT_DATABASE_TEST, &CProjectSettingsDlg::OnDatabaseTested)
    ON_EN_KILLFOCUS(IDC_CLIENT_LIBRARY, &CProjectSettingsDlg::OnClientLibraryChanged)
    ON_BN_CLICKED(IDC_CLIENT_LIBRARY_BROWSE, &CProjectSettingsDlg::OnBrowseClientLibrary)
    ON_BN_CLICKED(IDC_DBC_IMPORT, &CProjectSettingsDlg::OnImportDbcs)
    ON_BN_CLICKED(IDC_DBC_EXPORT, &CProjectSettingsDlg::OnExportDbcs)
    ON_BN_CLICKED(IDC_DBC_FAST_IMPORT, &CProjectSettingsDlg::OnFastImport)
END_MESSAGE_MAP()

// The settings are engine state: nothing to change before the session starts.
static bool HasSession() {
    CWowEditDoc* document = theApp.GetDocument();
    return document && document->GetSession();
}

static int ToSlider(const WowEditDistanceInfo& info, float value) {
    return static_cast<int>(value * info.sliderScale + 0.5f);
}

static void ReturnFocusToView() {
    if (CWowEditView* view = theApp.GetView()) {
        view->SetFocus();
    }
}

bool CProjectSettingsDlg::Create(CWnd* owner) {
    return CDialog::Create(IDD_PROJECT_SETTINGS, owner) != FALSE;
}

BOOL CProjectSettingsDlg::OnInitDialog() {
    CDialog::OnInitDialog();

    CTabCtrl* tabs = static_cast<CTabCtrl*>(this->GetDlgItem(IDC_SETTINGS_TABS));
    tabs->InsertItem(SETTINGSPAGE_GENERAL, _T("General"));
    tabs->InsertItem(SETTINGSPAGE_DATABASE, _T("Database"));

    for (int database = 0; database < NUM_WOWEDITDATABASES; database++) {
        this->LoadDatabase(database);
    }

    char library[260];
    WowEditGetClientLibrary(library, sizeof(library));
    this->SetDlgItemText(IDC_CLIENT_LIBRARY, CString(library));
    this->CheckDlgButton(IDC_DBC_FAST_IMPORT, WowEditGetFastImport() ? BST_CHECKED : BST_UNCHECKED);
    const WOWEDITDATASOURCE source = WowEditGetDataSource();
    this->CheckRadioButton(IDC_DATA_SOURCE_FILES, IDC_DATA_SOURCE_DATABASE,
        source == WOWEDITDATASOURCE_DATABASE ? IDC_DATA_SOURCE_DATABASE : source == WOWEDITDATASOURCE_FILES ? IDC_DATA_SOURCE_FILES : 0);
    this->ShowPage(SETTINGSPAGE_GENERAL);
    this->UpdateDatabaseControls();

    for (const SettingSlider& setting : s_sliders) {
        const WowEditDistanceInfo& info = WowEditGetDistanceInfo(setting.distance);
        static_cast<CSliderCtrl*>(this->GetDlgItem(setting.slider))->SetRange(ToSlider(info, info.min), ToSlider(info, info.max));
    }

    char path[260];
    WowEditGetDataPathSetting(path, sizeof(path));
    this->SetDlgItemText(IDC_DATA_PATH, CString(path));
    WowEditGetProjectPathSetting(path, sizeof(path));
    this->SetDlgItemText(IDC_PROJECT_PATH, CString(path));
    this->CheckDlgButton(IDC_LIVE_RELOAD, WowEditGetLiveReload() ? BST_CHECKED : BST_UNCHECKED);
    this->UpdatePathsNote();

    this->Refresh();
    return TRUE;
}

void CProjectSettingsDlg::Place() {
    if (this->m_placed || !this->GetOwner()) {
        return;
    }

    CRect owner;
    this->GetOwner()->GetClientRect(&owner);
    this->GetOwner()->ClientToScreen(&owner);

    CRect window;
    this->GetWindowRect(&window);

    const int margin = 24;
    this->SetWindowPos(nullptr, owner.right - window.Width() - margin * 4, owner.top + margin * 4, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
    this->m_placed = true;
}

void CProjectSettingsDlg::UpdateText(int setting, float value) {
    const SettingSlider& slider = s_sliders[setting];
    char text[128];

    if (slider.distance == WOWEDITDISTANCE_TERRAIN_TILES) {
        const int tiles = static_cast<int>(value + 0.5f);
        snprintf(text, sizeof(text), "Terrain: %d tiles out from the camera's (%d x %d)", tiles, 2 * tiles + 1, 2 * tiles + 1);
    } else if (slider.distance == WOWEDITDISTANCE_VIEW) {
        snprintf(text, sizeof(text), "View distance, WMOs load within: %.0f yards", value);
    } else {
        snprintf(text, sizeof(text), WowEditGetDistanceInfo(slider.distance).label, value);
    }

    this->SetDlgItemText(slider.text, text);
}

void CProjectSettingsDlg::Refresh() {
    if (!this->GetSafeHwnd()) {
        return;
    }

    const bool active = HasSession();
    // Game view has the game's view settings: the editor's wait for its end.
    const bool editable = active && !WowEditGetGameView();
    const bool wholeTiles = WowEditGetWholeTiles();
    this->GetDlgItem(IDC_WHOLE_TILES)->EnableWindow(editable);
    this->CheckDlgButton(IDC_WHOLE_TILES, wholeTiles ? BST_CHECKED : BST_UNCHECKED);
    this->GetDlgItem(IDC_TERRAIN_OCCLUSION)->EnableWindow(editable);
    this->CheckDlgButton(IDC_TERRAIN_OCCLUSION, active && WowEditGetTerrainOcclusion() ? BST_CHECKED : BST_UNCHECKED);
    this->GetDlgItem(IDC_PORTAL_CULLING)->EnableWindow(editable);
    this->CheckDlgButton(IDC_PORTAL_CULLING, active && WowEditGetPortalCulling() ? BST_CHECKED : BST_UNCHECKED);
    this->GetDlgItem(IDC_TEXTURE_LIMIT)->EnableWindow(editable);
    this->CheckDlgButton(IDC_TEXTURE_LIMIT, WowEditGetTextureLimit() ? BST_CHECKED : BST_UNCHECKED);
    this->GetDlgItem(IDC_LIVE_RELOAD)->EnableWindow(active);

    for (int i = 0; i < NUM_SLIDERS; i++) {
        const SettingSlider& setting = s_sliders[i];
        const bool enabled = editable && (setting.distance != WOWEDITDISTANCE_TERRAIN_TILES || wholeTiles);
        CWnd* slider = this->GetDlgItem(setting.slider);
        slider->EnableWindow(enabled);

        CWnd* capture = CWnd::GetCapture();

        if (active && !(capture && capture->GetSafeHwnd() == slider->GetSafeHwnd())) {
            const float value = WowEditGetDistance(setting.distance);
            const int position = ToSlider(WowEditGetDistanceInfo(setting.distance), value);
            CSliderCtrl* control = static_cast<CSliderCtrl*>(slider);

            if (control->GetPos() != position) {
                control->SetPos(position);
            }

            this->UpdateText(i, value);
        }
    }
}

void CProjectSettingsDlg::OnHScroll(UINT code, UINT position, CScrollBar* scrollBar) {
    if (!scrollBar || !HasSession()) {
        return;
    }

    const int id = scrollBar->GetDlgCtrlID();
    int setting = 0;

    while (setting < NUM_SLIDERS && s_sliders[setting].slider != id) {
        setting++;
    }

    if (setting == NUM_SLIDERS) {
        return;
    }

    const int distance = s_sliders[setting].distance;
    CSliderCtrl* slider = reinterpret_cast<CSliderCtrl*>(scrollBar);
    const float value = static_cast<float>(slider->GetPos()) / WowEditGetDistanceInfo(distance).sliderScale;
    this->UpdateText(setting, value);

    // The terrain tiles and the view distance rebuild the terrain buffers: once the thumb is let go.
    const bool onRelease = distance == WOWEDITDISTANCE_VIEW || distance == WOWEDITDISTANCE_TERRAIN_TILES;

    if (!onRelease || code != TB_THUMBTRACK) {
        WowEditSetDistance(distance, value);
    }

    if (code == TB_ENDTRACK) {
        ReturnFocusToView();
    }
}

void CProjectSettingsDlg::OnTerrainOcclusion() {
    if (HasSession()) {
        WowEditSetTerrainOcclusion(this->IsDlgButtonChecked(IDC_TERRAIN_OCCLUSION) == BST_CHECKED);
    }

    this->Refresh();
    ReturnFocusToView();
}

void CProjectSettingsDlg::OnPortalCulling() {
    if (HasSession()) {
        WowEditSetPortalCulling(this->IsDlgButtonChecked(IDC_PORTAL_CULLING) == BST_CHECKED);
    }

    this->Refresh();
    ReturnFocusToView();
}

void CProjectSettingsDlg::OnTextureLimit() {
    if (HasSession()) {
        WowEditSetTextureLimit(this->IsDlgButtonChecked(IDC_TEXTURE_LIMIT) == BST_CHECKED);
    }

    this->Refresh();
    ReturnFocusToView();
}

void CProjectSettingsDlg::OnWholeTiles() {
    if (HasSession()) {
        WowEditSetWholeTiles(this->IsDlgButtonChecked(IDC_WHOLE_TILES) == BST_CHECKED);
    }

    this->Refresh();
    ReturnFocusToView();
}

// ---- Paths

static void GetText(CWnd* dialog, int id, char* text, int size) {
    CString value;
    dialog->GetDlgItemText(id, value);
    value.Trim();
    snprintf(text, size, "%s", CStringA(value).GetString());
}

void CProjectSettingsDlg::UpdatePathsNote() {
    char project[260];
    char data[260];
    WowEditGetProjectPath(project, sizeof(project));
    WowEditGetClientDataPath(data, sizeof(data));

    char note[600];

    if (!_stricmp(project, data)) {
        snprintf(note, sizeof(note), "The project is the client's Data folder: saved files would go among the game's. Client data applies at the next start.");
    } else {
        snprintf(note, sizeof(note), "Project: %s\nClient data applies at the next start.", project);
    }

    this->SetDlgItemText(IDC_PATHS_NOTE, CString(note));
}

void CProjectSettingsDlg::OnDataPathChanged() {
    char path[260];
    GetText(this, IDC_DATA_PATH, path, sizeof(path));
    char saved[260];
    WowEditGetDataPathSetting(saved, sizeof(saved));

    if (strcmp(path, saved)) {
        WowEditSetDataPathSetting(path);
        this->UpdatePathsNote();
    }
}

void CProjectSettingsDlg::OnProjectPathChanged() {
    char path[260];
    GetText(this, IDC_PROJECT_PATH, path, sizeof(path));
    WowEditSetProjectPathSetting(path[0] ? path : "data");

    if (!path[0]) {
        this->SetDlgItemText(IDC_PROJECT_PATH, _T("data"));
    }

    this->UpdatePathsNote();
}

bool CProjectSettingsDlg::Browse(int edit) {
    CFolderPickerDialog picker(nullptr, 0, this);

    if (picker.DoModal() != IDOK) {
        return false;
    }

    this->SetDlgItemText(edit, picker.GetPathName());
    return true;
}

void CProjectSettingsDlg::OnBrowseDataPath() {
    if (this->Browse(IDC_DATA_PATH)) {
        this->OnDataPathChanged();
    }
}

void CProjectSettingsDlg::OnBrowseProjectPath() {
    if (this->Browse(IDC_PROJECT_PATH)) {
        this->OnProjectPathChanged();
    }
}

void CProjectSettingsDlg::OnLiveReloadChanged() {
    WowEditSetLiveReload(this->IsDlgButtonChecked(IDC_LIVE_RELOAD) == BST_CHECKED);
    this->CheckDlgButton(IDC_LIVE_RELOAD, WowEditGetLiveReload() ? BST_CHECKED : BST_UNCHECKED);
}

// ---- Pages

// The pages share the window's place: Database is its control range, General the rest (the tabs and Close are on
// both).
void CProjectSettingsDlg::ShowPage(int page) {
    for (CWnd* child = this->GetWindow(GW_CHILD); child; child = child->GetNextWindow()) {
        const int id = child->GetDlgCtrlID();

        if (id == IDC_SETTINGS_TABS || id == IDOK) {
            continue;
        }

        const bool database = id >= IDC_DATABASE_FIRST && id <= IDC_DATABASE_LAST;
        child->ShowWindow(database == (page == SETTINGSPAGE_DATABASE) ? SW_SHOW : SW_HIDE);
    }

    this->m_page = page;
    this->FitPage();
}

// The window as tall as its page: Close under the page's lowest control.
void CProjectSettingsDlg::FitPage() {
    int bottom = 0;

    for (CWnd* child = this->GetWindow(GW_CHILD); child; child = child->GetNextWindow()) {
        const int id = child->GetDlgCtrlID();

        if (id != IDOK && id != IDC_SETTINGS_TABS && (child->GetStyle() & WS_VISIBLE)) {
            CRect rect;
            child->GetWindowRect(&rect);
            this->ScreenToClient(&rect);
            bottom = rect.bottom > bottom ? static_cast<int>(rect.bottom) : bottom;
        }
    }

    CRect spacing(0, 0, 6, 8); // dialog units: the gap above Close, the margin under it
    this->MapDialogRect(&spacing);
    CWnd* close = this->GetDlgItem(IDOK);
    CRect closeRect;
    close->GetWindowRect(&closeRect);
    this->ScreenToClient(&closeRect);
    close->SetWindowPos(nullptr, closeRect.left, bottom + spacing.bottom, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);

    CRect client(0, 0, 0, bottom + spacing.bottom + closeRect.Height() + spacing.bottom);
    AdjustWindowRectEx(&client, this->GetStyle(), FALSE, this->GetExStyle());
    CRect window;
    this->GetWindowRect(&window);
    this->SetWindowPos(nullptr, 0, 0, window.Width(), client.Height(), SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);
}

void CProjectSettingsDlg::ShowDatabasePage() {
    static_cast<CTabCtrl*>(this->GetDlgItem(IDC_SETTINGS_TABS))->SetCurSel(SETTINGSPAGE_DATABASE);
    this->ShowPage(SETTINGSPAGE_DATABASE);
    this->CheckRadioButton(IDC_DATA_SOURCE_FILES, IDC_DATA_SOURCE_DATABASE,
        WowEditGetDataSource() == WOWEDITDATASOURCE_DATABASE ? IDC_DATA_SOURCE_DATABASE
        : WowEditGetDataSource() == WOWEDITDATASOURCE_FILES ? IDC_DATA_SOURCE_FILES : 0);
    this->UpdateDatabaseControls();
}

void CProjectSettingsDlg::OnTabChanged(NMHDR* header, LRESULT* result) {
    this->ShowPage(static_cast<CTabCtrl*>(this->GetDlgItem(IDC_SETTINGS_TABS))->GetCurSel());
    *result = 0;
}

// ---- Databases

void CProjectSettingsDlg::LoadDatabase(int database) {
    WowEditDatabaseSettings settings;
    WowEditGetDatabaseSettings(database, settings);
    const int host = s_databaseHosts[database];
    this->SetDlgItemText(host + DATABASEFIELD_HOST, CString(settings.m_host));
    this->SetDlgItemInt(host + DATABASEFIELD_PORT, settings.m_port, FALSE);
    this->SetDlgItemText(host + DATABASEFIELD_NAME, CString(settings.m_name));
    this->SetDlgItemText(host + DATABASEFIELD_USER, CString(settings.m_user));
    this->SetDlgItemText(host + DATABASEFIELD_PASSWORD, CString(settings.m_password));
    SecureZeroMemory(settings.m_password, sizeof(settings.m_password));
}

void CProjectSettingsDlg::OnDatabaseChanged(UINT id) {
    int database = 0;

    while (database + 1 < NUM_WOWEDITDATABASES && static_cast<int>(id) >= s_databaseHosts[database + 1]) {
        database++;
    }

    const int host = s_databaseHosts[database];

    if (static_cast<int>(id) >= host + NUM_DATABASEFIELDS) {
        return; // a label
    }

    WowEditDatabaseSettings settings = {};
    GetText(this, host + DATABASEFIELD_HOST, settings.m_host, sizeof(settings.m_host));
    settings.m_port = this->GetDlgItemInt(host + DATABASEFIELD_PORT, nullptr, FALSE);
    GetText(this, host + DATABASEFIELD_NAME, settings.m_name, sizeof(settings.m_name));
    GetText(this, host + DATABASEFIELD_USER, settings.m_user, sizeof(settings.m_user));
    // The password as typed: spaces can be part of it.
    CString password;
    this->GetDlgItemText(host + DATABASEFIELD_PASSWORD, password);
    snprintf(settings.m_password, sizeof(settings.m_password), "%s", CStringA(password).GetString());

    WowEditDatabaseSettings saved;
    WowEditGetDatabaseSettings(database, saved);

    // Only when it changed: the password's encryption differs at every write.
    if (memcmp(&settings, &saved, sizeof(settings))) {
        WowEditSetDatabaseSettings(database, settings);
        // The defaults it filled in (an empty server, port 0).
        this->LoadDatabase(database);
    }

    SecureZeroMemory(settings.m_password, sizeof(settings.m_password));
    SecureZeroMemory(saved.m_password, sizeof(saved.m_password));
}

// With the DBC files only, the connections and the tables wait for the databases.
void CProjectSettingsDlg::UpdateDatabaseControls() {
    const bool databases = WowEditGetDataSource() == WOWEDITDATASOURCE_DATABASE;

    for (int id = IDC_DATABASE_FIRST; id <= IDC_DATABASE_LAST; id++) {
        if (id == IDC_DATA_SOURCE_GROUP || id == IDC_DATA_SOURCE_FILES || id == IDC_DATA_SOURCE_DATABASE) {
            continue;
        }

        if (CWnd* control = this->GetDlgItem(id)) {
            control->EnableWindow(databases);
        }
    }

    if (!databases) {
        this->SetDlgItemText(IDC_DBC_TABLES_STATUS, WowEditGetDataSource() == WOWEDITDATASOURCE_FILES
                ? _T("DBC files only: the client's tables are used as they are.")
                : _T("Choose where the data tables come from."));
    }
}

void CProjectSettingsDlg::OnDataSource(UINT id) {
    WowEditSetDataSource(id == IDC_DATA_SOURCE_DATABASE ? WOWEDITDATASOURCE_DATABASE : WOWEDITDATASOURCE_FILES);
    this->SetDlgItemText(IDC_DBC_TABLES_STATUS, _T(""));
    this->UpdateDatabaseControls();
}

void CProjectSettingsDlg::ApplyFocusedBox() {
    CWnd* focus = CWnd::GetFocus();
    const int id = focus ? focus->GetDlgCtrlID() : 0;

    if (IsDatabaseBox(id)) {
        this->OnDatabaseChanged(id);
    } else if (id == IDC_CLIENT_LIBRARY) {
        this->OnClientLibraryChanged();
    }
}

void CProjectSettingsDlg::OnTestDatabase(UINT id) {
    this->ApplyFocusedBox();
    int database = 0;

    while (database + 1 < NUM_WOWEDITDATABASES && s_databaseTests[database] != static_cast<int>(id)) {
        database++;
    }

    this->SetDlgItemText(s_databaseStatus[database], _T("Connecting..."));
    this->GetDlgItem(s_databaseTests[database])->EnableWindow(FALSE);
    WowEditTestDatabase(database, this->GetSafeHwnd());
}

LRESULT CProjectSettingsDlg::OnDatabaseTested(WPARAM, LPARAM result) {
    DatabaseTestResult* test = reinterpret_cast<DatabaseTestResult*>(result);
    this->SetDlgItemText(s_databaseStatus[test->database], Utf8ToCString(test->text));
    this->GetDlgItem(s_databaseTests[test->database])
        ->EnableWindow(WowEditGetDataSource() == WOWEDITDATASOURCE_DATABASE);
    delete test;
    return 0;
}

void CProjectSettingsDlg::OnClientLibraryChanged() {
    char path[260];
    GetText(this, IDC_CLIENT_LIBRARY, path, sizeof(path));
    char saved[260];
    WowEditGetClientLibrary(saved, sizeof(saved));

    if (strcmp(path, saved)) {
        WowEditSetClientLibrary(path);

        // A library once loaded stays.
        if (MySqlGetClientPath()[0]) {
            this->SetDlgItemText(IDC_DBC_TABLES_STATUS, _T("The client library applies at the next start."));
        }
    }
}

void CProjectSettingsDlg::OnBrowseClientLibrary() {
    CFileDialog picker(TRUE, _T("dll"), nullptr, OFN_FILEMUSTEXIST | OFN_HIDEREADONLY,
        _T("MySQL client library (libmariadb.dll, libmysql.dll)|libmariadb.dll;libmysql.dll|DLL files (*.dll)|*.dll||"), this);

    if (picker.DoModal() == IDOK) {
        this->SetDlgItemText(IDC_CLIENT_LIBRARY, picker.GetPathName());
        this->OnClientLibraryChanged();
    }
}

static void ShowError(CWnd* owner, const CString& what, const std::string& error) {
    owner->MessageBox(what + _T("\n\n") + Utf8ToCString(error), _T("WowEdit"), MB_OK | MB_ICONERROR);
}

// The client's file as the game reads it: the MPQs, the project's loose files above them.
static bool ReadClientFile(const char* name, std::vector<uint8_t>& data) {
    SFileImpl* file = nullptr;

    if (!SFileOpenFile(name, &file)) {
        return false;
    }

    const uint32_t size = SFileGetFileSize(file, nullptr);
    data.resize(size);
    uint32_t read = 0;
    const bool ok = size == 0 || (SFileReadFile(file, data.data(), size, &read, nullptr, 0) && read == size);
    SFileCloseFile(file);
    return ok;
}

// The database's state, made if missing (the DBC database only), on a connection to the server.
static bool InspectDbcDatabase(CWnd* owner, MySqlConnection& connection, const MySqlSettings& settings,
    DbcSqlDatabaseState& state, bool create, bool* created) {
    std::string error;

    if (!DbcSqlInspect(connection, settings.database, state, error)) {
        ShowError(owner, _T("Could not read the DBC database."), error);
        return false;
    }

    if (!state.exists && create) {
        if (!DbcSqlCreateDatabase(connection, settings.database, error) || !DbcSqlInspect(connection, settings.database, state, error)) {
            ShowError(owner, _T("Could not create the DBC database."), error);
            return false;
        }

        *created = true;
    }

    return true;
}

static bool In(const std::vector<const DbcSqlTable*>& tables, const DbcSqlTable* table) {
    for (const DbcSqlTable* t : tables) {
        if (t == table) {
            return true;
        }
    }

    return false;
}

static CString CountedNames(const TCHAR* format, const std::vector<const DbcSqlTable*>& tables) {
    CString text;
    text.Format(format, static_cast<int>(tables.size()));
    return text + Utf8ToCString(DbcSqlListNames(tables, tables.size()));
}

void CProjectSettingsDlg::OnImportDbcs() {
    this->ApplyFocusedBox();
    WowEditApplyClientLibrary();
    const MySqlSettings settings = WowEditGetMySqlSettings(WOWEDITDATABASE_DBC);

    if (settings.database.empty()) {
        this->MessageBox(_T("Enter the DBC database's name first."), _T("Import Client DBCs"), MB_OK | MB_ICONINFORMATION);
        return;
    }

    std::vector<DbcTransferItem> items;
    std::vector<CString> notes;

    {
        CWaitCursor wait;
        MySqlConnection connection;
        MySqlSettings server = settings;
        server.database.clear();

        if (!connection.Connect(server)) {
            ShowError(this, _T("Could not connect to the DBC database's server."), connection.GetError());
            return;
        }

        DbcSqlDatabaseState state;
        bool created = false;

        if (!InspectDbcDatabase(this, connection, settings, state, true, &created)) {
            return;
        }

        if (created) {
            notes.push_back(_T("Created the database '") + Utf8ToCString(settings.database) + _T("'."));
        }

        // Tables made by older definitions: recreated from the client's files, or left as they are.
        bool recreate = false;

        if (!state.mismatched.empty()) {
            CString question;
            question.Format(_T("Outdated tables: %d (%s). An older WowEdit made them; they do not match the current ")
                            _T("definitions and cannot be exported.\n\n")
                            _T("Yes: recreate them from the client's DBCs (their rows are lost).\n")
                            _T("No: leave them as they are, and import the other tables."),
                static_cast<int>(state.mismatched.size()), Utf8ToCString(DbcSqlListNames(state.mismatched)).GetString());
            const int answer = this->MessageBox(question, _T("Import Client DBCs"), MB_YESNOCANCEL | MB_ICONWARNING | MB_DEFBUTTON2);

            if (answer == IDCANCEL) {
                return;
            }

            recreate = answer == IDYES;
        }

        // Tables with rows: a team's edits, replaced only when told to.
        bool replace = false;

        if (!state.filled.empty()) {
            CString question;
            question.Format(_T("%d of the %d tables already have rows in '%s' (%s).\n\n")
                            _T("Yes: replace their rows with the client's (their edits are lost).\n")
                            _T("No: import only the tables that are missing or empty."),
                static_cast<int>(state.filled.size()), NUM_DBCSQL_TABLES, Utf8ToCString(settings.database).GetString(),
                Utf8ToCString(DbcSqlListNames(state.filled)).GetString());
            const int answer = this->MessageBox(question, _T("Import Client DBCs"), MB_YESNOCANCEL | MB_ICONWARNING | MB_DEFBUTTON2);

            if (answer == IDCANCEL) {
                return;
            }

            replace = answer == IDYES;
        }

        std::vector<const DbcSqlTable*> kept;
        std::vector<const DbcSqlTable*> outdated;
        std::vector<const DbcSqlTable*> noFile;

        for (int32_t i = 0; i < NUM_DBCSQL_TABLES; i++) {
            const DbcSqlTable* table = &g_dbcSqlTables[i];
            const bool mismatched = In(state.mismatched, table);

            if (mismatched && !recreate) {
                outdated.push_back(table);
                continue;
            }

            if (In(state.filled, table) && !replace) {
                kept.push_back(table);
                continue;
            }

            DbcTransferItem item = { table, {}, replace, mismatched };

            if (!ReadClientFile(table->file, item.data)) {
                noFile.push_back(table);
                continue;
            }

            items.push_back(std::move(item));
        }

        if (!kept.empty()) {
            notes.push_back(CountedNames(_T("Kept %d tables that already have rows: "), kept));
        }

        if (!outdated.empty()) {
            notes.push_back(CountedNames(_T("Left %d outdated tables as they are: "), outdated));
        }

        if (!noFile.empty()) {
            notes.push_back(CountedNames(_T("%d tables are not in the client's data: "), noFile));
        }
    }

    if (items.empty()) {
        this->SetDlgItemText(IDC_DBC_TABLES_STATUS, _T("Nothing to import: every table already has rows."));
        this->OnTestDatabase(IDC_DBC_TEST);
        return;
    }

    CDbcTransferDlg transfer(this, CDbcTransferDlg::MODE_IMPORT, settings, std::move(items), std::string());
    transfer.SetFastImport(WowEditGetFastImport());

    for (const CString& note : notes) {
        transfer.AddNote(note);
    }

    transfer.DoModal();
    // The import may have recreated tables: the editor windows read their columns again.
    WowEditDbForget();

    CString status;
    status.Format(_T("Imported %u tables, %u failed%s."), transfer.GetDone(), transfer.GetFailed(),
        transfer.WasCancelled() ? _T(" (cancelled)") : _T(""));
    this->SetDlgItemText(IDC_DBC_TABLES_STATUS, status);
    // The database's state again (it may have said the database was empty).
    this->OnTestDatabase(IDC_DBC_TEST);
}

// Fast import changes the server's setting for everyone on it: on a shared server, worth a word first.
void CProjectSettingsDlg::OnFastImport() {
    const bool fast = this->IsDlgButtonChecked(IDC_DBC_FAST_IMPORT) == BST_CHECKED;

    if (fast) {
        const MySqlSettings settings = WowEditGetMySqlSettings(WOWEDITDATABASE_DBC);
        const bool local = settings.host.empty() || !_stricmp(settings.host.c_str(), "localhost")
            || settings.host == "127.0.0.1" || settings.host == "::1";
        const int answer = this->MessageBox(
            CString(local ? _T("") : _T("The DBC server is not this computer: other people may use it.\n\n"))
                + _T("While an import runs, the server writes its log to disk once a second rather than at every ")
                  _T("change (innodb_flush_log_at_trx_commit 2 instead of 1), for all of its databases. If the ")
                  _T("machine running the server crashes meanwhile, up to a second of everyone's changes can be ")
                  _T("lost. The setting is put back when the import ends, or when the server restarts.\n\n")
                  _T("The server's user needs the SYSTEM_VARIABLES_ADMIN (or SUPER) right; without it the import ")
                  _T("runs at the usual speed.\n\nUse fast import?"),
            _T("Fast Import"), MB_YESNO | (local ? MB_ICONQUESTION : MB_ICONWARNING) | MB_DEFBUTTON2);

        if (answer != IDYES) {
            this->CheckDlgButton(IDC_DBC_FAST_IMPORT, BST_UNCHECKED);
            return;
        }
    }

    WowEditSetFastImport(fast);
}

void CProjectSettingsDlg::OnExportDbcs() {
    this->ApplyFocusedBox();
    WowEditApplyClientLibrary();
    const MySqlSettings settings = WowEditGetMySqlSettings(WOWEDITDATABASE_DBC);
    std::vector<DbcTransferItem> items;
    std::vector<CString> notes;

    {
        CWaitCursor wait;
        MySqlConnection connection;
        MySqlSettings server = settings;
        server.database.clear();

        if (!connection.Connect(server)) {
            ShowError(this, _T("Could not connect to the DBC database's server."), connection.GetError());
            return;
        }

        DbcSqlDatabaseState state;

        if (!InspectDbcDatabase(this, connection, settings, state, false, nullptr)) {
            return;
        }

        if (!state.exists || (state.filled.empty() && state.empty.empty())) {
            this->MessageBox(_T("The DBC database has no tables yet: import the client's DBCs first."), _T("Export DBC Tables"),
                MB_OK | MB_ICONINFORMATION);
            return;
        }

        // The tables in the database; a missing one stays the client's own file.
        for (int32_t i = 0; i < NUM_DBCSQL_TABLES; i++) {
            const DbcSqlTable* table = &g_dbcSqlTables[i];

            if (In(state.filled, table) || In(state.empty, table)) {
                items.push_back({ table, {}, false, false });
            }
        }

        if (!state.mismatched.empty()) {
            notes.push_back(CountedNames(_T("Skipped %d outdated tables (Import Client DBCs recreates them): "), state.mismatched));
        }

        if (!state.missing.empty()) {
            notes.push_back(CountedNames(_T("%d tables are not in the database (the client keeps its own): "), state.missing));
        }
    }

    char project[260];
    WowEditGetProjectPath(project, sizeof(project));
    const std::string folder = std::string(project) + "DBFilesClient\\";

    if (SHCreateDirectoryExA(nullptr, folder.c_str(), nullptr) != ERROR_SUCCESS
        && GetFileAttributesA(folder.c_str()) == INVALID_FILE_ATTRIBUTES) {
        ShowError(this, _T("Could not make the project's DBFilesClient folder."), folder);
        return;
    }

    CDbcTransferDlg transfer(this, CDbcTransferDlg::MODE_EXPORT, settings, std::move(items), folder);

    for (const CString& note : notes) {
        transfer.AddNote(note);
    }

    transfer.DoModal();

    CString status;
    status.Format(_T("Exported %u tables to %s, %u failed%s. The client reads them at the next start."), transfer.GetDone(),
        CString(folder.c_str()).GetString(), transfer.GetFailed(), transfer.WasCancelled() ? _T(" (cancelled)") : _T(""));
    this->SetDlgItemText(IDC_DBC_TABLES_STATUS, status);
    this->OnTestDatabase(IDC_DBC_TEST);
}

// Enter in a path or database box applies it, Escape hides the window.
void CProjectSettingsDlg::OnOK() {
    CWnd* focus = CWnd::GetFocus();

    if (focus && (IsDatabaseBox(focus->GetDlgCtrlID()) || focus->GetDlgCtrlID() == IDC_CLIENT_LIBRARY)) {
        this->ApplyFocusedBox();
        return;
    }

    if (focus && (focus->GetDlgCtrlID() == IDC_DATA_PATH || focus->GetDlgCtrlID() == IDC_PROJECT_PATH)) {
        focus->GetDlgCtrlID() == IDC_DATA_PATH ? this->OnDataPathChanged() : this->OnProjectPathChanged();
        return;
    }

    this->ShowWindow(SW_HIDE);
}

void CProjectSettingsDlg::OnCancel() {
    this->ShowWindow(SW_HIDE);
}
