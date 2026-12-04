#include <windows.h>
#include <dbghelp.h>
#include <crtdbg.h>
#include <intrin.h>
#include <csignal>
#include <cstdlib>
#include <cstdio>
#include <cstring>

// Next to the executable: WowClient_crash.log, this run's log, and WowClient_crash.dmp, a dump of the first fatal
// error. The previous run's are kept as WowClient_crash.prev.log and .prev.dmp (a crash is often seen only after the
// next start).
static char s_logPath[MAX_PATH];
static char s_dumpPath[MAX_PATH];
static volatile LONG s_dumped;
static HANDLE s_console = INVALID_HANDLE_VALUE;
static HANDLE s_logFile = INVALID_HANDLE_VALUE;

static void LogLine(const char* text) {
    fputs(text, stderr);
    fflush(stderr);

    if (s_console != INVALID_HANDLE_VALUE) {
        DWORD written = 0;
        WriteFile(s_console, text, static_cast<DWORD>(strlen(text)), &written, nullptr);
    }

    if (s_logFile != INVALID_HANDLE_VALUE) {
        DWORD written = 0;
        WriteFile(s_logFile, text, static_cast<DWORD>(strlen(text)), &written, nullptr);
    }
}

static void ModuleOffset(void* address, char* out, size_t size) {
    HMODULE module = nullptr;
    char path[MAX_PATH] = "?";

    if (GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, static_cast<LPCSTR>(address), &module) && module) {
        GetModuleFileNameA(module, path, sizeof(path));
        const char* name = strrchr(path, '\\');
        _snprintf_s(out, size, _TRUNCATE, "%s+0x%llX", name ? name + 1 : path, static_cast<unsigned long long>(reinterpret_cast<char*>(address) - reinterpret_cast<char*>(module)));
    } else {
        _snprintf_s(out, size, _TRUNCATE, "%p", address);
    }
}

static void LogStack(CONTEXT* context) {
#if defined(_M_X64)
    HANDLE process = GetCurrentProcess();
    SymSetOptions(SYMOPT_UNDNAME | SYMOPT_DEFERRED_LOADS | SYMOPT_LOAD_LINES);
    SymInitialize(process, nullptr, TRUE);

    CONTEXT frame = *context;

    for (int depth = 0; depth < 24 && frame.Rip; depth++) {
        char where[MAX_PATH + 32];
        ModuleOffset(reinterpret_cast<void*>(frame.Rip), where, sizeof(where));

        char buffer[sizeof(SYMBOL_INFO) + 256] = {};
        SYMBOL_INFO* symbol = reinterpret_cast<SYMBOL_INFO*>(buffer);
        symbol->SizeOfStruct = sizeof(SYMBOL_INFO);
        symbol->MaxNameLen = 255;
        DWORD64 displacement = 0;

        IMAGEHLP_LINE64 source = {};
        source.SizeOfStruct = sizeof(source);
        DWORD lineDisplacement = 0;

        char line[1024];

        if (SymFromAddr(process, frame.Rip, &displacement, symbol)) {
            if (SymGetLineFromAddr64(process, frame.Rip, &lineDisplacement, &source)) {
                _snprintf_s(line, sizeof(line), _TRUNCATE, "  #%02d %s %s+0x%llX (%s:%lu)\n", depth, where, symbol->Name, static_cast<unsigned long long>(displacement), source.FileName, source.LineNumber);
            } else {
                _snprintf_s(line, sizeof(line), _TRUNCATE, "  #%02d %s %s+0x%llX\n", depth, where, symbol->Name, static_cast<unsigned long long>(displacement));
            }
        } else {
            _snprintf_s(line, sizeof(line), _TRUNCATE, "  #%02d %s\n", depth, where);
        }

        LogLine(line);

        DWORD64 imageBase = 0;
        PRUNTIME_FUNCTION function = RtlLookupFunctionEntry(frame.Rip, &imageBase, nullptr);

        if (!function) {
            frame.Rip = *reinterpret_cast<DWORD64*>(frame.Rsp);
            frame.Rsp += 8;
            continue;
        }

        void* handlerData = nullptr;
        DWORD64 establisher = 0;
        RtlVirtualUnwind(UNW_FLAG_NHANDLER, imageBase, frame.Rip, function, &frame, &handlerData, &establisher, nullptr);
    }
#endif
}

