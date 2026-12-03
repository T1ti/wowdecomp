#include "Tools/DbObject/DbObject.h"
#include <cctype>
#include <charconv>
#include <cstdlib>
#include <cstring>
#include <limits>

// See DbObject.h.

static bool EqualsNoCase(const std::string& a, const std::string& b) {
    return a.size() == b.size() && !_stricmp(a.c_str(), b.c_str());
}

static std::string Trim(const std::string& text) {
    size_t begin = 0;
    size_t end = text.size();

    while (begin < end && isspace(static_cast<unsigned char>(text[begin]))) {
        begin++;
    }

    while (end > begin && isspace(static_cast<unsigned char>(text[end - 1]))) {
        end--;
    }

    return text.substr(begin, end - begin);
}

static std::string ToText(int64_t value) {
    char text[32];
    return std::string(text, std::to_chars(text, text + sizeof(text), value).ptr);
}

// ---- DbTable

// The column's type from SHOW COLUMNS' Type: "int", "int(11) unsigned", "float", "varchar(64)".
static void ParseType(DbColumn& column) {
    std::string base;

    for (char c : column.sqlType) {
        if (c == '(' || c == ' ') {
            break;
        }

        base += static_cast<char>(tolower(static_cast<unsigned char>(c)));
    }

    const bool isUnsigned = column.sqlType.find("unsigned") != std::string::npos;
    int bits = 0;

    if (base == "tinyint" || base == "bool" || base == "boolean") {
        bits = 8;
    } else if (base == "smallint") {
        bits = 16;
    } else if (base == "mediumint") {
        bits = 24;
    } else if (base == "int" || base == "integer") {
        bits = 32;
    } else if (base == "bigint") {
        bits = 64;
    }

    if (bits) {
        column.type = DBCOLUMN_INT;

        if (bits == 64) {
            column.minimum = isUnsigned ? 0 : std::numeric_limits<int64_t>::min();
            column.maximum = std::numeric_limits<int64_t>::max();
        } else if (isUnsigned) {
            column.minimum = 0;
            column.maximum = (int64_t(1) << bits) - 1;
        } else {
            column.minimum = -(int64_t(1) << (bits - 1));
            column.maximum = (int64_t(1) << (bits - 1)) - 1;
        }
    } else if (base == "float" || base == "double" || base == "real" || base == "decimal" || base == "numeric") {
        column.type = DBCOLUMN_FLOAT;
        column.isFloat = base == "float";
    } else if (base == "char" || base == "varchar" || base.find("text") != std::string::npos) {
        column.type = DBCOLUMN_TEXT;
    } else {
        column.type = DBCOLUMN_OTHER;
    }
}

// MySQL 8 shows an expression default (a TEXT column's DEFAULT ('')) as its SQL, quotes escaped, flagged
// DEFAULT_GENERATED: _utf8mb4\'\' for ''. The text a quoted one stands for; others (CURRENT_TIMESTAMP) as shown.
static std::string LiteralDefault(const std::string& shown) {
    std::string sql;

    for (size_t i = 0; i < shown.size(); i++) {
        sql += shown[i] == '\\' && i + 1 < shown.size() ? shown[++i] : shown[i];
    }

    // A character set introducer: _utf8mb4'...'.
    size_t start = 0;

    if (!sql.empty() && sql[0] == '_') {
        while (start < sql.size() && (isalnum(static_cast<unsigned char>(sql[start])) || sql[start] == '_')) {
            start++;
        }
    }

    if (sql.size() < start + 2 || sql[start] != '\'' || sql.back() != '\'') {
        return shown;
    }

    std::string text;

    for (size_t i = start + 1; i + 1 < sql.size(); i++) {
        if ((sql[i] == '\\' || (sql[i] == '\'' && sql[i + 1] == '\'')) && i + 2 < sql.size()) {
            i++;
        }

        text += sql[i];
    }

    return text;
}

