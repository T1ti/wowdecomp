// mopaq: makes and changes MPQ archives from the command line. Restored from Blizzard's mopaq.exe 4.20: the same
// options, with what is not for WoW left out (-C and -Z, which choose between PKWare and zlib; -z for .WAV files; -v,
// as it always prints lines) and a
// few added (Usage). -s signs the archive the way the 3.3.5 client checks wow-patch.mpq, not with the older
// "(signature)" file.

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <windows.h>
#include "mopaq.h"
#include "Engine/Source/Storm/H/storm.h"
#include "Engine/Tools/Signature/Key.h"

static char gszArchiveName[260];
char gszCustomRoot[260];
static char gszPrependFile[260];
static char gszHardlinkFile[260];
static char gszOrderFile[260];
static char gszKeyFile[260];
static char gszExtractDir[260];
static char gszDummy[260];
static int32_t gbShowHelp;
static int32_t gbAddFiles;
int32_t gbDeleteFiles;
int32_t gbDeleteMarkers;
int32_t gbListArchive;
int32_t gbExtractFiles;
static int32_t gbFreshenFiles;
static int32_t gbUseArchiveTimestamp;
static int32_t gbUseArchiveChecksum;
static int32_t gbListFile = 1;
static int32_t gbQuiet;
int32_t gbStorePaths;
int32_t gbRecurseAlways;
static int32_t gbCompactArchive;
static int32_t gbAttribFile = 1;
static uint32_t gdwInitialHashSize;
static uint32_t gdwPaddingSize;
static uint32_t gdwOptimization;
uint32_t gLcid;
uint32_t gdwFileFlags = MPQ_FILE_COMPRESSED;
static uint32_t gdwAttribFlags = MPQ_ATTRIBUTE_ALL;
static uint64_t sgArchiveTime;
static uint32_t sgErrors;

[[noreturn]] void Fatal(const char* format, const char* argument) {
    fprintf(stderr, format, argument);
    exit(1);
}

static void Error(const char* format, const char* argument) {
    fprintf(stderr, format, argument);
    sgErrors++;
}

static void Usage() {
    printf("Usage:\n"
           "    mopaq [options] <outfile>[.MPQ] [<filespec> [<filespec>...]]\n"
           "    mopaq [options] @cmdfile\n\n"
           "    -?            show this help\n"
           "    -a            add files to existing .MPQ archive\n"
           "    -b[+|-]       enable/disable datetime attrib section for archive [default = enabled]\n"
           "    -c[+|-]       enable/disable compression [default = enabled]\n"
           "    -c[+|-]<ext>  force/disable compression for files with extension <ext>\n"
           "    -d            delete files from existing .MPQ archive\n"
           "    -e[+|-]       enable/disable encryption  [default = disabled]\n"
           "    -e[+|-]<ext>  force/disable encryption for files with extension <ext>\n"
           "    -f[f|c]       freshen files in existing .MPQ archive\n"
           "                      f = use internal .MPQ archive filetimes [default = off]\n"
           "                      c = use internal .MPQ archive checksums [default = off]\n"
           "    -h<value>     specify hash table size\n"
           "    -k<root>      store files under the path <root>\n"
           "    -l[+|-]       build file list into .MPQ archive [default = on]\n"
           "    -L<value>     specify the locale ID to store subsequent files with\n"
           "    -n<file>      create hardlinks in outfile using <file> (lines of <from>,<to>)\n"
           "    -o<file>      order files in outfile using <file>\n"
           "    -O<value>     specify file compression level:\n"
           "                      0 = default compression quality\n"
           "                      1 = favor size\n"
           "                      2 = favor speed\n"
           "    -p<file>      prepend file to .MPQ archive\n"
           "    -P<value>     prepend <value> bytes of data to .MPQ archive\n"
           "    -q            quiet mode\n"
           "    -r[+|-]       store specified pathnames [default = off]\n"
           "    -R            always recurse subdirectories\n"
           "    -s<file>      sign .MPQ archive using key in <file>\n"
           "    -t            perform compacting (removes free space in the archive)\n"
           "    -x[+|-]       build file attributes into .MPQ archive [default = on]\n\n"
           "Not in the original:\n"
           "    -D            mark files as deleted, also from the archives this one patches\n"
           "    -T            list the files in the archive\n"
           "    -X<dir>       extract files from the archive to <dir>; without filespecs, all\n");
}

