#include "Tools/DbcSql/DbcSql.h"
#include <algorithm>
#include <atomic>
#include <charconv>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <mutex>
#include <thread>
#include <unordered_map>

// See DbcSql.h.

static const uint32_t WDBC_MAGIC = 0x43424457; // 'WDBC'
static const size_t WDBC_HEADER_SIZE = 20;
// One INSERT statement's size, under the server's max_allowed_packet (16 MB in MariaDB, 64 MB in MySQL 8).
static const size_t MAX_STATEMENT = 1024 * 1024;
// A replacing import fills a copy of a table whose file is at least this big, rather than deleting its rows (DbcSqlImport).
static const size_t DBCSQL_COPY_ABOVE = 1024 * 1024;

struct WdbcHeader {
    uint32_t magic;
    uint32_t records;
    uint32_t fields;
    uint32_t recordSize;
    uint32_t stringSize;
};

const DbcSqlTable* DbcSqlFindTable(const char* name) {
    // Without the folder and the extension.
    const char* base = name;

    for (const char* c = name; *c; c++) {
        if (*c == '\\' || *c == '/') {
            base = c + 1;
        }
    }

    size_t length = strlen(base);

    if (length > 4 && !_stricmp(base + length - 4, ".dbc")) {
        length -= 4;
    }

    for (int32_t i = 0; i < NUM_DBCSQL_TABLES; i++) {
        if (strlen(g_dbcSqlTables[i].name) == length && !_strnicmp(g_dbcSqlTables[i].name, base, length)) {
            return &g_dbcSqlTables[i];
        }
    }

    return nullptr;
}

static std::string Identifier(const char* name) {
    std::string out;
    MySqlConnection::AppendIdentifier(out, name);
    return out;
}

bool DbcSqlCreateDatabase(MySqlConnection& connection, const std::string& name, std::string& error) {
    if (!connection.Execute("CREATE DATABASE IF NOT EXISTS " + Identifier(name.c_str())
            + " CHARACTER SET utf8mb4 COLLATE utf8mb4_general_ci")) {
        error = connection.GetError();
        return false;
    }

    return true;
}

bool DbcSqlCreateTable(MySqlConnection& connection, const DbcSqlTable& table, std::string& error) {
    if (connection.Execute(table.createSql)) {
        return true;
    }

    error = std::string(table.name) + ": " + connection.GetError();

    // A server that refuses compressed tables (innodb_file_per_table off, a page size over 16 KB, MariaDB 10.6's
    // innodb_read_only_compressed) gets the table uncompressed: twice the size, otherwise the same.
    const char* options = strstr(table.createSql, " ROW_FORMAT=COMPRESSED");

    if (!options || !connection.Execute(std::string(table.createSql, options))) {
        return false;
    }

    error.clear();
    return true;
}

int64_t DbcSqlCountRows(MySqlConnection& connection, const DbcSqlTable& table, std::string& error) {
    error.clear();
    std::string value;

    if (!connection.QueryValue("SELECT COUNT(*) FROM " + Identifier(table.name), value)) {
        if (connection.GetErrorNumber() != MYSQL_ER_NO_SUCH_TABLE) {
            error = std::string(table.name) + ": " + connection.GetError();
        }

        return -1;
    }

    return _strtoi64(value.c_str(), nullptr, 10);
}

bool DbcSqlCheckColumns(MySqlConnection& connection, const DbcSqlTable& table, std::string& error) {
    MySqlResult result;

    if (!connection.Query("SHOW COLUMNS FROM " + Identifier(table.name), result)) {
        error = std::string(table.name) + ": " + connection.GetError();
        return false;
    }

    std::vector<std::string> names;

    while (result.Next()) {
        if (const char* name = result.GetField(0)) {
            names.push_back(name);
        }
    }

    std::string missing;
    auto has = [&](const char* name) {
        for (const std::string& existing : names) {
            if (!_stricmp(existing.c_str(), name)) {
                return true;
            }
        }

        return false;
    };

    if (table.rowOrder && !has(DBCSQL_ROW_ORDER)) {
        missing += std::string(missing.empty() ? "" : ", ") + DBCSQL_ROW_ORDER;
    }

    for (int32_t i = 0; i < table.numColumns; i++) {
        if (!has(table.columns[i].name)) {
            missing += std::string(missing.empty() ? "" : ", ") + table.columns[i].name;
        }
    }

    if (!missing.empty()) {
        error = std::string(table.name) + " lacks columns of its definition (made by an older one?): " + missing;
        return false;
    }

    return true;
}