bool DbTable::Load(MySqlConnection& connection, const std::string& name, std::string& error) {
    this->m_name = name;
    this->m_columns.clear();
    this->m_keyColumn = -1;

    std::string sql = "SHOW COLUMNS FROM ";
    MySqlConnection::AppendIdentifier(sql, name.c_str());
    MySqlResult result;

    if (!connection.Query(sql, result)) {
        error = connection.GetErrorNumber() == MYSQL_ER_NO_SUCH_TABLE ? "The database has no table " + name + "."
                                                                     : name + ": " + connection.GetError();
        return false;
    }

    // Field, Type, Null, Key, Default, Extra.
    int32_t keys = 0;

    while (result.Next()) {
        DbColumn column;
        column.name = result.GetField(0) ? result.GetField(0) : "";
        column.sqlType = result.GetField(1) ? result.GetField(1) : "";
        column.nullable = result.GetField(2) && !strcmp(result.GetField(2), "YES");
        column.key = result.GetField(3) && !strcmp(result.GetField(3), "PRI");
        column.hasDefault = result.GetField(4) != nullptr;
        column.defaultValue = column.hasDefault ? result.GetField(4) : "";

        if (column.hasDefault && result.GetField(5) && strstr(result.GetField(5), "DEFAULT_GENERATED")) {
            column.defaultValue = LiteralDefault(column.defaultValue);
        }
        ParseType(column);

        if (column.key) {
            keys++;
            this->m_keyColumn = static_cast<int32_t>(this->m_columns.size());
        }

        this->m_columns.push_back(column);
    }

    if (connection.GetErrorNumber()) {
        error = name + ": " + connection.GetError();
        return false;
    }

    if (keys != 1 || this->m_columns[this->m_keyColumn].type != DBCOLUMN_INT) {
        this->m_keyColumn = -1;
    }

    return true;
}

int32_t DbTable::FindColumn(const std::string& name) const {
    for (size_t i = 0; i < this->m_columns.size(); i++) {
        if (EqualsNoCase(this->m_columns[i].name, name)) {
            return static_cast<int32_t>(i);
        }
    }

    return -1;
}

std::string DbTable::GetIdentifier() const {
    std::string out;
    MySqlConnection::AppendIdentifier(out, this->m_name.c_str());
    return out;
}

std::string DbTable::Qualify(size_t column) const {
    return this->Qualify(this->m_columns[column].name);
}

std::string DbTable::Qualify(const std::string& column) const {
    std::string out = this->GetIdentifier();
    out += '.';
    MySqlConnection::AppendIdentifier(out, column.c_str());
    return out;
}

// ---- DbSchema

const DbTable* DbSchema::GetTable(MySqlConnection& connection, const std::string& name, std::string& error) {
    for (const std::unique_ptr<DbTable>& table : this->m_tables) {
        if (EqualsNoCase(table->GetName(), name)) {
            return table.get();
        }
    }

    std::unique_ptr<DbTable> table(new DbTable());

    if (!table->Load(connection, name, error)) {
        return nullptr;
    }

    this->m_tables.push_back(std::move(table));
    return this->m_tables.back().get();
}

// ---- Values

std::string DbReadExpression(const DbTable& table, size_t column) {
    std::string expression = table.Qualify(column);

    // A FLOAT's text is rounded to 6 digits; as a DOUBLE it is exact.
    if (table.GetColumn(column).isFloat) {
        expression += "+0e0";
    }

    return expression;
}

std::string DbFormatValue(const DbColumn& column, const char* text, size_t length) {
    if (!text) {
        return std::string();
    }

    if (column.isFloat) {
        const float value = static_cast<float>(strtod(text, nullptr));
        char out[32];
        return std::string(out, std::to_chars(out, out + sizeof(out), value).ptr);
    }

    return std::string(text, length);
}

// An integer as typed: decimal, or 0x hexadecimal (a flags value: 0x80000000 in a signed INT column is its bit
// pattern, -2147483648).
static bool ParseInt(const DbColumn& column, const std::string& text, int64_t& value, std::string& error) {
    const char* begin = text.c_str();
    const char* end = begin + text.size();
    const bool hex = text.size() > 2 && text[0] == '0' && (text[1] == 'x' || text[1] == 'X');

    if (hex) {
        uint64_t bits = 0;
        const std::from_chars_result result = std::from_chars(begin + 2, end, bits, 16);

        if (result.ec != std::errc() || result.ptr != end) {
            error = "'" + text + "' is not a hexadecimal number.";
            return false;
        }

        const uint64_t span = static_cast<uint64_t>(column.maximum) - static_cast<uint64_t>(column.minimum);

        if (column.minimum == std::numeric_limits<int64_t>::min() || bits <= static_cast<uint64_t>(column.maximum)) {
            value = static_cast<int64_t>(bits);
        } else if (column.minimum < 0 && bits <= span) {
            value = static_cast<int64_t>(bits - span - 1);
        } else {
            error = text + " does not fit the column (" + column.sqlType + ").";
            return false;
        }

        return true;
    }

    const std::from_chars_result result = std::from_chars(*begin == '+' ? begin + 1 : begin, end, value);

    if (result.ec == std::errc::result_out_of_range) {
        error = text + " does not fit the column (" + column.sqlType + ").";
        return false;
    }

    if (result.ec != std::errc() || result.ptr != end) {
        error = "'" + text + "' is not a whole number.";
        return false;
    }

    if (value < column.minimum || value > column.maximum) {
        error = text + " is out of the column's range (" + ToText(column.minimum) + " to " + ToText(column.maximum)
            + ").";
        return false;
    }

    return true;
}

