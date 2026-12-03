#ifndef TOOLS_WOWEDITAPP_CHANGELOG_H
#define TOOLS_WOWEDITAPP_CHANGELOG_H

// WowEdit application: the change log, after Blizzard's ("there was a DB table that every time someone did anything,
// it wrote a record to that table", a developer of their tools recalled; "and yes, a constant DB connection was
// required"). Every edit the editor writes to a database, it also writes here: who made it, when, with what, and each
// changed column's value before and after. The History buttons show a row's log, the lists' Modified By filters rows
// by who changed them.
//
// The log is in the editor's own database (WOWEDITDATABASE_EDITOR, "wowedit" by default: Project Settings >
// Database), apart from the data it describes: the DBC database and the emulator's world database stay as their
// tools make them (an emulator ignores a table it does not know, but its own updates may drop one), and several
// projects or users can share one log. Other editor data (the terrain objects' unique IDs...) goes there too. The
// database and its tables are made when missing.
//
//   change_log: id, time (the server's, to the millisecond), user and computer (Windows'), session (one editor run),
//               edit (a number in the session: the rows one Save, one Move, one Undo wrote), tool ("Spawn Tool:
//               Move"), database_name and table_name (the edited row's), row_key, action (add, change, delete),
//               column_name, old_value, new_value
//
// A change writes a log row per changed column. An added or deleted row writes one log row, without a column: the
// whole row as a JSON object of its columns' values (as text, null for NULL) as its new value (added) or its old one
// (deleted), so what was deleted can be read back. The log's history is by row key: a key deleted and added again
// keeps the log of the row it had before. A session keeps one entry per change, from the value before the session to
// the latest (a column changed ten times: one entry, removed when back to its value; a row added this session: its
// add, holding its latest values; added then deleted: nothing). The edits are made whether or not the log can be written: a log that
// cannot be written is said once a session.
//
// The editor database's tables are compressed (InnoDB ROW_FORMAT=COMPRESSED; tables made before are converted once),
// unless the server cannot (innodb_file_per_table off, a MariaDB that keeps compressed tables read-only): then they
// stay as they are.

#include "StdAfx.h"
#include <cstdint>
#include <string>
#include <vector>
#include "Tools/DbObject/DbObject.h"

enum CHANGEACTION : uint8_t {
    CHANGEACTION_ADD,
    CHANGEACTION_CHANGE,
    CHANGEACTION_DELETE,
};

// The editor database's tables made when missing ('connection' on the server, without a database: the database is
// made too). 'created' when the database was made.
bool WowEditPrepareEditorDatabase(MySqlConnection& connection, const std::string& name, bool& created,
    std::string& error);

// This editor run's session, and who the log says made its edits.
const std::string& WowEditGetSessionId();
const std::string& WowEditGetUserName();

// One edit: the rows it wrote, logged together once it is made.
class CWowEditChange {
    public:
    // 'tool': what made it ("Spell: Save", "Spawn Tool: Move").
    explicit CWowEditChange(const std::string& tool);

    void Add(int32_t database, const DbTable& table, int64_t key, CHANGEACTION action,
        const std::vector<DbChange>& columns = std::vector<DbChange>());
    // A row's changes as DbRecord has them before Update, an added row after Insert, a deleted row before Delete.
    void AddUpdate(int32_t database, const DbRecord& record);
    void AddInsert(int32_t database, const DbRecord& record);
    void AddDelete(int32_t database, const DbRecord& record);
    // Columns a tool always changes together, as one change under a name of its own: the Spawn Tool's position_x,
    // position_y and position_z as "position", "x, y, z" before and after.
    void AddNamed(int32_t database, const DbTable& table, int64_t key, const std::string& name,
        const std::string& oldValue, const std::string& newValue);
    bool IsEmpty() const {
        return this->m_rows.empty();
    }
    // Writes the log; 'owner' says once a session when it cannot.
    void Write(CWnd* owner);

    private:
    struct Row {
        int32_t database;
        std::string table;
        int64_t key;
        CHANGEACTION action;
        std::string column; // empty: the row (an add or a delete; its values as JSON)
        bool oldNull;
        bool newNull;
        std::string oldValue;
        std::string newValue;
    };

    std::string m_tool;
    std::vector<Row> m_rows;
};

// ---- Reading the log

// A whole row's values as an add or delete logs them (JSON): its columns in order, each NULL or its text.
struct RowValue {
    std::string column;
    bool null;
    std::string value;
};
typedef std::vector<RowValue> RowValues;

// The values of an add's new value or a delete's old one; false for text the log did not write so.
bool WowEditParseRowValues(const std::string& json, RowValues& values);

struct HistoryEntry {
    std::string time;
    std::string user;
    std::string computer;
    std::string session;
    uint32_t edit;
    std::string tool;
    std::string table;
    int64_t key;
    CHANGEACTION action;
    std::string column; // empty: the whole row (old or new value: JSON)
    bool oldNull;
    bool newNull;
    std::string oldValue;
    std::string newValue;
};

// Rows of a table to read the log of: some, or (no keys) all of them.
struct HistoryTarget {
    int32_t database;
    std::string table;
    std::vector<int64_t> keys;
};

// The latest entries first, at most 'limit'; this session's only with 'sessionOnly'.
bool WowEditReadHistory(const std::vector<HistoryTarget>& targets, bool sessionOnly, size_t limit,
    std::vector<HistoryEntry>& entries, std::string& error);
// The keys of a table's rows a user changed (added, changed or deleted), for a list's Modified By: the user's name as
// the log has it, ignoring case.
bool WowEditFindModifiedBy(int32_t database, const std::string& table, const std::string& user,
    std::vector<int64_t>& keys, std::string& error);

#endif
