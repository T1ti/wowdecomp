#ifndef TOOLS_MOPAQ_MOPAQ_MOPAQ_H
#define TOOLS_MOPAQ_MOPAQ_MOPAQ_H

#include <cstdint>
#include "Engine/Source/Storm/H/stpl.h"
#include "Tools/MoPaq/h/mpqapi.h"

struct FILESPEC {
    char fullPath[260];
    char relPath[260];
    uint32_t lcid;
};

// mopaq.cpp
extern char gszCustomRoot[260];
extern int32_t gbDeleteFiles;
extern int32_t gbDeleteMarkers;
extern int32_t gbExtractFiles;
extern int32_t gbListArchive;
extern int32_t gbRecurseAlways;
extern int32_t gbStorePaths;
extern uint32_t gLcid;
extern uint32_t gdwFileFlags;

[[noreturn]] void Fatal(const char* format, const char* argument);
void ProcessLines(const char* path, void (*callback)(char* line, uint32_t number));

// fflags.cpp
uint32_t* fflags_create_type(const char* extension);
uint32_t fflags_get_method(const char* path);
// argument: "+" or "-" (or nothing, for "+"), and the extension, if it is not for all files
void fflags_set(const char* argument, uint32_t flag);

// input.cpp
extern TSGrowableArray<FILESPEC*> sgFileList;

int32_t STORMAPI ProcessInputFilespec(const char* filespec);
void OrderInputFiles(const char* orderFile);

#endif
