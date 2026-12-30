#if defined(WOWDECOMP_ARCH_32)

#include <cstdint>
#include <ctime>
#include <windows.h>
#include "Engine/Source/Os/Time.h"

// VERIFY: 68114d6f auto
// OFFSET: 0x0086D450
int32_t OsGetTimeZone() {
    TIME_ZONE_INFORMATION information;

    if (GetTimeZoneInformation(&information) == TIME_ZONE_ID_INVALID) {
        return 0;
    }

    return -information.Bias;
}

// VERIFY: 2a9a4e85 auto
// OFFSET: 0x0086D490
void OsGetTimeStamp(char* buffer, uint32_t size) {
    __time32_t now;
    _time32(&now);
    strftime(buffer, size, "%m%d%y_%H%M%S", _localtime32(&now));
}

#if defined(WOWDECOMP_TOOL_FEATURES)
// From 0.5.3 (0x0045BB70-0x0045BF60).
void OsFileTimeGetCurrent(OSFILETIME* fileTime) {
    SYSTEMTIME systime;
    GetSystemTime(&systime);
    SystemTimeToFileTime(&systime, reinterpret_cast<FILETIME*>(fileTime));
}

int32_t OsFileTimeCompare(const OSFILETIME* fileTime1, const OSFILETIME* fileTime2) {
    return CompareFileTime(reinterpret_cast<const FILETIME*>(fileTime1), reinterpret_cast<const FILETIME*>(fileTime2));
}

void OsFileTimeToLocalFileTime(const OSFILETIME* fileTime, OSFILETIME* localFileTime) {
    FileTimeToLocalFileTime(reinterpret_cast<const FILETIME*>(fileTime), reinterpret_cast<FILETIME*>(localFileTime));
}

void OsFileTimeToSystemTime(const OSFILETIME* fileTime, OSSYSTEMTIME* sysTime) {
    FileTimeToSystemTime(reinterpret_cast<const FILETIME*>(fileTime), reinterpret_cast<SYSTEMTIME*>(sysTime));
}

void OsSystemTimeToFileTime(const OSSYSTEMTIME* sysTime, OSFILETIME* fileTime) {
    SystemTimeToFileTime(reinterpret_cast<const SYSTEMTIME*>(sysTime), reinterpret_cast<FILETIME*>(fileTime));
}

void OsGetLocalTime(OSSYSTEMTIME* sysTime) {
    GetLocalTime(reinterpret_cast<SYSTEMTIME*>(sysTime));
}

void OsGetSystemTime(OSSYSTEMTIME* sysTime) {
    GetSystemTime(reinterpret_cast<SYSTEMTIME*>(sysTime));
}

// The form of ctime, without its line end: "Thu Dec 11 17:58:40 2003".
void OsGetTimeStr(char* buffer, uint32_t len) {
    __time32_t now;
    _time32(&now);
    OsGetTimeStr(buffer, len, "%a %b %d %H:%M:%S %Y", now);
}

void OsGetTimeStr(char* buffer, uint32_t len, const char* format, int32_t timer) {
    __time32_t time = timer;
    strftime(buffer, len, format, _localtime32(&time));
}
#endif

#endif
