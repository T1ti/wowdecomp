#ifndef TOOLS_DBCSQL_DBCSQL_H
#define TOOLS_DBCSQL_DBCSQL_H

// DbcSql: the client's DBC files to MySQL/MariaDB tables and back, a table at a time or many at once over several
// connections (DbcSqlRun; the tables: DbcSqlTables.h).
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
#include "Tools/MySqlClient/MySqlClient.h"

static const char* const DBCSQL_ROW_ORDER = "_RowOrder";
// An import replacing a big table's rows fills <Table>__import, then renames the table to <Table>__replaced and the
// copy to <Table> (one atomic RENAME), and drops the old one. A small table's rows are deleted and inserted in one
// transaction.
static const char* const DBCSQL_STAGING_SUFFIX = "__import";
static const char* const DBCSQL_REPLACED_SUFFIX = "__replaced";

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

// ---- Many tables at once

// One table of a DbcSqlRun.
struct DbcSqlJob {
    const DbcSqlTable* table = nullptr;
    std::vector<uint8_t> data; // import: the file (freed once imported); export: the file made (freed after OnDone)
    bool replace = false; // import: replace the rows already there
    bool recreate = false; // import: drop the table first (made by an older definition)

    // The result; a job never started (cancelled) has neither ok nor an error.
    bool ok = false;
    uint32_t rows = 0;
    std::string error;
};

// What a DbcSqlRun tells its caller, from the worker threads: implementations must be thread-safe.
class DbcSqlListener {
    public:
    virtual ~DbcSqlListener() = default;
    virtual void OnStarting(size_t job) {
    }
    // The job is done, ok or not; an export's file is in its data until this returns (written here).
    virtual void OnDone(size_t job) {
    }
    // Asked before each job: true starts no more (those in progress finish; an import is one transaction).
    virtual bool IsCancelled() {
        return false;
    }
    // A line about the run as a whole (fast import on, off, or not put back).
    virtual void OnNote(const std::string& note) {
    }
};

enum DBCSQL_RUN {
    DBCSQL_RUN_IMPORT,
    DBCSQL_RUN_EXPORT,
};

// Connections a run uses by default: the server works on several tables at once (an import is mostly the server
// parsing and storing rows, which one connection does on one core).
static const int32_t DBCSQL_DEFAULT_CONNECTIONS = 4;

struct DbcSqlRunOptions {
    int32_t connections = DBCSQL_DEFAULT_CONNECTIONS;
    // Import: relaxes the server's redo-log flushing while the run lasts (SET GLOBAL innodb_flush_log_at_trx_commit=2,
    // from 1, put back at the end): the import is about 2.5 times faster, as the server then syncs its log to disk once
    // a second rather than at every write. The setting is the whole server's: until it is put back, a crash of the
    // machine (not of the server) can lose the last second of every database's writes. It needs the server user to
    // have SYSTEM_VARIABLES_ADMIN (or SUPER); without it the import runs at the usual speed. A named lock
    // (DBCSQL_FAST_IMPORT_LOCK) keeps two runs from relaxing it at once: the second leaves it to the first. SET GLOBAL
    // is not saved, so if the run never ends (the editor killed), the server's restart puts it back.
    bool fastImport = false;
};

static const char* const DBCSQL_FAST_IMPORT_LOCK = "wowedit_dbcsql_fast_import";

// Imports or exports the jobs over up to options.connections connections, each on its own thread, the biggest tables
// first (Spell takes longest: started last, it would end the run alone). 'settings' names the database, which must
// exist. False, with the reason, when the server cannot be reached; each job's failure is in the job.
bool DbcSqlRun(DBCSQL_RUN mode, const MySqlSettings& settings, std::vector<DbcSqlJob>& jobs,
    const DbcSqlRunOptions& options, DbcSqlListener* listener, std::string& error);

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
