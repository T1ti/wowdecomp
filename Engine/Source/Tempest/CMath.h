#ifndef ENGINE_SOURCE_TEMPEST_CMATH_H
#define ENGINE_SOURCE_TEMPEST_CMATH_H

#include <cfloat>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include "Engine/Source/Storm/H/storm.h"

static const float PI = 3.1415927f;
static const float HALF_PI = 1.5707964f;
static const float TWO_PI = 6.2831855f;
static const float DEG_TO_RAD = 0.017453292f; // PI / 180
static const float RAD_TO_DEG = 57.29578f; // 180 / PI
static const float ONE_OVER_255 = 0.0039215689f; // Scales a byte (color channel, progress) to 0..1

enum : uint32_t {
    rexp = 0x3F800000, // Float exponent bias, encoded as the bits of 1.0f.
    rmant = 0x7FFFFF, // Float stored fraction bits.
    lrexp = 0x3FF00000, // Double exponent bias in its high word.
    lrmant = 0xFFFFF, // Double stored fraction bits in its high word.
};

class CMath {
    public:
    static float cos_(float x);
    static double exp_(float x);
    static double exp2_(double x);
    static bool fequal(float a, float b);
    static bool finite_(float x) {
        return std::isfinite(x);
    }
    static int32_t fint_(float f);
    static int32_t fint_n(float f);
    static int32_t ftrunc(float f);
    static int32_t ftol_round_0_255_(float x);
    static uint8_t ftol_0_256_(float x);
    static int16_t ftrunc_16_(float x);
    static uint32_t fuint_(float r);
    static uint32_t fuint_n(float r);
    static double log2_(double x);
    static bool fnotequal(float a, float b);
    static bool fequal_(float a, float b);
    static bool fequalz_(float a, float b, float z);
    static bool fnotequal_(float a, float b);
    static float normalizeAnglePi(float angle);
    static float normalizeAngleNegPiToPi_(float angle);
    static float normalizeangle0to2pi_(float angle);
    static float sin_(float x);
    static bool solvequad_(float a, float b, float c, float& r0, float& r1);
    static void split_(float x, float* frac, int32_t* whole);
    static void sincos_(float x, float* s, float* c);
    static uint32_t fuint_pi(float f);
    static float sqrt_(float x);
    static uint32_t sqrt_(uint32_t n);
    static float sqrtinv_(float x);
};

class CSoftFloat {
    public:
    static constexpr int32_t EXPONENT_MASK = 0x7F800000;
    static CSoftFloat Ceil(const CSoftFloat& value);
    static uint32_t CountLeadingZeros(uint32_t value);
    static CSoftFloat Floor(const CSoftFloat& value);
    static CSoftFloat FromInt(int32_t value);
    static CSoftFloat FromRatio(int32_t numerator, int32_t denominator);
    static CSoftFloat Reciprocal(const CSoftFloat& a);
    static CSoftFloat Round(const CSoftFloat& value);

    /* 0000 */ uint32_t bits;
};

CSoftFloat operator*(const CSoftFloat& l, const CSoftFloat& r);
CSoftFloat operator+(const CSoftFloat& l, const CSoftFloat& r);

float fclamp(float value, float min, float max);
bool fequal(float a, float b);
int32_t fequalz(float a, float b, float z);
int32_t fnotequalz(float a, float b, float z);
uint32_t CeilToInt64(float value);
int32_t FloatToInt64(float value);
void ClampInPlace(float& value, float min, float max);
bool fnotequal(float a, float b);
int32_t IsNaN(double value);

// VERIFY: 7fd316a4 auto
// OFFSET: 0x005C59F0
// INLINED (name inferred): the one out-of-line copy sits among TalentInfo.cpp's functions, though its only callers are
// PollJoystick and SpanRasterizer::AddSpan, so it's an inline header function. 12213 inlines it into AddSpan in the
// same branchless form, with no assert.
inline int32_t Clamp(int32_t value, int32_t min, int32_t max) {
    uint32_t offset = value - min;
    uint32_t range = max - min;

    if (offset > range) {
        return min + (range & ~(static_cast<int32_t>(offset) >> 31));
    }

    return value;
}