// ---- Options

static int32_t STORMAPI fix_compression(_CMDPARAMS* params, const char* argument) {
    fflags_set(argument, MPQ_FILE_COMPRESSED);
    return 1;
}

static int32_t STORMAPI fix_encryption(_CMDPARAMS* params, const char* argument) {
    fflags_set(argument, MPQ_FILE_ENCRYPTED);
    return 1;
}

static int32_t STORMAPI fix_timestamp(_CMDPARAMS* params, const char* argument) {
    gdwAttribFlags = *argument == '-' ? gdwAttribFlags & ~MPQ_ATTRIBUTE_TIME : gdwAttribFlags | MPQ_ATTRIBUTE_TIME;
    return 1;
}

static int32_t STORMAPI fix_freshen(_CMDPARAMS* params, const char* argument) {
    gbFreshenFiles = 1;
    gbUseArchiveTimestamp |= strchr(argument, 'f') != nullptr;
    gbUseArchiveChecksum |= strchr(argument, 'c') != nullptr;
    return 1;
}

static int32_t STORMAPI fix_extract(_CMDPARAMS* params, const char* argument) {
    gbExtractFiles = 1;
    return 1;
}

// Calls it for every line that is not empty. The lines are its to change.
void ProcessLines(const char* path, void (*callback)(char* line, uint32_t number)) {
    FILE* file = fopen(path, "r");

    if (!file) {
        Fatal("unable to open file %s\n", path);
    }

    char line[1024];

    for (uint32_t number = 1; fgets(line, sizeof(line), file); number++) {
        line[strcspn(line, "\r\n")] = '\0';

        if (line[0]) {
            callback(line, number);
        }
    }

    fclose(file);
}

// ---- The archive

static _HARCHIVE* gHandle;

static bool Freshen(const FILESPEC* file) {
    WIN32_FILE_ATTRIBUTE_DATA data;
    uint64_t time = 0;
    uint64_t archiveTime;
    uint32_t crc;

    if (GetFileAttributesExA(file->fullPath, GetFileExInfoStandard, &data)) {
        time = (static_cast<uint64_t>(data.ftLastWriteTime.dwHighDateTime) << 32) | data.ftLastWriteTime.dwLowDateTime;
    }

    if (gbUseArchiveTimestamp) {
        if (!MPQGetFileTime(gHandle, file->relPath, &archiveTime) || !archiveTime) {
            Error("Unable to use internal archive timestamp for file \"%s\"\n", file->relPath);
        } else if (time > archiveTime) {
            return true;
        } else if (!gbUseArchiveChecksum) {
            return false;
        }
    }

    if (gbUseArchiveChecksum) {
        uint32_t archiveCrc = MPQGetFileCrc(gHandle, file->relPath);

        // An empty file's is 0.
        if (archiveCrc || !MPQGetFileSize(gHandle, file->relPath)) {
            return !MPQCalcFileCrc(file->fullPath, &crc) || crc != archiveCrc;
        }

        Error("Unable to use internal archive CRC for file \"%s\"\n", file->relPath);
    }

    return time > sgArchiveTime;
}

