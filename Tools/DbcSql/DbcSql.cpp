#include "Tools/DbcSql/DbcSql.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <unordered_map>

// See DbcSql.h.

static const uint32_t WDBC_MAGIC = 0x43424457; // 'WDBC'
static const size_t WDBC_HEADER_SIZE = 20;
// One INSERT statement's size, under the server's max_allowed_packet (16 MB in MariaDB, 64 MB in MySQL 8).
static const size_t MAX_STATEMENT = 1024 * 1024;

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
    if (!connection.Execute(table.createSql)) {
        error = std::string(table.name) + ": " + connection.GetError();
        return false;
    }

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

static void AppendValue(std::string& out, MySqlConnection& connection, const DbcSqlColumn& column, const uint8_t* field,
    const char* strings, uint32_t stringSize) {
    char text[64];

    switch (column.type) {
    case DBCSQL_INT: {
        int32_t value;
        memcpy(&value, field, 4);
        snprintf(text, sizeof(text), "%d", value);
        break;
    }
    case DBCSQL_UINT: {
        uint32_t value;
        memcpy(&value, field, 4);
        snprintf(text, sizeof(text), "%u", value);
        break;
    }
    case DBCSQL_FLOAT: {
        float value;
        memcpy(&value, field, 4);
        snprintf(text, sizeof(text), "%.9g", value);
        break;
    }
    case DBCSQL_INT8:
        snprintf(text, sizeof(text), "%d", static_cast<int8_t>(*field));
        break;
    case DBCSQL_UINT8:
        snprintf(text, sizeof(text), "%u", *field);
        break;
    case DBCSQL_INT16: {
        int16_t value;
        memcpy(&value, field, 2);
        snprintf(text, sizeof(text), "%d", value);
        break;
    }
    case DBCSQL_UINT16: {
        uint16_t value;
        memcpy(&value, field, 2);
        snprintf(text, sizeof(text), "%u", value);
        break;
    }
    case DBCSQL_STRING: {
        uint32_t offset;
        memcpy(&offset, field, 4);
        const char* string = offset < stringSize ? strings + offset : "";
        connection.AppendQuoted(out, string, strlen(string));
        return;
    }
    }

    out += text;
}

static std::string InsertPrefix(const DbcSqlTable& table) {
    std::string prefix = "INSERT INTO " + Identifier(table.name) + " (";

    if (table.rowOrder) {
        prefix += Identifier(DBCSQL_ROW_ORDER) + ",";
    }

    for (int32_t i = 0; i < table.numColumns; i++) {
        if (i) {
            prefix += ',';
        }

        MySqlConnection::AppendIdentifier(prefix, table.columns[i].name);
    }

    return prefix + ") VALUES ";
}

static bool Fail(MySqlConnection& connection, const DbcSqlTable& table, std::string& error, bool rollback) {
    error = std::string(table.name) + ": " + connection.GetError();

    if (rollback) {
        connection.Execute("ROLLBACK");
    }

    return false;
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
    const uint8_t* records = data + WDBC_HEADER_SIZE;
    const char* strings = reinterpret_cast<const char*>(records + header.records * header.recordSize);

    if (!connection.Execute("START TRANSACTION")) {
        return Fail(connection, table, error, false);
    }

    // The count inside the transaction: nothing slips in between it and the delete.
    std::string count;

    if (!connection.QueryValue("SELECT COUNT(*) FROM " + Identifier(table.name) + " FOR UPDATE", count)) {
        return Fail(connection, table, error, true);
    }

    if (atoll(count.c_str()) > 0) {
        if (!replace) {
            connection.Execute("ROLLBACK");
            error = std::string(table.name) + " already has " + count + " rows";
            return false;
        }

        if (!connection.Execute("DELETE FROM " + Identifier(table.name))) {
            return Fail(connection, table, error, true);
        }
    }

    const std::string prefix = InsertPrefix(table);
    std::string statement;
    statement.reserve(MAX_STATEMENT + 64 * 1024);

    for (uint32_t row = 0; row < header.records; row++) {
        statement += statement.empty() ? prefix : ",";
        statement += '(';

        if (table.rowOrder) {
            char order[16];
            snprintf(order, sizeof(order), "%u,", row + 1);
            statement += order;
        }

        const uint8_t* field = records + row * header.recordSize;

        for (int32_t i = 0; i < table.numColumns; i++) {
            if (i) {
                statement += ',';
            }

            AppendValue(statement, connection, table.columns[i], field, strings, header.stringSize);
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
