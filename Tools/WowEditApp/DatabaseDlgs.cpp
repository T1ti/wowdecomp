#include "StdAfx.h"
#include "DatabaseDlgs.h"
#include <algorithm>
#include <cstdint>
#include <cstdio>
#include "resource.h"
#include "ChangeLog.h"
#include "WowEdit/Source/App/WowEditSettings.h"

// See DatabaseDlgs.h.

static const UINT WM_TRANSFER_PROGRESS = WM_APP + 41;
static const UINT WM_TRANSFER_FINISHED = WM_APP + 42;
static const UINT WM_TRANSFER_STARTING = WM_APP + 44;

CString Utf8ToCString(const std::string& text) {
    const int length = MultiByteToWideChar(CP_UTF8, 0, text.c_str(), -1, nullptr, 0);

    if (length <= 0) {
        return CString(text.c_str());
    }

    std::vector<wchar_t> wide(length);
    MultiByteToWideChar(CP_UTF8, 0, text.c_str(), -1, wide.data(), length);
    return CString(wide.data());
}

MySqlSettings WowEditGetMySqlSettings(int32_t database) {
    WowEditDatabaseSettings settings;
    WowEditGetDatabaseSettings(database, settings);
    MySqlSettings result;
    result.host = settings.m_host;
    result.port = settings.m_port;
    result.user = settings.m_user;
    result.password = settings.m_password;
    result.database = settings.m_name;
    SecureZeroMemory(settings.m_password, sizeof(settings.m_password));
    return result;
}

void WowEditApplyClientLibrary() {
    char path[260];
    WowEditGetClientLibrary(path, sizeof(path));
    MySqlSetClientLibrary(path);
}

// ---- Connection test

struct DatabaseTestJob {
    int32_t database;
    MySqlSettings settings;
    HWND notify;
};

// The connection's failure, with what to check.
static std::string ConnectError(const MySqlConnection& connection) {
    std::string text = connection.GetError();

    switch (connection.GetErrorNumber()) {
    case MYSQL_ER_ACCESS_DENIED_ERROR:
        text += " Check the user and password.";
        break;
    case MYSQL_CR_CONNECTION_ERROR:
    case MYSQL_CR_CONN_HOST_ERROR:
    case MYSQL_CR_UNKNOWN_HOST:
        text += " Check the server and port, and that the server runs.";
        break;
    default:
        break;
    }

    return text;
}

// The DBC database: made if missing, then its tables against the definitions.
static void TestDbcDatabase(MySqlConnection& connection, const std::string& name, DatabaseTestResult& result) {
    DbcSqlDatabaseState state;
    std::string error;
    bool created = false;

    if (DbcSqlInspect(connection, name, state, error) && !state.exists) {
        created = DbcSqlCreateDatabase(connection, name, error) && DbcSqlInspect(connection, name, state, error);
    }

    if (!error.empty()) {
        result.text += " The database '" + name + "' could not be " + (state.exists ? "read: " : "created: ") + error;
        return;
    }

    char count[64];

    if (created) {
        result.text += " Created the database '" + name + "'; it is empty: Import Client DBCs fills it.";
    } else if (!state.mismatched.empty()) {
        const size_t outdated = state.mismatched.size();
        snprintf(count, sizeof(count), " %zu %s", outdated, outdated == 1 ? "table does not match" : "tables do not match");
        result.text += count + std::string(" the current definitions (") + DbcSqlListNames(state.mismatched)
            + "): Import Client DBCs recreates " + (outdated == 1 ? "it." : "them.");

        if (!state.missing.empty()) {
            snprintf(count, sizeof(count), " %zu more %s missing.", state.missing.size(), state.missing.size() == 1 ? "is" : "are");
            result.text += count;
        }
    } else if (state.IsEmpty()) {
        result.text += " '" + name + "' is empty: Import Client DBCs fills it.";
    } else if (!state.missing.empty()) {
        snprintf(count, sizeof(count), " %zu of %d tables missing (", state.missing.size(), NUM_DBCSQL_TABLES);
        result.text += " '" + name + "' is incomplete:" + count + DbcSqlListNames(state.missing) + "): Import Client DBCs adds them.";
    } else {
        snprintf(count, sizeof(count), "%d tables.", NUM_DBCSQL_TABLES);
        result.text += " '" + name + "' is ready: " + count;
        result.ready = true;
    }
}