// ---- Files

bool DbcSqlValidateFile(const DbcSqlTable& table, const uint8_t* data, size_t size, std::string& error) {
    WdbcHeader header;

    if (size < WDBC_HEADER_SIZE) {
        error = std::string(table.file) + ": too short for a DBC file";
        return false;
    }

    memcpy(&header, data, sizeof(header));

    if (header.magic != WDBC_MAGIC) {
        error = std::string(table.file) + ": not a WDBC file";
        return false;
    }

    char text[256];

    if (header.fields != static_cast<uint32_t>(table.numColumns) || header.recordSize != static_cast<uint32_t>(table.rowSize)) {
        snprintf(text, sizeof(text), ": %u columns of %u bytes a row; the definition has %d columns of %d bytes",
            header.fields, header.recordSize, table.numColumns, table.rowSize);
        error = table.file + std::string(text);
        return false;
    }

    const uint64_t expected = WDBC_HEADER_SIZE + static_cast<uint64_t>(header.records) * header.recordSize + header.stringSize;

    if (expected > size) {
        snprintf(text, sizeof(text), ": %zu bytes, the header needs %llu", size, static_cast<unsigned long long>(expected));
        error = table.file + std::string(text);
        return false;
    }

    const char* strings = reinterpret_cast<const char*>(data + WDBC_HEADER_SIZE + header.records * header.recordSize);

    if (header.stringSize && strings[header.stringSize - 1] != '\0') {
        error = std::string(table.file) + ": the string block does not end with a terminator";
        return false;
    }

    for (uint32_t row = 0; row < header.records; row++) {
        const uint8_t* record = data + WDBC_HEADER_SIZE + row * header.recordSize;
        uint32_t offset = 0;

        for (int32_t i = 0; i < table.numColumns; i++) {
            const DbcSqlColumn& column = table.columns[i];

            if (column.type == DBCSQL_STRING) {
                uint32_t value;
                memcpy(&value, record + offset, 4);

                if (value && value >= header.stringSize) {
                    snprintf(text, sizeof(text), ": row %u, %s: string offset %u past the string block (%u bytes)", row,
                        column.name, value, header.stringSize);
                    error = table.file + std::string(text);
                    return false;
                }
            }

            offset += column.size;
        }
    }

    return true;
}

// ---- Import

template <typename T>
static T Load(const uint8_t* field) {
    T value;
    memcpy(&value, field, sizeof(value));
    return value;
}

// A file's strings, quoted once each: the same offset comes back in many rows (Spell's tooltips, empty names).
class QuotedStrings {
    public:
    QuotedStrings(MySqlConnection& connection, const char* strings, uint32_t size)
        : m_connection(connection), m_strings(strings), m_size(size) {
    }

    void Append(std::string& out, uint32_t offset) {
        auto found = this->m_quoted.find(offset);

        if (found == this->m_quoted.end()) {
            std::string quoted;
            const char* string = offset < this->m_size ? this->m_strings + offset : "";
            this->m_connection.AppendQuoted(quoted, string, strlen(string));
            found = this->m_quoted.emplace(offset, std::move(quoted)).first;
        }

        out += found->second;
    }

    private:
    MySqlConnection& m_connection;
    const char* m_strings;
    uint32_t m_size;
    std::unordered_map<uint32_t, std::string> m_quoted;
};

