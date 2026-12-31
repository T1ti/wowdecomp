#if defined(WOWDECOMP_ARCH_32)

#include <cstdarg>
#include <cstdint>
#include <cstring>
#include <windows.h>
#include "Engine/Source/Storm/Source/SLog.h"
#include "Engine/Source/Storm/Source/SOption.h"
#include "Engine/Source/Storm/H/storm.h"

// STATIC: 0x00CB7220
static int32_t s_logsysteminit;

// STATIC: 0x00CB7224
static uintptr_t s_sequence;

// STATIC: 0x00CB7228
static char s_defaultdir[MAX_PATH];

// STATIC: 0x00CB732C
static CRITICAL_SECTION s_defaultdir_critsect;

// STATIC: 0x00CB7344
static _LOG* s_loghead[4];

// STATIC: 0x00CB7358
static CRITICAL_SECTION s_critsect[4];

// VERIFY: a1f6ce62 manual
// OFFSET: 0x007750D0
static uint32_t PathGetRootChars(const char* path) {
    if (*path == '/') {
        return 1;
    }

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

    const char* curr = path + 2;

    for (int32_t i = 0; i < 2; i++) {
        if (curr) {
            curr = SStrChr(curr, '\\') + 1;
        }
    }

    return curr ? static_cast<uint32_t>(curr - path) : length;
}

// VERIFY: d1f3e43a auto
// OFFSET: 0x00775140
static void FlushLog(_LOG* logptr) {
    if (logptr->bufferused) {
        STORM_ASSERT(logptr->file != INVALID_HANDLE_VALUE);

        DWORD byteswritten;
        WriteFile(logptr->file, logptr->buffer, logptr->bufferused, &byteswritten, nullptr);
        FlushFileBuffers(logptr->file);
        logptr->bufferused = 0;
        logptr->pendpoint = 0;
    }
}

// VERIFY: e67c3745 manual
// OFFSET: 0x00775190
static _LOG* LockLog(HSLOG log, HLOCKEDLOG* lockedhandle, int32_t createifnecessary) {
    if (!log) {
        *lockedhandle = reinterpret_cast<HLOCKEDLOG>(-1);
        return nullptr;
    }

    uintptr_t index = reinterpret_cast<uintptr_t>(log) & 3;
    EnterCriticalSection(&s_critsect[index]);
    *lockedhandle = reinterpret_cast<HLOCKEDLOG>(index);

    _LOG** prevptr = &s_loghead[index];

    for (_LOG* logptr = s_loghead[index]; logptr; logptr = logptr->next) {
        if (logptr->log == log) {
            return logptr;
        }

        prevptr = &logptr->next;
    }

    if (!createifnecessary) {
        LeaveCriticalSection(&s_critsect[index]);
        *lockedhandle = reinterpret_cast<HLOCKEDLOG>(-1);
        return nullptr;
    }

    _LOG* logptr = static_cast<_LOG*>(VirtualAlloc(nullptr, sizeof(_LOG), MEM_COMMIT, PAGE_READWRITE));
    *prevptr = logptr;

    if (!logptr) {
        LeaveCriticalSection(&s_critsect[index]);
        *lockedhandle = reinterpret_cast<HLOCKEDLOG>(-1);
        return nullptr;
    }

    logptr->log = log;
    logptr->next = nullptr;
    logptr->filename[0] = 0;
    logptr->file = INVALID_HANDLE_VALUE;
    logptr->bufferused = 0;
    logptr->pendpoint = 0;

    return logptr;
}

// VERIFY: d3609405 manual
// OFFSET: 0x00775250
static void OutputIndent(_LOG* logptr) {
    int32_t indent = logptr->indent;

    if (indent > 0) {
        if (indent >= 128) {
            indent = 128;
        }

        memset(&logptr->buffer[logptr->bufferused], ' ', indent);
        logptr->buffer[logptr->bufferused + indent] = 0;
        logptr->bufferused += indent;
    }
}

// INLINED: [0x00775B2B->0x00775B54]
static void OutputReturn(_LOG* logptr) {
    strcpy(&logptr->buffer[logptr->bufferused], "\r\n");
    logptr->bufferused += 2;
}

