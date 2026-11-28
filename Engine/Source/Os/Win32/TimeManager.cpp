#if defined(WOWDECOMP_ARCH_32)

#include <cstdint>
#include <windows.h>
#include <cstdlib>
#include <new>
#include "Engine/Source/Os/System.h"
#include "Engine/Source/Os/TimeManager.h"
#include "Engine/Source/Storm/H/storm.h"

// STATIC: 0x00D4159C
static OsTimeManager* s_OsTimeMgr;

// VERIFY: ff120c63 manual
// OFFSET: 0x0086AB30
OsTimeManager::TimingMethod OsTimeManager::Calibrate() {
    if (!QueryPerformanceFrequency(reinterpret_cast<LARGE_INTEGER*>(&this->m_performanceFrequency))) {
        this->m_timingTestError = TimingTestError_NoPerformanceCounter;
        return SystemMethod1;
    }

    if (!this->m_performanceFrequency) {
        this->m_timingTestError = TimingTestError_ZeroFrequency;
        return SystemMethod1;
    }

    HANDLE process = GetCurrentProcess();
    HANDLE thread = GetCurrentThread();
    DWORD priorityClass = GetPriorityClass(process);
    int32_t threadPriority = GetThreadPriority(thread);
    SetPriorityClass(process, HIGH_PRIORITY_CLASS);
    SetThreadPriority(thread, THREAD_PRIORITY_TIME_CRITICAL);
    OsSleep(0);

    this->m_timingTestError = TimingTestError_None;

    DWORD tick = GetTickCount();
    DWORD startTick;
    do {
        startTick = GetTickCount();
    } while (tick == startTick);

    LARGE_INTEGER startCount;
    QueryPerformanceCounter(&startCount);

    uint32_t processors = OsGetNumberOfProcessors();
    if (processors > 1) {
        int64_t lastCount = startCount.QuadPart;

        DWORD_PTR processAffinity;
        DWORD_PTR systemAffinity;
        GetProcessAffinityMask(process, &processAffinity, &systemAffinity);

        for (uint32_t i = 0; i < 512; i++) {
            SetThreadAffinityMask(thread, 1 << (i % processors));
            OsSleep(0);

            LARGE_INTEGER count;
            QueryPerformanceCounter(&count);

            if (count.QuadPart <= lastCount) {
                this->m_timingTestError = TimingTestError_NotMonotonic;
                break;
            }

            lastCount = count.QuadPart;
        }

        SetThreadAffinityMask(thread, processAffinity);
        OsSleep(0);
    }

    if (!this->m_timingTestError) {
        DWORD now;
        do {
            now = GetTickCount();
        } while (now - startTick < 250);

        DWORD endTick;
        do {
            endTick = GetTickCount();
        } while (now == endTick);

        LARGE_INTEGER endCount;
        QueryPerformanceCounter(&endCount);

        int64_t elapsed = static_cast<int64_t>(static_cast<double>(endCount.QuadPart - startCount.QuadPart) / static_cast<double>(this->m_performanceFrequency) * 1000.0);
        if (abs(static_cast<int32_t>(endTick - static_cast<uint32_t>(elapsed) - startTick)) >= 5) {
            this->m_timingTestError = TimingTestError_TickDrift;
        }
    }

    SetPriorityClass(process, priorityClass);
    SetThreadPriority(thread, threadPriority);
    OsSleep(0);

    return this->m_timingTestError ? SystemMethod1 : SystemMethod2;
}

// VERIFY: af8d11ce auto
// OFFSET: 0x0086AD50
uint32_t OsTimeGetTestError() {
    return s_OsTimeMgr->m_timingTestError;
}

// VERIFY: d51c349e auto
// OFFSET: 0x0086AD60
OsTimeManager::TimingMethod OsTimeGetTimingMethod() {
    return s_OsTimeMgr->m_activeMethod;
}

// VERIFY: de22f91c auto
// OFFSET: 0x0086AD70
const char* GetTimingMethodName(OsTimeManager::TimingMethod method) {
    switch (method) {
        case OsTimeManager::TimingMethodNotSet:
            return "[Not Set]";

        case OsTimeManager::BestAvailable:
            return "[Best Available]";

        case OsTimeManager::SystemMethod1:
            return "GetTickCount";

        case OsTimeManager::SystemMethod2:
            return "QueryPerformanceCounter";

        default:
            return "[Unknown]";
    }
}

