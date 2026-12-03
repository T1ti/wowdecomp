#ifndef TOOLS_WOWEDITAPP_DBACCESS_H
#define TOOLS_WOWEDITAPP_DBACCESS_H

// WowEdit application: the editor windows' connections to the databases (WOWEDITDATABASE), on the UI thread. The
// windows read and write through the database object interface (Tools/DbObject/DbObject.h); this keeps one connection
// per database for them, and each database's table columns (DbSchema).
//
// A connection is made when first asked for, and again when the settings in WowEdit.ini changed (Project Settings >
// Database) or the server dropped it (its wait_timeout, a restart). WowEditDbRun runs an operation, retrying a read once
// over a new connection when the old one was found gone; a write is not retried (it may have run), and reports.
//
// The queries are made on the UI thread: a list of every spell (about 50,000 rows) reads in well under a second from a
// local server. The engine does not draw while one runs, nor while a modal editor is out.

#include "StdAfx.h"
#include <string>
#include "Tools/DbObject/DbObject.h"

// The connection to the database, made if needed. Null with the reason when the editor uses the DBC files only, or
// the server cannot be reached.
MySqlConnection* WowEditDbConnect(int32_t database, std::string& error);
// The table's columns.
const DbTable* WowEditDbGetTable(int32_t database, const std::string& name, std::string& error);
// Forgets the tables' columns (an import recreated tables) and closes the connections.
void WowEditDbForget();

enum DBACCESS {
    DBACCESS_READ, // retried once over a new connection when the server dropped the old one
    DBACCESS_WRITE, // not retried
};

// Runs 'operation' (bool(MySqlConnection&, std::string& error)) on the database's connection.
template <typename Operation>
bool WowEditDbRun(int32_t database, DBACCESS access, std::string& error, Operation&& operation) {
    for (int32_t attempt = 0; attempt < 2; attempt++) {
        MySqlConnection* connection = WowEditDbConnect(database, error);

        if (!connection) {
            return false;
        }

        error.clear();

        if (operation(*connection, error)) {
            return true;
        }

        if (!connection->IsConnectionLost()) {
            return false;
        }

        // Gone: the next call connects again.
        connection->Close();

        if (access == DBACCESS_WRITE) {
            error += " The connection to the server was lost: check whether the change was saved.";
            return false;
        }
    }

    return false;
}

// A failure, in a message box: 'what' was being done, 'error' why it failed.
void WowEditDbReport(CWnd* owner, const CString& what, const std::string& error);

// The databases' text is UTF-8; the application's windows are in the ANSI code page (Utf8ToCString, DatabaseDlgs.h,
// goes the other way).
std::string CStringToUtf8(const CString& text);
// A window's text as UTF-8, read as Unicode (lossless from a Unicode window, CDbRecordDlg's value).
std::string GetWindowTextUtf8(HWND window);
// Sets a window's text from UTF-8, as Unicode.
void SetWindowTextUtf8(HWND window, const std::string& text);
// UTF-8 text to the clipboard, as Unicode; nothing when empty.
void WowEditCopyText(CWnd* owner, const std::string& text);
// UTF-8 into an ANSI buffer (a list's cell), cut to fit.
void Utf8ToAnsiBuffer(const char* text, char* buffer, int size);

#endif