// VERIFY: 75bf51f4 auto
// OFFSET: 0x007752A0
static void OutputTime(_LOG* logptr, int32_t show) {
    // STATIC: 0x00CB7400
    static uint32_t lasttime;
    // STATIC: 0x00CB73C0
    static char timestr[64];
    // STATIC: 0x00CB73B8
    static uint32_t timestrlen;

    if (!logptr->timeStamp) {
        return;
    }

    DWORD time = GetTickCount();

    if (time != lasttime) {
        lasttime = time;

        SYSTEMTIME systime;
        GetLocalTime(&systime);
        wsprintfA(timestr, "%u/%u %02u:%02u:%02u.%03u  ", systime.wMonth, systime.wDay, systime.wHour, systime.wMinute, systime.wSecond, systime.wMilliseconds);
        timestrlen = SStrLen(timestr);
    }

    if (show) {
        memcpy(&logptr->buffer[logptr->bufferused], timestr, timestrlen + 1);
    } else {
        memset(&logptr->buffer[logptr->bufferused], ' ', timestrlen);
        logptr->buffer[logptr->bufferused + timestrlen] = 0;
    }

    logptr->bufferused += timestrlen;
}

// VERIFY: e3eed43b manual
// OFFSET: 0x00775380
static void UnlockDeleteLog(_LOG* logptr, HLOCKEDLOG lockedhandle) {
    uintptr_t index = reinterpret_cast<uintptr_t>(lockedhandle);
    _LOG** prevptr = &s_loghead[index];

    for (_LOG* curr = s_loghead[index]; curr; curr = curr->next) {
        if (curr == logptr) {
            *prevptr = curr->next;
            VirtualFree(curr, 0, MEM_RELEASE);
            break;
        }

        prevptr = &curr->next;
    }

    LeaveCriticalSection(&s_critsect[index]);
}

// INLINED
static void UnlockLog(HLOCKEDLOG lockedhandle) {
    LeaveCriticalSection(&s_critsect[reinterpret_cast<uintptr_t>(lockedhandle)]);
}

// VERIFY: b723691e auto
// OFFSET: 0x007753E0
static const char* PrependDefaultDir(char* newfilename, uint32_t newfilenamesize, const char* filename) {
    if (!filename || !*filename || filename[1] == ':' || SStrChr(filename, '\\')) {
        return filename;
    }

    EnterCriticalSection(&s_defaultdir_critsect);

    if (s_defaultdir[0]) {
        size_t chars = SStrCopy(newfilename, s_defaultdir, newfilenamesize);
        SStrCopy(&newfilename[chars], filename, newfilenamesize - chars);
    } else {
        GetModuleFileNameA(GetModuleHandleA(nullptr), newfilename, newfilenamesize);

        char* slash = SStrChrR(newfilename, '\\');

        if (slash) {
            *slash = 0;
        }

        SStrPack(newfilename, "\\", newfilenamesize);
        SStrPack(newfilename, filename, newfilenamesize);
    }

    LeaveCriticalSection(&s_defaultdir_critsect);

    return newfilename;
}

// VERIFY: 32cafee2 auto
// OFFSET: 0x007754A0
void STORMAPI SLogClose(HSLOG log) {
    if (!s_logsysteminit) {
        return;
    }

    HLOCKEDLOG lockedhandle;
    _LOG* logptr = LockLog(log, &lockedhandle, 0);

    if (!logptr) {
        return;
    }

    if (logptr->file != INVALID_HANDLE_VALUE) {
        FlushLog(logptr);
        CloseHandle(logptr->file);
    }

    UnlockDeleteLog(logptr, lockedhandle);
}

// VERIFY: 919c6525 auto
// OFFSET: 0x00775500
void STORMAPI SLogFlush(HSLOG log) {
    HLOCKEDLOG lockedhandle;
    _LOG* logptr = LockLog(log, &lockedhandle, 0);

    if (logptr) {
        if (logptr->file != INVALID_HANDLE_VALUE) {
            FlushLog(logptr);
        }

        UnlockLog(lockedhandle);
    }
}

