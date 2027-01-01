// Storm's freeze watchdog. The 3.3.5 event scheduler still calls it (SErrStartWatchdog(20, 1), then a ping each
// pass), but the Windows release compiled the bodies to nothing. Included by W32/SErr.cpp and W64/SErr.cpp, whose
// error log helpers the debug bodies use.

#if defined(WOWDECOMP_DEBUG_FEATURES)

#include "Engine/Source/Storm/Source/SThread.h"

// Debug feature: freeze watchdog state (0.5.3 names).
static uint32_t s_freezeperiod;
static uint32_t s_secondsfrozen;
static int32_t s_checkkeyboard;
static int32_t s_keysweredown;
static volatile int32_t s_watchdogrunning;
static HANDLE s_watchdogevent;
static HANDLE s_watchdogthread;
static volatile LONG s_pingcounter;

// Debug feature: writes an error log with the stack of every live Storm thread.
// 0.5.3 reference: LogThreads (called by WatchdogThreadProc 0x00638B80 and CheckKeyboard). 0.5.3 kept all threads
// suspended until the log was done. This port suspends each one only to take its context: walking a stack allocates,
// and would wait for ever on a suspended thread that holds the heap's lock. The stack of a thread that is not frozen
// may change meanwhile, and its lines be wrong.
static void LogThreads(const char* description, const char* suffix) {
    S_Thread::s_threadCrit.Enter();

    if (S_Thread::s_numthreads > 0) {
        HANDLE logfile = CreateErrorLog(suffix, description, nullptr);

        if (logfile != INVALID_HANDLE_VALUE) {
            LoadMachineStateSymbols();

            int32_t numthreads = S_Thread::s_numthreads;
            DWORD currentId = GetCurrentThreadId();
            char message[256];
            SStrPrintf(message, sizeof(message), "==============================================================================\n\nLogging %d threads\n\n", numthreads);
            WriteMessageToLog(logfile, message);

            int32_t logged = 0;

            for (int32_t i = 0; i < numthreads; i++) {
                HANDLE thread = S_Thread::s_threads[i].threadH;

                if (S_Thread::s_threads[i].threadId == currentId || SuspendThread(thread) == static_cast<DWORD>(-1)) {
                    continue;
                }

                CONTEXT context = {};
                context.ContextFlags = CONTEXT_FULL;
                BOOL haveContext = GetThreadContext(thread, &context);
                ResumeThread(thread);

                SStrPrintf(message, sizeof(message),
                    "==============================================================================\n"
                    "==============================================================================\n"
                    "\n"
                    "Logging thread %d of %d, thread id = 0x%08X, thread handle = 0x%08X\n"
                    "\n",
                    ++logged,
                    numthreads,
                    S_Thread::s_threads[i].threadId,
                    static_cast<uint32_t>(reinterpret_cast<uintptr_t>(thread)));
                WriteMessageToLog(logfile, message);

                if (haveContext) {
                    LogMachineState(LOG_OPTION_DEFAULT, WriteLine, logfile, 0, &context);
                }
            }

            UnloadMachineStateSymbols();
            CloseHandle(logfile);
        }
    }

    S_Thread::s_threadCrit.Leave();
}

// Debug feature: Ctrl-Alt-Shift-PageDown writes the thread log.
// 0.5.3 reference: CheckKeyboard.
static void CheckKeyboard() {
    int32_t modifiers = (GetAsyncKeyState(VK_CONTROL) & 0x8000) && (GetAsyncKeyState(VK_SHIFT) & 0x8000) && (GetAsyncKeyState(VK_MENU) & 0x8000);

    if (GetAsyncKeyState(VK_NEXT) & 0x8000) {
        if (modifiers && !s_keysweredown) {
            LogThreads("User initiated log -- The user held down Ctrl-Alt-Shift-PageDown", "Log");
        }

        s_keysweredown = modifiers;
    } else {
        s_keysweredown = 0;
    }
}

// Debug feature: once a second, counts the seconds without a ping and logs the threads after s_freezeperiod of them,
// once per freeze.
// 0.5.3 reference: WatchdogThreadProc (0x00638B80). SErrPauseWatchdog and SErrResumeWatchdog are not brought back.
static DWORD WINAPI WatchdogThreadProc(void* param) {
    LONG lastFreezePingCount = s_pingcounter - 1;

    while (s_watchdogrunning) {
        LONG before = s_pingcounter;
        DWORD wait = WaitForSingleObject(s_watchdogevent, 1000);
        LONG after = s_pingcounter;

        if (!s_watchdogrunning) {
            return 0;
        }

        if (s_checkkeyboard) {
            CheckKeyboard();
        }

        if (!s_freezeperiod || wait != WAIT_TIMEOUT || s_displaying) {
            continue;
        }

        if (before != after || lastFreezePingCount == after) {
            s_secondsfrozen = 0;
        } else if (++s_secondsfrozen >= s_freezeperiod) {
            s_secondsfrozen = 0;
            lastFreezePingCount = after;

            char description[256];
            SStrPrintf(description, sizeof(description), "Freeze Log: The game was frozen for at least %d seconds", s_freezeperiod);
            LogThreads(description, "Freeze");
        }
    }

    return 0;
}

#endif

// Debug feature: starts the watchdog, or restarts its count; (0, 0) stops it.
// 0.5.3 reference: SErrStartWatchdog (0x00638AF0).
// OFFSET: 0x00653A10
void STORMAPI SErrStartWatchdog(uint32_t freezeSeconds, int32_t checkKeyboard) {
#if defined(WOWDECOMP_DEBUG_FEATURES)
    if (!freezeSeconds && !checkKeyboard) {
        SErrStopWatchdog();
        return;
    }

    s_freezeperiod = freezeSeconds;
    s_secondsfrozen = 0;
    s_checkkeyboard = checkKeyboard;
    s_keysweredown = 0;

    if (s_watchdogrunning) {
        SetEvent(s_watchdogevent);
        return;
    }

    s_watchdogrunning = 1;
    s_watchdogevent = CreateEventA(nullptr, FALSE, FALSE, nullptr);
    s_watchdogthread = CreateThread(nullptr, 0, WatchdogThreadProc, nullptr, 0, nullptr);
#endif
}

// Debug feature: ends the watchdog thread.
// 0.5.3 reference: SErrStopWatchdog (0x00638D80).
// OFFSET: 0x005EEB70
void STORMAPI SErrStopWatchdog() {
#if defined(WOWDECOMP_DEBUG_FEATURES)
    if (!s_watchdogrunning) {
        return;
    }

    s_watchdogrunning = 0;
    SetEvent(s_watchdogevent);
    WaitForSingleObject(s_watchdogthread, 1000);
    CloseHandle(s_watchdogevent);
    CloseHandle(s_watchdogthread);
    s_watchdogevent = nullptr;
    s_watchdogthread = nullptr;
#endif
}

// Debug feature: tells the watchdog the game is still running.
// 0.5.3 reference: SErrPingWatchdog (0x00638DE0).
// OFFSET: 0x005EEB70
void STORMAPI SErrPingWatchdog() {
#if defined(WOWDECOMP_DEBUG_FEATURES)
    InterlockedIncrement(&s_pingcounter);
#endif
}