// A dump of the process, once per run, written from the failing thread itself: the engine's own dump (LogMiniDump)
// is written from a new thread, which does not run once the process is exiting (a failure in a DLL's unloading).
static void WriteDump(EXCEPTION_POINTERS* info, const char* reason) {
    if (InterlockedExchange(&s_dumped, 1)) {
        return;
    }

    HANDLE file = CreateFileA(s_dumpPath, GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file == INVALID_HANDLE_VALUE) {
        LogLine("DUMP failed: cannot create the file\n");
        return;
    }

    MINIDUMP_EXCEPTION_INFORMATION exception = {};
    exception.ThreadId = GetCurrentThreadId();
    exception.ExceptionPointers = info;
    exception.ClientPointers = FALSE;

    const MINIDUMP_TYPE type = static_cast<MINIDUMP_TYPE>(MiniDumpWithDataSegs | MiniDumpWithHandleData | MiniDumpWithThreadInfo | MiniDumpWithUnloadedModules
        | MiniDumpWithIndirectlyReferencedMemory | MiniDumpWithFullMemoryInfo | MiniDumpWithProcessThreadData);
    const BOOL written = MiniDumpWriteDump(GetCurrentProcess(), GetCurrentProcessId(), file, type, info ? &exception : nullptr, nullptr, nullptr);
    CloseHandle(file);

    char line[MAX_PATH + 64];
    _snprintf_s(line, sizeof(line), _TRUNCATE, written ? "DUMP (%s) written to %s\n" : "DUMP (%s) failed (%s)\n", reason, s_dumpPath);
    LogLine(line);
}

// The type of a thrown C++ object (MSVC's exception 0xE06D7363), from its throw information, decorated (".?AV...").
static void CppExceptionType(const EXCEPTION_RECORD* record, char* out, size_t size) {
    _snprintf_s(out, size, _TRUNCATE, "?");

    __try {
        if (record->NumberParameters < 4) {
            return;
        }

        const char* base = reinterpret_cast<const char*>(record->ExceptionInformation[3]);
        const int* throwInfo = reinterpret_cast<const int*>(record->ExceptionInformation[2]);
        const int* catchableTypes = reinterpret_cast<const int*>(base + throwInfo[3]);
        const int* catchableType = reinterpret_cast<const int*>(base + catchableTypes[1]);
        const char* typeDescriptor = base + catchableType[1];
        _snprintf_s(out, size, _TRUNCATE, "%s", typeDescriptor + 2 * sizeof(void*));
    } __except (EXCEPTION_EXECUTE_HANDLER) {
    }
}

// Abort (std::terminate, an exception thrown out of a destructor or a DLL's unloading, a failed CRT check): what led
// to it, then a dump. A library can put its own handler in place of this one (the MySQL client's ends in a breakpoint,
// which FirstChanceHandler takes).
static void OnAbort(int signal) {
    LogLine("ABORT\n");

    CONTEXT context;
    RtlCaptureContext(&context);
    LogStack(&context);

    EXCEPTION_RECORD record = {};
    record.ExceptionCode = STATUS_FATAL_APP_EXIT;
#if defined(_M_X64)
    record.ExceptionAddress = reinterpret_cast<void*>(context.Rip);
#else
    record.ExceptionAddress = reinterpret_cast<void*>(context.Eip);
#endif
    EXCEPTION_POINTERS pointers = { &record, &context };
    WriteDump(&pointers, "abort");
}