// VERIFY: d043ba56 manual
// OFFSET: 0x00775550
void STORMAPI SLogFlushAll() {
    for (int32_t i = 0; i < 4; i++) {
        EnterCriticalSection(&s_critsect[i]);

        for (_LOG* logptr = s_loghead[i]; logptr; logptr = logptr->next) {
            if (logptr->file != INVALID_HANDLE_VALUE) {
                FlushLog(logptr);
            }
        }

        LeaveCriticalSection(&s_critsect[i]);
    }
}

// VERIFY: 96e44ff5 manual
// OFFSET: 0x007755F0
void STORMAPI SLogInitialize() {
    if (s_logsysteminit) {
        return;
    }

    for (int32_t i = 0; i < 4; i++) {
        InitializeCriticalSection(&s_critsect[i]);
    }

    InitializeCriticalSection(&s_defaultdir_critsect);
    s_logsysteminit = 1;
}

// INLINED: [0x0077565E->0x007756AA]
static void PathStripFilename(char* path) {
    char* backslash = SStrChrR(path, '\\');
    char* slash = SStrChrR(path, '/');
    char* last = backslash > slash ? backslash : slash;

    if (last) {
        char* root = &path[PathGetRootChars(path)];

        if (last >= root) {
            last[1] = 0;
        } else {
            *root = 0;
        }
    }
}

// INLINED: [0x007756BC->0x007756E5]
static void PathConvertSlashes(char* path) {
    for (char* curr = SStrChr(path, '/'); curr; curr = SStrChr(curr + 1, '/')) {
        *curr = '\\';
    }
}

// VERIFY: e029d791 manual
// OFFSET: 0x00775630
static int32_t CreateFileDirectory(const char* path) {
    if (!path) {
        SErrSetLastError(ERROR_INVALID_PARAMETER);
        return 0;
    }

    char buffer[MAX_PATH];
    SStrCopy(buffer, path, sizeof(buffer));
    PathStripFilename(buffer);

    char* dirs = &buffer[PathGetRootChars(buffer)];
    PathConvertSlashes(dirs);

    for (char* curr = SStrChr(dirs, '\\'); curr; curr = SStrChr(curr + 1, '\\')) {
        *curr = 0;
        CreateDirectoryA(buffer, nullptr);
        *curr = '\\';
    }

    return CreateDirectoryA(buffer, nullptr);
}