// ---- DbRecord

DbRecord::DbRecord(const DbTable& table) : m_table(&table) {
    const size_t count = table.GetNumColumns();
    this->m_values.resize(count);
    this->m_null.resize(count);
    this->m_modified.resize(count);
    this->m_saved.resize(count);
    this->m_savedNull.resize(count);
}

void DbRecord::Remember() {
    this->m_saved = this->m_values;
    this->m_savedNull = this->m_null;
    std::fill(this->m_modified.begin(), this->m_modified.end(), 0);
}

void DbRecord::UpdateModified(size_t column) {
    this->m_modified[column] = this->m_null[column] != this->m_savedNull[column]
        || (!this->m_null[column] && this->m_values[column] != this->m_saved[column]);
}

void DbRecord::Revert(size_t column) {
    this->m_values[column] = this->m_saved[column];
    this->m_null[column] = this->m_savedNull[column];
    this->m_modified[column] = 0;
}

void DbRecord::Revert() {
    for (size_t i = 0; i < this->m_values.size(); i++) {
        this->Revert(i);
    }
}

void DbRecord::GetChanges(std::vector<DbChange>& changes) const {
    changes.clear();

    for (size_t i = 0; i < this->m_values.size(); i++) {
        if (this->m_modified[i]) {
            changes.push_back({ i, this->m_savedNull[i] != 0, this->m_null[i] != 0, this->m_saved[i], this->m_values[i] });
        }
    }
}

void DbRecord::GetValues(std::vector<DbChange>& values, bool asOld) const {
    values.clear();

    for (size_t i = 0; i < this->m_values.size(); i++) {
        DbChange change = { i, true, true, std::string(), std::string() };
        (asOld ? change.oldNull : change.newNull) = this->m_null[i] != 0;
        (asOld ? change.oldValue : change.newValue) = this->m_values[i];
        values.push_back(change);
    }
}

void DbRecord::SetDefaults() {
    for (size_t i = 0; i < this->m_values.size(); i++) {
        const DbColumn& column = this->m_table->GetColumn(i);
        this->m_null[i] = !column.hasDefault && column.nullable;

        if (column.hasDefault) {
            this->m_values[i] = DbFormatValue(column, column.defaultValue.c_str(), column.defaultValue.size());
        } else {
            this->m_values[i] = column.type == DBCOLUMN_INT || column.type == DBCOLUMN_FLOAT ? "0" : "";
        }
    }

    this->Remember();
    this->m_loaded = false;
}

std::string DbRecord::KeyCondition(int64_t key) const {
    return this->m_table->Qualify(this->m_table->GetKeyColumn()) + " = " + ToText(key);
}

bool DbRecord::Load(MySqlConnection& connection, int64_t id, std::string& error) {
    error.clear();

    if (this->m_table->GetKeyColumn() < 0) {
        error = this->m_table->GetName() + " has no single key column: its rows are not edited one by one.";
        return false;
    }

    std::string sql = "SELECT ";

    for (size_t i = 0; i < this->m_values.size(); i++) {
        if (i) {
            sql += ", ";
        }

        sql += DbReadExpression(*this->m_table, i);
    }

    sql += " FROM " + this->m_table->GetIdentifier() + " WHERE " + this->KeyCondition(id);
    MySqlResult result;

    if (!connection.Query(sql, result)) {
        error = this->m_table->GetName() + ": " + connection.GetError();
        return false;
    }

    if (!result.Next()) {
        if (connection.GetErrorNumber()) {
            error = this->m_table->GetName() + ": " + connection.GetError();
        }

        return false;
    }

    for (size_t i = 0; i < this->m_values.size(); i++) {
        size_t length = 0;
        const char* field = result.GetField(static_cast<uint32_t>(i), &length);
        this->m_null[i] = field == nullptr;
        this->m_values[i] = DbFormatValue(this->m_table->GetColumn(i), field, length);
    }

    this->Remember();
    this->m_loaded = true;
    this->m_loadedKey = id;
    return true;
}

