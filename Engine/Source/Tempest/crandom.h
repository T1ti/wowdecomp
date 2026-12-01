#ifndef ENGINE_SOURCE_TEMPEST_CRANDOM_H
#define ENGINE_SOURCE_TEMPEST_CRANDOM_H

#include <cstddef>
#include <cstdint>
#include "Engine/Source/Tempest/C2Vector.h"
#include "Engine/Source/Tempest/C3Vector.h"
#include "Engine/Source/Tempest/cmath.h"
#include "Engine/Source/Storm/H/storm.h"

class CRndSeed {
    public:
    /* 0000 */ uint32_t rndacc;
    /* 0004 */ uint32_t rndvls;

    CRndSeed() = default;
    CRndSeed(uint32_t seed);
    void SetSeed(uint32_t seed);
};

class CRandom {
    public:
    static C2Vector C2Vector_(CRndSeed& seed);
    static C3Vector C3Vector_(CRndSeed& seed);
    static uint32_t dice_(uint32_t sides, CRndSeed& seed);
    static uint32_t dice_(uint32_t sides, uint32_t rolls, CRndSeed& seed);
    static float realg_(CRndSeed& seed);
    static float realg_(float mean, float deviation, CRndSeed& seed);
    static float sfloat_(CRndSeed& seed);
    static float __stdcall ufloat_(float range, CRndSeed& seed);
    static float ufloat_(CRndSeed& seed);
    static uint32_t uint32_(CRndSeed& seed);
};

extern CRndSeed g_rndSeed;

// INLINED: asserted at crandom.h:344/345 in 12213. Sums `rolls` dice of `sides` faces (0-based); past 16 rolls it
// samples the matching normal curve instead. 3.3.5a only passes one roll, so the release keeps just the dice_ call.
inline uint32_t CRandom::dice_(uint32_t sides, uint32_t rolls, CRndSeed& seed) {
    STORM_ASSERT(sides > 0);
    STORM_ASSERT(rolls > 0);

    if (rolls == 0) {
        return 0;
    }

    if (rolls > 16) {
        uint32_t range = (sides - 1) * rolls;
        float frange = static_cast<float>(range);
        int32_t total = static_cast<int32_t>(CRandom::realg_(frange * 0.5f, CMath::sqrt_(frange), seed) + 0.5f);

        if (range < static_cast<uint32_t>(total)) {
            return total < 0 ? 0 : range;
        }

        return static_cast<uint32_t>(total);
    }

    uint32_t total = 0;

    for (uint32_t i = 0; i < rolls; i++) {
        total += CRandom::dice_(sides, seed);
    }

    return total;
}

#endif
