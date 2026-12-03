#include "StdAfx.h"
#include "ChangeLog.h"
#include <random>
#include "DbAccess.h"
#include "DatabaseDlgs.h"
#include "WowEdit/Source/App/WowEditSettings.h"

// See ChangeLog.h.

static const char* const CHANGE_LOG_TABLE =
    "CREATE TABLE IF NOT EXISTS `change_log` ("
    "`id` BIGINT UNSIGNED NOT NULL AUTO_INCREMENT, "
    "`time` DATETIME(3) NOT NULL, "
    "`user` VARCHAR(64) NOT NULL, "
    "`computer` VARCHAR(64) NOT NULL DEFAULT '', "
    "`session` CHAR(16) NOT NULL, "
    "`edit` INT UNSIGNED NOT NULL, "
    "`tool` VARCHAR(128) NOT NULL DEFAULT '', "
    "`database_name` VARCHAR(64) NOT NULL, "
    "`table_name` VARCHAR(64) NOT NULL, "
    "`row_key` BIGINT NOT NULL, "
    "`action` ENUM('add', 'change', 'delete') NOT NULL, "
    "`column_name` VARCHAR(64) NULL, "
    "`old_value` MEDIUMTEXT NULL, "
    "`new_value` MEDIUMTEXT NULL, "
    "PRIMARY KEY (`id`), "
    "KEY `row` (`database_name`, `table_name`, `row_key`), "
    "KEY `user` (`user`), "
    "KEY `session` (`session`)"
    ") ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COMMENT='WowEdit: every edit the editor wrote (Tools/WowEditApp/ChangeLog.h)'";

// The editor database's tables (each made by its CREATE TABLE IF NOT EXISTS).
static const char* const s_editorTables[][2] = {
    { "change_log", CHANGE_LOG_TABLE },
};

static const char* const s_actions[] = { "add", "change", "delete" };

static std::string ToText(int64_t value) {
    char text[32];
    snprintf(text, sizeof(text), "%lld", value);
    return text;
}

bool WowEditPrepareEditorDatabase(MySqlConnection& connection, const std::string& name, bool& created,
    std::string& error) {
    created = false;
    std::string sql = "SELECT COUNT(*) FROM information_schema.schemata WHERE schema_name = ";
    connection.AppendQuoted(sql, name.data(), name.size());
    std::string exists;

    if (!connection.QueryValue(sql, exists)) {
        error = connection.GetError();
        return false;
    }

    std::string identifier;
    MySqlConnection::AppendIdentifier(identifier, name.c_str());

    if (exists == "0") {
        if (!connection.Execute("CREATE DATABASE " + identifier + " CHARACTER SET utf8mb4")) {
            error = connection.GetError();
            return false;
        }

        created = true;
    }

    if (!connection.Execute("USE " + identifier)) {
        error = connection.GetError();
        return false;
    }

    // Strict: a ROW_FORMAT the server cannot make fails, rather than making another (and rebuilding at each start).
    connection.Execute("SET SESSION innodb_strict_mode = ON");

    for (const auto& table : s_editorTables) {
        // Compressed when the server can; else as it is.
        if (!connection.Execute(std::string(table[1]) + " ROW_FORMAT=COMPRESSED")
            && !connection.Execute(table[1])) {
            error = connection.GetError();
            return false;
        }

        // A table made before (uncompressed): converted once, if the server can.
        std::string format;
        std::string sql = "SELECT ROW_FORMAT FROM information_schema.tables WHERE table_schema = ";
        connection.AppendQuoted(sql, name.data(), name.size());
        sql += " AND table_name = ";
        connection.AppendQuoted(sql, table[0], strlen(table[0]));

        if (connection.QueryValue(sql, format) && _stricmp(format.c_str(), "Compressed")) {
            std::string tableIdentifier;
            MySqlConnection::AppendIdentifier(tableIdentifier, table[0]);
            connection.Execute("ALTER TABLE " + tableIdentifier + " ROW_FORMAT=COMPRESSED");
        }
    }

    return true;
}

// ---- Who

static std::string WideToUtf8(const wchar_t* text) {
    const int size = WideCharToMultiByte(CP_UTF8, 0, text, -1, nullptr, 0, nullptr, nullptr);
    std::string result(size > 0 ? size - 1 : 0, '\0');

    if (size > 1) {
        WideCharToMultiByte(CP_UTF8, 0, text, -1, &result[0], size, nullptr, nullptr);
    }

    return result;
}

const std::string& WowEditGetSessionId() {
    static std::string session;

    if (session.empty()) {
        std::random_device random;
        char text[17];
        snprintf(text, sizeof(text), "%08x%08x", random(), random());
        session = text;
    }

    return session;
}

const std::string& WowEditGetUserName() {
    static std::string user;

    if (user.empty()) {
        wchar_t name[256];
        DWORD size = 256;
        user = GetUserNameW(name, &size) ? WideToUtf8(name) : "unknown";
    }

    return user;
}