// The emulator's database: there or not (its setup makes it), and whether it looks like world data.
static void TestEmulatorDatabase(MySqlConnection& connection, const std::string& name, DatabaseTestResult& result) {
    std::string sql = "SELECT COUNT(*), SUM(table_name = 'creature_template') FROM information_schema.tables WHERE table_schema = ";
    connection.AppendQuoted(sql, name.data(), name.size());
    MySqlResult rows;
    std::string tables = "0";
    bool world = false;

    if (connection.Query(sql, rows) && rows.Next()) {
        tables = rows.GetField(0) ? rows.GetField(0) : "0";
        world = rows.GetField(1) && atoi(rows.GetField(1)) > 0;
    }

    rows.Free();
    std::string exists;
    sql = "SELECT COUNT(*) FROM information_schema.schemata WHERE schema_name = ";
    connection.AppendQuoted(sql, name.data(), name.size());
    connection.QueryValue(sql, exists);

    if (exists == "0") {
        result.text += " The database '" + name + "' does not exist: your emulator's setup creates it.";
    } else if (world) {
        result.text += " '" + name + "': " + tables + " tables, the emulator's world data.";
        result.ready = true;
    } else {
        result.text += " '" + name + "': " + tables + " tables, but no creature_template: is it the world database?";
    }
}

// The editor's database: made if missing, with its tables (ChangeLog.h).
static void TestEditorDatabase(MySqlConnection& connection, const std::string& name, DatabaseTestResult& result) {
    bool created = false;
    std::string error;

    if (!WowEditPrepareEditorDatabase(connection, name, created, error)) {
        result.text += " The database '" + name + "' could not be made ready: " + error;
        return;
    }

    std::string count = "0";
    connection.QueryValue("SELECT COUNT(*) FROM `change_log`", count);
    result.text += created ? " Created the database '" + name + "': the change log starts with the next edit."
                           : " '" + name + "' is ready: " + count + " changes logged.";
    result.ready = true;
}

static DWORD WINAPI TestDatabase(void* param) {
    DatabaseTestJob* job = static_cast<DatabaseTestJob*>(param);
    DatabaseTestResult* result = new DatabaseTestResult{ job->database, false, false, std::string() };

    // The server first, without the database: whether the address, user and password work.
    MySqlSettings server = job->settings;
    server.database.clear();
    MySqlConnection connection;

    if (job->settings.database.empty()) {
        result->text = "Enter the database's name.";
    } else if (!connection.Connect(server)) {
        result->text = ConnectError(connection);
    } else {
        result->ok = true;
        result->text = "Connected (server " + connection.GetServerVersion() + ").";

        if (job->database == WOWEDITDATABASE_DBC) {
            TestDbcDatabase(connection, job->settings.database, *result);
        } else if (job->database == WOWEDITDATABASE_EDITOR) {
            TestEditorDatabase(connection, job->settings.database, *result);
        } else {
            TestEmulatorDatabase(connection, job->settings.database, *result);
        }
    }

    if (!PostMessage(job->notify, WM_WOWEDIT_DATABASE_TEST, 0, reinterpret_cast<LPARAM>(result))) {
        delete result;
    }

    SecureZeroMemory(&job->settings.password[0], job->settings.password.size());
    delete job;
    return 0;
}

void WowEditTestDatabase(int32_t database, HWND notify) {
    WowEditApplyClientLibrary();
    DatabaseTestJob* job = new DatabaseTestJob{ database, WowEditGetMySqlSettings(database), notify };
    HANDLE thread = CreateThread(nullptr, 0, TestDatabase, job, 0, nullptr);

    if (thread) {
        CloseHandle(thread);
    } else {
        delete job;
    }
}

// ---- First start

BEGIN_MESSAGE_MAP(CDatabaseSetupDlg, CDialog)
    ON_BN_CLICKED(IDC_SETUP_DATABASES, &CDatabaseSetupDlg::OnDatabases)
    ON_BN_CLICKED(IDC_SETUP_FILES, &CDatabaseSetupDlg::OnFiles)
END_MESSAGE_MAP()

CDatabaseSetupDlg::CDatabaseSetupDlg(CWnd* parent) : CDialog(IDD_DATABASE_SETUP, parent) {
}