static void AppendValue(std::string& out, QuotedStrings& strings, const DbcSqlColumn& column, const uint8_t* field) {
    char text[32];
    std::to_chars_result result = { text, std::errc() };

    switch (column.type) {
    case DBCSQL_INT:
        result = std::to_chars(text, text + sizeof(text), Load<int32_t>(field));
        break;
    case DBCSQL_UINT:
        result = std::to_chars(text, text + sizeof(text), Load<uint32_t>(field));
        break;
    case DBCSQL_FLOAT:
        // The shortest text that reads back as the same float.
        result = std::to_chars(text, text + sizeof(text), Load<float>(field));
        break;
    case DBCSQL_INT8:
        result = std::to_chars(text, text + sizeof(text), static_cast<int32_t>(static_cast<int8_t>(*field)));
        break;
    case DBCSQL_UINT8:
        result = std::to_chars(text, text + sizeof(text), static_cast<uint32_t>(*field));
        break;
    case DBCSQL_INT16:
        result = std::to_chars(text, text + sizeof(text), Load<int16_t>(field));
        break;
    case DBCSQL_UINT16:
        result = std::to_chars(text, text + sizeof(text), Load<uint16_t>(field));
        break;
    case DBCSQL_STRING:
        strings.Append(out, Load<uint32_t>(field));
        return;
    }

    out.append(text, result.ptr);
}

static bool Fail(MySqlConnection& connection, const DbcSqlTable& table, std::string& error, bool rollback) {
    error = std::string(table.name) + ": " + connection.GetError();

    if (rollback) {
        connection.Execute("ROLLBACK");
    }

    return false;
}

// The file's rows into 'target' in one transaction, after deleting the rows there when 'deleteFirst'.
static bool InsertRows(MySqlConnection& connection, const DbcSqlTable& table, const char* target, const uint8_t* data,
    bool deleteFirst, std::string& error) {
    WdbcHeader header;
    memcpy(&header, data, sizeof(header));
    const uint8_t* records = data + WDBC_HEADER_SIZE;
    QuotedStrings strings(connection, reinterpret_cast<const char*>(records + header.records * header.recordSize),
        header.stringSize);

    if (!connection.Execute("START TRANSACTION")) {
        return Fail(connection, table, error, false);
    }

    if (deleteFirst && !connection.Execute("DELETE FROM " + Identifier(target))) {
        return Fail(connection, table, error, true);
    }

    std::string prefix = "INSERT INTO " + Identifier(target) + " (";

    if (table.rowOrder) {
        prefix += Identifier(DBCSQL_ROW_ORDER) + ",";
    }

    for (int32_t i = 0; i < table.numColumns; i++) {
        if (i) {
            prefix += ',';
        }

        MySqlConnection::AppendIdentifier(prefix, table.columns[i].name);
    }

    prefix += ") VALUES ";
    std::string statement;
    statement.reserve(MAX_STATEMENT + 64 * 1024);

    for (uint32_t row = 0; row < header.records; row++) {
        statement += statement.empty() ? prefix : ",";
        statement += '(';

        if (table.rowOrder) {
            char order[16];
            statement.append(order, std::to_chars(order, order + sizeof(order), row + 1).ptr);
            statement += ',';
        }

        const uint8_t* field = records + row * header.recordSize;

        for (int32_t i = 0; i < table.numColumns; i++) {
            if (i) {
                statement += ',';
            }

            AppendValue(statement, strings, table.columns[i], field);
            field += table.columns[i].size;
        }

        statement += ')';

        if (statement.size() >= MAX_STATEMENT || row + 1 == header.records) {
            if (!connection.Execute(statement)) {
                return Fail(connection, table, error, true);
            }

            statement.clear();
        }
    }

    if (!connection.Execute("COMMIT")) {
        return Fail(connection, table, error, true);
    }

    return true;
}