// VERIFY: 803fd35b manual
// OFFSET: 0x00775740
static int32_t OpenLogFile(const char* filename, void** file, uint32_t flags) {
    if (!filename || !*filename) {
        *file = INVALID_HANDLE_VALUE;
        return 0;
    }

    char newfilename[MAX_PATH];
    const char* path = PrependDefaultDir(newfilename, sizeof(newfilename), filename);
    int32_t append = (flags & SLOG_FLAG_APPEND) != 0;
    CreateFileDirectory(path);

    *file = CreateFileA(path, GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, append ? OPEN_ALWAYS : CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    int32_t result = *file != INVALID_HANDLE_VALUE;

    if (result && append) {
        SetFilePointer(*file, 0, nullptr, FILE_END);
    }

    return result;
}

// VERIFY: 73b1be42 auto
// OFFSET: 0x007757E0
int32_t STORMAPI SLogCreate(const char* filename, uint32_t flags, HSLOG* log) {
    if (!filename || !*filename || !log) {
        SErrSetLastError(ERROR_INVALID_PARAMETER);
        return 0;
    }

    *log = nullptr;

    if (flags & SLOG_FLAG_NOFILE) {
        filename = "";
        flags &= ~SLOG_FLAG_OPENFILE;
    }

    void* file = INVALID_HANDLE_VALUE;

    if ((flags & SLOG_FLAG_OPENFILE) && !OpenLogFile(filename, &file, flags)) {
        return 0;
    }

    *log = reinterpret_cast<HSLOG>(++s_sequence);

    HLOCKEDLOG lockedhandle;
    _LOG* logptr = LockLog(*log, &lockedhandle, 1);

    if (!logptr) {
        *log = nullptr;
        return 0;
    }

    logptr->file = file;
    SStrCopy(logptr->filename, filename, sizeof(logptr->filename));
    logptr->flags = flags;
    logptr->timeStamp = 1;
    logptr->indent = 0;
    UnlockLog(lockedhandle);

    return 1;
}

// VERIFY: f5a9b1b2 manual
// OFFSET: 0x007758E0
void STORMAPI SLogDestroy() {
    SLogFlushAll();

    for (int32_t i = 0; i < 4; i++) {
        EnterCriticalSection(&s_critsect[i]);

        while (s_loghead[i]) {
            char filename[MAX_PATH];
            SStrCopy(filename, s_loghead[i]->filename, STORM_MAX_STR);
            SLogClose(s_loghead[i]->log);
            SErrReportNamedResourceLeak("HSLOG", filename);
        }

        LeaveCriticalSection(&s_critsect[i]);
    }

    s_logsysteminit = 0;

    for (int32_t i = 0; i < 4; i++) {
        DeleteCriticalSection(&s_critsect[i]);
    }

    DeleteCriticalSection(&s_defaultdir_critsect);
}

// INLINED: [0x00775AB0->0x00775ADE]
static int32_t PrepareLog(_LOG* logptr) {
    if (logptr->file != INVALID_HANDLE_VALUE) {
        return 1;
    }

    if (OpenLogFile(logptr->filename, &logptr->file, logptr->flags)) {
        return 1;
    }

    logptr->filename[0] = 0;
    return 0;
}

// VERIFY: 4df47df3 manual
// OFFSET: 0x00775A90
void STORMAPI SLogVWrite(HSLOG log, const char* format, va_list arglist) {
    HLOCKEDLOG lockedhandle;
    _LOG* logptr = LockLog(log, &lockedhandle, 0);

    if (!logptr) {
        return;
    }

    if (PrepareLog(logptr)) {
        OutputTime(logptr, 1);
        OutputIndent(logptr);
        SStrVPrintf(&logptr->buffer[logptr->bufferused], sizeof(logptr->buffer) - logptr->bufferused, format, arglist);
        logptr->bufferused += SStrLen(&logptr->buffer[logptr->bufferused]);
        OutputReturn(logptr);

        if (g_opt.echotooutputdebugstring) {
            OutputDebugStringA(&logptr->buffer[logptr->pendpoint]);
        }

        logptr->pendpoint = logptr->bufferused;

        if (logptr->bufferused >= SLOG_FLUSH_SIZE) {
            FlushLog(logptr);
        }
    }

    UnlockLog(lockedhandle);
}

// VERIFY: b1197dc5 auto
// OFFSET: 0x00775BB0
void SLogWrite(HSLOG log, const char* format, ...) {
    va_list arglist;
    va_start(arglist, format);
    SLogVWrite(log, format, arglist);
    va_end(arglist);
}

#if defined(WOWDECOMP_TOOL_FEATURES)
// From 0.5.3 (0x00642D50-0x006433E0).
static const uint32_t DUMP_LINE_BYTES = 8;
static const uint32_t DUMP_GROUP_BYTES = 4;
static const uint8_t ASCII_DEL = 0x7F;

void STORMAPI SLogDump(HSLOG log, const void* data, uint32_t bytes) {
    HLOCKEDLOG lockedhandle;
    _LOG* logptr = LockLog(log, &lockedhandle, 0);

    if (!logptr) {
        return;
    }

    if (PrepareLog(logptr)) {
        const uint8_t* curr = static_cast<const uint8_t*>(data);

        for (uint32_t line = 0; line < bytes; line += DUMP_LINE_BYTES) {
            char text[80];
            char* dest = text + wsprintfA(text, "%04x: ", line);

            for (uint32_t i = line; i < line + DUMP_LINE_BYTES; i++) {
                dest += i < bytes ? wsprintfA(dest, "%02x ", curr[i]) : wsprintfA(dest, "   ");

                if (i % DUMP_GROUP_BYTES == DUMP_GROUP_BYTES - 1) {
                    dest += wsprintfA(dest, "  ");
                }
            }

            for (uint32_t i = line; i < line + DUMP_LINE_BYTES; i++) {
                *dest++ = i >= bytes ? ' ' : curr[i] < ' ' || curr[i] == ASCII_DEL ? '.' : static_cast<char>(curr[i]);

                if (i % DUMP_LINE_BYTES == DUMP_GROUP_BYTES - 1) {
                    *dest++ = ' ';
                }
            }

            *dest = 0;

            // 0.5.3 only flushes after the last line, so a long dump ran past the buffer.
            if (logptr->bufferused >= SLOG_FLUSH_SIZE) {
                FlushLog(logptr);
            }

            OutputTime(logptr, 0);
            OutputIndent(logptr);
            logptr->bufferused += SStrCopy(&logptr->buffer[logptr->bufferused], text, sizeof(logptr->buffer) - logptr->bufferused);
            OutputReturn(logptr);
        }

        if (g_opt.echotooutputdebugstring && logptr->bufferused) {
            OutputDebugStringA(&logptr->buffer[logptr->pendpoint]);
        }

        logptr->pendpoint = logptr->bufferused;

        if (logptr->bufferused >= SLOG_FLUSH_SIZE) {
            FlushLog(logptr);
        }
    }

    UnlockLog(lockedhandle);
}

void STORMAPI SLogGetDefaultDirectory(char* dirname, uint32_t dirnamesize) {
    EnterCriticalSection(&s_defaultdir_critsect);
    SStrCopy(dirname, s_defaultdir, dirnamesize);
    LeaveCriticalSection(&s_defaultdir_critsect);
}

int32_t STORMAPI SLogIsInitialized() {
    return s_logsysteminit;
}

// Writes a line that the next pending line replaces; the last one stays.
void SLogPend(HSLOG log, const char* format, ...) {
    HLOCKEDLOG lockedhandle;
    _LOG* logptr = LockLog(log, &lockedhandle, 0);

    if (!logptr) {
        return;
    }

    if (PrepareLog(logptr)) {
        va_list arglist;
        va_start(arglist, format);
        logptr->bufferused = logptr->pendpoint;
        OutputTime(logptr, 1);
        OutputIndent(logptr);
        SStrVPrintf(&logptr->buffer[logptr->bufferused], sizeof(logptr->buffer) - logptr->bufferused, format, arglist);
        logptr->bufferused += SStrLen(&logptr->buffer[logptr->bufferused]);
        OutputReturn(logptr);
        va_end(arglist);
    }

    UnlockLog(lockedhandle);
}

int32_t STORMAPI SLogSetAbsIndent(HSLOG log, int32_t indent) {
    HLOCKEDLOG lockedhandle;
    _LOG* logptr = LockLog(log, &lockedhandle, 0);

    if (!logptr) {
        return 0;
    }

    int32_t oldIndent = logptr->indent;
    logptr->indent = indent;
    UnlockLog(lockedhandle);

    return oldIndent;
}

void STORMAPI SLogSetDefaultDirectory(const char* dirname) {
    EnterCriticalSection(&s_defaultdir_critsect);
    uint32_t length = static_cast<uint32_t>(SStrCopy(s_defaultdir, dirname, sizeof(s_defaultdir)));

    // 0.5.3 has no test for an empty name.
    if (length && length < sizeof(s_defaultdir) - 1 && s_defaultdir[length - 1] != '\\') {
        s_defaultdir[length] = '\\';
        s_defaultdir[length + 1] = 0;
    }

    LeaveCriticalSection(&s_defaultdir_critsect);
}

int32_t STORMAPI SLogSetIndent(HSLOG log, int32_t deltaIndent) {
    HLOCKEDLOG lockedhandle;
    _LOG* logptr = LockLog(log, &lockedhandle, 0);

    if (!logptr) {
        return 0;
    }

    int32_t oldIndent = logptr->indent;
    logptr->indent += deltaIndent;
    UnlockLog(lockedhandle);

    return oldIndent;
}

void STORMAPI SLogSetTimestamp(HSLOG log, int32_t timeStamp) {
    HLOCKEDLOG lockedhandle;
    _LOG* logptr = LockLog(log, &lockedhandle, 0);

    if (logptr) {
        logptr->timeStamp = timeStamp;
        UnlockLog(lockedhandle);
    }
}
#endif

#endif
