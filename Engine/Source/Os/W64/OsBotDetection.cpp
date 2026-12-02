#if defined(WOWDECOMP_ARCH_64)

#include <cstdint>
#include "Engine/Source/Os/OsBotDetection.h"

// OFFSET: 0x0086C3C0
int32_t GatherAdditionalChecks(uint8_t* check1, uint8_t* check2, uint8_t* check3) {
    *check1 = 0;
    *check2 = 0;
    *check3 = 0;

    return 0;
}

#endif
