#include "Tools/MySqlClient/MySqlClient.h"
#include <windows.h>
#include <cstdio>
#include <cstring>

// See MySqlClient.h.

// The C API as both libraries export it (mysql.h). MYSQL and MYSQL_RES stay opaque; unsigned long is 32 bits on
// Windows, as the libraries were built.
typedef void* (__stdcall* MysqlInitFn)(void*);
typedef void* (__stdcall* MysqlRealConnectFn)(void*, const char*, const char*, const char*, const char*, unsigned int,
    const char*, unsigned long);
typedef int (__stdcall* MysqlOptionsFn)(void*, int, const void*);
typedef void (__stdcall* MysqlCloseFn)(void*);
typedef const char* (__stdcall* MysqlErrorFn)(void*);
typedef unsigned int (__stdcall* MysqlErrnoFn)(void*);
typedef int (__stdcall* MysqlRealQueryFn)(void*, const char*, unsigned long);
typedef void* (__stdcall* MysqlUseResultFn)(void*);
typedef unsigned int (__stdcall* MysqlNumFieldsFn)(void*);
typedef char** (__stdcall* MysqlFetchRowFn)(void*);
typedef unsigned long* (__stdcall* MysqlFetchLengthsFn)(void*);
typedef void (__stdcall* MysqlFreeResultFn)(void*);
typedef unsigned long (__stdcall* MysqlRealEscapeStringFn)(void*, char*, const char*, unsigned long);
typedef int (__stdcall* MysqlSetCharacterSetFn)(void*, const char*);
typedef const char* (__stdcall* MysqlGetServerInfoFn)(void*);
typedef unsigned long long (__stdcall* MysqlAffectedRowsFn)(void*);
typedef int (__stdcall* MysqlServerInitFn)(int, char**, char**);
typedef void (__stdcall* MysqlThreadEndFn)();

// mysql_option values (the same in both libraries).
static const int MYSQL_OPT_CONNECT_TIMEOUT = 0;
static const int MYSQL_OPT_READ_TIMEOUT = 11;
static const int MYSQL_OPT_WRITE_TIMEOUT = 12;

struct MySqlApi {
    MysqlInitFn init;
    MysqlRealConnectFn realConnect;
    MysqlOptionsFn options;
    MysqlCloseFn close;
    MysqlErrorFn error;
    MysqlErrnoFn errorNumber;
    MysqlRealQueryFn realQuery;
    MysqlUseResultFn useResult;
    MysqlNumFieldsFn numFields;
    MysqlFetchRowFn fetchRow;
    MysqlFetchLengthsFn fetchLengths;
    MysqlFreeResultFn freeResult;
    MysqlRealEscapeStringFn realEscapeString;
    MysqlSetCharacterSetFn setCharacterSet;
    MysqlGetServerInfoFn getServerInfo;
    MysqlAffectedRowsFn affectedRows;
    // Optional: mysql_library_init (a macro for mysql_server_init) and mysql_thread_end.
    MysqlServerInitFn serverInit;
    MysqlThreadEndFn threadEnd;
};

static MySqlApi s_api;
static HMODULE s_library;
static std::string s_libraryPath;
static std::string s_configuredPath;
// Loading happens once, whichever thread connects first.
static SRWLOCK s_loadLock = SRWLOCK_INIT;

void MySqlSetClientLibrary(const char* path) {
    s_configuredPath = path ? path : "";
}

const char* MySqlGetClientPath() {
    return s_libraryPath.c_str();
}

static std::wstring Widen(const std::string& text) {
    std::wstring result;
    const int length = MultiByteToWideChar(CP_UTF8, 0, text.c_str(), -1, nullptr, 0);

    if (length > 0) {
        result.resize(length - 1);
        MultiByteToWideChar(CP_UTF8, 0, text.c_str(), -1, &result[0], length);
    }

    return result;
}

static std::string Narrow(const std::wstring& text) {
    std::string result;
    const int length = WideCharToMultiByte(CP_UTF8, 0, text.c_str(), -1, nullptr, 0, nullptr, nullptr);

    if (length > 0) {
        result.resize(length - 1);
        WideCharToMultiByte(CP_UTF8, 0, text.c_str(), -1, &result[0], length, nullptr, nullptr);
    }

    return result;
}

static bool FileExists(const std::wstring& path) {
    const DWORD attributes = GetFileAttributesW(path.c_str());
    return attributes != INVALID_FILE_ATTRIBUTES && !(attributes & FILE_ATTRIBUTE_DIRECTORY);
}

