// MakePathing: makes the server's pathing files (PM4) of a map from the client's files.
//
//   MakePathing <map> -g <game> -o <project> [options]     every tile of a map, "Azeroth" as in World\Maps
//   MakePathing -w <wmo> -g <game> -o <project> [options]  one WMO's floors alone
//     -g <game>        the game's directory, with Data in it
//     -o <project>     the project's directory: its files come before the game's, and the new ones go into it, to
//                      World\Maps\Azeroth\Azeroth_32_48.pm4 and, beside each WMO's name, its floors (.pd4)
//   MakePathing -c [-v <version>]                          lists the settings and constants (PathConfig.h)
//   options:
//     -d <directory>   more files over the game's, laid out as in its archives; several can be given, first one first
//     -t <x_y>         only this tile, or -t <x_y-x_y> those from corner to corner; several can be given
//     -n               with -t: also the tiles that objects of these reach, and of the tiles round them those that a
//                      change of these has put out of date
//     -j <threads>     default: all of the processor's but two
//     -f               makes also the tiles whose files are up to date
//     -l <locale>      the game's language (default: the first one that Data has)
//     -v <version>     3.3.5 (default), or 1.0: a WMO's floors are up to 50 degrees steep, not 53
//
// A tile is made again when its ADT, a model on it, the tool, or what it needs of its neighbors has changed: their ground
// along the border, and their objects when one of them reaches it. <map>.pathlog beside the tiles remembers what they
// were made from. A run that was stopped goes on where it was.
//
// <map>.buildings, there too, has the server's game objects of the destructible buildings (PathBuildings.h). The tool
// reads it when it is there; WowEdit writes it.
//
// The rules are those of the tool that made the pathing files of the development map around 3.3.5, found out from these
// files (docs/PM4.md); docs/MakePathing.md has the design, and what is not known. The names of the tool and of nearly
// everything in it are inferred: no client has a trace of it.
//
// Exit code: 0 on success, 1 when a tile failed, 2 on bad usage.

#include <cstdio>
#include <windows.h>
#include "Engine/Source/BlizzardCore/SFile2-Core.h"
#include "Engine/Source/Os/OsFile.h"
#include "Engine/Source/Os/System.h"
#include "Engine/Source/Os/Time.h"
#include "PathBuildings.h"
#include "PathConfig.h"
#include "PathMap.h"
#include "PathMapObj.h"
#include "WoW/Tools/GameArchives/GameArchives.h"

struct OPTIONS {
    PATHMAPOPTIONS map;
    const char* mapObj = nullptr;
    bool isConfig = false;
    char game[PATHDATA_MAX_NAME] = {};
    const char* locale = nullptr;
    PATHTOOL_VERSION version = PATHTOOL_3_3_5;
    TSGrowableArray<const char*> directories;
};

static int32_t Usage() {
    printf("MakePathing <map> -g <game> -o <project> [options]\n"
           "MakePathing -w <wmo> -g <game> -o <project> [options]\n"
           "MakePathing -c [-v <version>]    lists the settings and constants\n"
           "  -g <game>        the game's directory, with Data in it\n"
           "  -o <project>     the project's directory: read before the game's files, and where the new ones go\n"
           "  -d <directory>   more files over the game's; several can be given\n"
           "  -t <x_y>         only this tile, or <x_y-x_y> those from corner to corner; several can be given\n"
           "  -n               with -t: also the tiles that objects of these reach or have left\n"
           "  -j <threads>     default: all of the processor's but two\n"
           "  -f               makes also the tiles whose files are up to date\n"
           "  -l <locale>      the game's language (default: the first one that Data has)\n"
           "  -v <version>     3.3.5 (default), or 1.0: a WMO's floors are up to 50 degrees steep, not 53\n");
    return 2;
}

static bool ParseTileRange(const char* text, PATHTILERANGE& range) {
    int32_t length = 0;
    int32_t count = sscanf_s(text, "%d_%d%n-%d_%d%n", &range.firstX, &range.firstY, &length, &range.lastX, &range.lastY, &length);

    if (count == 2) {
        range.lastX = range.firstX;
        range.lastY = range.firstY;
    }

    return (count == 2 || count == 4) && !text[length];
}

// Whole, as the game's files are: they are not looked for in the working directory.
static bool GetFullPath(const char* path, char (&fullPath)[PATHDATA_MAX_NAME]) {
    DWORD length = GetFullPathNameA(path, sizeof(fullPath), fullPath, nullptr);
    return length && length < sizeof(fullPath);
}