void DbRecord::Detach() {
    this->m_loaded = false;
}

int64_t DbRecord::GetId() const {
    const int32_t key = this->m_table->GetKeyColumn();
    return key < 0 ? 0 : _strtoi64(this->m_values[key].c_str(), nullptr, 10);
}

void DbRecord::SetId(int64_t id) {
    const int32_t key = this->m_table->GetKeyColumn();

    if (key >= 0) {
        this->m_values[key] = ToText(id);
        this->m_null[key] = 0;
        this->UpdateModified(key);
    }
}

int64_t DbRecord::GetInt(const std::string& column) const {
    const int32_t index = this->m_table->FindColumn(column);
    return index < 0 ? 0 : _strtoi64(this->m_values[index].c_str(), nullptr, 10);
}

double DbRecord::GetFloat(const std::string& column) const {
    const int32_t index = this->m_table->FindColumn(column);
    return index < 0 ? 0.0 : strtod(this->m_values[index].c_str(), nullptr);
}

const std::string& DbRecord::GetText(const std::string& column) const {
    static const std::string s_empty;
    const int32_t index = this->m_table->FindColumn(column);
    return index < 0 ? s_empty : this->m_values[index];
}

bool DbRecord::SetValue(size_t column, const std::string& value, std::string& error) {
    const DbColumn& info = this->m_table->GetColumn(column);
    std::string text = value;

    if (info.type == DBCOLUMN_INT || info.type == DBCOLUMN_FLOAT) {
        text = Trim(value);

        if (text.empty()) {
            if (!info.nullable) {
                error = info.name + " needs a number.";
                return false;
            }

            this->SetNull(column);
            return true;
        }
    }

    if (info.type == DBCOLUMN_INT) {
        int64_t number = 0;

        if (!ParseInt(info, text, number, error)) {
            error = info.name + ": " + error;
            return false;
        }

        text = ToText(number);
    } else if (info.type == DBCOLUMN_FLOAT) {
        char* end = nullptr;
        strtod(text.c_str(), &end);

        if (end != text.c_str() + text.size()) {
            error = info.name + ": '" + text + "' is not a number.";
            return false;
        }

        // A FLOAT keeps what the column will hold: the typed number rounded to a float.
        if (info.isFloat) {
            text = DbFormatValue(info, text.c_str(), text.size());
        }
    }

    this->m_values[column] = text;
    this->m_null[column] = 0;
    this->UpdateModified(column);

    return true;
}

bool DbRecord::SetInt(const std::string& column, int64_t value, std::string& error) {
    const int32_t index = this->m_table->FindColumn(column);

    if (index < 0) {
        error = this->m_table->GetName() + " has no column " + column + ".";
        return false;
    }

    return this->SetValue(index, ToText(value), error);
}

void DbRecord::SetNull(size_t column) {
    this->m_null[column] = 1;
    this->m_values[column].clear();
    this->UpdateModified(column);
}

bool DbRecord::IsModified() const {
    for (uint8_t modified : this->m_modified) {
        if (modified) {
            return true;
        }
    }

    return false;
}

void DbRecord::AppendLiteral(MySqlConnection& connection, std::string& sql, size_t column) const {
    if (this->m_null[column]) {
        sql += "NULL";
        return;
    }

    const std::string& value = this->m_values[column];

    switch (this->m_table->GetColumn(column).type) {
    case DBCOLUMN_INT:
    case DBCOLUMN_FLOAT:
        // Checked by SetValue, or read from the server.
        sql += value.empty() ? "0" : value;
        break;
    default:
        connection.AppendQuoted(sql, value.data(), value.size());
        break;
    }
}