static const std::string& GetComputer() {
    static std::string computer;
    static bool read = false;

    if (!read) {
        wchar_t name[MAX_COMPUTERNAME_LENGTH + 1];
        DWORD size = MAX_COMPUTERNAME_LENGTH + 1;
        computer = GetComputerNameW(name, &size) ? WideToUtf8(name) : "";
        read = true;
    }

    return computer;
}

// The edited database's name, as the log keeps it.
static std::string DatabaseName(int32_t database) {
    MySqlSettings settings = WowEditGetMySqlSettings(database);
    SecureZeroMemory(&settings.password[0], settings.password.size());
    return settings.database;
}

// ---- Writing

static uint32_t s_edits;
static bool s_failureSaid;

CWowEditChange::CWowEditChange(const std::string& tool) : m_tool(tool) {
}

void CWowEditChange::Add(int32_t database, const DbTable& table, int64_t key, CHANGEACTION action,
    const std::vector<DbChange>& columns) {
    if (columns.empty()) {
        this->m_rows.push_back({ database, table.GetName(), key, action, std::string(), true, true, std::string(),
            std::string() });
        return;
    }

    for (const DbChange& change : columns) {
        this->m_rows.push_back({ database, table.GetName(), key, action, table.GetColumn(change.column).name,
            change.oldNull, change.newNull, change.oldValue, change.newValue });
    }
}

void CWowEditChange::AddUpdate(int32_t database, const DbRecord& record) {
    std::vector<DbChange> changes;
    record.GetChanges(changes);

    if (!changes.empty()) {
        this->Add(database, record.GetTable(), record.GetId(), CHANGEACTION_CHANGE, changes);
    }
}

// The row as a JSON object of its columns' values: {"ID": "133", "name_lang_enUS": "Fireball", ...}, null for NULL.
static std::string RowJson(const DbRecord& record) {
    auto append = [](std::string& json, const std::string& text) {
        json += '"';

        for (const char c : text) {
            switch (c) {
                case '"':
                    json += "\\\"";
                    break;
                case '\\':
                    json += "\\\\";
                    break;
                case '\n':
                    json += "\\n";
                    break;
                case '\r':
                    json += "\\r";
                    break;
                case '\t':
                    json += "\\t";
                    break;
                default:
                    if (static_cast<unsigned char>(c) < 0x20) {
                        char escape[8];
                        snprintf(escape, sizeof(escape), "\\u%04x", static_cast<unsigned char>(c));
                        json += escape;
                    } else {
                        json += c;
                    }
            }
        }

        json += '"';
    };

    const DbTable& table = record.GetTable();
    std::string json = "{";

    for (size_t i = 0; i < table.GetNumColumns(); i++) {
        json += i ? ", " : "";
        append(json, table.GetColumn(i).name);
        json += ": ";

        if (record.IsNull(i)) {
            json += "null";
        } else {
            append(json, record.GetValue(i));
        }
    }

    return json + "}";
}

void CWowEditChange::AddInsert(int32_t database, const DbRecord& record) {
    this->m_rows.push_back({ database, record.GetTable().GetName(), record.GetId(), CHANGEACTION_ADD, std::string(),
        true, false, std::string(), RowJson(record) });
}

void CWowEditChange::AddDelete(int32_t database, const DbRecord& record) {
    this->m_rows.push_back({ database, record.GetTable().GetName(), record.GetId(), CHANGEACTION_DELETE, std::string(),
        false, true, RowJson(record), std::string() });
}

void CWowEditChange::Write(CWnd* owner) {
    if (this->m_rows.empty()) {
        return;
    }

    const uint32_t edit = ++s_edits;
    std::string names[NUM_WOWEDITDATABASES];

    for (int32_t i = 0; i < NUM_WOWEDITDATABASES; i++) {
        names[i] = DatabaseName(i);
    }

    std::string error;
    const bool written = WowEditDbRun(WOWEDITDATABASE_EDITOR, DBACCESS_WRITE, error,
        [&](MySqlConnection& connection, std::string& failure) {
            // In statements of up to 200 rows, one time for the edit.
            static const size_t BATCH = 200;
            std::string time;

            if (!connection.QueryValue("SELECT NOW(3)", time)) {
                failure = connection.GetError();
                return false;
            }

            auto quote = [&](std::string& sql, const std::string& text) {
                connection.AppendQuoted(sql, text.data(), text.size());
            };

            for (size_t start = 0; start < this->m_rows.size(); start += BATCH) {
                std::string sql = "INSERT INTO `change_log` (`time`, `user`, `computer`, `session`, `edit`, `tool`, "
                                  "`database_name`, `table_name`, `row_key`, `action`, `column_name`, `old_value`, "
                                  "`new_value`) VALUES ";

                for (size_t i = start; i < this->m_rows.size() && i < start + BATCH; i++) {
                    const Row& row = this->m_rows[i];
                    sql += i == start ? "(" : ", (";
                    quote(sql, time);
                    sql += ", ";
                    quote(sql, WowEditGetUserName());
                    sql += ", ";
                    quote(sql, GetComputer());
                    sql += ", ";
                    quote(sql, WowEditGetSessionId());
                    sql += ", " + ToText(edit) + ", ";
                    quote(sql, this->m_tool);
                    sql += ", ";
                    quote(sql, names[row.database]);
                    sql += ", ";
                    quote(sql, row.table);
                    sql += ", " + ToText(row.key) + ", '" + s_actions[row.action] + "', ";

                    if (row.column.empty()) {
                        sql += "NULL, ";
                    } else {
                        quote(sql, row.column);
                        sql += ", ";
                    }

                    if (row.oldNull) {
                        sql += "NULL";
                    } else {
                        quote(sql, row.oldValue);
                    }

                    sql += ", ";

                    if (row.newNull) {
                        sql += "NULL";
                    } else {
                        quote(sql, row.newValue);
                    }

                    sql += ")";
                }

                if (!connection.Execute(sql)) {
                    failure = connection.GetError();
                    return false;
                }
            }

            return true;
        });

    this->m_rows.clear();

    if (!written && !s_failureSaid && owner) {
        s_failureSaid = true;
        WowEditDbReport(owner,
            _T("The edit was made, but the change log could not be written (said once a session; check the editor ")
            _T("database in Project Settings > Database):"),
            error);
    }
}