static void AddFile(const FILESPEC* file) {
    uint32_t flags = fflags_get_method(file->relPath);
    MPQSetLocale(file->lcid);

    if (gbFreshenFiles && MPQFileExists(gHandle, file->relPath)) {
        if (!Freshen(file)) {
            return;
        }

        flags |= MPQ_FILE_REPLACE;
    } else if (gbAddFiles) {
        flags |= MPQ_FILE_REPLACE;
    }

    if (!gbQuiet) {
        printf("%s: %s%s%s\n", gbFreshenFiles ? "Freshening" : "Adding", file->relPath, (flags & MPQ_FILE_COMPRESSED) ? "" : " (not compressed)", (flags & MPQ_FILE_ENCRYPTED) ? " (encrypted)" : "");
    }

    bool success = MPQAddFile(gHandle, file->fullPath, file->relPath, flags);

    if (!success && GetLastError() == MPQ_ERROR_HASH_TABLE_FULL && MPQIncreaseMaxFiles(gHandle, 2 * MPQGetMaxFiles(gHandle))) {
        success = MPQAddFile(gHandle, file->fullPath, file->relPath, flags);
    }

    if (!success) {
        switch (GetLastError()) {
            case MPQ_ERROR_HASH_TABLE_FULL:
            case MPQ_ERROR_NO_LISTFILE:
                Error("Unable to add file \"%s\": Hash table is full!\n", file->relPath);
                break;
            case MPQ_ERROR_ALREADY_EXISTS:
                Error("Unable to add file \"%s\": Hash collision with existing file!\n", file->relPath);
                break;
            case MPQ_ERROR_TOO_BIG:
                Error("Unable to add file \"%s\": The archive would be over 4 GB!\n", file->relPath);
                break;
            default:
                Error("Unable to process file \"%s\"\n", file->relPath);
                break;
        }
    }
}

static void AddHardlink(char* line, uint32_t number) {
    char links[1026] = {};
    char* comma = strchr(line, ',');

    if (comma) {
        *comma = '\0';
        size_t length = strlen(line) + 1;
        memcpy(links, line, length);
        SStrCopy(links + length, comma + 1, sizeof(links) - length - 1);
    }

    if (!comma || !MPQHardlinkFiles(gHandle, links)) {
        fprintf(stderr, "hardlink err in line %u\n", number);
        sgErrors++;
    }
}

static void ListFile(const char* name, void* param) {
    uint64_t time;
    SYSTEMTIME date = {};
    MPQGetFileTime(gHandle, name, &time);
    FILETIME filetime = { static_cast<DWORD>(time), static_cast<DWORD>(time >> 32) };

    if (time) {
        FileTimeToSystemTime(&filetime, &date);
    }

    if (MPQIsDeleteMarker(gHandle, name)) {
        printf("%10s  %8s  %16s  %s\n", "deleted", "", "", name);
    } else {
        printf("%10u  %08X  %04u-%02u-%02u %02u:%02u  %s\n", MPQGetFileSize(gHandle, name), MPQGetFileCrc(gHandle, name), date.wYear, date.wMonth, date.wDay, date.wHour, date.wMinute, name);
    }
}

static void ExtractFile(const char* name, void* param) {
    if (MPQIsDeleteMarker(gHandle, name)) {
        return;
    }

    // An archive may come from anywhere: its names must not lead out of the directory.
    if (strchr(name, ':') || strstr(name, "..") || name[0] == '\\' || name[0] == '/') {
        Error("Not extracting \"%s\": not a relative path\n", name);
        return;
    }

    uint8_t* data;
    uint32_t size;

    if (!MPQReadFileToMemory(gHandle, name, &data, &size)) {
        Error("Unable to read file \"%s\"\n", name);
        return;
    }

    if (!gbQuiet) {
        printf("Extracting: %s\n", name);
    }

    if (!WriteWholeFile(std::filesystem::path(gszExtractDir) / name, data, size)) {
        Error("Unable to write file \"%s\"\n", name);
    }

    SMemFree(data, __FILE__, __LINE__, 0);
}

