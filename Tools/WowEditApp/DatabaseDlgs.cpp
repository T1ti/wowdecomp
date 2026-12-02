#include "StdAfx.h"
#include "DatabaseDlgs.h"
#include <cstdio>
#include "resource.h"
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

static DWORD WINAPI TestDatabase(void* param) {
    DatabaseTestJob* job = static_cast<DatabaseTestJob*>(param);
    DatabaseTestResult* result = new DatabaseTestResult;
    result->database = job->database;

    MySqlConnection connection;
    result->ok = connection.Connect(job->settings);

    if (result->ok) {
        std::string tables;
        connection.QueryValue("SELECT COUNT(*) FROM information_schema.tables WHERE table_schema = DATABASE()", tables);
        const char* library = MySqlGetClientPath();
        const char* name = strrchr(library, '\\');
        result->text = "Connected: server " + connection.GetServerVersion() + ", " + tables + " tables (" + (name ? name + 1 : library) + ")";
    } else {
        result->text = connection.GetError();

        if (connection.GetErrorNumber() == MYSQL_ER_BAD_DB_ERROR) {
            result->text += " Import Client DBCs creates it.";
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
    ON_MESSAGE(WM_TRANSFER_STARTING, &CDbcTransferDlg::OnStarting)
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

void CDbcTransferDlg::Post(uint32_t index, const std::string& line) {
    std::string* copy = new std::string(line);

    if (!this->PostMessage(WM_TRANSFER_PROGRESS, index, reinterpret_cast<LPARAM>(copy))) {
        delete copy;
    }
}

// The worker: its own connection, a table at a time, Cancel between tables (a table's import is one transaction).
void CDbcTransferDlg::Run() {
    MySqlConnection connection;

    if (!connection.Connect(this->m_settings)) {
        this->Post(0, "Could not connect: " + connection.GetError());
        this->m_failed = static_cast<uint32_t>(this->m_items.size());
        this->PostMessage(WM_TRANSFER_FINISHED);
        return;
    }

    for (uint32_t i = 0; i < this->m_items.size(); i++) {
        if (InterlockedCompareExchange(&this->m_cancel, 0, 0)) {
            this->m_cancelled = true;
            break;
        }

        DbcTransferItem& item = this->m_items[i];
        const DbcSqlTable& table = *item.table;
        this->PostMessage(WM_TRANSFER_STARTING, i, reinterpret_cast<LPARAM>(table.name));
        std::string error;
        uint32_t rows = 0;
        char text[64];

        if (this->m_mode == MODE_IMPORT) {
            if (DbcSqlImport(connection, table, item.data.data(), item.data.size(), item.replace, &rows, error)) {
                snprintf(text, sizeof(text), ": %u rows", rows);
                this->Post(i + 1, table.name + std::string(text));
                this->m_done++;
            } else {
                this->Post(i + 1, "FAILED " + error);
                this->m_failed++;
            }

            // The file is no longer needed.
            std::vector<uint8_t>().swap(item.data);
            continue;
        }

        std::vector<uint8_t> file;

        if (!DbcSqlExport(connection, table, file, &rows, error)) {
            this->Post(i + 1, "FAILED " + error);
            this->m_failed++;
            continue;
        }

        // Written beside, then moved over the old file: the client never reads half a file.
        const std::string path = this->m_folder + table.name + ".dbc";
        const std::string temporary = path + ".tmp";
        FILE* out = fopen(temporary.c_str(), "wb");
        const bool written = out && fwrite(file.data(), 1, file.size(), out) == file.size();

        if (out && fclose(out) != 0) {
            out = nullptr;
        }

        if (!written || !MoveFileExA(temporary.c_str(), path.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) {
            DeleteFileA(temporary.c_str());
            this->Post(i + 1, "FAILED " + std::string(table.name) + ": cannot write " + path);
            this->m_failed++;
            continue;
        }

        snprintf(text, sizeof(text), ": %u rows", rows);
        this->Post(i + 1, table.name + std::string(text));
        this->m_done++;
    }

    this->PostMessage(WM_TRANSFER_FINISHED);
}

void CDbcTransferDlg::AppendLog(const CString& line) {
    CEdit* log = static_cast<CEdit*>(this->GetDlgItem(IDC_TRANSFER_LOG));
    const int end = log->GetWindowTextLength();
    log->SetSel(end, end);
    log->ReplaceSel(line + _T("\r\n"));
}

LRESULT CDbcTransferDlg::OnProgress(WPARAM index, LPARAM line) {
    std::string* text = reinterpret_cast<std::string*>(line);
    this->AppendLog(Utf8ToCString(*text));
    delete text;

    static_cast<CProgressCtrl*>(this->GetDlgItem(IDC_TRANSFER_PROGRESS))->SetPos(static_cast<int>(index));
    return 0;
}

// A table starts: its name, for the big ones (Spell takes seconds).
LRESULT CDbcTransferDlg::OnStarting(WPARAM index, LPARAM name) {
    if (!this->m_cancel) {
        CString status;
        status.Format(_T("%s %s (%u of %u)..."), this->m_mode == MODE_IMPORT ? _T("Importing") : _T("Exporting"),
            CString(reinterpret_cast<const char*>(name)).GetString(), static_cast<unsigned>(index + 1),
            static_cast<unsigned>(this->m_items.size()));
        this->SetDlgItemText(IDC_TRANSFER_TEXT, status);
    }

    return 0;
}

LRESULT CDbcTransferDlg::OnFinished(WPARAM, LPARAM) {
    this->m_running = false;
    CString summary;
    summary.Format(_T("%s: %u tables, %u failed%s, %.1f s."), this->m_mode == MODE_IMPORT ? _T("Import") : _T("Export"),
        this->m_done, this->m_failed, this->m_cancelled ? _T(", cancelled") : _T(""), (GetTickCount() - this->m_start) / 1000.0);
    this->SetDlgItemText(IDC_TRANSFER_TEXT, summary);
    this->AppendLog(summary);
    this->SetDlgItemText(IDCANCEL, _T("Close"));
    this->GetDlgItem(IDCANCEL)->EnableWindow(TRUE);
    return 0;
}

// Cancel stops after the table in progress; once done, the button closes.
void CDbcTransferDlg::OnCancel() {
    if (this->m_running) {
        InterlockedExchange(&this->m_cancel, 1);
        this->SetDlgItemText(IDC_TRANSFER_TEXT, _T("Cancelling after the current table..."));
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