static LONG CALLBACK FirstChanceHandler(EXCEPTION_POINTERS* info) {
    DWORD code = info->ExceptionRecord->ExceptionCode;

    // C++ exceptions, caught or not, with where they were thrown: the first few of a run.
    static volatile LONG s_cppLogged;

    if (code == 0xE06D7363 && InterlockedIncrement(&s_cppLogged) <= 16) {
        char type[256];
        CppExceptionType(info->ExceptionRecord, type, sizeof(type));

        char line[512];
        _snprintf_s(line, sizeof(line), _TRUNCATE, "C++ EXCEPTION %s (thread %lu)\n", type, GetCurrentThreadId());
        LogLine(line);
        LogStack(info->ContextRecord);
    }

    // A breakpoint with no debugger to take it is a fatal one (a debug break, an abort handler's).
    const bool fatalBreakpoint = code == EXCEPTION_BREAKPOINT && !IsDebuggerPresent();

    if (code == EXCEPTION_ACCESS_VIOLATION || code == EXCEPTION_ILLEGAL_INSTRUCTION || code == EXCEPTION_INT_DIVIDE_BY_ZERO || code == EXCEPTION_STACK_OVERFLOW || code == EXCEPTION_PRIV_INSTRUCTION
        || fatalBreakpoint) {
        char where[MAX_PATH + 32];
        ModuleOffset(info->ExceptionRecord->ExceptionAddress, where, sizeof(where));

        char line[1024];

        if (code == EXCEPTION_ACCESS_VIOLATION && info->ExceptionRecord->NumberParameters >= 2) {
            _snprintf_s(line, sizeof(line), _TRUNCATE, "CRASH 0x%08lX at %s (%s 0x%llX)\n", code, where, info->ExceptionRecord->ExceptionInformation[0] ? "write" : "read", static_cast<unsigned long long>(info->ExceptionRecord->ExceptionInformation[1]));
        } else {
            _snprintf_s(line, sizeof(line), _TRUNCATE, "CRASH 0x%08lX at %s\n", code, where);
        }

        LogLine(line);
        LogStack(info->ContextRecord);
        WriteDump(info, "crash");
    }

    return EXCEPTION_CONTINUE_SEARCH;
}

static int CrtReportHook(int type, char* message, int* returnValue) {
    char line[4096];
    _snprintf_s(line, sizeof(line), _TRUNCATE, "CRTREPORT %s: %s%s", type == _CRT_ASSERT ? "assert" : type == _CRT_ERROR ? "error" : "warning", message ? message : "", message && strchr(message, '\n') ? "" : "\n");
    LogLine(line);

    if (type != _CRT_WARN) {
        CONTEXT context;
        RtlCaptureContext(&context);
        LogStack(&context);
        ExitProcess(0x5718);
    }

    *returnValue = 0;
    return TRUE;
}

// The program's main windows: visible, top-level and owned by no other window (the editor's tool windows are owned by
// its frame), the console left out.
static BOOL CALLBACK PostCloseToMainWindow(HWND window, LPARAM param) {
    DWORD processId = 0;
    GetWindowThreadProcessId(window, &processId);

    if (processId == GetCurrentProcessId() && window != GetConsoleWindow() && IsWindowVisible(window) && !GetWindow(window, GW_OWNER)) {
        PostMessageA(window, WM_CLOSE, 0, 0);
    }

    return TRUE;
}

// The console is a log, not the program's window: Ctrl+C and Ctrl+Break in it do nothing. By default they, and closing
// the console, end the process from the console's thread (ExitProcess) while the program runs on, unloading MFC under
// the editor's windows (it throws, and the process aborts) and dropping its unsaved edits. Closing the console (its
// close button is removed, but it can still be closed from the taskbar) closes the main window instead, as its own
// close button would; Windows ends the process anyway if it is still running a few seconds later.
static BOOL WINAPI ConsoleCtrlHandler(DWORD type) {
    char line[64];
    _snprintf_s(line, sizeof(line), _TRUNCATE, "CONSOLE event %lu (0 Ctrl+C, 1 Ctrl+Break, 2 close)\n", type);
    LogLine(line);

    if (type == CTRL_C_EVENT || type == CTRL_BREAK_EVENT) {
        return TRUE;
    }

    if (type == CTRL_CLOSE_EVENT) {
        EnumWindows(PostCloseToMainWindow, 0);

        // Returning would end the process here: the main thread closes and exits it.
        Sleep(INFINITE);
    }

    return FALSE;
}