bool DbcSqlImport(MySqlConnection& connection, const DbcSqlTable& table, const uint8_t* data, size_t size, bool replace,
    uint32_t* rows, std::string& error) {
    if (rows) {
        *rows = 0;
    }

    if (!DbcSqlValidateFile(table, data, size, error)) {
        return false;
    }

    if (!DbcSqlCreateTable(connection, table, error) || !DbcSqlCheckColumns(connection, table, error)) {
        return false;
    }

    WdbcHeader header;
    memcpy(&header, data, sizeof(header));
    std::string any;

    if (!connection.QueryValue("SELECT EXISTS(SELECT 1 FROM " + Identifier(table.name) + ")", any)) {
        return Fail(connection, table, error, false);
    }

    if (any != "0" && !replace) {
        error = std::string(table.name) + " already has rows";
        return false;
    }

    if (any == "0" || size < DBCSQL_COPY_ABOVE) {
        // The rows go straight in, the old ones (if any) deleted in the same transaction.
        if (!InsertRows(connection, table, table.name, data, any != "0", error)) {
            return false;
        }
    } else {
        // A big table's rows: the new ones fill a copy of the table, which takes its place in one RENAME. Deleting
        // the old rows costs about as much as inserting them (Spell: seconds); the copy costs three statements that
        // change tables (tens of milliseconds), and readers still see the old rows or the new ones, never none.
        const std::string staging = std::string(table.name) + DBCSQL_STAGING_SUFFIX;
        const std::string replaced = std::string(table.name) + DBCSQL_REPLACED_SUFFIX;

        if (!connection.Execute("DROP TABLE IF EXISTS " + Identifier(staging.c_str()) + "," + Identifier(replaced.c_str()))
            || !connection.Execute("CREATE TABLE " + Identifier(staging.c_str()) + " LIKE " + Identifier(table.name))) {
            return Fail(connection, table, error, false);
        }

        if (!InsertRows(connection, table, staging.c_str(), data, false, error)
            || !connection.Execute("RENAME TABLE " + Identifier(table.name) + " TO " + Identifier(replaced.c_str()) + ","
                + Identifier(staging.c_str()) + " TO " + Identifier(table.name))) {
            if (error.empty()) {
                Fail(connection, table, error, false);
            }

            connection.Execute("DROP TABLE IF EXISTS " + Identifier(staging.c_str()));
            return false;
        }

        // The old rows; left behind if this fails, which only costs space (DbcSqlInspect counts it as another table).
        connection.Execute("DROP TABLE " + Identifier(replaced.c_str()));
    }

    if (rows) {
        *rows = header.records;
    }

    return true;
}

// ---- Export

bool DbcSqlExport(MySqlConnection& connection, const DbcSqlTable& table, std::vector<uint8_t>& file, uint32_t* rows,
    std::string& error) {
    if (rows) {
        *rows = 0;
    }

    if (!DbcSqlCheckColumns(connection, table, error)) {
        return false;
    }

    std::string sql = "SELECT ";

    for (int32_t i = 0; i < table.numColumns; i++) {
        if (i) {
            sql += ',';
        }

        MySqlConnection::AppendIdentifier(sql, table.columns[i].name);

        // A FLOAT's text is rounded to 6 digits; as a DOUBLE it is exact.
        if (table.columns[i].type == DBCSQL_FLOAT) {
            sql += "+0e0";
        }
    }

    sql += " FROM " + Identifier(table.name) + " ORDER BY " + table.orderBy;

    MySqlResult result;

    if (!connection.Query(sql, result)) {
        error = std::string(table.name) + ": " + connection.GetError();
        return false;
    }

    std::vector<uint8_t> records;
    std::vector<char> strings(1, '\0');
    std::unordered_map<std::string, uint32_t> offsets;
    offsets.emplace(std::string(), 0);
    uint32_t count = 0;

    while (result.Next()) {
        const size_t base = records.size();
        records.resize(base + table.rowSize);
        uint8_t* field = records.data() + base;

        for (int32_t i = 0; i < table.numColumns; i++) {
            const DbcSqlColumn& column = table.columns[i];
            size_t length = 0;
            const char* text = result.GetField(i, &length);

            if (!text) {
                text = "";
                length = 0;
            }

            switch (column.type) {
            case DBCSQL_INT:
            case DBCSQL_UINT: {
                const uint32_t value = static_cast<uint32_t>(_strtoi64(text, nullptr, 10));
                memcpy(field, &value, 4);
                break;
            }
            case DBCSQL_FLOAT: {
                const float value = static_cast<float>(strtod(text, nullptr));
                memcpy(field, &value, 4);
                break;
            }
            case DBCSQL_INT8:
            case DBCSQL_UINT8:
                *field = static_cast<uint8_t>(_strtoi64(text, nullptr, 10));
                break;
            case DBCSQL_INT16:
            case DBCSQL_UINT16: {
                const uint16_t value = static_cast<uint16_t>(_strtoi64(text, nullptr, 10));
                memcpy(field, &value, 2);
                break;
            }
            case DBCSQL_STRING: {
                // The string's first appearance adds it; later ones point at it.
                auto inserted = offsets.emplace(std::string(text, length), static_cast<uint32_t>(strings.size()));

                if (inserted.second) {
                    strings.insert(strings.end(), text, text + length);
                    strings.push_back('\0');
                }

                memcpy(field, &inserted.first->second, 4);
                break;
            }
            }

            field += column.size;
        }

        count++;
    }

    if (connection.GetErrorNumber()) {
        error = std::string(table.name) + ": " + connection.GetError();
        return false;
    }

    const WdbcHeader header = { WDBC_MAGIC, count, static_cast<uint32_t>(table.numColumns),
        static_cast<uint32_t>(table.rowSize), static_cast<uint32_t>(strings.size()) };
    file.resize(sizeof(header) + records.size() + strings.size());
    memcpy(file.data(), &header, sizeof(header));

    if (!records.empty()) {
        memcpy(file.data() + sizeof(header), records.data(), records.size());
    }

    memcpy(file.data() + sizeof(header) + records.size(), strings.data(), strings.size());

    if (rows) {
        *rows = count;
    }

    return true;
}

