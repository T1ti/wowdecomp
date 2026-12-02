#ifndef TOOLS_WOWEDITAPP_DATABASEDLGS_H
#define TOOLS_WOWEDITAPP_DATABASEDLGS_H

// WowEdit application: the MySQL/MariaDB side of the editor (WowEditSettings.h has the settings, Tools/DbcSql the
// import and export).
//
// - The first start asks where the data tables come from (CDatabaseSetupDlg): set up the databases, use the DBC files
//   only (world editing), or ask again next time.
// - A connection test runs on its own thread and posts its result (WowEditTestDatabase): the server first (address,
//   user, password), then the database's state and the next step. The DBC database is created when missing (an empty
//   database: harmless, and the test then never depends on an import); the emulator's is left to the emulator's
//   setup.
// - Import Client DBCs reads the client's DBC files (MPQs, then the project's loose files) into the DBC database;
//   Export to Project writes the database's tables to <project>\DBFilesClient, which the client reads above the MPQs
//   at the next start. Both run on a worker thread in CDbcTransferDlg, a table at a time, with Cancel.

#include "StdAfx.h"
#include <string>
#include <vector>
#include "Tools/DbcSql/DbcSql.h"

// Posted to the main frame once the first session is up: the first start's question, or the database check.
static const UINT WM_WOWEDIT_DATABASE_STARTUP = WM_APP + 43;

// Posted to the window a connection test reports to: lParam is a DatabaseTestResult* the receiver deletes.
static const UINT WM_WOWEDIT_DATABASE_TEST = WM_APP + 40;

struct DatabaseTestResult {
    int32_t database; // WOWEDITDATABASE
    bool ok; // the server took the connection
    bool ready; // and the database is ready (DBC: every table, matching its definition)
    std::string text; // what was found and the next step, or the error
};

// The connection settings of a database, as WowEdit.ini has them.
MySqlSettings WowEditGetMySqlSettings(int32_t database);
// Points the client library loader at WowEdit.ini's ClientLibrary (before the first connection).
void WowEditApplyClientLibrary();
// Tests a connection on a worker thread; posts WM_WOWEDIT_DATABASE_TEST to 'notify'.
void WowEditTestDatabase(int32_t database, HWND notify);
// UTF-8 (MySQL's text) for the dialogs.
CString Utf8ToCString(const std::string& text);

// The first start's question.
class CDatabaseSetupDlg : public CDialog {
    public:
    enum RESULT {
        RESULT_LATER,
        RESULT_DATABASES,
        RESULT_FILES,
    };

    CDatabaseSetupDlg(CWnd* parent);
    RESULT GetResult() const {
        return this->m_result;
    }

    protected:
    BOOL OnInitDialog() override;
    afx_msg void OnDatabases();
    afx_msg void OnFiles();
    DECLARE_MESSAGE_MAP()

    private:
    RESULT m_result = RESULT_LATER;
};

// One table of an import or export: { table, file (import), replace, recreate }.
typedef DbcSqlJob DbcTransferItem;

// Imports or exports tables over several connections at once (DbcSqlRun), on worker threads.
class CDbcTransferDlg : public CDialog, private DbcSqlListener {
    public:
    enum MODE {
        MODE_IMPORT,
        MODE_EXPORT,
    };

    // Export writes into 'folder' (with a trailing backslash).
    CDbcTransferDlg(CWnd* parent, MODE mode, const MySqlSettings& settings, std::vector<DbcTransferItem>&& items,
        const std::string& folder);
    ~CDbcTransferDlg() override;

    uint32_t GetDone() const {
        return static_cast<uint32_t>(this->m_done);
    }
    uint32_t GetFailed() const {
        return static_cast<uint32_t>(this->m_failed);
    }
    bool WasCancelled() const {
        return this->m_cancelled;
    }
    // Import: relaxes the server's log flushing while it runs (DbcSqlRunOptions::fastImport).
    void SetFastImport(bool fast) {
        this->m_options.fastImport = fast;
    }
    // A line for the log before the work starts (tables skipped...).
    void AddNote(const CString& note) {
        this->m_notes.push_back(note);
    }

    protected:
    BOOL OnInitDialog() override;
    void OnCancel() override;
    void OnOK() override;
    afx_msg LRESULT OnProgress(WPARAM index, LPARAM line);
    afx_msg LRESULT OnTableStarting(WPARAM job, LPARAM);
    afx_msg LRESULT OnFinished(WPARAM, LPARAM);
    DECLARE_MESSAGE_MAP()

    private:
    static DWORD WINAPI Work(void* param);
    void Run();
    void Post(size_t job, const std::string& line);
    void AppendLog(const CString& line);
    void ShowActive();

    // DbcSqlListener, on the run's worker threads.
    void OnStarting(size_t job) override;
    void OnDone(size_t job) override;
    bool IsCancelled() override;
    void OnNote(const std::string& note) override;

    MODE m_mode;
    MySqlSettings m_settings;
    std::vector<DbcTransferItem> m_items;
    std::string m_folder;
    DbcSqlRunOptions m_options;
    std::vector<CString> m_notes;
    HANDLE m_thread = nullptr;
    volatile LONG m_cancel = 0;
    bool m_running = false;
    bool m_cancelled = false;
    volatile LONG m_done = 0;
    volatile LONG m_failed = 0;
    DWORD m_start = 0;
    // The window's side: the tables in progress, and how many finished.
    std::vector<size_t> m_active;
    uint32_t m_finished = 0;
};

#endif
