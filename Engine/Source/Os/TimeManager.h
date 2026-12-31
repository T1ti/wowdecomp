#ifndef ENGINE_SOURCE_OS_TIMEMANAGER_H
#define ENGINE_SOURCE_OS_TIMEMANAGER_H

#include <cstdint>

// Keep integer and single-precision conversion factors distinct at native call sites.
constexpr int32_t TIME_MILLISECONDS_PER_SECOND = 1000;
constexpr int32_t TIME_MILLISECONDS_PER_MINUTE = 60 * TIME_MILLISECONDS_PER_SECOND;
constexpr int32_t TIME_MILLISECONDS_PER_HOUR = 60 * TIME_MILLISECONDS_PER_MINUTE;
constexpr int32_t TIME_MILLISECONDS_PER_DAY = 24 * TIME_MILLISECONDS_PER_HOUR;
constexpr int32_t TIME_SECONDS_PER_MINUTE = 60;
constexpr int32_t TIME_SECONDS_PER_HOUR = 60 * TIME_SECONDS_PER_MINUTE;
constexpr int32_t TIME_SECONDS_PER_DAY = 24 * TIME_SECONDS_PER_HOUR;
constexpr float TIME_MILLISECONDS_PER_SECOND_FLOAT = 1000.0f;
constexpr float TIME_MILLISECONDS_PER_MINUTE_FLOAT = 60000.0f;
constexpr float TIME_MILLISECONDS_PER_HOUR_FLOAT = 3600000.0f;
constexpr float TIME_MILLISECONDS_PER_DAY_FLOAT = 86400000.0f;
constexpr float TIME_SECONDS_PER_MILLISECOND_FLOAT = 0.001f;

class OsTimeManager {
    public:
    enum TimingMethod {
        TimingMethodNotSet = -1,
        BestAvailable = 0,
        SystemMethod1 = 1,
        SystemMethod2 = 2,
        // Range bounds named by the 3.0 asserts.
        TimingMethod_First = BestAvailable,
        TimingMethod_FirstActual = SystemMethod1,
        TimingMethod_Last = SystemMethod2,
    };

    // m_timingTestError ("timingTestError" CVar); named from the Calibrate
    // check that sets each value (inferred).
    enum TimingTestError : uint32_t {
        TimingTestError_None = 0,
        TimingTestError_NoPerformanceCounter = 1, // QueryPerformanceFrequency failed
        TimingTestError_ZeroFrequency = 2,
        TimingTestError_TickDrift = 3, // counter and GetTickCount disagree by 5 ms or more
        TimingTestError_NotMonotonic = 4, // counter went back when switching processors
        TimingTestError_MethodForced = 5, // SystemMethod2 requested after calibration chose SystemMethod1
    };

    /* 0000 */ double scaleToMs;
    /* 0008 */ OsTimeManager::TimingMethod activeMethod; // 3.0: "activeMethod"
    /* 000C */ uint32_t timingTestError; // TimingTestError
    /* 0010 */ int64_t performanceFrequency;
    /* 0018 */ double timeBegin;

    OsTimeManager(OsTimeManager::TimingMethod desiredMethod);
    uint64_t Snapshot();

    private:
    OsTimeManager::TimingMethod Calibrate();
    void SetTimingMethod(OsTimeManager::TimingMethod method); // INLINED (name inferred)
};

uint32_t OsTimeGetTestError();
OsTimeManager::TimingMethod OsTimeGetTimingMethod();
const char* GetTimingMethodName(OsTimeManager::TimingMethod method);
uint32_t OsGetAsyncTimeMs();
uint64_t OsGetAsyncTimeClocks();
int64_t OsGetAsyncClocksPerSecond();
void OsTimeManagerCreate(OsTimeManager::TimingMethod method);
void OsTimeManagerDestroy();
void OsSleep(uint32_t milliseconds);

#endif