static BOOL CALLBACK FindMainWindow(HWND window, LPARAM param) {
    DWORD processId = 0;
    GetWindowThreadProcessId(window, &processId);

    if (processId == GetCurrentProcessId() && window != GetConsoleWindow() && IsWindowVisible(window) && !GetWindow(window, GW_OWNER)) {
        *reinterpret_cast<bool*>(param) = true;
        return FALSE;
    }

    return TRUE;
}

// A program that closed its main window but does not exit: once the window has been gone for 10 seconds, a dump of
// every thread, which shows what the exit waits on (left running, the console is often closed then, see
// ConsoleCtrlHandler).
static DWORD WINAPI ExitWatchdog(void* param) {
    bool hadWindow = false;
    DWORD goneSince = 0;

    for (;;) {
        Sleep(1000);

        bool hasWindow = false;
        EnumWindows(FindMainWindow, reinterpret_cast<LPARAM>(&hasWindow));

        if (hasWindow) {
            hadWindow = true;
            goneSince = 0;
            continue;
        }

        if (!hadWindow) {
            continue;
        }

        if (!goneSince) {
            goneSince = GetTickCount();
        } else if (GetTickCount() - goneSince >= 10000) {
            LogLine("HANG: the main window closed 10 seconds ago and the process still runs\n");
            WriteDump(nullptr, "exit hang");
            return 0;
        }
    }
}

static struct CrashLogInit {
    CrashLogInit() {
        GetModuleFileNameA(nullptr, s_logPath, sizeof(s_logPath));
        char* slash = strrchr(s_logPath, '\\');

        char prevLog[MAX_PATH];
        char prevDump[MAX_PATH];
        strcpy_s(s_dumpPath, s_logPath);
        strcpy_s(prevLog, s_logPath);
        strcpy_s(prevDump, s_logPath);

        if (slash) {
            const size_t offset = slash + 1 - s_logPath;
            strcpy_s(s_logPath + offset, sizeof(s_logPath) - offset, "WowClient_crash.log");
            strcpy_s(s_dumpPath + offset, sizeof(s_dumpPath) - offset, "WowClient_crash.dmp");
            strcpy_s(prevLog + offset, sizeof(prevLog) - offset, "WowClient_crash.prev.log");
            strcpy_s(prevDump + offset, sizeof(prevDump) - offset, "WowClient_crash.prev.dmp");
        }

        // The previous run's, kept; its dump only with its log, so the two stay a pair.
        if (GetFileAttributesA(s_logPath) != INVALID_FILE_ATTRIBUTES) {
            MoveFileExA(s_logPath, prevLog, MOVEFILE_REPLACE_EXISTING);
            DeleteFileA(prevDump);
            MoveFileExA(s_dumpPath, prevDump, MOVEFILE_REPLACE_EXISTING);
        }

        s_logFile = CreateFileA(s_logPath, FILE_APPEND_DATA, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);

        SYSTEMTIME time;
        GetLocalTime(&time);
        char header[MAX_PATH + 96];
        _snprintf_s(header, sizeof(header), _TRUNCATE, "START %04u-%02u-%02u %02u:%02u:%02u pid %lu\n", time.wYear, time.wMonth, time.wDay, time.wHour, time.wMinute, time.wSecond, GetCurrentProcessId());

        if (AllocConsole()) {
            SetConsoleTitleA("WowClient");
            s_console = CreateFileA("CONOUT$", GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING, 0, nullptr);
            SetConsoleCtrlHandler(ConsoleCtrlHandler, TRUE);

            if (HMENU menu = GetSystemMenu(GetConsoleWindow(), FALSE)) {
                DeleteMenu(menu, SC_CLOSE, MF_BYCOMMAND);
            }
        }

        LogLine(header);
        AddVectoredExceptionHandler(1, FirstChanceHandler);
        signal(SIGABRT, OnAbort);

        if (HANDLE watchdog = CreateThread(nullptr, 0, ExitWatchdog, nullptr, 0, nullptr)) {
            CloseHandle(watchdog);
        }
        _CrtSetReportHook(CrtReportHook);
        _set_abort_behavior(0, _WRITE_ABORT_MSG | _CALL_REPORTFAULT);
        SetErrorMode(SEM_FAILCRITICALERRORS | SEM_NOGPFAULTERRORBOX);
    }
} s_crashLogInit;
