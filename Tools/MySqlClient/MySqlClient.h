#ifndef TOOLS_MYSQLCLIENT_MYSQLCLIENT_H
#define TOOLS_MYSQLCLIENT_MYSQLCLIENT_H

// MySqlClient: a MySQL/MariaDB connection through the client library (libmariadb.dll or libmysql.dll), loaded when first
// needed rather than linked: building needs no SDK, and without the library the editor still runs (DBC files only).
// Both libraries export the same C API; only the calls below are used.
//
// The library is searched for, in order:
//   - the path set with MySqlSetClientLibrary (WowEdit.ini [Databases] ClientLibrary), when set
//   - next to the executable, then the DLL search path: libmariadb.dll, libmysql.dll
//   - the usual install folders: Program Files\MariaDB*\lib, MariaDB Connector C*\lib, MySQL\MySQL Server*\lib
//     (with its bin folder, which holds libmysql's OpenSSL DLLs)

#include <cstdint>
#include <string>
#include <vector>

struct MySqlSettings {
    std::string host;
    uint32_t port = 3306;
    std::string user;
    std::string password;
    std::string database; // empty: connect without one
};

// The client library to load; empty to search. Applies to the next load (before any connection is made).
void MySqlSetClientLibrary(const char* path);
// Loads the client library if it is not yet. False with the reason when it cannot be found or loaded.
bool MySqlLoadClient(std::string& error);
// The path of the loaded client library; empty when none.
const char* MySqlGetClientPath();
// Frees the calling thread's client state (mysql_thread_end): a thread that connected calls it before it ends, once
// its connections are closed. The library and MySqlLoadClient are thread-safe; a connection is used by one thread
// at a time.
void MySqlThreadEnd();

// Client error numbers (the same in MySQL and MariaDB).
static const uint32_t MYSQL_CR_CONNECTION_ERROR = 2002; // no server on the socket or pipe
static const uint32_t MYSQL_CR_CONN_HOST_ERROR = 2003; // no server at the address and port
static const uint32_t MYSQL_CR_UNKNOWN_HOST = 2005;
static const uint32_t MYSQL_CR_SERVER_GONE_ERROR = 2006;
static const uint32_t MYSQL_CR_SERVER_LOST = 2013;

class MySqlResult;

class MySqlConnection {
    public:
    MySqlConnection() = default;
    ~MySqlConnection();
    MySqlConnection(const MySqlConnection&) = delete;
    MySqlConnection& operator=(const MySqlConnection&) = delete;

    // Connects with utf8mb4 and a 10-second timeout.
    bool Connect(const MySqlSettings& settings);
    void Close();
    bool IsConnected() const {
        return this->m_mysql != nullptr;
    }

    bool Execute(const char* sql, size_t length);
    bool Execute(const std::string& sql) {
        return this->Execute(sql.data(), sql.size());
    }
    // A query whose rows are read one at a time from the server (no other statement until the result is done).
    bool Query(const std::string& sql, MySqlResult& result);
    // The first column of the first row, or false (with no rows, value is cleared).
    bool QueryValue(const std::string& sql, std::string& value);

    // 'text' quoted and escaped for this connection.
    void AppendQuoted(std::string& out, const char* text, size_t length);
    static void AppendIdentifier(std::string& out, const char* name);

    // The last error: the server's or the library's, with its number.
    const std::string& GetError() const {
        return this->m_error;
    }
    uint32_t GetErrorNumber() const {
        return this->m_errorNumber;
    }
    std::string GetServerVersion();
    // The rows the last INSERT, UPDATE or DELETE changed (an UPDATE that sets a row's values to what they were does
    // not count it).
    uint64_t GetAffectedRows();
    // The connection is gone (the server restarted, or closed it after its wait_timeout): connect again.
    bool IsConnectionLost() const {
        return this->m_errorNumber == MYSQL_CR_SERVER_GONE_ERROR || this->m_errorNumber == MYSQL_CR_SERVER_LOST;
    }

    private:
    void SetError();

    void* m_mysql = nullptr;
    std::string m_error;
    uint32_t m_errorNumber = 0;
    std::vector<char> m_escape;

    friend class MySqlResult;
};

class MySqlResult {
    public:
    MySqlResult() = default;
    ~MySqlResult();
    MySqlResult(const MySqlResult&) = delete;
    MySqlResult& operator=(const MySqlResult&) = delete;

    uint32_t GetNumFields() const {
        return this->m_numFields;
    }
    // The next row; false at the end (or on an error: the connection's GetError).
    bool Next();
    // The current row's field; null for SQL NULL.
    const char* GetField(uint32_t index, size_t* length = nullptr) const;
    void Free();

    private:
    void* m_result = nullptr;
    MySqlConnection* m_connection = nullptr;
    char** m_row = nullptr;
    unsigned long* m_lengths = nullptr;
    uint32_t m_numFields = 0;

    friend class MySqlConnection;
};

// Server error numbers (the same in MySQL and MariaDB).
static const uint32_t MYSQL_ER_BAD_DB_ERROR = 1049; // unknown database
static const uint32_t MYSQL_ER_ACCESS_DENIED_ERROR = 1045;
static const uint32_t MYSQL_ER_NO_SUCH_TABLE = 1146;

#endif