// ---- Reading

static CHANGEACTION ParseAction(const char* text) {
    for (int i = 0; i < 3; i++) {
        if (text && !strcmp(text, s_actions[i])) {
            return static_cast<CHANGEACTION>(i);
        }
    }

    return CHANGEACTION_CHANGE;
}

bool WowEditReadHistory(const std::vector<HistoryTarget>& targets, bool sessionOnly, size_t limit,
    std::vector<HistoryEntry>& entries, std::string& error) {
    entries.clear();

    return WowEditDbRun(WOWEDITDATABASE_EDITOR, DBACCESS_READ, error, [&](MySqlConnection& connection,
                                                                          std::string& failure) {
        std::string sql = "SELECT DATE_FORMAT(`time`, '%Y-%m-%d %H:%i:%s'), `user`, `computer`, `session`, `edit`, "
                          "`tool`, `table_name`, `row_key`, `action`, `column_name`, `old_value`, `new_value` "
                          "FROM `change_log` WHERE (";

        for (size_t i = 0; i < targets.size(); i++) {
            const HistoryTarget& target = targets[i];
            const std::string name = DatabaseName(target.database);
            sql += i ? " OR (`database_name` = " : "(`database_name` = ";
            connection.AppendQuoted(sql, name.data(), name.size());
            sql += " AND `table_name` = ";
            connection.AppendQuoted(sql, target.table.data(), target.table.size());

            if (!target.keys.empty()) {
                sql += " AND `row_key` IN (";

                for (size_t k = 0; k < target.keys.size(); k++) {
                    sql += (k ? "," : "") + ToText(target.keys[k]);
                }

                sql += ")";
            }

            sql += ")";
        }

        if (targets.empty()) {
            sql += "FALSE";
        }

        sql += ")";

        if (sessionOnly) {
            sql += " AND `session` = ";
            connection.AppendQuoted(sql, WowEditGetSessionId().data(), WowEditGetSessionId().size());
        }

        sql += " ORDER BY `id` DESC LIMIT " + ToText(static_cast<int64_t>(limit));
        MySqlResult result;

        if (!connection.Query(sql, result)) {
            failure = connection.GetError();
            return false;
        }

        auto text = [&](uint32_t field) {
            const char* value = result.GetField(field);
            return std::string(value ? value : "");
        };

        while (result.Next()) {
            HistoryEntry entry;
            entry.time = text(0);
            entry.user = text(1);
            entry.computer = text(2);
            entry.session = text(3);
            entry.edit = static_cast<uint32_t>(strtoul(text(4).c_str(), nullptr, 10));
            entry.tool = text(5);
            entry.table = text(6);
            entry.key = _strtoi64(text(7).c_str(), nullptr, 10);
            entry.action = ParseAction(result.GetField(8));
            entry.column = text(9);
            entry.oldNull = result.GetField(10) == nullptr;
            entry.newNull = result.GetField(11) == nullptr;
            entry.oldValue = text(10);
            entry.newValue = text(11);
            entries.push_back(entry);
        }

        return true;
    });
}

bool WowEditFindModifiedBy(int32_t database, const std::string& table, const std::string& user,
    std::vector<int64_t>& keys, std::string& error) {
    keys.clear();

    return WowEditDbRun(WOWEDITDATABASE_EDITOR, DBACCESS_READ, error, [&](MySqlConnection& connection,
                                                                          std::string& failure) {
        const std::string name = DatabaseName(database);
        std::string sql = "SELECT DISTINCT `row_key` FROM `change_log` WHERE `database_name` = ";
        connection.AppendQuoted(sql, name.data(), name.size());
        sql += " AND `table_name` = ";
        connection.AppendQuoted(sql, table.data(), table.size());
        sql += " AND `user` = ";
        connection.AppendQuoted(sql, user.data(), user.size());
        MySqlResult result;

        if (!connection.Query(sql, result)) {
            failure = connection.GetError();
            return false;
        }

        while (result.Next()) {
            const char* key = result.GetField(0);
            keys.push_back(key ? _strtoi64(key, nullptr, 10) : 0);
        }

        return true;
    });
}
