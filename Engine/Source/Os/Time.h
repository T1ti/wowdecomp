#ifndef ENGINE_SOURCE_OS_TIME_H
#define ENGINE_SOURCE_OS_TIME_H

#include <cstdint>
#include "Engine/Source/Os/TimeManager.h"

#if defined(WOWDECOMP_TOOL_FEATURES)
// 100 nanosecond units since 1601.
struct OSFILETIME {
    /* 0000 */ uint64_t m_value;
};

static const uint64_t OSFILETIME_PER_SECOND = 10000000ULL; // (name inferred)

struct OSSYSTEMTIME {
    /* 0000 */ uint16_t year;
    /* 0002 */ uint16_t month;
    /* 0004 */ uint16_t dayOfWeek;
    /* 0006 */ uint16_t day;
    /* 0008 */ uint16_t hour;
    /* 000A */ uint16_t minute;
    /* 000C */ uint16_t second;
    /* 000E */ uint16_t milliseconds;
};

void OsFileTimeAdd(OSFILETIME* fileTime, uint32_t seconds);
int32_t OsFileTimeCompare(const OSFILETIME* fileTime1, const OSFILETIME* fileTime2);
void OsFileTimeGetCurrent(OSFILETIME* fileTime);
void OsFileTimeToLocalFileTime(const OSFILETIME* fileTime, OSFILETIME* localFileTime);
void OsFileTimeToSystemTime(const OSFILETIME* fileTime, OSSYSTEMTIME* sysTime);
void OsGetLocalTime(OSSYSTEMTIME* sysTime);
void OsGetSystemTime(OSSYSTEMTIME* sysTime);
void OsGetTimeStr(char* buffer, uint32_t len);
void OsGetTimeStr(char* buffer, uint32_t len, const char* format, int32_t timer);
int32_t OsSystemTimeCompare(const OSSYSTEMTIME* sysTime1, const OSSYSTEMTIME* sysTime2);
void OsSystemTimeToFileTime(const OSSYSTEMTIME* sysTime, OSFILETIME* fileTime);
void OsTimeToFileTime(uint32_t time, OSFILETIME* fileTime);
void OsTimeToLocalSystemTime(uint32_t time, OSSYSTEMTIME* localSysTime);
#endif

float OsGetAsyncTimeSec();
void OsGetTimeStamp(char* buffer, uint32_t size);
int32_t OsGetTimeZone();
void OsTimeStartup(OsTimeManager::TimingMethod method);
void OsTimeShutdown();

#endif