// VERIFY: 6979dacf manual
// OFFSET: 0x0086ADC0
uint64_t OsTimeManager::Snapshot() {
    switch (this->m_activeMethod) {
        case SystemMethod1:
            break;

        case SystemMethod2: {
            LARGE_INTEGER count;
            QueryPerformanceCounter(&count);
            return static_cast<int64_t>(static_cast<double>(count.QuadPart) * this->m_scaleToMs + this->m_timeBegin);
        }

        default:
            break;
    }

    int64_t ticks = GetTickCount();
    return static_cast<int64_t>(static_cast<double>(ticks) * this->m_scaleToMs + this->m_timeBegin);
}

// VERIFY: 354d2f2e manual
// OFFSET: 0x0086AE20
uint32_t OsGetAsyncTimeMs() {
    return static_cast<uint32_t>(s_OsTimeMgr->Snapshot());
}

// VERIFY: 963f69c6 manual
// OFFSET: 0x0086AE30
uint64_t OsGetAsyncTimeClocks() {
    switch (s_OsTimeMgr->m_activeMethod) {
        case OsTimeManager::SystemMethod1:
            break;

        case OsTimeManager::SystemMethod2: {
            LARGE_INTEGER count;
            QueryPerformanceCounter(&count);
            return count.QuadPart;
        }

        default:
            break;
    }

    return GetTickCount();
}

// VERIFY: b5084b6e manual
// OFFSET: 0x0086AE70
int64_t OsGetAsyncClocksPerSecond() {
    switch (s_OsTimeMgr->m_activeMethod) {
        case OsTimeManager::SystemMethod1:
            break;

        case OsTimeManager::SystemMethod2:
            return s_OsTimeMgr->m_performanceFrequency;

        default:
            break;
    }

    return 1000;
}

// VERIFY: e025f0a1 auto
// INLINED (name inferred): a separate function in 3.0 (W32/TimeManager.cpp:112), folded into the constructor by 3.3.5.
void OsTimeManager::SetTimingMethod(OsTimeManager::TimingMethod method) {
    STORM_ASSERT(this->m_activeMethod == TimingMethodNotSet); // 3.0: "activeMethod == TimingMethodNotSet"
    STORM_ASSERT(method >= TimingMethod_FirstActual && method <= TimingMethod_Last); // 3.0: "method >= TimingMethod_FirstActual && method <= TimingMethod_Last"

    this->m_activeMethod = method;

    int64_t clocksPerSecond;
    switch (method) {
        case SystemMethod1:
            clocksPerSecond = 1000;
            break;

        case SystemMethod2:
            clocksPerSecond = this->m_performanceFrequency;
            break;

        default:
            clocksPerSecond = 1000;
            break;
    }

    this->m_scaleToMs = 1000.0 / static_cast<double>(clocksPerSecond);
    this->m_timeBegin = 0.0;
}

// OFFSET: 0x0086AEA0
OsTimeManager::OsTimeManager(OsTimeManager::TimingMethod desiredMethod) {
    STORM_ASSERT(desiredMethod >= TimingMethod_First && desiredMethod <= TimingMethod_Last); // 3.0: "desiredMethod >= TimingMethod_First && desiredMethod <= TimingMethod_Last"

    this->m_activeMethod = TimingMethodNotSet;

    OsTimeManager::TimingMethod calibrated = this->Calibrate();
    if (desiredMethod != BestAvailable && calibrated != desiredMethod) {
        if (desiredMethod == SystemMethod2 && calibrated == SystemMethod1) {
            this->m_timingTestError = TimingTestError_MethodForced;
        }

        calibrated = desiredMethod;
    }

    this->SetTimingMethod(calibrated);
}

// VERIFY: 46e9a018 manual
// OFFSET: 0x0086AF20
void OsTimeManagerCreate(OsTimeManager::TimingMethod method) {
    STORM_ASSERT(!s_OsTimeMgr); // 3.0: "!s_OsTimeMgr"
    s_OsTimeMgr = new (SMemAlloc(sizeof(OsTimeManager), __FILE__, __LINE__, SMEM_FLAG_ZEROMEMORY)) OsTimeManager(method);
}

// VERIFY: e138f351 manual
// OFFSET: 0x0086AF60
void OsTimeManagerDestroy() {
    if (s_OsTimeMgr) {
        delete s_OsTimeMgr;
        s_OsTimeMgr = nullptr;
    }
}

// VERIFY: 3caadb5b auto
// OFFSET: 0x0086B280
void OsSleep(uint32_t milliseconds) {
    Sleep(milliseconds);
}

#endif
