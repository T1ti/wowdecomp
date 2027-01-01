#include <cstdint>
#include "Engine/Source/Scrn/Layer.h"
#include "Engine/Source/Scrn/Perf.h"
#include "Engine/Source/Scrn/Scrn.h"
#include "Engine/Source/Scrn/Stock.h"

// STATIC: 0x00B49A24
static int32_t s_initParam;

// VERIFY: 1cb84010 manual
// OFFSET: 0x004A8D10
void ScrnDestroy() {
    ILayerDestroy();
#ifdef WOWDECOMP_DEBUG_FEATURES
    // Debug feature: the performance display (Perf.h), in 0.5.3's order.
    IPerfDestroy();
#endif
    IStockDestroy();
}

// VERIFY: 47b62661 auto
// OFFSET: 0x004A8D20
void ScrnInitialize(int32_t param) {
    ILayerInitialize();
    s_initParam = param;
    IStockInitialize();
#ifdef WOWDECOMP_DEBUG_FEATURES
    // Debug feature: the 0.5.3 performance display (Perf.h), which 0.5.3's ScrnInitialize set up here.
    IPerfInitialize();
#endif
}
