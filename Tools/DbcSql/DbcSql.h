#ifndef TOOLS_DBCSQL_DBCSQL_H
#define TOOLS_DBCSQL_DBCSQL_H

// DbcSql: the client's DBC files to MySQL/MariaDB tables and back, one table at a time (the tables: DbcSqlTables.h).
//
// Import reads a WDBC file and inserts its rows, in one transaction: a failure leaves the table as it was. A table that
// already has rows is left alone unless the import replaces them.
//
// Export writes a WDBC file from the table: the rows in the order Blizzard's export gave them (by ID, or by the table's
// rule: Tools/DBSchema/row_order.json; where no rule gives the file's order, by _RowOrder, which the import fills), each
// distinct string once in the string block, in the order it first appears. The 3.3.5 files are laid out the same way,
// so a table imported and exported unchanged gives the same bytes back; a row added in the database takes its place
// by the rule.
//
// Floats are FLOAT columns (what an editor shows reads as typed); they are read back through DOUBLE, which holds them
// exactly, and written in the import with 9 significant digits, which identify a float.

#include <cstdint>
#include <string>
#include <vector>
#include "Tools/DbcSql/DbcSqlTables.h"
#include "Tools/DbcSql/MySqlClient.h"

static const char* const DBCSQL_ROW_ORDER = "_RowOrder";

// Creates the database if missing (utf8mb4), on a connection made without one.
bool DbcSqlCreateDatabase(MySqlConnection& connection, const std::string& name, std::string& error);
bool DbcSqlCreateTable(MySqlConnection& connection, const DbcSqlTable& table, std::string& error);
// The table's rows; -1 when it does not exist (error empty) or on an error (error set).
int64_t DbcSqlCountRows(MySqlConnection& connection, const DbcSqlTable& table, std::string& error);
// Checks the table has every column of its definition (a table made by an older definition does not).
bool DbcSqlCheckColumns(MySqlConnection& connection, const DbcSqlTable& table, std::string& error);

// Checks a WDBC file against the table's definition: the header, the sizes, every string offset.
bool DbcSqlValidateFile(const DbcSqlTable& table, const uint8_t* data, size_t size, std::string& error);

// Creates the table if missing and inserts the file's rows. With rows already there: replaces them when 'replace',
// fails otherwise.
bool DbcSqlImport(MySqlConnection& connection, const DbcSqlTable& table, const uint8_t* data, size_t size, bool replace,
    uint32_t* rows, std::string& error);

bool DbcSqlExport(MySqlConnection& connection, const DbcSqlTable& table, std::vector<uint8_t>& file, uint32_t* rows,
    std::string& error);

bool DbcSqlDropTable(MySqlConnection& connection, const DbcSqlTable& table, std::string& error);

// What a database holds, against the table definitions.
struct DbcSqlDatabaseState {
    bool exists = false;
    std::vector<const DbcSqlTable*> missing; // no table
    std::vector<const DbcSqlTable*> mismatched; // the table lacks columns of its definition (made by an older one)
    std::vector<const DbcSqlTable*> empty; // the table has no rows (some client files have none)
    std::vector<const DbcSqlTable*> filled; // matches its definition and has rows
    int32_t otherTables = 0; // tables that are not the client's

    // Every table there and matching (empty ones included: the client has empty files).
    bool IsReady() const {
        return this->exists && this->missing.empty() && this->mismatched.empty();
    }
    bool IsEmpty() const {
        return this->exists && this->filled.empty() && this->mismatched.empty();
    }
};

// Inspects 'database' (on a connection made with or without one): a few queries, whatever the number of rows.
bool DbcSqlInspect(MySqlConnection& connection, const std::string& database, DbcSqlDatabaseState& state, std::string& error);
// "Spell, Item, ... (12)": the first few names of a list, for reports.
std::string DbcSqlListNames(const std::vector<const DbcSqlTable*>& tables, size_t shown = 4);

#endif
