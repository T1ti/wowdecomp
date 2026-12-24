#include <cstring>
#include "mopaq.h"
#include "Engine/Source/Storm/H/storm.h"

// What -c and -e say, for all files and by extension

namespace {

struct FILEFLAGS {
    char extension[16];
    uint32_t flags;
};

}

static TSGrowableArray<FILEFLAGS> sgFileFlags;

static uint32_t* FindFileFlags(const char* extension) {
    for (uint32_t i = 0; i < sgFileFlags.Count(); i++) {
        if (!SStrCmpI(sgFileFlags[i].extension, extension, STORM_MAX_STR)) {
            return &sgFileFlags[i].flags;
        }
    }

    return nullptr;
}

uint32_t* fflags_create_type(const char* extension) {
    uint32_t* flags = FindFileFlags(extension);

    if (!flags) {
        FILEFLAGS* entry = sgFileFlags.New();
        SStrCopy(entry->extension, extension, sizeof(entry->extension));
        entry->flags = gdwFileFlags;
        flags = &entry->flags;
    }

    return flags;
}

uint32_t fflags_get_method(const char* path) {
    const char* extension = strrchr(path, '.');
    const uint32_t* flags = extension ? FindFileFlags(extension) : nullptr;
    return flags ? *flags : gdwFileFlags;
}

void fflags_set(const char* argument, uint32_t flag) {
    bool enable = *argument != '-';

    if (*argument == '-' || *argument == '+') {
        argument++;
    }

    if (*argument && *argument != '.') {
        Fatal("Invalid file extension '%s'\n", argument);
    }

    uint32_t* flags = *argument ? fflags_create_type(argument) : &gdwFileFlags;
    *flags = enable ? *flags | flag : *flags & ~flag;
}