BOOL CDatabaseSetupDlg::OnInitDialog() {
    CDialog::OnInitDialog();
    this->SetDlgItemText(IDC_SETUP_TEXT,
        _T("WowEdit edits the game's data tables (the DBC files: areas, creatures' display data, spells...) in a ")
        _T("MySQL or MariaDB database, shared by the team, and exports them back to DBC files for the client. A ")
        _T("second database holds the server emulator's world data.\r\n\r\n")
        _T("Set Up Databases: enter the connections in Project Settings > Database, then import the client's DBC ")
        _T("files once.\r\n\r\n")
        _T("Use DBC Files Only: world editing (terrain, objects) with the client's files as they are; the data ")
        _T("tables cannot be edited. Project Settings > Database changes this later."));
    return TRUE;
}

void CDatabaseSetupDlg::OnDatabases() {
    this->m_result = RESULT_DATABASES;
    this->EndDialog(IDOK);
}

void CDatabaseSetupDlg::OnFiles() {
    this->m_result = RESULT_FILES;
    this->EndDialog(IDOK);
}

// ---- Import and export

BEGIN_MESSAGE_MAP(CDbcTransferDlg, CDialog)
    ON_MESSAGE(WM_TRANSFER_PROGRESS, &CDbcTransferDlg::OnProgress)
    ON_MESSAGE(WM_TRANSFER_FINISHED, &CDbcTransferDlg::OnFinished)
    ON_MESSAGE(WM_TRANSFER_STARTING, &CDbcTransferDlg::OnTableStarting)
END_MESSAGE_MAP()

CDbcTransferDlg::CDbcTransferDlg(CWnd* parent, MODE mode, const MySqlSettings& settings, std::vector<DbcTransferItem>&& items,
    const std::string& folder)
    : CDialog(IDD_DBC_TRANSFER, parent), m_mode(mode), m_settings(settings), m_items(std::move(items)), m_folder(folder) {
}

CDbcTransferDlg::~CDbcTransferDlg() {
    if (this->m_thread) {
        WaitForSingleObject(this->m_thread, INFINITE);
        CloseHandle(this->m_thread);
    }

    if (!this->m_settings.password.empty()) {
        SecureZeroMemory(&this->m_settings.password[0], this->m_settings.password.size());
    }
}

BOOL CDbcTransferDlg::OnInitDialog() {
    CDialog::OnInitDialog();
    this->SetWindowText(this->m_mode == MODE_IMPORT ? _T("Import Client DBCs") : _T("Export DBC Tables"));
    CProgressCtrl* progress = static_cast<CProgressCtrl*>(this->GetDlgItem(IDC_TRANSFER_PROGRESS));
    progress->SetRange32(0, static_cast<int>(this->m_items.size()));

    for (const CString& note : this->m_notes) {
        this->AppendLog(note);
    }

    this->m_start = GetTickCount();
    this->m_running = true;
    this->m_thread = CreateThread(nullptr, 0, Work, this, 0, nullptr);

    if (!this->m_thread) {
        this->m_running = false;
        this->AppendLog(_T("Could not start the worker thread."));
        this->SetDlgItemText(IDCANCEL, _T("Close"));
    }

    return TRUE;
}

DWORD WINAPI CDbcTransferDlg::Work(void* param) {
    static_cast<CDbcTransferDlg*>(param)->Run();
    return 0;
}

void CDbcTransferDlg::Post(size_t job, const std::string& line) {
    std::string* copy = new std::string(line);

    if (!this->PostMessage(WM_TRANSFER_PROGRESS, job, reinterpret_cast<LPARAM>(copy))) {
        delete copy;
    }
}

// The worker: DbcSqlRun's connections, several tables at once; Cancel starts no more (a table's import is one
// transaction, finished or rolled back).
void CDbcTransferDlg::Run() {
    std::string error;

    if (!DbcSqlRun(this->m_mode == MODE_IMPORT ? DBCSQL_RUN_IMPORT : DBCSQL_RUN_EXPORT, this->m_settings, this->m_items,
            this->m_options, this, error)) {
        this->Post(SIZE_MAX, "Could not connect: " + error);
        InterlockedExchange(&this->m_failed, static_cast<LONG>(this->m_items.size()) - this->m_done);
    }

    this->m_cancelled = InterlockedCompareExchange(&this->m_cancel, 0, 0) != 0
        && static_cast<size_t>(this->m_done + this->m_failed) < this->m_items.size();
    this->PostMessage(WM_TRANSFER_FINISHED);
}

void CDbcTransferDlg::OnStarting(size_t job) {
    this->PostMessage(WM_TRANSFER_STARTING, job);
}

void CDbcTransferDlg::OnNote(const std::string& note) {
    this->Post(SIZE_MAX, note);
}

bool CDbcTransferDlg::IsCancelled() {
    return InterlockedCompareExchange(&this->m_cancel, 0, 0) != 0;
}