static bool ParseOptions(int32_t argc, char** argv, OPTIONS& options) {
    uint32_t processors = OsGetNumberOfProcessors();
    options.map.threads = processors > 3 ? processors - 2 : 1;

    for (int32_t i = 1; i < argc; i++) {
        const char* option = argv[i];

        if (option[0] != '-') {
            if (options.map.map[0]) {
                return false;
            }

            SStrCopy(options.map.map, option, sizeof(options.map.map));
            continue;
        }

        if (!option[1] || option[2]) {
            return false;
        }

        if (option[1] == 'c') {
            options.isConfig = true;
            continue;
        }

        if (option[1] == 'f') {
            options.map.isForced = true;
            continue;
        }

        if (option[1] == 'n') {
            options.map.isWithReached = true;
            continue;
        }

        if (++i == argc) {
            return false;
        }

        const char* value = argv[i];

        switch (option[1]) {
            case 'g':
                if (!GetFullPath(value, options.game)) {
                    return false;
                }

                break;

            case 'o':
                if (!GetFullPath(value, options.map.project)) {
                    return false;
                }

                break;

            case 'd':
                *options.directories.New() = value;
                break;

            case 'l':
                options.locale = value;
                break;

            case 'w':
                options.mapObj = value;
                break;

            case 'v':
                options.version = SStrCmp(value, "1.0", STORM_MAX_STR) ? PATHTOOL_3_3_5 : PATHTOOL_1_0;

                if (options.version == PATHTOOL_3_3_5 && SStrCmp(value, "3.3.5", STORM_MAX_STR)) {
                    return false;
                }

                break;

            case 'j':
                options.map.threads = SStrToInt(value);
                break;

            case 't':
                if (!ParseTileRange(value, *options.map.tiles.New())) {
                    return false;
                }

                break;

            default:
                return false;
        }
    }

    return options.isConfig || !options.map.map[0] != !options.mapObj && options.map.project[0] && (options.game[0] || options.directories.Count()) && options.map.threads >= 1
        && options.map.threads <= PATH_MAX_THREADS;
}

// ---- The game's files

static void ReportArchive(const char* path, bool isFatal) {
    PathReport(isFatal ? "could not open %s" : "left out %s, which could not be opened", path);
}

static int32_t FindLocale(OS_FILE_DATA& data, void* param) {
    char* locale = static_cast<char*>(param);

    if (!locale[0] && (data.flags & OS_FILE_ATTRIBUTE_DIRECTORY) && SStrLen(data.fileName) == 4 && GameArchivesHasLocale(data.fileName)) {
        SStrCopy(locale, data.fileName, 5);
    }

    return 0;
}

static bool OpenGame(const OPTIONS& options, TSGrowableArray<SArchive*>& archives) {
    char path[PATHDATA_MAX_NAME];
    char locale[5] = {};
    uint8_t expansionLevel;
    SStrPrintf(path, sizeof(path), "%s\\", options.game);
    SFile::SetBasePath(path);
    SFile::SetDataPath("Data\\");

    if (options.locale) {
        SStrCopy(locale, options.locale, sizeof(locale));
    } else {
        SStrPrintf(path, sizeof(path), "%s\\Data\\", options.game);
        OsFileList(path, "*", FindLocale, locale, 0);
    }

    if (!GameArchivesHasLocale(locale)) {
        PathReport("no archives of the game in %s\\Data", options.game);
        return false;
    }

    return GameArchivesOpen(locale, true, ReportArchive, archives, expansionLevel);
}

// The project first, then the other directories: all over the archives
static bool OpenDirectories(const OPTIONS& options, TSGrowableArray<SArchive*>& archives) {
    OsCreateDirectory(options.map.project, 1);

    for (uint32_t i = 0; i <= options.directories.m_count; i++) {
        const char* directory = i ? options.directories.m_data[i - 1] : options.map.project;
        char path[PATHDATA_MAX_NAME];
        SArchive* archive;

        if (!GetFullPath(directory, path) || !SFile::OpenDirectoryArchive(path, INT32_MAX - i, &archive)) {
            PathReport("no directory %s", directory);
            return false;
        }

        *archives.New() = archive;
    }

    return true;
}

static bool MakeMapObj(const char* name, CPathResources& resources) {
    CPathMapObj* mapObj = resources.GetMapObj(name);
    const CPathFile* floors = mapObj ? mapObj->GetFloors() : nullptr;

    if (floors) {
        printf("%s: %u floors, %s\n", name, floors->m_surfaces.m_count, CPathMapObj::s_counts.made ? "made" : "up to date");
    }

    if (mapObj) {
        resources.Release(mapObj);
    }

    return floors != nullptr;
}

int main(int argc, char** argv) {
    OPTIONS options;
    StormInitialize();
    OsTimeStartup(OsTimeManager::BestAvailable);

    if (!ParseOptions(argc, argv, options)) {
        return Usage();
    }

    CPathMapObj::SetVersion(options.version);

    if (options.isConfig) {
        PathConfigPrint(options.map.threads);
        return 0;
    }

    TSGrowableArray<SArchive*> archives;
    bool isDone = false;

    CPathMapObj::SetFloorFiles(options.map.project);

    if (OpenDirectories(options, archives) && (!options.game[0] || OpenGame(options, archives))) {
        PathBuildingsLoad(options.map.map);
        CPathResources resources(PATH_MODEL_MEMORY);

        if (options.mapObj) {
            isDone = MakeMapObj(options.mapObj, resources);
        } else {
            CPathMap* map = new CPathMap(options.map, resources);
            isDone = map->MakeTiles();
            delete map;
        }
    }

    PathBuildingsUnload();

    GameArchivesClose(archives);
    return isDone ? 0 : 1;
}