static _HARCHIVE* OpenArchive() {
    uint32_t flags;

    if (gbListArchive || gbExtractFiles) {
        flags = MPQ_OPEN_EXISTING | MPQ_READ_ONLY;
    } else if (gbDeleteFiles || gbCompactArchive && !sgFileList.Count()) {
        flags = MPQ_OPEN_EXISTING;
    } else if (gbAddFiles || gbFreshenFiles || gbDeleteMarkers || gszHardlinkFile[0] && !sgFileList.Count()) {
        flags = MPQ_OPEN_ALWAYS;
    } else {
        flags = MPQ_CREATE_ALWAYS;
    }

    if (gszPrependFile[0]) {
        if (!CopyFileA(gszPrependFile, gszArchiveName, FALSE)) {
            Fatal("Prepend file '%s' does not exist\n", gszPrependFile);
        }

        flags = MPQ_APPEND_TO_FILE;
    }

    WIN32_FILE_ATTRIBUTE_DATA data;

    if (GetFileAttributesExA(gszArchiveName, GetFileExInfoStandard, &data)) {
        sgArchiveTime = (static_cast<uint64_t>(data.ftLastWriteTime.dwHighDateTime) << 32) | data.ftLastWriteTime.dwLowDateTime;
    }

    // Room to spare: a full table is slow.
    uint32_t files = gdwInitialHashSize ? gdwInitialHashSize : sgFileList.Count() + sgFileList.Count() / 2;
    return MPQCreateArchive(gszArchiveName, flags | (gbListFile ? MPQ_MAINTAIN_LISTFILE : 0), files, gbAttribFile ? gdwAttribFlags : 0, gdwPaddingSize);
}

static void RegisterArguments() {
    uint32_t id = 1;
    // Archive first: it is the first argument without a dash.
    SCmdRegisterArgument(SCMD_TYPE_STRING | SCMD_ARG_REQUIRED, id++, nullptr, gszArchiveName, sizeof(gszArchiveName), 0, 0, nullptr);

    static const struct {
        const char* name;
        int32_t* variable;
    } s_switches[] = {
        { "?", &gbShowHelp },
        { "a", &gbAddFiles },
        { "d", &gbDeleteFiles },
        { "D", &gbDeleteMarkers },
        { "l", &gbListFile },
        { "q", &gbQuiet },
        { "r", &gbStorePaths },
        { "R", &gbRecurseAlways },
        { "t", &gbCompactArchive },
        { "T", &gbListArchive },
        { "x", &gbAttribFile },
    };

    for (const auto& entry : s_switches) {
        SCmdRegisterArgument(SCMD_TYPE_BOOL | SCMD_CASE_SENSITIVE, id++, entry.name, entry.variable, sizeof(int32_t), 1, 0xFFFFFFFF, nullptr);
    }

    static const struct {
        const char* name;
        uint32_t* variable;
    } s_numbers[] = {
        { "h", &gdwInitialHashSize },
        { "L", &gLcid },
        { "O", &gdwOptimization },
        { "P", &gdwPaddingSize },
    };

    for (const auto& entry : s_numbers) {
        SCmdRegisterArgument(SCMD_TYPE_NUMBER | SCMD_CASE_SENSITIVE, id++, entry.name, entry.variable, sizeof(uint32_t), 0, 0, nullptr);
    }

    static const struct {
        const char* name;
        char* variable;
        int32_t (STORMAPI* callback)(_CMDPARAMS*, const char*);
    } s_strings[] = {
        { "b", gszDummy, fix_timestamp },
        { "c", gszDummy, fix_compression },
        { "e", gszDummy, fix_encryption },
        { "f", gszDummy, fix_freshen },
        { "k", gszCustomRoot, nullptr },
        { "n", gszHardlinkFile, nullptr },
        { "o", gszOrderFile, nullptr },
        { "p", gszPrependFile, nullptr },
        { "s", gszKeyFile, nullptr },
        { "X", gszExtractDir, fix_extract },
    };

    for (const auto& entry : s_strings) {
        SCmdRegisterArgument(SCMD_TYPE_STRING | SCMD_CASE_SENSITIVE, id++, entry.name, entry.variable, 260, 0, 0, entry.callback);
    }
}

