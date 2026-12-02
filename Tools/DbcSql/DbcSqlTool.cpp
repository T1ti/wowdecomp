// DbcSqlTool: the client's DBC files to MySQL/MariaDB and back, from the command line (DbcSql.h). For setting up a
// database without the editor, for servers, and for the round-trip test.
//
//   DbcSqlTool <command> [options]
//     create                     creates the database if missing, and every table
//     import <dir> [--replace]   imports <dir>\<Table>.dbc for every table found there; a table that already has
//                                rows is skipped unless --replace
//     export <dir>               writes every table to <dir>\<Table>.dbc
//     roundtrip <dbcdir> <dir>   imports <dbcdir> (replacing), exports to <dir>, compares the files byte for byte;
//                                use a scratch database
//     list                       the tables and their row counts
//     status                     whether the database is ready: its missing, outdated, empty and filled tables
//                                (exit code 0 when ready)
//   options:
//     --host <h> (localhost)  --port <p> (3306)  --user <u> (root)  --password <p>  --database <d> (wowedit_dbc)
//     --table <name>          only this table (repeatable)
//     --client-lib <path>     libmariadb.dll / libmysql.dll to load (default: searched, MySqlClient.h)
//     --connections <n>       tables imported or exported at once (default 4)
//     --fast                  import: relaxes the server's log flushing while it runs (DbcSqlRunOptions::fastImport:
//                             about 2.5 times faster; needs SYSTEM_VARIABLES_ADMIN, the whole server's setting)
//   The password can also come from the DBCSQL_PASSWORD environment variable.
//
// Exit code: 0 on success, 1 when a table failed (each failure is printed), 2 on bad usage or no connection.

#include <windows.h>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <mutex>
#include <string>
#include <vector>
#include "Tools/DbcSql/DbcSql.h"

static void Usage() {
    fputs("usage: DbcSqlTool create|import <dir> [--replace]|export <dir>|roundtrip <dbcdir> <dir>|list|status\n"
          "       [--host h] [--port p] [--user u] [--password p] [--database d] [--table name]... [--client-lib path]\n"
          "       [--connections n] [--fast]\n",
        stderr);
}

static bool ReadFile(const std::string& path, std::vector<uint8_t>& data) {
    FILE* file = fopen(path.c_str(), "rb");

    if (!file) {
        return false;
    }

    fseek(file, 0, SEEK_END);
    const long size = ftell(file);
    fseek(file, 0, SEEK_SET);
    data.resize(size > 0 ? size : 0);
    const bool ok = data.empty() || fread(data.data(), 1, data.size(), file) == data.size();
    fclose(file);
    return ok;
}

static bool WriteFile(const std::string& path, const std::vector<uint8_t>& data) {
    FILE* file = fopen(path.c_str(), "wb");

    if (!file) {
        return false;
    }

    const bool ok = data.empty() || fwrite(data.data(), 1, data.size(), file) == data.size();
    return fclose(file) == 0 && ok;
}

static std::string FileIn(const std::string& folder, const DbcSqlTable& table) {
    return folder + "\\" + table.name + ".dbc";
}

// A run's progress: a line per table, the files written (export) or compared (roundtrip).
class Printer : public DbcSqlListener {
    public:
    Printer(std::vector<DbcSqlJob>& jobs, const std::vector<std::vector<uint8_t>>* originals, const std::string& folder,
        bool verbose)
        : m_jobs(jobs), m_originals(originals), m_folder(folder), m_verbose(verbose) {
    }

    void OnNote(const std::string& note) override {
        std::lock_guard<std::mutex> lock(this->m_lock);
        printf("%s\n", note.c_str());
    }

    void OnDone(size_t index) override {
        DbcSqlJob& job = this->m_jobs[index];
        std::lock_guard<std::mutex> lock(this->m_lock);

        if (job.ok && !this->m_folder.empty() && !WriteFile(FileIn(this->m_folder, *job.table), job.data)) {
            job.ok = false;
            job.error = std::string(job.table->name) + ": cannot write " + FileIn(this->m_folder, *job.table);
        }

        if (!job.ok) {
            fprintf(stderr, "%s\n", job.error.c_str());
            this->failed++;
            return;
        }

        // roundtrip: the same bytes?
        if (this->m_originals && job.data != (*this->m_originals)[index]) {
            const std::vector<uint8_t>& original = (*this->m_originals)[index];
            size_t at = 0;

            while (at < job.data.size() && at < original.size() && job.data[at] == original[at]) {
                at++;
            }

            fprintf(stderr, "%s: differs at byte %zu (%zu bytes, the original %zu)\n", job.table->name, at,
                job.data.size(), original.size());
            this->failed++;
            return;
        }

        if (this->m_verbose) {
            printf("%-40s %u rows\n", job.table->name, job.rows);
        }

        this->done++;
    }

