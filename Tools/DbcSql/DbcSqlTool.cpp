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
//   options:
//     --host <h> (localhost)  --port <p> (3306)  --user <u> (root)  --password <p>  --database <d> (dbc)
//     --table <name>          only this table (repeatable)
//     --client-lib <path>     libmariadb.dll / libmysql.dll to load (default: searched, MySqlClient.h)
//   The password can also come from the DBCSQL_PASSWORD environment variable.
//
// Exit code: 0 on success, 1 when a table failed (each failure is printed), 2 on bad usage or no connection.

#include <windows.h>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>
#include "Tools/DbcSql/DbcSql.h"

static void Usage() {
    fputs("usage: DbcSqlTool create|import <dir> [--replace]|export <dir>|roundtrip <dbcdir> <dir>|list\n"
          "       [--host h] [--port p] [--user u] [--password p] [--database d] [--table name]... [--client-lib path]\n",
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
    settings.database = "dbc";
    bool replace = false;

    if (const char* password = getenv("DBCSQL_PASSWORD")) {
        settings.password = password;
    }

    for (int i = 2; i < argc; i++) {
        const std::string arg = argv[i];
        const bool hasValue = i + 1 < argc;

        if (arg == "--replace") {
            replace = true;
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

    if ((command != "create" && command != "import" && command != "export" && command != "roundtrip" && command != "list")
        || positional.size() != needed) {
        Usage();
        return 2;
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
    const std::string first = positional.empty() ? "" : positional[0];

    if (command == "roundtrip") {
        replace = true;
        CreateDirectoryA(positional[1].c_str(), nullptr);
    } else if (command == "export") {
        CreateDirectoryA(first.c_str(), nullptr);
    }

    const DWORD start = GetTickCount();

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

        if (command == "list") {
            const int64_t count = DbcSqlCountRows(connection, *table, error);

            if (!error.empty()) {
                fprintf(stderr, "%s\n", error.c_str());
                failed++;
            } else if (count < 0) {
                printf("%-40s (no table)\n", table->name);
            } else {
                printf("%-40s %lld\n", table->name, static_cast<long long>(count));
            }

            continue;
        }

        std::vector<uint8_t> original;

        if (command == "import" || command == "roundtrip") {
            if (!ReadFile(FileIn(first, *table), original)) {
                printf("%-40s no file, skipped\n", table->name);
                continue;
            }

            uint32_t rows = 0;

            if (!DbcSqlImport(connection, *table, original.data(), original.size(), replace, &rows, error)) {
                fprintf(stderr, "%s\n", error.c_str());
                failed++;
                continue;
            }

            if (command == "import") {
                printf("%-40s %u rows\n", table->name, rows);
                done++;
                continue;
            }
        }

        std::vector<uint8_t> exported;
        uint32_t rows = 0;

        if (!DbcSqlExport(connection, *table, exported, &rows, error)) {
            fprintf(stderr, "%s\n", error.c_str());
            failed++;
            continue;
        }

        const std::string out = command == "export" ? first : positional[1];

        if (!WriteFile(FileIn(out, *table), exported)) {
            fprintf(stderr, "%s: cannot write %s\n", table->name, FileIn(out, *table).c_str());
            failed++;
            continue;
        }

        if (command == "export") {
            printf("%-40s %u rows\n", table->name, rows);
            done++;
            continue;
        }

        // roundtrip: the same bytes?
        if (exported == original) {
            done++;
            continue;
        }

        size_t at = 0;

        while (at < exported.size() && at < original.size() && exported[at] == original[at]) {
            at++;
        }

        fprintf(stderr, "%s: differs at byte %zu (%zu bytes, the original %zu)\n", table->name, at, exported.size(),
            original.size());
        failed++;
    }

    if (command != "list") {
        printf("%s: %d tables done, %d failed, %.1f s\n", command.c_str(), done, failed, (GetTickCount() - start) / 1000.0);
    }

    return failed ? 1 : 0;
}