// INLINED
inline bool CMath::fequal_(float a, float b) {
    return ::fequal(a, b);
}

// INLINED
inline bool CMath::fequalz_(float a, float b, float z) {
    return ::fequalz(a, b, z) != 0;
}

// INLINED
inline bool CMath::fnotequal_(float a, float b) {
    return ::fnotequal(a, b);
}

// VERIFY: 03d90c2d auto
// OFFSET: 0x005FFF80
inline float CMath::cos_(float x) {
    float frac;
    int32_t whole;
    CMath::split_(x * 0.31830987f, &frac, &whole);

    float result = 1.0f - frac * ((6.0f - 4.0f * frac) * frac);

    return (whole & 1) ? -result : result;
}

// INLINED
inline int32_t CMath::fint_(float f) {
    return static_cast<int32_t>(lrintf(f));
}

// INLINED: asserted at cmath.h:169/170 in 12213; callers scale to 0..255 first. 4.1 inlines it in
// CImVector::operator=(const C3Vector&), which 3.3.5a compiles to a rounding fistp.
inline int32_t CMath::ftol_round_0_255_(float x) {
    STORM_ASSERT(x > -0.5f);
    STORM_ASSERT(x < 255.5f);
    return CMath::fint_(x);
}

// INLINED: asserted at cmath.h:153/154 in 12213; 0.5.3 names it and returns unsigned char. 12213 also clamps
// to 0..255.999 after the asserts, but 3.3.5a (CGWorldFrame) and 0.5.3 do not, so the clamp is left out.
inline uint8_t CMath::ftol_0_256_(float x) {
    STORM_ASSERT(x >= -0.5f);
    STORM_ASSERT(x <= 256.5f);

    // Adding 512 pins the exponent so the integer part lands in the mantissa bits above bit 14.
    float biased = x + 512.0f;
    return static_cast<uint8_t>(*reinterpret_cast<uint32_t*>(&biased) >> 14);
}

// INLINED (name inferred): asserted at cmath.h:131/132 in 12213 (CSimplePathAnim::Apply in 4.1). Truncates toward
// zero for |x| < 32768: adding 65536 puts the integer part of |x| in mantissa bits 7..21, then the sign is applied.
inline int16_t CMath::ftrunc_16_(float x) {
    STORM_ASSERT(x >= -32767.97f);
    STORM_ASSERT(x <= 32767.97f);

    float biased = fabsf(x) + 65536.0f;
    uint32_t sign = *reinterpret_cast<uint32_t*>(&x) >> 31;
    return static_cast<int16_t>((((*reinterpret_cast<int32_t*>(&biased) >> 7) & 0x7FFF) ^ sign) - sign);
}

// INLINED: asserted at cmath.h:257 in 12213 (the truncating fuint_ that fint_ uses on negated input); 0.5.3 names it.
inline uint32_t CMath::fuint_(float r) {
    STORM_ASSERT(r >= 0.0f);
    return static_cast<uint32_t>(r);
}

// VERIFY: 7b233428 manual
// OFFSET: 0x0048BCF0
// Asserted at cmath.h:254 in 12213 (MovementShared's spline duration among others); 0.5.3 names it. MSVC converts to
// unsigned through a 64-bit integer, which also keeps the low bits of a negative input.
inline uint32_t CMath::fuint_n(float r) {
    STORM_ASSERT(r >= 0.0f);
    return static_cast<uint32_t>(static_cast<int64_t>(r + 0.5f));
}

// INLINED: asserted at cmath.h:545 in 12213 (217 functions); 4.1 and 0.5.3 name it.
inline float CMath::sqrt_(float x) {
    STORM_ASSERT(x >= 0.0f);
    return sqrtf(x);
}

// INLINED (name inferred, after 0.5.3's sqrtinvarray_): asserted at cmath.h:551 in 12213, right after sqrt_.
inline float CMath::sqrtinv_(float x) {
    float s = CMath::sqrt_(x);
    STORM_ASSERT(s > FLT_EPSILON);
    return 1.0f / s;
}

float OrganicSmooth(float from, float to, float progress);

#endif