// ---- Many tables at once

static void RunJob(DBCSQL_RUN mode, MySqlConnection& connection, DbcSqlJob& job) {
    const DbcSqlTable& table = *job.table;

    if (mode == DBCSQL_RUN_EXPORT) {
        job.ok = DbcSqlExport(connection, table, job.data, &job.rows, job.error);
        return;
    }

    // An outdated table goes first: the import's CREATE TABLE IF NOT EXISTS then makes it as the definition has it.
    job.ok = (!job.recreate || DbcSqlDropTable(connection, table, job.error))
        && DbcSqlImport(connection, table, job.data.data(), job.data.size(), job.replace || job.recreate, &job.rows,
            job.error);
    // The file is no longer needed.
    std::vector<uint8_t>().swap(job.data);
}

// The tables' sizes in the database, for an export's order: name (lower case, as MySQL on Windows keeps it) to bytes.
static std::unordered_map<std::string, uint64_t> TableSizes(MySqlConnection& connection, const std::string& database) {
    std::unordered_map<std::string, uint64_t> sizes;
    std::string sql = "SELECT LOWER(table_name), data_length FROM information_schema.tables WHERE table_schema=";
    connection.AppendQuoted(sql, database.data(), database.size());
    MySqlResult result;

    if (connection.Query(sql, result)) {
        while (result.Next()) {
            const char* name = result.GetField(0);
            const char* size = result.GetField(1);

            if (name && size) {
                sizes[name] = _strtoui64(size, nullptr, 10);
            }
        }
    }

    return sizes;
}

static std::string Lower(const char* text);

// Fast import (DbcSqlRunOptions::fastImport): relaxes the server's log flushing on 'connection', which then holds the
// lock until RestoreFlushing. False (with a note) when it is left as it is.
static bool RelaxFlushing(MySqlConnection& connection, std::string& previous, DbcSqlListener* listener) {
    const std::string lockName = std::string("'") + DBCSQL_FAST_IMPORT_LOCK + "'";
    std::string locked;

    if (!connection.QueryValue("SELECT GET_LOCK(" + lockName + ",0)", locked)) {
        listener->OnNote("Fast import is off: " + connection.GetError());
        return false;
    }

    if (locked != "1") {
        listener->OnNote("Fast import: another import is running with it; the server's log flushing stays as that one "
                         "set it.");
        return false;
    }

    std::string reason;

    if (!connection.QueryValue("SELECT @@GLOBAL.innodb_flush_log_at_trx_commit", previous)) {
        reason = "Fast import is off: " + connection.GetError();
    } else if (previous != "1") {
        reason = "Fast import: the server already syncs its log lazily (innodb_flush_log_at_trx_commit=" + previous + ").";
    } else if (!connection.Execute("SET GLOBAL innodb_flush_log_at_trx_commit=2")) {
        reason = "Fast import is off: the server's user cannot change innodb_flush_log_at_trx_commit (it needs "
                 "SYSTEM_VARIABLES_ADMIN or SUPER): " + connection.GetError();
    }

    if (!reason.empty()) {
        std::string released;
        connection.QueryValue("SELECT RELEASE_LOCK(" + lockName + ")", released);
        listener->OnNote(reason);
        return false;
    }

    listener->OnNote("Fast import: the server syncs its log to disk once a second until the import ends "
                     "(innodb_flush_log_at_trx_commit=2, then 1 again).");
    return true;
}

