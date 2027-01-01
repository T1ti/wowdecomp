#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <windows.h>
#include "Engine/Source/Storm/H/storm.h"

#if defined(WOWDECOMP_DEBUG_FEATURES)
// Debug feature: the log calls whose bodies the release client compiled out, in any configuration. The text goes to the
// debugger, and to a file when the environment variable below is set (port addition): "1" for Logs\debug.log, or a
// path. Nothing is formatted when neither listens, so a viewer that only captures debug output (no debugger) gets
// nothing; set the variable then.
static const char* const DEBUG_LOG_VARIABLE = "WOWDECOMP_DEBUGLOG";
static const char* const DEBUG_LOG_DEFAULT_PATH = "Logs\\debug.log";
static const uint32_t DEBUG_LOG_TEXT_BYTES = 1024;

static HANDLE DebugLogOpenFile() {
    char path[MAX_PATH];
    DWORD length = GetEnvironmentVariableA(DEBUG_LOG_VARIABLE, path, sizeof(path));

    if (!length || length >= sizeof(path)) {
        return INVALID_HANDLE_VALUE;
    }

    const char* filename = path;

    if (!strcmp(path, "1")) {
        CreateDirectoryA("Logs", nullptr);
        filename = DEBUG_LOG_DEFAULT_PATH;
    }

    // A new file each run. Every line is one append, so threads need no lock, and it is on disk if the game crashes.
    return CreateFileA(filename, FILE_APPEND_DATA, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
}

// Some of the client's texts have a '%' that is no conversion ("BNUI: Friend Removed: ID % not found"), which the C
// runtime answers by ending the process. Nothing formatted them in the release.
static void DebugLogBadFormat(const wchar_t* expression, const wchar_t* function, const wchar_t* file, unsigned int line, uintptr_t reserved) {
}

static void DebugLogV(const char* format, va_list args) {
    // The empty function of the release leaves the last error alone.
    DWORD lastError = GetLastError();

    static HANDLE file = DebugLogOpenFile();
    BOOL debugger = IsDebuggerPresent();

    if (debugger || file != INVALID_HANDLE_VALUE) {
        char buffer[DEBUG_LOG_TEXT_BYTES + 2];
        _invalid_parameter_handler previous = _set_thread_local_invalid_parameter_handler(DebugLogBadFormat);

        if (vsnprintf(buffer, DEBUG_LOG_TEXT_BYTES, format, args) < 0) {
            strncpy_s(buffer, DEBUG_LOG_TEXT_BYTES, format, _TRUNCATE);
        }

        _set_thread_local_invalid_parameter_handler(previous);
        size_t length = strlen(buffer);

        if (length == 0 || buffer[length - 1] != '\n') {
            buffer[length++] = '\n';
            buffer[length] = 0;
        }

        if (debugger) {
            OutputDebugStringA(buffer);
        }

        if (file != INVALID_HANDLE_VALUE) {
            DWORD written;
            WriteFile(file, buffer, static_cast<DWORD>(length), &written, nullptr);
        }
    }

    SetLastError(lastError);
}

void DebugLog(const char* format, ...) {
    va_list args;
    va_start(args, format);
    DebugLogV(format, args);
    va_end(args);
}

void DebugLog(int32_t target, const char* format, ...) {
    va_list args;
    va_start(args, format);
    DebugLogV(format, args);
    va_end(args);
}

void DebugLog(char* text) {
    DebugLog("%s", text);
}

void DebugValidate(const char* expression) {
    DebugLog("Validation failed: %s", expression);
}
#elif !defined(NDEBUG)
void DebugLog(const char* format, ...) {
    char buffer[1024];

    va_list args;
    va_start(args, format);
    vsnprintf(buffer, sizeof(buffer), format, args);
    va_end(args);

    OutputDebugStringA(buffer);

    size_t length = strlen(buffer);

    if (length == 0 || buffer[length - 1] != '\n') {
        OutputDebugStringA("\n");
    }
}

void DebugLog(int32_t target, const char* format, ...) {
    char buffer[1024];

    va_list args;
    va_start(args, format);
    vsnprintf(buffer, sizeof(buffer), format, args);
    va_end(args);

    DebugLog("%s", buffer);
}

void DebugValidate(const char* expression) {
    DebugLog("Validation failed: %s", expression);
}
#endif
