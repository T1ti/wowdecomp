#if defined(WOWDECOMP_ARCH_32)

#include <cstdint>
#include <windows.h>
#include "Engine/Source/Os/Tls.h"
#include "Engine/Source/Storm/H/storm.h"

// VERIFY: fe2dbf30 auto
// OFFSET: 0x0086D6B0
uint32_t OsTlsAlloc() {
    uint32_t tlsIndex = TlsAlloc();
    STORM_ASSERT(tlsIndex != (DWORD)-1); // 3.0: "tlsIndex!=(DWORD)-1"
    return tlsIndex;
}

// VERIFY: ba10ce28 auto
// OFFSET: 0x0086D6C0
void OsTlsFree(uint32_t index) {
    STORM_ASSERT(index < (64 - 1)); // 3.0: "index<(64-1)"
    TlsFree(index);
}

// VERIFY: ca8e348e auto
// OFFSET: 0x0086D6D0
void* OsTlsGetValue(uint32_t index) {
    STORM_ASSERT(index < (64 - 1)); // 3.0: "index<(64-1)"
    void* value = TlsGetValue(index);
    STORM_ASSERT(GetLastError() == 0); // 3.0: "GetLastError()==0"
    return value;
}

// VERIFY: ed514a94 auto
// OFFSET: 0x0086D6E0
int32_t OsTlsSetValue(uint32_t index, void* value) {
    int32_t set = TlsSetValue(index, value);
    STORM_ASSERT(set); // 3.0: "set"
    return set;
}

#endif