static void RestoreFlushing(MySqlConnection& connection, const MySqlSettings& settings, const std::string& previous,
    DbcSqlListener* listener) {
    const std::string sql = "SET GLOBAL innodb_flush_log_at_trx_commit=" + previous;

    // The connection may have dropped during a long import: then once more on a new one.
    if (!connection.Execute(sql) && (!connection.Connect(settings) || !connection.Execute(sql))) {
        listener->OnNote("Could not put the server's log flushing back (" + connection.GetError() + "): run \"" + sql
            + "\" as its administrator, or restart the server.");
        return;
    }

    std::string released;
    connection.QueryValue(std::string("SELECT RELEASE_LOCK('") + DBCSQL_FAST_IMPORT_LOCK + "')", released);
}

bool DbcSqlRun(DBCSQL_RUN mode, const MySqlSettings& settings, std::vector<DbcSqlJob>& jobs,
    const DbcSqlRunOptions& options, DbcSqlListener* listener, std::string& error) {
    DbcSqlListener none;

    if (!listener) {
        listener = &none;
    }

    // A first connection: the server is there (or the reason it is not), an export's table sizes, and a fast import's
    // setting, held until the end.
    std::vector<uint64_t> sizes(jobs.size());
    MySqlConnection control;

    if (!control.Connect(settings)) {
        error = control.GetError();
        return false;
    }

    if (mode == DBCSQL_RUN_EXPORT) {
        const std::unordered_map<std::string, uint64_t> found = TableSizes(control, settings.database);

        for (size_t i = 0; i < jobs.size(); i++) {
            auto size = found.find(Lower(jobs[i].table->name));
            sizes[i] = size == found.end() ? 0 : size->second;
        }
    } else {
        for (size_t i = 0; i < jobs.size(); i++) {
            sizes[i] = jobs[i].data.size();
        }
    }

    std::string previousFlushing;
    const bool relaxed = mode == DBCSQL_RUN_IMPORT && options.fastImport && !jobs.empty()
        && RelaxFlushing(control, previousFlushing, listener);

    // The biggest first; otherwise in the caller's order.
    std::vector<size_t> order(jobs.size());

    for (size_t i = 0; i < order.size(); i++) {
        order[i] = i;
    }

    std::stable_sort(order.begin(), order.end(), [&](size_t a, size_t b) {
        return sizes[a] > sizes[b];
    });

    std::atomic<size_t> next(0);
    std::mutex errorLock;
    std::string connectError;
    auto work = [&]() {
        MySqlConnection connection;

        if (!connection.Connect(settings)) {
            std::lock_guard<std::mutex> lock(errorLock);
            connectError = connection.GetError();
        } else {
            while (!listener->IsCancelled()) {
                const size_t index = next++;

                if (index >= order.size()) {
                    break;
                }

                DbcSqlJob& job = jobs[order[index]];
                listener->OnStarting(order[index]);
                RunJob(mode, connection, job);
                listener->OnDone(order[index]);

                if (mode == DBCSQL_RUN_EXPORT) {
                    std::vector<uint8_t>().swap(job.data);
                }
            }

            connection.Close();
        }

        MySqlThreadEnd();
    };

    const size_t count = std::min<size_t>(options.connections > 1 ? options.connections : 1, jobs.size());
    std::vector<std::thread> threads;

    for (size_t i = 0; i < count; i++) {
        threads.emplace_back(work);
    }

    for (std::thread& thread : threads) {
        thread.join();
    }

    if (relaxed) {
        RestoreFlushing(control, settings, previousFlushing, listener);
    }

    // Every worker failing to connect leaves jobs untaken, not cancelled.
    if (!listener->IsCancelled() && next < order.size()) {
        error = connectError;
        return false;
    }

    return true;
}

// ---- Inspection

bool DbcSqlDropTable(MySqlConnection& connection, const DbcSqlTable& table, std::string& error) {
    if (!connection.Execute("DROP TABLE IF EXISTS " + Identifier(table.name))) {
        error = std::string(table.name) + ": " + connection.GetError();
        return false;
    }

    return true;
}