void CDbcTransferDlg::OnDone(size_t job) {
    DbcTransferItem& item = this->m_items[job];
    const DbcSqlTable& table = *item.table;

    // An export's file: written beside, then moved over the old one, so the client never reads half a file.
    if (item.ok && this->m_mode == MODE_EXPORT) {
        const std::string path = this->m_folder + table.name + ".dbc";
        const std::string temporary = path + ".tmp";
        FILE* out = fopen(temporary.c_str(), "wb");
        bool written = out && fwrite(item.data.data(), 1, item.data.size(), out) == item.data.size();

        if (out && fclose(out) != 0) {
            written = false;
        }

        if (!written || !MoveFileExA(temporary.c_str(), path.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) {
            DeleteFileA(temporary.c_str());
            item.ok = false;
            item.error = std::string(table.name) + ": cannot write " + path;
        }
    }

    if (!item.ok) {
        InterlockedIncrement(&this->m_failed);
        this->Post(job, "FAILED " + item.error);
        return;
    }

    InterlockedIncrement(&this->m_done);
    char text[64];
    snprintf(text, sizeof(text), ": %u rows", item.rows);
    this->Post(job, table.name + std::string(text));
}

void CDbcTransferDlg::AppendLog(const CString& line) {
    CEdit* log = static_cast<CEdit*>(this->GetDlgItem(IDC_TRANSFER_LOG));
    const int end = log->GetWindowTextLength();
    log->SetSel(end, end);
    log->ReplaceSel(line + _T("\r\n"));
}

// "Importing Spell, Item (12 of 241 done)...": the tables in progress, for the big ones (Spell takes seconds).
void CDbcTransferDlg::ShowActive() {
    if (this->m_cancel || !this->m_running) {
        return;
    }

    CString names;

    for (size_t i = 0; i < this->m_active.size(); i++) {
        if (i) {
            names += _T(", ");
        }

        names += CString(this->m_items[this->m_active[i]].table->name);
    }

    CString status;
    status.Format(_T("%s %s (%u of %u done)..."), this->m_mode == MODE_IMPORT ? _T("Importing") : _T("Exporting"),
        names.GetString(), this->m_finished, static_cast<unsigned>(this->m_items.size()));
    this->SetDlgItemText(IDC_TRANSFER_TEXT, status);
}

LRESULT CDbcTransferDlg::OnProgress(WPARAM job, LPARAM line) {
    std::string* text = reinterpret_cast<std::string*>(line);
    this->AppendLog(Utf8ToCString(*text));
    delete text;

    if (job != SIZE_MAX) {
        this->m_active.erase(std::remove(this->m_active.begin(), this->m_active.end(), job), this->m_active.end());
        this->m_finished++;
        static_cast<CProgressCtrl*>(this->GetDlgItem(IDC_TRANSFER_PROGRESS))->SetPos(static_cast<int>(this->m_finished));
        this->ShowActive();
    }

    return 0;
}

LRESULT CDbcTransferDlg::OnTableStarting(WPARAM job, LPARAM) {
    this->m_active.push_back(job);
    this->ShowActive();
    return 0;
}

LRESULT CDbcTransferDlg::OnFinished(WPARAM, LPARAM) {
    this->m_running = false;
    CString summary;
    summary.Format(_T("%s: %u tables, %u failed%s, %.1f s."), this->m_mode == MODE_IMPORT ? _T("Import") : _T("Export"),
        this->GetDone(), this->GetFailed(), this->m_cancelled ? _T(", cancelled") : _T(""), (GetTickCount() - this->m_start) / 1000.0);
    this->SetDlgItemText(IDC_TRANSFER_TEXT, summary);
    this->AppendLog(summary);
    this->SetDlgItemText(IDCANCEL, _T("Close"));
    this->GetDlgItem(IDCANCEL)->EnableWindow(TRUE);
    return 0;
}

// Cancel stops after the tables in progress; once done, the button closes.
void CDbcTransferDlg::OnCancel() {
    if (this->m_running) {
        InterlockedExchange(&this->m_cancel, 1);
        this->SetDlgItemText(IDC_TRANSFER_TEXT, _T("Cancelling after the tables in progress..."));
        this->GetDlgItem(IDCANCEL)->EnableWindow(FALSE);
        return;
    }

    CDialog::OnCancel();
}

// Enter does not close the window while it works.
void CDbcTransferDlg::OnOK() {
    if (!this->m_running) {
        CDialog::OnOK();
    }
}
