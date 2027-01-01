#include <cstdint>
#include "Engine/Source/Os/Time.h"
#include "Engine/Source/Os/TimeManager.h"

// VERIFY: de97a1c7 auto
// OFFSET: 0x0086D400
float OsGetAsyncTimeSec() {
    return static_cast<float>(OsGetAsyncTimeMs()) * TIME_SECONDS_PER_MILLISECOND_FLOAT;
}

// VERIFY: b4efc621 auto
// OFFSET: 0x0086D430
void OsTimeStartup(OsTimeManager::TimingMethod method) {
    OsTimeManagerCreate(method);
}

// VERIFY: f2a82140 auto
// OFFSET: 0x0086D440
void OsTimeShutdown() {
    OsTimeManagerDestroy();
}

#if defined(WOWDECOMP_TOOL_FEATURES)
// From 0.5.3 (0x0045BCD0, 0x0045BDD0, 0x0045BE50, 0x0045BFC0). The rest is in W32 and W64.
static const uint64_t SECONDS_1601_TO_1970 = 11644473600ULL;

void OsFileTimeAdd(OSFILETIME* fileTime, uint32_t seconds) {
    fileTime->m_value += OSFILETIME_PER_SECOND * seconds;
}

int32_t OsSystemTimeCompare(const OSSYSTEMTIME* sysTime1, const OSSYSTEMTIME* sysTime2) {
    int32_t result = sysTime1->year - sysTime2->year;

    if (!result) {
        result = sysTime1->month - sysTime2->month;
    }

    if (!result) {
        result = sysTime1->day - sysTime2->day;
    }

    if (!result) {
        result = sysTime1->hour - sysTime2->hour;
    }

    if (!result) {
        result = sysTime1->minute - sysTime2->minute;
    }

    if (!result) {
        result = sysTime1->second - sysTime2->second;
    }

    if (!result) {
        result = sysTime1->milliseconds - sysTime2->milliseconds;
    }

    return result;
}

// time is in seconds since 1970.
void OsTimeToFileTime(uint32_t time, OSFILETIME* fileTime) {
    fileTime->m_value = OSFILETIME_PER_SECOND * (time + SECONDS_1601_TO_1970);
}

void OsTimeToLocalSystemTime(uint32_t time, OSSYSTEMTIME* localSysTime) {
    OSFILETIME fileTime;
    OSFILETIME localFileTime;
    OsTimeToFileTime(time, &fileTime);
    OsFileTimeToLocalFileTime(&fileTime, &localFileTime);
    OsFileTimeToSystemTime(&localFileTime, localSysTime);
}
#endif