static std::string Lower(const char* text) {
    std::string result(text);

    for (char& c : result) {
        if (c >= 'A' && c <= 'Z') {
            c = static_cast<char>(c - 'A' + 'a');
        }
    }

    return result;
}

bool DbcSqlInspect(MySqlConnection& connection, const std::string& database, DbcSqlDatabaseState& state, std::string& error) {
    state = DbcSqlDatabaseState();
    error.clear();

    std::string sql = "SELECT COUNT(*) FROM information_schema.schemata WHERE schema_name = ";
    connection.AppendQuoted(sql, database.data(), database.size());
    std::string value;

    if (!connection.QueryValue(sql, value)) {
        error = connection.GetError();
        return false;
    }

    if (value == "0") {
        return true;
    }

    state.exists = true;

    // Every table's columns in one query (MySQL on Windows keeps the names in lower case: compared so).
    sql = "SELECT table_name, column_name FROM information_schema.columns WHERE table_schema = ";
    connection.AppendQuoted(sql, database.data(), database.size());
    MySqlResult result;

    if (!connection.Query(sql, result)) {
        error = connection.GetError();
        return false;
    }

    std::unordered_map<std::string, std::vector<std::string>> columns;

    while (result.Next()) {
        const char* table = result.GetField(0);
        const char* column = result.GetField(1);

        if (table && column) {
            columns[Lower(table)].push_back(Lower(column));
        }
    }

    if (connection.GetErrorNumber()) {
        error = connection.GetError();
        return false;
    }

    result.Free();

    std::vector<const DbcSqlTable*> present;
    size_t known = 0;

    for (int32_t i = 0; i < NUM_DBCSQL_TABLES; i++) {
        const DbcSqlTable& table = g_dbcSqlTables[i];
        auto found = columns.find(Lower(table.name));

        if (found == columns.end()) {
            state.missing.push_back(&table);
            continue;
        }

        known++;
        const std::vector<std::string>& have = found->second;
        auto has = [&](const char* name) {
            const std::string lower = Lower(name);

            for (const std::string& column : have) {
                if (column == lower) {
                    return true;
                }
            }

            return false;
        };

        bool matches = !table.rowOrder || has(DBCSQL_ROW_ORDER);

        for (int32_t c = 0; matches && c < table.numColumns; c++) {
            matches = has(table.columns[c].name);
        }

        if (matches) {
            present.push_back(&table);
        } else {
            state.mismatched.push_back(&table);
        }
    }

    state.otherTables = static_cast<int32_t>(columns.size() - known);

    if (present.empty()) {
        return true;
    }

    // Which have rows: one statement, EXISTS stops at the first row.
    sql.clear();

    for (size_t i = 0; i < present.size(); i++) {
        sql += i ? " UNION ALL SELECT " : "SELECT ";
        char index[16];
        snprintf(index, sizeof(index), "%zu", i);
        sql += index;
        sql += ", EXISTS(SELECT 1 FROM " + Identifier(database.c_str()) + "." + Identifier(present[i]->name) + ")";
    }

    if (!connection.Query(sql, result)) {
        error = connection.GetError();
        return false;
    }

    std::vector<bool> hasRows(present.size(), false);

    while (result.Next()) {
        const char* index = result.GetField(0);
        const char* exists = result.GetField(1);

        if (index && exists) {
            const size_t i = strtoul(index, nullptr, 10);

            if (i < hasRows.size()) {
                hasRows[i] = exists[0] == '1';
            }
        }
    }

    if (connection.GetErrorNumber()) {
        error = connection.GetError();
        return false;
    }

    for (size_t i = 0; i < present.size(); i++) {
        (hasRows[i] ? state.filled : state.empty).push_back(present[i]);
    }

    return true;
}

std::string DbcSqlListNames(const std::vector<const DbcSqlTable*>& tables, size_t shown) {
    std::string text;

    for (size_t i = 0; i < tables.size() && i < shown; i++) {
        text += i ? ", " : "";
        text += tables[i]->name;
    }

    if (tables.size() > shown) {
        char more[32];
        snprintf(more, sizeof(more), "... (%zu)", tables.size());
        text += more;
    }

    return text;
}
