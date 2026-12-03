#ifndef TOOLS_DBOBJECT_DBOBJECT_H
#define TOOLS_DBOBJECT_DBOBJECT_H

// DbObject: the editor's database object interface. The editors and the list windows read and change rows through
// these objects instead of writing SQL text of their own:
//   - DbTable: a table's columns, as the server describes them (DbSchema keeps them, read once per table)
//   - DbRecord: one row, by its key: load, change its values (checked against the column types), insert, update
//     (only the changed columns), delete
//   - DbQuery (DbQuery.h): the SELECT of a list window: its columns, its conditions, its order
// Only MySqlConnection (Tools/MySqlClient) knows the server's client library.
//
// Why an interface of our own rather than an ORM or SQL written in each window: a Blizzard developer recalled their
// tools having "our own database object interface in C++", so that a change of database server "only required
// changing that one object". An ORM (NHibernate in their later .NET tools, ODB or sqlpp11 in C++) maps a class to
// each table, written or generated per table; here the columns come from the server, so the same objects work for
// every table, the 241 DBC tables (Tools/DbcSql) and the emulator's world tables alike, with nothing to regenerate
// when a table changes. Per-table knowledge (titles, which columns name a row, references) lives with the editor
// windows (Tools/WowEditApp/DbTables.h), not here.
//
// Values travel as text, as the server's text protocol gives them: a row is strings, typed on the way in
// (DbRecord::SetValue checks an INT is an integer in its column's range, a FLOAT a number) and written as literals of
// the column's type. A FLOAT is read through DOUBLE (exact) and given as the shortest text that reads back to the
// same float, so a row copied or saved keeps its floats bit for bit.
//
// Standard C++ only (no MFC, no Storm): see Tools/DbcSql's note on the two stacks.

#include <cstdint>
#include <memory>
#include <string>
#include <vector>
#include "Tools/MySqlClient/MySqlClient.h"

enum DBCOLUMNTYPE : uint8_t {
    DBCOLUMN_INT, // TINYINT..BIGINT, signed or not
    DBCOLUMN_FLOAT, // FLOAT, DOUBLE, DECIMAL
    DBCOLUMN_TEXT, // CHAR, VARCHAR, TEXT
    DBCOLUMN_OTHER, // anything else (dates, blobs): edited as text, the server converts
};

struct DbColumn {
    std::string name;
    std::string sqlType; // as the server describes it: "int", "int unsigned", "float", "text"
    DBCOLUMNTYPE type = DBCOLUMN_OTHER;
    bool isFloat = false; // FLOAT (single precision): read through DOUBLE, given in float's shortest text
    int64_t minimum = 0; // an INT column's range (BIGINT UNSIGNED stops at INT64_MAX)
    int64_t maximum = 0;
    bool nullable = false;
    bool key = false; // part of the primary key
    bool hasDefault = false;
    std::string defaultValue;
};

class DbTable {
    public:
    // Reads the table's columns (SHOW COLUMNS). False with the reason; a missing table says so.
    bool Load(MySqlConnection& connection, const std::string& name, std::string& error);

    const std::string& GetName() const {
        return this->m_name;
    }
    size_t GetNumColumns() const {
        return this->m_columns.size();
    }
    const DbColumn& GetColumn(size_t index) const {
        return this->m_columns[index];
    }
    // The column by its name, ignoring case; -1 when the table has none.
    int32_t FindColumn(const std::string& name) const;
    // The primary key when it is one INT column (every DBC table: its ID, or _RowOrder), else -1: such a table is
    // listed but its rows are not edited through DbRecord.
    int32_t GetKeyColumn() const {
        return this->m_keyColumn;
    }
    // `Table`.`column`, for SQL.
    std::string Qualify(size_t column) const;
    std::string Qualify(const std::string& column) const;
    // `Table`
    std::string GetIdentifier() const;

    private:
    std::string m_name;
    std::vector<DbColumn> m_columns;
    int32_t m_keyColumn = -1;
};

// The tables of one database, each read when first asked for.
class DbSchema {
    public:
    // Null with the reason when the table cannot be read.
    const DbTable* GetTable(MySqlConnection& connection, const std::string& name, std::string& error);
    // Forgets the tables (another database, or tables recreated by an import).
    void Clear() {
        this->m_tables.clear();
    }

