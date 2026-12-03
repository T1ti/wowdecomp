#include "StdAfx.h"
#include "DbAccess.h"
#include "ChangeLog.h"
#include "DatabaseDlgs.h"
#include "WowEdit/Source/App/WowEditSettings.h"

// See DbAccess.h.

struct DbAccessState {
    MySqlConnection connection;
    MySqlSettings settings; // what the connection was made with
    DbSchema schema;
    bool prepared = false; // the editor database: made, with its tables, for these settings
};

static DbAccessState s_databases[NUM_WOWEDITDATABASES];

static bool SameSettings(const MySqlSettings& a, const MySqlSettings& b) {
    return a.host == b.host && a.port == b.port && a.user == b.user && a.password == b.password
        && a.database == b.database;
}

MySqlConnection* WowEditDbConnect(int32_t database, std::string& error) {
    if (database < 0 || database >= NUM_WOWEDITDATABASES) {
        error = "No such database.";
        return nullptr;
    }

    if (WowEditGetDataSource() != WOWEDITDATASOURCE_DATABASE) {
        error = "The editor uses the DBC files only: the data tables are edited in the databases (Project Settings > "
                "Database).";
        return nullptr;
    }

    DbAccessState& state = s_databases[database];
    MySqlSettings settings = WowEditGetMySqlSettings(database);

    if (state.connection.IsConnected() && SameSettings(settings, state.settings)) {
        SecureZeroMemory(&settings.password[0], settings.password.size());
        return &state.connection;
    }

    // Another server or database: other tables.
    if (!SameSettings(settings, state.settings)) {
        state.schema.Clear();
        state.prepared = false;
    }

    if (settings.database.empty()) {
        error = "No database name is set (Project Settings > Database).";
        return nullptr;
    }

    WowEditApplyClientLibrary();
    CWaitCursor wait;

    // The editor's own database is made when missing, with its tables (ChangeLog.h).
    if (database == WOWEDITDATABASE_EDITOR && !state.prepared) {
        MySqlSettings server = settings;
        server.database.clear();
        bool created = false;

        if (!state.connection.Connect(server)
            || !WowEditPrepareEditorDatabase(state.connection, settings.database, created, error)) {
            if (error.empty()) {
                error = state.connection.GetError();
            }

            state.connection.Close();
            SecureZeroMemory(&settings.password[0], settings.password.size());
            SecureZeroMemory(&server.password[0], server.password.size());
            return nullptr;
        }

        state.connection.Close();
        SecureZeroMemory(&server.password[0], server.password.size());
        state.prepared = true;
    }

    if (!state.connection.Connect(settings)) {
        error = state.connection.GetError();
        SecureZeroMemory(&settings.password[0], settings.password.size());
        return nullptr;
    }

    if (!state.settings.password.empty()) {
        SecureZeroMemory(&state.settings.password[0], state.settings.password.size());
    }

    state.settings = settings;
    SecureZeroMemory(&settings.password[0], settings.password.size());
    return &state.connection;
}

const DbTable* WowEditDbGetTable(int32_t database, const std::string& name, std::string& error) {
    const DbTable* table = nullptr;
    WowEditDbRun(database, DBACCESS_READ, error, [&](MySqlConnection& connection, std::string& failure) {
        table = s_databases[database].schema.GetTable(connection, name, failure);
        return table != nullptr;
    });

    return table;
}

void WowEditDbForget() {
    for (DbAccessState& state : s_databases) {
        state.schema.Clear();
        state.prepared = false;
        state.connection.Close();
    }
}

static std::string WideToUtf8(const wchar_t* text, int length) {
    std::string result;
    const int size = WideCharToMultiByte(CP_UTF8, 0, text, length, nullptr, 0, nullptr, nullptr);

    if (size > 0) {
        result.resize(size);
        WideCharToMultiByte(CP_UTF8, 0, text, length, &result[0], size, nullptr, nullptr);
    }

    return result;
}

static std::wstring Utf8ToWide(const std::string& text) {
    std::wstring result;
    const int size = MultiByteToWideChar(CP_UTF8, 0, text.data(), static_cast<int>(text.size()), nullptr, 0);

    if (size > 0) {
        result.resize(size);
        MultiByteToWideChar(CP_UTF8, 0, text.data(), static_cast<int>(text.size()), &result[0], size);
    }

    return result;
}

std::string CStringToUtf8(const CString& text) {
    const CStringW wide(text);
    return WideToUtf8(wide.GetString(), wide.GetLength());
}

std::string GetWindowTextUtf8(HWND window) {
    const int length = GetWindowTextLengthW(window);
    std::vector<wchar_t> text(length + 1);
    const int read = GetWindowTextW(window, text.data(), length + 1);
    return WideToUtf8(text.data(), read);
}

void SetWindowTextUtf8(HWND window, const std::string& text) {
    SetWindowTextW(window, Utf8ToWide(text).c_str());
}

void WowEditCopyText(CWnd* owner, const std::string& text) {
    const std::wstring wide = Utf8ToWide(text);

    if (wide.empty() || !owner->OpenClipboard()) {
        return;
    }

    EmptyClipboard();
    const size_t bytes = (wide.size() + 1) * sizeof(wchar_t);

    if (HGLOBAL memory = GlobalAlloc(GMEM_MOVEABLE, bytes)) {
        memcpy(GlobalLock(memory), wide.c_str(), bytes);
        GlobalUnlock(memory);

        if (!SetClipboardData(CF_UNICODETEXT, memory)) {
            GlobalFree(memory);
        }
    }

    CloseClipboard();
}

void Utf8ToAnsiBuffer(const char* text, char* buffer, int size) {
    if (size <= 0) {
        return;
    }

    // Plain ASCII, most cells: as it is.
    int i = 0;

    for (; i < size - 1 && text[i] && !(static_cast<unsigned char>(text[i]) & 0x80); i++) {
        buffer[i] = text[i];
    }

    if (!text[i] || i == size - 1) {
        buffer[i] = '\0';
        return;
    }

    const std::wstring wide = Utf8ToWide(text);
    const int needed = WideCharToMultiByte(CP_ACP, 0, wide.c_str(), static_cast<int>(wide.size()), nullptr, 0, nullptr,
        nullptr);
    std::string ansi(needed > 0 ? needed : 0, '\0');

    if (needed > 0) {
        WideCharToMultiByte(CP_ACP, 0, wide.c_str(), static_cast<int>(wide.size()), &ansi[0], needed, nullptr, nullptr);
    }

    lstrcpynA(buffer, ansi.c_str(), size);
}

void WowEditDbReport(CWnd* owner, const CString& what, const std::string& error) {
    const CString text = what + _T("\n\n") + Utf8ToCString(error);
    owner->MessageBox(text, _T("WowEdit"), MB_OK | MB_ICONWARNING);
}