    int done = 0;
    int failed = 0;

    private:
    std::vector<DbcSqlJob>& m_jobs;
    const std::vector<std::vector<uint8_t>>* m_originals;
    std::string m_folder;
    bool m_verbose;
    std::mutex m_lock;
};

int main(int argc, char** argv) {
    if (argc < 2) {
        Usage();
        return 2;
    }

    const std::string command = argv[1];
    std::vector<std::string> positional;
    std::vector<const DbcSqlTable*> tables;
    MySqlSettings settings;
    settings.host = "localhost";
    settings.user = "root";
    settings.database = "wowedit_dbc";
    bool replace = false;
    DbcSqlRunOptions options;

    if (const char* password = getenv("DBCSQL_PASSWORD")) {
        settings.password = password;
    }

    for (int i = 2; i < argc; i++) {
        const std::string arg = argv[i];
        const bool hasValue = i + 1 < argc;

        if (arg == "--replace") {
            replace = true;
        } else if (arg == "--fast") {
            options.fastImport = true;
        } else if (arg == "--host" && hasValue) {
            settings.host = argv[++i];
        } else if (arg == "--port" && hasValue) {
            settings.port = static_cast<uint32_t>(atoi(argv[++i]));
        } else if (arg == "--user" && hasValue) {
            settings.user = argv[++i];
        } else if (arg == "--password" && hasValue) {
            settings.password = argv[++i];
        } else if (arg == "--database" && hasValue) {
            settings.database = argv[++i];
        } else if (arg == "--connections" && hasValue) {
            options.connections = atoi(argv[++i]);
        } else if (arg == "--client-lib" && hasValue) {
            MySqlSetClientLibrary(argv[++i]);
        } else if (arg == "--table" && hasValue) {
            const DbcSqlTable* table = DbcSqlFindTable(argv[++i]);

            if (!table) {
                fprintf(stderr, "unknown table %s\n", argv[i]);
                return 2;
            }

            tables.push_back(table);
        } else if (arg.size() > 2 && arg.compare(0, 2, "--") == 0) {
            fprintf(stderr, "unknown option %s\n", arg.c_str());
            Usage();
            return 2;
        } else {
            positional.push_back(arg);
        }
    }

    const size_t needed = command == "import" || command == "export" ? 1 : command == "roundtrip" ? 2 : 0;

    if ((command != "create" && command != "import" && command != "export" && command != "roundtrip" && command != "list"
            && command != "status")
        || positional.size() != needed) {
        Usage();
        return 2;
    }

    // The database's state, on a connection to the server (the database may not exist).
    if (command == "status") {
        MySqlSettings server = settings;
        server.database.clear();
        MySqlConnection connection;
        DbcSqlDatabaseState state;
        std::string error;

        if (!connection.Connect(server)) {
            fprintf(stderr, "%s\n", connection.GetError().c_str());
            return 2;
        }

        if (!DbcSqlInspect(connection, settings.database, state, error)) {
            fprintf(stderr, "%s\n", error.c_str());
            return 2;
        }

        printf("%s, server %s, database %s\n", MySqlGetClientPath(), connection.GetServerVersion().c_str(),
            settings.database.c_str());

        if (!state.exists) {
            printf("the database does not exist (create or import makes it)\n");
            return 1;
        }

        printf("%zu filled, %zu empty, %zu missing, %zu outdated (columns of an older definition), %d other tables\n",
            state.filled.size(), state.empty.size(), state.missing.size(), state.mismatched.size(), state.otherTables);

        if (!state.missing.empty()) {
            printf("missing: %s\n", DbcSqlListNames(state.missing, state.missing.size()).c_str());
        }

        if (!state.mismatched.empty()) {
            printf("outdated: %s\n", DbcSqlListNames(state.mismatched, state.mismatched.size()).c_str());
        }

        if (!state.empty.empty()) {
            printf("empty: %s\n", DbcSqlListNames(state.empty, state.empty.size()).c_str());
        }

        printf("%s\n", state.IsReady() ? "ready" : "not ready");
        return state.IsReady() ? 0 : 1;
    }

    if (tables.empty()) {
        for (int32_t i = 0; i < NUM_DBCSQL_TABLES; i++) {
            tables.push_back(&g_dbcSqlTables[i]);
        }
    }

    // The database first, made if missing (create, import, roundtrip).
    MySqlConnection connection;
    std::string error;

    if (command == "create" || command == "import" || command == "roundtrip") {
        MySqlSettings server = settings;
        server.database.clear();

        if (!connection.Connect(server) || !DbcSqlCreateDatabase(connection, settings.database, error)) {
            fprintf(stderr, "%s\n", error.empty() ? connection.GetError().c_str() : error.c_str());
            return 2;
        }

        connection.Close();
    }

    if (!connection.Connect(settings)) {
        fprintf(stderr, "%s\n", connection.GetError().c_str());
        return 2;
    }

    printf("%s, server %s, database %s\n", MySqlGetClientPath(), connection.GetServerVersion().c_str(),
        settings.database.c_str());

    int failed = 0;
    int done = 0;
    const DWORD start = GetTickCount();

    if (command == "create" || command == "list") {
        for (const DbcSqlTable* table : tables) {
            if (command == "create") {
                if (!DbcSqlCreateTable(connection, *table, error)) {
                    fprintf(stderr, "%s\n", error.c_str());
                    failed++;
                } else {
                    done++;
                }

                continue;
            }

            const int64_t count = DbcSqlCountRows(connection, *table, error);

            if (!error.empty()) {
                fprintf(stderr, "%s\n", error.c_str());
                failed++;
            } else if (count < 0) {
                printf("%-40s (no table)\n", table->name);
            } else {
                printf("%-40s %lld\n", table->name, static_cast<long long>(count));
            }
        }

        if (command == "create") {
            printf("create: %d tables done, %d failed, %.1f s\n", done, failed, (GetTickCount() - start) / 1000.0);
        }

        return failed ? 1 : 0;
    }

    connection.Close();

    // import, export, roundtrip: over several connections.
    const std::string first = positional[0];
    std::vector<DbcSqlJob> imports;
    std::vector<std::vector<uint8_t>> originals; // roundtrip: the files, compared with the export

    if (command == "import" || command == "roundtrip") {
        for (const DbcSqlTable* table : tables) {
            DbcSqlJob job;
            job.table = table;
            job.replace = replace || command == "roundtrip";

            if (!ReadFile(FileIn(first, *table), job.data)) {
                printf("%-40s no file, skipped\n", table->name);
                continue;
            }

            if (command == "roundtrip") {
                originals.push_back(job.data);
            }

            imports.push_back(std::move(job));
        }

        Printer printer(imports, nullptr, std::string(), command == "import");

        if (!DbcSqlRun(DBCSQL_RUN_IMPORT, settings, imports, options, &printer, error)) {
            fprintf(stderr, "%s\n", error.c_str());
            return 2;
        }

        done = printer.done;
        failed = printer.failed;
    }

    if (command == "export" || command == "roundtrip") {
        std::vector<DbcSqlJob> exports;

        if (command == "export") {
            for (const DbcSqlTable* table : tables) {
                DbcSqlJob job;
                job.table = table;
                exports.push_back(std::move(job));
            }
        } else {
            // The tables imported.
            for (const DbcSqlJob& imported : imports) {
                DbcSqlJob job;
                job.table = imported.table;
                exports.push_back(std::move(job));
            }
        }

        const std::string out = command == "export" ? first : positional[1];
        CreateDirectoryA(out.c_str(), nullptr);
        Printer printer(exports, command == "roundtrip" ? &originals : nullptr, out, command == "export");

        if (!DbcSqlRun(DBCSQL_RUN_EXPORT, settings, exports, options, &printer, error)) {
            fprintf(stderr, "%s\n", error.c_str());
            return 2;
        }

        done = printer.done;
        failed += printer.failed;
    }

    printf("%s: %d tables done, %d failed, %.1f s\n", command.c_str(), done, failed, (GetTickCount() - start) / 1000.0);
    return failed ? 1 : 0;
}