// Loads a library by full path; its dependencies come from its own folder, then 'extraFolder' (MySQL's bin, which
// holds the OpenSSL DLLs libmysql.dll needs), then the usual search.
static HMODULE LoadFrom(const std::wstring& path, const std::wstring& extraFolder) {
    wchar_t previous[MAX_PATH] = {};
    const bool hadPrevious = GetDllDirectoryW(MAX_PATH, previous) != 0;

    if (!extraFolder.empty()) {
        SetDllDirectoryW(extraFolder.c_str());
    }

    HMODULE library = LoadLibraryExW(path.c_str(), nullptr, LOAD_WITH_ALTERED_SEARCH_PATH);

    if (!extraFolder.empty()) {
        SetDllDirectoryW(hadPrevious ? previous : nullptr);
    }

    return library;
}

static std::wstring ParentFolder(const std::wstring& path) {
    const size_t slash = path.find_last_of(L"\\/");
    return slash == std::wstring::npos ? std::wstring() : path.substr(0, slash);
}

// The candidates in an install root: Program Files\<pattern>\lib\<dll>, newest folder name last (tried first).
static void AddInstalled(std::vector<std::wstring>& candidates, const std::wstring& root, const wchar_t* pattern,
    const wchar_t* dll) {
    WIN32_FIND_DATAW find;
    HANDLE handle = FindFirstFileW((root + L"\\" + pattern).c_str(), &find);

    if (handle == INVALID_HANDLE_VALUE) {
        return;
    }

    std::vector<std::wstring> found;

    do {
        if ((find.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) && find.cFileName[0] != L'.') {
            found.push_back(root + L"\\" + find.cFileName + L"\\lib\\" + dll);
        }
    } while (FindNextFileW(handle, &find));

    FindClose(handle);

    for (size_t i = found.size(); i-- > 0;) {
        candidates.push_back(found[i]);
    }
}

static bool Resolve(HMODULE library) {
    MySqlApi api = {};
    bool ok = true;
    auto get = [&](const char* name) -> FARPROC {
        FARPROC proc = GetProcAddress(library, name);
        ok = ok && proc;
        return proc;
    };

    api.init = reinterpret_cast<MysqlInitFn>(get("mysql_init"));
    api.realConnect = reinterpret_cast<MysqlRealConnectFn>(get("mysql_real_connect"));
    api.options = reinterpret_cast<MysqlOptionsFn>(get("mysql_options"));
    api.close = reinterpret_cast<MysqlCloseFn>(get("mysql_close"));
    api.error = reinterpret_cast<MysqlErrorFn>(get("mysql_error"));
    api.errorNumber = reinterpret_cast<MysqlErrnoFn>(get("mysql_errno"));
    api.realQuery = reinterpret_cast<MysqlRealQueryFn>(get("mysql_real_query"));
    api.useResult = reinterpret_cast<MysqlUseResultFn>(get("mysql_use_result"));
    api.numFields = reinterpret_cast<MysqlNumFieldsFn>(get("mysql_num_fields"));
    api.fetchRow = reinterpret_cast<MysqlFetchRowFn>(get("mysql_fetch_row"));
    api.fetchLengths = reinterpret_cast<MysqlFetchLengthsFn>(get("mysql_fetch_lengths"));
    api.freeResult = reinterpret_cast<MysqlFreeResultFn>(get("mysql_free_result"));
    api.realEscapeString = reinterpret_cast<MysqlRealEscapeStringFn>(get("mysql_real_escape_string"));
    api.setCharacterSet = reinterpret_cast<MysqlSetCharacterSetFn>(get("mysql_set_character_set"));
    api.getServerInfo = reinterpret_cast<MysqlGetServerInfoFn>(get("mysql_get_server_info"));
    api.affectedRows = reinterpret_cast<MysqlAffectedRowsFn>(get("mysql_affected_rows"));

    // Not needed to connect: looked up without failing.
    api.serverInit = reinterpret_cast<MysqlServerInitFn>(GetProcAddress(library, "mysql_server_init"));
    api.threadEnd = reinterpret_cast<MysqlThreadEndFn>(GetProcAddress(library, "mysql_thread_end"));

    if (ok) {
        s_api = api;
    }

    return ok;
}

static bool LoadClient(std::string& error);

bool MySqlLoadClient(std::string& error) {
    AcquireSRWLockExclusive(&s_loadLock);
    const bool loaded = s_library || LoadClient(error);
    ReleaseSRWLockExclusive(&s_loadLock);
    return loaded;
}

void MySqlThreadEnd() {
    if (s_library && s_api.threadEnd) {
        s_api.threadEnd();
    }
}

