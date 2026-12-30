#include <cstdint>
#include "Engine/Source/Os/Path.h"
#include "Engine/Source/Storm/H/storm.h"

// VERIFY: 191ce23a manual
// OFFSET: 0x0086BC30
uint32_t OsPathGetRootChars(const char* path) {
    uint32_t length = SStrLen(path);

    if (length < 2) {
        return 0;
    }

    if (path[1] == ':') {
        return (path[2] == '\\') + 2;
    }

    if (path[0] != '\\' || path[1] != '\\') {
        return 0;
    }

    const char* p = path + 2;

    for (int32_t i = 2; i; i--) {
        if (p) {
            p = SStrChr(p, '\\') + 1;
        }
    }

    if (p) {
        return static_cast<uint32_t>(p - path);
    }

    return length;
}

// VERIFY: 1756afaa auto
// OFFSET: 0x0086BCA0
uint32_t GetExecutablePathUTF8(char* path, uint32_t size) {
    return GetModuleFileNameUTF8(nullptr, path, size);
}

// VERIFY: b2787fd1 auto
// OFFSET: 0x0086BCC0
char* IOsPathFindExtension(char* path, int32_t offset) {
    char* extension = nullptr;

    while (true) {
        switch (*path) {
            case '\0':
                return extension ? extension : path;

            case '.':
                extension = path + offset;
                path++;
                break;

            case '/':
            case '\\':
                extension = nullptr;
                path++;
                break;

            default:
                path++;
                break;
        }
    }
}

// VERIFY: 0e83d15a auto
// OFFSET: 0x0086BD60
char* OsPathFindExtensionWithoutDot(char* path) {
    return IOsPathFindExtension(path, 1);
}

// VERIFY: 57238f7e auto
// OFFSET: 0x0086BD80
void OsBuildFontFilePath(const char* fontName, char* path, uint32_t size) {
    SStrPrintf(path, size, "%s\\%s", "Fonts", fontName);
}

// VERIFY: 8de68232 manual
// OFFSET: 0x0086BE50
void OsPathStripFilename(char* path) {
    char* filename = path;

    for (char* p = path; *p; p++) {
        if (*p == '/' || *p == '\\') {
            filename = p + 1;
        }
    }

    if (filename != path) {
        char* root = path + OsPathGetRootChars(path);

        if (filename >= root) {
            *filename = '\0';
        } else {
            *root = '\0';
        }
    }
}

// VERIFY: 6ea4d387 auto
// OFFSET: 0x0086BEA0
void OsGetExePath(char* path, uint32_t size) {
    GetModuleFileNameUTF8(nullptr, path, size);
    OsPathStripFilename(path);
}

#if defined(WOWDECOMP_TOOL_FEATURES)
// From 0.5.3 (0x0045CD60-0x0045CF40). 0.5.3 only knows '\\'; '/' separates too here, as in 3.3.5's OsPathStripFilename.
static const char* const s_invalidFileNames[] = {
    "nul", "con", "prn", "aux", "com1", "com2", "com3", "com4", "com5", "com6", "com7",
    "com8", "com9", "lpt1", "lpt2", "lpt3", "lpt4", "lpt5", "lpt6", "lpt7", "lpt8", "lpt9",
};

static const char* FindFilename(const char* path) {
    const char* filename = path;

    for (const char* p = path; *p; p++) {
        if (*p == '/' || *p == '\\') {
            filename = p + 1;
        }
    }

    return filename;
}

static int32_t HasChars(const char* string, const char* chars) {
    for (; *string; string++) {
        if (SStrChr(chars, *string)) {
            return 1;
        }
    }

    return 0;
}

// "C:\\a\\b\\" and "C:\\a\\b" become "C:\\a\\".
void OsPathStripLastDir(char* path) {
    size_t length = SStrLen(path);

    if (length > OsPathGetRootChars(path)) {
        if (path[length - 1] == '\\' || path[length - 1] == '/') {
            path[length - 1] = '\0';
        }

        OsPathStripFilename(path);
    }
}

void OsPathGetFilename(const char* path, char* buffer, uint32_t size) {
    STORM_ASSERT(path && buffer && size);
    SStrCopy(buffer, FindFilename(path), size);
}

// The name of the directory that holds the file: "b" for "C:\\a\\b\\c.txt".
void OsPathGetLastDirectory(const char* string, char* buffer, uint32_t size) {
    STORM_ASSERT(string && buffer && size);

    char path[260];
    SStrCopy(path, string, sizeof(path));
    OsPathStripFilename(path);

    size_t length = SStrLen(path);

    if (length && (path[length - 1] == '\\' || path[length - 1] == '/')) {
        path[length - 1] = '\0';
    }

    SStrCopy(buffer, FindFilename(path), size);
}

int32_t OsPathIsRelative(const char* path) {
    return !OsPathGetRootChars(path);
}

// ':' counts as invalid: a path with a drive has invalid characters.
int32_t OsPathHasInvalidChars(const char* path) {
    return HasChars(path, "*/:><|&+^?\"");
}

int32_t OsFileNameHasInvalidChars(const char* fileName) {
    return HasChars(fileName, "\\*/:><|&+^?\"");
}

// Neither invalid characters nor the name of a DOS device, with or without an extension.
int32_t OsFileNameIsValid(const char* fileName) {
    if (OsFileNameHasInvalidChars(fileName)) {
        return 0;
    }

    char filenameNoExt[260];
    const char* extension = SStrChrR(fileName, '.');
    size_t size = extension ? extension - fileName + 1 : sizeof(filenameNoExt);
    SStrCopy(filenameNoExt, fileName, size < sizeof(filenameNoExt) ? size : sizeof(filenameNoExt));

    for (uint32_t i = 0; i < ARRSIZE(s_invalidFileNames); i++) {
        if (!SStrCmpI(s_invalidFileNames[i], filenameNoExt, STORM_MAX_STR)) {
            return 0;
        }
    }

    return 1;
}
#endif