int main() {
    // Compressed already
    static const char* const s_extensions[] = { ".MPQ", ".SMK", ".BIK", ".AVI", ".GIF", ".JPG", ".MP3" };

    for (const char* extension : s_extensions) {
        *fflags_create_type(extension) = 0;
    }

    RegisterArguments();
    int32_t processed = SCmdProcessCommandLine(ProcessInputFilespec, nullptr);

    if (gbShowHelp || !processed || !gszArchiveName[0]) {
        Usage();
        return gbShowHelp ? 0 : 1;
    }

    if ((gbAddFiles || gbDeleteFiles || gbDeleteMarkers || gbFreshenFiles) && gszPrependFile[0]) {
        Fatal("Cannot specify both -%s and -prepend options\n", gbAddFiles ? "add" : gbFreshenFiles ? "freshen" : "delete");
    }

    if ((gbAddFiles || gbDeleteFiles || gbDeleteMarkers) && gbFreshenFiles) {
        Fatal("Cannot specify both -%s and -freshen options\n", gbAddFiles ? "add" : "delete");
    }

    if (!std::filesystem::path(gszArchiveName).has_extension()) {
        SStrPack(gszArchiveName, ".MPQ", sizeof(gszArchiveName));
    }

    if (gszOrderFile[0]) {
        OrderInputFiles(gszOrderFile);
    }

    if (!MPQSetOptimizationType(gdwOptimization)) {
        Fatal("Invalid argument: %s\n", "-O");
    }

    Key key;

    if (gszKeyFile[0] && (!key.Load(gszKeyFile) || key.m_privExponent.empty())) {
        Fatal("Signature file '%s' is not a private key\n", gszKeyFile);
    }

    gHandle = OpenArchive();

    if (!gHandle) {
        Fatal(std::filesystem::exists(gszArchiveName) || gbListArchive || gbExtractFiles || gbDeleteFiles || gbCompactArchive ? "Could not open archive \"%s\"\n" : "Could not create archive \"%s\"\n", gszArchiveName);
    }

    if (gdwInitialHashSize && !gbListArchive && !gbExtractFiles && !MPQIncreaseMaxFiles(gHandle, gdwInitialHashSize)) {
        Error("Failed to increase hash table size of %s: it has files without a name\n", gszArchiveName);
    }

    if (gbListArchive || gbExtractFiles) {
        void (*callback)(const char*, void*) = gbExtractFiles ? ExtractFile : ListFile;

        for (uint32_t i = 0; i < sgFileList.Count(); i++) {
            MPQSetLocale(sgFileList[i]->lcid);

            if (MPQFileExists(gHandle, sgFileList[i]->relPath)) {
                callback(sgFileList[i]->relPath, nullptr);
            } else {
                Error("Could not find file \"%s\"\n", sgFileList[i]->relPath);
            }
        }

        if (!sgFileList.Count()) {
            MPQEnumFiles(gHandle, callback, nullptr);
        }

        MPQCloseArchive(gHandle, nullptr);
        return sgErrors ? 1 : 0;
    }

    for (uint32_t i = 0; i < sgFileList.Count(); i++) {
        const FILESPEC* file = sgFileList[i];
        MPQSetLocale(file->lcid);

        if (gbDeleteFiles) {
            if (!MPQDeleteFile(gHandle, file->relPath)) {
                Error("Could not find file \"%s\"\n", file->relPath);
            }
        } else if (gbDeleteMarkers) {
            if (!MPQAddDeleteMarker(gHandle, file->relPath)) {
                Error("Unable to add file \"%s\": Hash table is full!\n", file->relPath);
            }
        } else {
            AddFile(file);
        }
    }

    MPQSetLocale(0);

    if (gszHardlinkFile[0]) {
        ProcessLines(gszHardlinkFile, AddHardlink);
    }

    if (gbCompactArchive && !MPQCompactArchive(gHandle)) {
        Error("Compacting %s failed\n", gszArchiveName);
    }

    if (!MPQCloseArchive(gHandle, gszKeyFile[0] ? gszKeyFile : nullptr)) {
        Error(GetLastError() == MPQ_ERROR_SIGNING ? "An error occurred while signing the archive %s\n" : "An error occurred closing the archive %s. Check that there is sufficient disk space and that the archive is writable.\n", gszArchiveName);
    }

    if (!gbQuiet) {
        printf("Output file: %s\n", gszArchiveName);
    }

    return sgErrors ? 1 : 0;
}