static bool LoadClient(std::string& error) {

    std::vector<std::wstring> candidates;

    if (!s_configuredPath.empty()) {
        candidates.push_back(Widen(s_configuredPath));
    } else {
        wchar_t exe[MAX_PATH];
        GetModuleFileNameW(nullptr, exe, MAX_PATH);
        const std::wstring exeFolder = ParentFolder(exe);
        candidates.push_back(exeFolder + L"\\libmariadb.dll");
        candidates.push_back(exeFolder + L"\\libmysql.dll");
        candidates.push_back(L"libmariadb.dll"); // the DLL search path
        candidates.push_back(L"libmysql.dll");

        wchar_t programFiles[MAX_PATH];

        if (GetEnvironmentVariableW(L"ProgramFiles", programFiles, MAX_PATH)) {
            AddInstalled(candidates, programFiles, L"MariaDB*", L"libmariadb.dll");
            AddInstalled(candidates, std::wstring(programFiles) + L"\\MariaDB", L"MariaDB Connector C*", L"libmariadb.dll");
            AddInstalled(candidates, programFiles, L"MariaDB Connector C*", L"libmariadb.dll");
            AddInstalled(candidates, std::wstring(programFiles) + L"\\MySQL", L"MySQL Server*", L"libmysql.dll");
            AddInstalled(candidates, std::wstring(programFiles) + L"\\MySQL", L"MySQL Connector C*", L"libmysql.dll");
        }
    }

    std::string tried;

    for (const std::wstring& candidate : candidates) {
        const bool qualified = candidate.find(L'\\') != std::wstring::npos;

        if (qualified && !FileExists(candidate)) {
            continue;
        }

        // A MySQL Server install keeps the OpenSSL DLLs in bin, beside lib.
        const std::wstring bin = qualified ? ParentFolder(ParentFolder(candidate)) + L"\\bin" : std::wstring();
        HMODULE library = qualified ? LoadFrom(candidate, bin) : LoadLibraryW(candidate.c_str());

        if (!library) {
            if (qualified) {
                char reason[64];
                snprintf(reason, sizeof(reason), " (error %lu)", GetLastError());
                tried += "\n  " + Narrow(candidate) + reason;
            }

            continue;
        }

        if (!Resolve(library)) {
            FreeLibrary(library);
            tried += "\n  " + Narrow(candidate) + " (not a MySQL client library)";
            continue;
        }

        // The library's global state, set up here rather than by the first mysql_init, which is not thread-safe.
        if (s_api.serverInit && s_api.serverInit(0, nullptr, nullptr)) {
            FreeLibrary(library);
            tried += "\n  " + Narrow(candidate) + " (mysql_library_init failed)";
            continue;
        }

        wchar_t path[MAX_PATH];
        GetModuleFileNameW(library, path, MAX_PATH);
        s_library = library;
        s_libraryPath = Narrow(path);
        return true;
    }

    if (!s_configuredPath.empty()) {
        error = "The MySQL client library could not be loaded: " + s_configuredPath + tried;
    } else {
        error = "No MySQL client library found (libmariadb.dll or libmysql.dll). Put one next to the executable, "
                "install MariaDB Connector/C, or set its path in Project Settings > Database.";

        if (!tried.empty()) {
            error += "\nFound but not loaded:" + tried;
        }
    }

    return false;
}

// ---- Connection

MySqlConnection::~MySqlConnection() {
    this->Close();
}

void MySqlConnection::SetError() {
    if (this->m_mysql) {
        this->m_errorNumber = s_api.errorNumber(this->m_mysql);
        char text[64];
        snprintf(text, sizeof(text), " (MySQL error %u)", this->m_errorNumber);
        this->m_error = std::string(s_api.error(this->m_mysql)) + text;
    }
}

bool MySqlConnection::Connect(const MySqlSettings& settings) {
    this->Close();
    this->m_error.clear();
    this->m_errorNumber = 0;

    if (!MySqlLoadClient(this->m_error)) {
        return false;
    }

    this->m_mysql = s_api.init(nullptr);

    if (!this->m_mysql) {
        this->m_error = "Out of memory for the MySQL connection.";
        return false;
    }

    const unsigned int connectTimeout = 10;
    const unsigned int ioTimeout = 600; // an import's statements can take a while
    s_api.options(this->m_mysql, MYSQL_OPT_CONNECT_TIMEOUT, &connectTimeout);
    s_api.options(this->m_mysql, MYSQL_OPT_READ_TIMEOUT, &ioTimeout);
    s_api.options(this->m_mysql, MYSQL_OPT_WRITE_TIMEOUT, &ioTimeout);

    const char* host = settings.host.empty() ? "localhost" : settings.host.c_str();
    const char* database = settings.database.empty() ? nullptr : settings.database.c_str();

    if (!s_api.realConnect(this->m_mysql, host, settings.user.c_str(), settings.password.c_str(), database,
            settings.port ? settings.port : 3306, nullptr, 0)) {
        this->SetError();
        s_api.close(this->m_mysql);
        this->m_mysql = nullptr;
        return false;
    }

    if (s_api.setCharacterSet(this->m_mysql, "utf8mb4")) {
        this->SetError();
        this->Close();
        return false;
    }

    return true;
}