    private:
    std::vector<std::unique_ptr<DbTable>> m_tables;
};

// A column's value before and after a change (DbRecord::GetChanges), as the change log keeps it.
struct DbChange {
    size_t column;
    bool oldNull;
    bool newNull;
    std::string oldValue;
    std::string newValue;
};

// One row of a table with a key (DbTable::GetKeyColumn). It keeps the values it was loaded (or last written, or given
// as a new row's defaults) with: a column is modified while its value differs from that one, so a value changed back
// is not.
class DbRecord {
    public:
    explicit DbRecord(const DbTable& table);

    const DbTable& GetTable() const {
        return *this->m_table;
    }

    // A new row: every column its default (0, empty text or NULL where the column has no default), none loaded.
    void SetDefaults();
    // The row with this key. False with error empty when there is none.
    bool Load(MySqlConnection& connection, int64_t id, std::string& error);
    // Came from the database (Update and Delete need it); a new row, or a copy given a new key, has not.
    bool IsLoaded() const {
        return this->m_loaded;
    }
    // Forgets where it came from, so Insert writes it as a new row (a copy: then SetId).
    void Detach();

    int64_t GetId() const;
    void SetId(int64_t id);

    const std::string& GetValue(size_t column) const {
        return this->m_values[column];
    }
    bool IsNull(size_t column) const {
        return this->m_null[column] != 0;
    }
    // By column name (-1/0/empty when the table has no such column).
    int64_t GetInt(const std::string& column) const;
    double GetFloat(const std::string& column) const;
    const std::string& GetText(const std::string& column) const;

    // Checks the text against the column's type and keeps it. False with the reason, leaving the value as it was.
    bool SetValue(size_t column, const std::string& value, std::string& error);
    bool SetInt(const std::string& column, int64_t value, std::string& error);
    void SetNull(size_t column);

    bool IsModified(size_t column) const {
        return this->m_modified[column] != 0;
    }
    bool IsModified() const;
    // The value it was loaded or last written with.
    const std::string& GetSavedValue(size_t column) const {
        return this->m_saved[column];
    }
    bool IsSavedNull(size_t column) const {
        return this->m_savedNull[column] != 0;
    }
    // Back to the saved value: one column, or all of them.
    void Revert(size_t column);
    void Revert();
    // The modified columns, from their saved values to the current ones (before Update writes them).
    void GetChanges(std::vector<DbChange>& changes) const;
    // Every column's current value, as the new value of a change (an insert) or the old one (a delete).
    void GetValues(std::vector<DbChange>& values, bool asOld) const;

    // Writes it as a new row (every column). Then it is loaded, unmodified.
    bool Insert(MySqlConnection& connection, std::string& error);
    // Writes the changed columns to the row it was loaded from (its key may be among them). Nothing changed: true.
    bool Update(MySqlConnection& connection, std::string& error);
    bool Delete(MySqlConnection& connection, std::string& error);

    private:
    void AppendLiteral(MySqlConnection& connection, std::string& sql, size_t column) const;
    std::string KeyCondition(int64_t key) const;
    // The current values become the saved ones.
    void Remember();
    void UpdateModified(size_t column);

    const DbTable* m_table;
    std::vector<std::string> m_values;
    std::vector<uint8_t> m_null;
    std::vector<uint8_t> m_modified;
    std::vector<std::string> m_saved;
    std::vector<uint8_t> m_savedNull;
    bool m_loaded = false;
    int64_t m_loadedKey = 0;
};

// The key a new row takes: one past the highest (1 in an empty table). -1 with the reason on an error.
int64_t DbGetNextId(MySqlConnection& connection, const DbTable& table, std::string& error);
// Deletes the rows with these keys, in one statement.
bool DbDeleteRows(MySqlConnection& connection, const DbTable& table, const std::vector<int64_t>& ids, uint64_t* deleted,
    std::string& error);

// A column's select expression as DbRecord and the lists read it: a FLOAT through DOUBLE (exact).
std::string DbReadExpression(const DbTable& table, size_t column);
// A value read through DbReadExpression, given back as the column's text: a FLOAT as float's shortest round trip.
std::string DbFormatValue(const DbColumn& column, const char* text, size_t length);

#endif
