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
#if defined(WOWDECOMP_TOOL_FEATURES)
    // 0.5.3 has it as another SetSeed; under that name the SetSeed(0) calls would not compile.
    void SetSeedFromString(const char* password);
#endif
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

#if defined(WOWDECOMP_TOOL_FEATURES)
    // A number out of a password.
    static uint32_t Seed(const char* password);

    // Exponential: around 1, or around a mean.
    static float reale_(CRndSeed& seed);
    static float reale_(float mean, CRndSeed& seed);
    // l: a double.
    static double lreale_(CRndSeed& seed);
    static double lreale_(double mean, CRndSeed& seed);
    static double lrealg_(CRndSeed& seed);
    static double lrealg_(double mean, double deviation, CRndSeed& seed);

    // Arrays of count values: array_ from [0, 1), arrayp_ from (0, 1], arrays_ from (-1, 1), arraye_ as reale_,
    // arrayg_ as realg_.
    static void array_(uint32_t* buf, uint32_t count, CRndSeed& seed);
    static void array_(int32_t* buf, uint32_t count, CRndSeed& seed);
    static void array_(C2Vector* buf, uint32_t count, CRndSeed& seed);
    static void array_(C3Vector* buf, uint32_t count, CRndSeed& seed);
    static void array_(float* buf, uint32_t count, CRndSeed& seed);
    static void arrayp_(float* buf, uint32_t count, CRndSeed& seed);
    static void arrays_(float* buf, uint32_t count, CRndSeed& seed);
    static void arraye_(float* buf, uint32_t count, CRndSeed& seed);
    static void arrayg_(float* buf, uint32_t count, CRndSeed& seed);
    static void arraye_(float* buf, uint32_t count, float mean, CRndSeed& seed);
    static void arrayg_(float* buf, uint32_t count, float mean, float deviation, CRndSeed& seed);
    static void array_(double* buf, uint32_t count, CRndSeed& seed);
    static void arrayp_(double* buf, uint32_t count, CRndSeed& seed);
    static void arrays_(double* buf, uint32_t count, CRndSeed& seed);
    static void arraye_(double* buf, uint32_t count, CRndSeed& seed);
    static void arrayg_(double* buf, uint32_t count, CRndSeed& seed);
    static void arraye_(double* buf, uint32_t count, double mean, CRndSeed& seed);
    static void arrayg_(double* buf, uint32_t count, double mean, double deviation, CRndSeed& seed);

    // The values of buf in a random order.
    static void shuffle_(char* str, CRndSeed& seed);
    static void shuffle_(char* buf, uint32_t count, CRndSeed& seed);
    static void shuffle_(uint8_t* buf, uint32_t count, CRndSeed& seed);
    static void shuffle_(int16_t* buf, uint32_t count, CRndSeed& seed);
    static void shuffle_(uint16_t* buf, uint32_t count, CRndSeed& seed);
    static void shuffle_(int32_t* buf, uint32_t count, CRndSeed& seed);
    static void shuffle_(uint32_t* buf, uint32_t count, CRndSeed& seed);
    static void shuffle_(float* buf, uint32_t count, CRndSeed& seed);
    static void shuffle_(double* buf, uint32_t count, CRndSeed& seed);

    // A random number that stays the same for a point of a grid, and those of the points around it: x first, then y,
    // then z. 2, 4, 8: from the point up; 3, 9, 27: from one before it.
    static uint32_t lattice_(int32_t x);
    static uint32_t lattice_(int32_t x, int32_t y);
    static uint32_t lattice_(int32_t x, int32_t y, int32_t z);
    static uint32_t lattice_(int32_t x, int32_t y, int32_t z, int32_t w);
    static void lattice2_(int32_t x, uint32_t* vtx);
    static void lattice3_(int32_t x, uint32_t* vtx);
    static void lattice4_(int32_t x, int32_t y, uint32_t* vtx);
    static void lattice9_(int32_t x, int32_t y, uint32_t* vtx);
    static void lattice8_(int32_t x, int32_t y, int32_t z, uint32_t* vtx);
    static void lattice27_(int32_t x, int32_t y, int32_t z, uint32_t* vtx);

    // Smooth noise from about 0 to 1, a new value at each whole number. d: the slope, up to a scale.
    static float noise_(double x);
    static float noise_(double x, double y);
    static float noise_(double x, double y, double z);
    static float noise_(double x, double y, double z, C3Vector& d);
    // Five octaves of noise_.
    static float turbulence_(double x, double y, double z, C3Vector& d, uint32_t unused);
#endif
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
