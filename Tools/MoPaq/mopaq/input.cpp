#include <cstring>
#include <windows.h>
#include "mopaq.h"
#include "Engine/Source/Storm/H/storm.h"

// The files of the command line

TSGrowableArray<FILESPEC*> sgFileList;

static void SetupFile(const char* relativePath, const char* fullPath) {
    FILESPEC* file = static_cast<FILESPEC*>(SMemAlloc(sizeof(FILESPEC), __FILE__, __LINE__, 0));

    if (gszCustomRoot[0]) {
        SStrPrintf(file->relPath, sizeof(file->relPath), "%s\\%s", gszCustomRoot, relativePath);
    } else {
        SStrCopy(file->relPath, relativePath, sizeof(file->relPath));
    }

    for (char* c = file->relPath; *c; c++) {
        *c = *c == '/' ? '\\' : *c;
    }

    SStrCopy(file->fullPath, fullPath, sizeof(file->fullPath));
    file->lcid = gLcid;

    if (sgFileList.Count() == sgFileList.m_alloc) {
        sgFileList.Reserve(sgFileList.Count() + 1024, 1);
    }

    *sgFileList.New() = file;
}

// base is what the names in the archive leave out of the path.
static bool ProcessDirectory(size_t base, const char* directory, const char* name) {
    char path[260];
    WIN32_FIND_DATAA data;
    bool found = false;
    SStrPrintf(path, sizeof(path), "%s%s", directory, name);
    HANDLE find = FindFirstFileA(path, &data);

    if (find != INVALID_HANDLE_VALUE) {
        do {
            if (!(data.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) {
                SStrPrintf(path, sizeof(path), "%s%s", directory, data.cFileName);
                SetupFile(path + base, path);
                found = true;
            }
        } while (FindNextFileA(find, &data));

        FindClose(find);
    }

    if (gbRecurseAlways) {
        SStrPrintf(path, sizeof(path), "%s*", directory);
        find = FindFirstFileA(path, &data);

        if (find != INVALID_HANDLE_VALUE) {
            do {
                if ((data.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) && strcmp(data.cFileName, ".") && strcmp(data.cFileName, "..")) {
                    SStrPrintf(path, sizeof(path), "%s%s\\", directory, data.cFileName);
                    found = ProcessDirectory(base, path, name) || found;
                }
            } while (FindNextFileA(find, &data));

            FindClose(find);
        }
    }

    return found;
}

int32_t STORMAPI ProcessInputFilespec(const char* filespec) {
    if (gbDeleteFiles || gbDeleteMarkers || gbExtractFiles || gbListArchive) {
        // Names in the archive
        SetupFile(filespec, filespec);
        return 1;
    }

    char directory[260];
    SStrCopy(directory, filespec, sizeof(directory));
    char* name = directory;

    for (char* c = directory; *c; c++) {
        *c = *c == '/' ? '\\' : *c;

        if (*c == '\\' || *c == ':') {
            name = c + 1;
        }
    }

    char spec[260];
    SStrCopy(spec, name, sizeof(spec));
    *name = '\0';

    if (!ProcessDirectory(gbStorePaths ? 0 : strlen(directory), directory, spec)) {
        Fatal("Unable to process '%s'\n", filespec);
    }

    return 1;
}

static uint32_t sgOrdered;

// The ones the order file has go first, in its order.
static void OrderFile(char* line, uint32_t number) {
    for (uint32_t i = sgOrdered; i < sgFileList.Count(); i++) {
        if (!SStrCmpI(sgFileList[i]->relPath, line, STORM_MAX_STR)) {
            FILESPEC* file = sgFileList[i];
            memmove(&sgFileList[sgOrdered + 1], &sgFileList[sgOrdered], sizeof(FILESPEC*) * (i - sgOrdered));
            sgFileList[sgOrdered++] = file;
            return;
        }
    }
}

void OrderInputFiles(const char* orderFile) {
    ProcessLines(orderFile, OrderFile);
}
