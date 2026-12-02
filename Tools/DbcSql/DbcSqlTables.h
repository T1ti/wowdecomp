#ifndef TOOLS_DBCSQL_DBCSQLTABLES_H
#define TOOLS_DBCSQL_DBCSQLTABLES_H

// DbcSql: the client's DBC tables as the importer and exporter see them (DbcSql.h). Generated from the record classes
// (WoW/Source/DB/Rec) by Tools/DBSchema/generate_dbc_schema.py into DbcSqlTables.generated.cpp: rerun it when a
// record class changes.

#include <cstdint>

enum DBCSQLTYPE : uint8_t {
    DBCSQL_INT,
    DBCSQL_UINT, // also a localized string's flags column
    DBCSQL_FLOAT,
    DBCSQL_STRING, // an offset into the file's string block
    DBCSQL_INT8,
    DBCSQL_UINT8,
    DBCSQL_INT16,
    DBCSQL_UINT16,
};

struct DbcSqlColumn {
    const char* name; // the SQL column
    DBCSQLTYPE type;
    uint8_t size; // bytes in the file
};

struct DbcSqlTable {
    const char* name; // the SQL table, the file's name without .dbc
    const char* file; // in the client's data: DBFilesClient\<name>.dbc
    int32_t idColumn; // the ID column's index; -1 when the file has none (the key is then _RowOrder)
    const DbcSqlColumn* columns; // in file order
    int32_t numColumns;
    int32_t rowSize;
    // The table has _RowOrder, the rows' order in the imported file: where no rule gives it (Tools/DBSchema/
    // row_order.json), and in a table without an ID column, where it is the key.
    bool rowOrder;
    const char* orderBy; // the export's ORDER BY: the ID, the table's rule then the ID, or _RowOrder
    const char* createSql; // CREATE TABLE IF NOT EXISTS
};

extern const DbcSqlTable g_dbcSqlTables[];
extern const int32_t NUM_DBCSQL_TABLES;

// The table by its name or file name (AreaTable, AreaTable.dbc, DBFilesClient\AreaTable.dbc), ignoring case.
const DbcSqlTable* DbcSqlFindTable(const char* name);

#endif