bool DbRecord::Insert(MySqlConnection& connection, std::string& error) {
    std::string sql = "INSERT INTO " + this->m_table->GetIdentifier() + " (";

    for (size_t i = 0; i < this->m_values.size(); i++) {
        if (i) {
            sql += ", ";
        }

        MySqlConnection::AppendIdentifier(sql, this->m_table->GetColumn(i).name.c_str());
    }

    sql += ") VALUES (";

    for (size_t i = 0; i < this->m_values.size(); i++) {
        if (i) {
            sql += ", ";
        }

        this->AppendLiteral(connection, sql, i);
    }

    sql += ")";

    if (!connection.Execute(sql)) {
        error = this->m_table->GetName() + ": " + connection.GetError();
        return false;
    }

    this->Remember();
    this->m_loaded = true;
    this->m_loadedKey = this->GetId();
    return true;
}

bool DbRecord::Update(MySqlConnection& connection, std::string& error) {
    if (!this->m_loaded) {
        error = "The row is not in the database yet.";
        return false;
    }

    if (!this->IsModified()) {
        return true;
    }

    std::string sql = "UPDATE " + this->m_table->GetIdentifier() + " SET ";
    bool first = true;

    for (size_t i = 0; i < this->m_values.size(); i++) {
        if (!this->m_modified[i]) {
            continue;
        }

        if (!first) {
            sql += ", ";
        }

        first = false;
        sql += this->m_table->Qualify(i) + " = ";
        this->AppendLiteral(connection, sql, i);
    }

    sql += " WHERE " + this->KeyCondition(this->m_loadedKey);

    if (!connection.Execute(sql)) {
        error = this->m_table->GetName() + ": " + connection.GetError();
        return false;
    }

    // No row changed: the values were already those, or the row is gone.
    if (!connection.GetAffectedRows()) {
        std::string count;
        const std::string newKey = this->KeyCondition(this->GetId());

        if (connection.QueryValue("SELECT COUNT(*) FROM " + this->m_table->GetIdentifier() + " WHERE " + newKey, count)
            && count == "0") {
            error = this->m_table->GetName() + ": the row " + ToText(this->m_loadedKey)
                + " is no longer in the database (deleted by someone else?).";
            return false;
        }
    }

    this->Remember();
    this->m_loadedKey = this->GetId();
    return true;
}

bool DbRecord::Delete(MySqlConnection& connection, std::string& error) {
    if (!this->m_loaded) {
        error = "The row is not in the database.";
        return false;
    }

    if (!connection.Execute("DELETE FROM " + this->m_table->GetIdentifier() + " WHERE "
            + this->KeyCondition(this->m_loadedKey))) {
        error = this->m_table->GetName() + ": " + connection.GetError();
        return false;
    }

    this->m_loaded = false;
    return true;
}

int64_t DbGetNextId(MySqlConnection& connection, const DbTable& table, std::string& error) {
    if (table.GetKeyColumn() < 0) {
        error = table.GetName() + " has no single key column.";
        return -1;
    }

    std::string value;

    if (!connection.QueryValue("SELECT COALESCE(MAX(" + table.Qualify(table.GetKeyColumn()) + "), 0) + 1 FROM "
            + table.GetIdentifier(), value)) {
        error = table.GetName() + ": " + connection.GetError();
        return -1;
    }

    return _strtoi64(value.c_str(), nullptr, 10);
}

bool DbDeleteRows(MySqlConnection& connection, const DbTable& table, const std::vector<int64_t>& ids, uint64_t* deleted,
    std::string& error) {
    if (deleted) {
        *deleted = 0;
    }

    if (table.GetKeyColumn() < 0) {
        error = table.GetName() + " has no single key column.";
        return false;
    }

    // In statements of up to 1000 keys.
    static const size_t BATCH = 1000;

    for (size_t start = 0; start < ids.size(); start += BATCH) {
        std::string sql = "DELETE FROM " + table.GetIdentifier() + " WHERE " + table.Qualify(table.GetKeyColumn())
            + " IN (";

        for (size_t i = start; i < ids.size() && i < start + BATCH; i++) {
            if (i != start) {
                sql += ',';
            }

            sql += ToText(ids[i]);
        }

        sql += ')';

        if (!connection.Execute(sql)) {
            error = table.GetName() + ": " + connection.GetError();
            return false;
        }

        if (deleted) {
            *deleted += connection.GetAffectedRows();
        }
    }

    return true;
}