void MySqlConnection::Close() {
    if (this->m_mysql) {
        s_api.close(this->m_mysql);
        this->m_mysql = nullptr;
    }
}

bool MySqlConnection::Execute(const char* sql, size_t length) {
    if (!this->m_mysql) {
        this->m_error = "Not connected.";
        return false;
    }

    if (s_api.realQuery(this->m_mysql, sql, static_cast<unsigned long>(length))) {
        this->SetError();
        return false;
    }

    // A statement with a result (none of ours, through Execute): read and drop it.
    if (void* result = s_api.useResult(this->m_mysql)) {
        while (s_api.fetchRow(result)) {
        }

        s_api.freeResult(result);
    }

    return true;
}

bool MySqlConnection::Query(const std::string& sql, MySqlResult& result) {
    result.Free();

    if (!this->m_mysql) {
        this->m_error = "Not connected.";
        return false;
    }

    this->m_errorNumber = 0;

    if (s_api.realQuery(this->m_mysql, sql.data(), static_cast<unsigned long>(sql.size()))) {
        this->SetError();
        return false;
    }

    result.m_result = s_api.useResult(this->m_mysql);

    if (!result.m_result) {
        this->SetError();
        return false;
    }

    result.m_connection = this;
    result.m_numFields = s_api.numFields(result.m_result);
    return true;
}

bool MySqlConnection::QueryValue(const std::string& sql, std::string& value) {
    value.clear();
    MySqlResult result;

    if (!this->Query(sql, result)) {
        return false;
    }

    if (result.Next()) {
        size_t length = 0;
        const char* field = result.GetField(0, &length);

        if (field) {
            value.assign(field, length);
        }

        while (result.Next()) {
        }
    }

    return this->m_errorNumber == 0;
}

void MySqlConnection::AppendQuoted(std::string& out, const char* text, size_t length) {
    this->m_escape.resize(length * 2 + 1);
    const unsigned long written = s_api.realEscapeString(this->m_mysql, this->m_escape.data(), text,
        static_cast<unsigned long>(length));
    out += '\'';
    out.append(this->m_escape.data(), written);
    out += '\'';
}

void MySqlConnection::AppendIdentifier(std::string& out, const char* name) {
    out += '`';

    for (const char* c = name; *c; c++) {
        if (*c == '`') {
            out += '`';
        }

        out += *c;
    }

    out += '`';
}

uint64_t MySqlConnection::GetAffectedRows() {
    return this->m_mysql ? s_api.affectedRows(this->m_mysql) : 0;
}

std::string MySqlConnection::GetServerVersion() {
    return this->m_mysql ? s_api.getServerInfo(this->m_mysql) : "";
}

// ---- Result

MySqlResult::~MySqlResult() {
    this->Free();
}

bool MySqlResult::Next() {
    if (!this->m_result) {
        return false;
    }

    this->m_row = s_api.fetchRow(this->m_result);

    if (!this->m_row) {
        // The end, or a read error.
        if (s_api.errorNumber(this->m_connection->m_mysql)) {
            this->m_connection->SetError();
        }

        this->m_lengths = nullptr;
        return false;
    }

    this->m_lengths = s_api.fetchLengths(this->m_result);
    return true;
}

const char* MySqlResult::GetField(uint32_t index, size_t* length) const {
    if (!this->m_row || index >= this->m_numFields) {
        return nullptr;
    }

    if (length) {
        *length = this->m_lengths ? this->m_lengths[index] : 0;
    }

    return this->m_row[index];
}

void MySqlResult::Free() {
    if (this->m_result) {
        // Drain what the server still sends, so the connection takes the next statement.
        while (s_api.fetchRow(this->m_result)) {
        }

        s_api.freeResult(this->m_result);
        this->m_result = nullptr;
    }

    this->m_row = nullptr;
    this->m_lengths = nullptr;
    this->m_numFields = 0;
}
