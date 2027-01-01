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
static const float ONE_OVER_PI = 0.31830987f; // 1 / PI
static const float LN_2 = 0.69314718f; // log2 to the natural logarithm
static const float ONE_OVER_255 = 0.0039215689f; // Scales a byte (color channel, progress) to 0..1

// How near is equal, in float steps at 1.0: two of them for fequal_, eight for fequal8_ (0.5.3, 0.9.1; names of the
// constants inferred). Lengths under the first count as none.
static const float FEQUAL_EPSILON = 2.0f * FLT_EPSILON;
static const float FEQUAL4_EPSILON = 4.0f * FLT_EPSILON;
static const float FEQUAL8_EPSILON = 8.0f * FLT_EPSILON;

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
    static bool fequal8_(float a, float b); // name from 0.9.1
    static bool finite_(float x) {
        return std::isfinite(x);
    }
    // INLINED: named by 12213's SoundInterface2.cpp asserts ("!CMath::isnan_(pos.x)").
    static bool isnan_(float x) {
        return std::isnan(x);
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
    static bool fnotequal8_(float a, float b); // name inferred, after fequal8_
    static bool fequal_(float a, float b);
    static bool fequalz_(float a, float b, float z);
    static bool fnotequal_(float a, float b);
    static bool fnotequalz_(float a, float b, float z); // name inferred, after fnotequalz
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
#if defined(WOWDECOMP_TOOL_FEATURES)
    // Not in the 3.3.5a binary: the rest of 0.5.3's toolbox (0x0049A1B0-0x0049B140), atan2_ and clamp_ from 0.9.1.
    static float atan2_(float y, float x);
    static float clamp_(float x, float min, float max);
    // The smallest, middle, largest and mean value, and largest less smallest
    static int32_t min_(int32_t a, int32_t b, int32_t c);
    static int32_t med_(int32_t a, int32_t b, int32_t c);
    static int32_t max_(int32_t a, int32_t b, int32_t c);
    static int32_t span_(int32_t a, int32_t b, int32_t c);
    static int32_t mean_(int32_t a, int32_t b, int32_t c);
    static int32_t min_(int32_t a, int32_t b, int32_t c, int32_t d, int32_t e);
    static int32_t med_(int32_t a, int32_t b, int32_t c, int32_t d, int32_t e);
    static int32_t max_(int32_t a, int32_t b, int32_t c, int32_t d, int32_t e);
    static int32_t span_(int32_t a, int32_t b, int32_t c, int32_t d, int32_t e);
    static int32_t mean_(int32_t a, int32_t b, int32_t c, int32_t d, int32_t e);
    static void normalize_(float& x, float& y);
    static void normalize_(float& x, float& y, float& z);
    static void normalize_(double& x, double& y);
    static void normalize_(double& x, double& y, double& z);
    // split_, but a whole negative number comes out one lower, with a fraction of 1.
    static void splitr_(float r, float& frac, float& whole);
    static void splitr_(double lr, double& frac, double& whole);
    // From 0 to 1: at a, between a and b, straight from a to b, and smoothly
    static float step_(float x, float a);
    static float pulse_(float x, float a, float b);
    static float bstep_(float x, float a, float b);
    static float smoothstep_(float x, float a, float b);
    static double gammai_(float x, float g);
    static double gamma_(float x, float g);
    // Bend x from 0 to 1: bias_ to g at a half, gain_ on both sides of it. 0.5 changes nothing.
    static double bias_(float x, float g);
    static double gain_(float x, float g);
    // sin(pi * x) / (pi * x)
    static float sinc_(float x);
    static float sinc_(float x, float a);
    static double sinc_(double x);
    static double sinc_(double x, double a);
    // A Catmull-Rom curve through n knots, at x from 0 (the second one) to 1 (the last but one)
    static float spline_(float x, const float* knot, uint32_t n);
    static double spline_(double x, const double* knot, uint32_t n);
    // Whether a ray from (x, y, z) along the unit vector (dx, dy, dz) meets a sphere around the origin; r2: its squared
    // radius
    static bool xsectunitsphere_(double x, double y, double z, double dx, double dy, double dz, double r2);
#endif
#if defined(WOWDECOMP_ASSERTIONS)
    // Assertion builds only (12213 and 3.0.2 keep it, the 3.3.5a Windows release compiles it out). Name from the 4.1
    // Mac symbols (CMath::checkfloats(float*, unsigned int, char*, float, float)).
    static int32_t checkfloats(const float* values, uint32_t count, const char* name, float minimum, float maximum);
#endif
};

float fclamp(float value, float min, float max);
bool fequal(float a, float b);
int32_t fequalz(float a, float b, float z);
int32_t fnotequalz(float a, float b, float z);
uint32_t CeilToInt64(float r);
int32_t FloatToInt64(float value);
void ClampInPlace(float& value, float min, float max);
bool fnotequal(float a, float b);
bool fequal8(float a, float b); // name inferred, after fequal
bool fnotequal8(float a, float b); // name inferred, after fnotequal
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

// INLINED: the comparisons below, for the callers 3.3.5a inlines them into; the free functions below are the
// copies it calls. The not-equal ones are true for a NaN.
inline bool CMath::fequal_(float a, float b) {
    return fabsf(a - b) < FEQUAL_EPSILON;
}

// INLINED
inline bool CMath::fequalz_(float a, float b, float z) {
    return fabsf(a - b) < z;
}

// INLINED
inline bool CMath::fnotequal_(float a, float b) {
    return !(fabsf(a - b) < FEQUAL_EPSILON);
}

// INLINED
inline bool CMath::fnotequalz_(float a, float b, float z) {
    return !(fabsf(a - b) < z);
}

// INLINED
inline bool CMath::fequal8_(float a, float b) {
    return fabsf(a - b) < FEQUAL8_EPSILON;
}

// INLINED
inline bool CMath::fnotequal8_(float a, float b) {
    return !(fabsf(a - b) < FEQUAL8_EPSILON);
}

// VERIFY: 03d90c2d auto
// OFFSET: 0x005FFF80
inline float CMath::cos_(float x) {
    float frac;
    int32_t whole;
    CMath::split_(x * ONE_OVER_PI, &frac, &whole);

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

// VERIFY: dd4c8f48 manual
// OFFSET: 0x00407930
inline int32_t FloatToInt64(float value) {
    if (value > 0.0f) {
        return static_cast<int32_t>(static_cast<int64_t>(value));
    }

    return static_cast<int32_t>(value);
}

// VERIFY: 2ff13d8c auto
// OFFSET: 0x00482870
inline int32_t fequalz(float a, float b, float z) {
    return fabsf(a - b) < z;
}

// VERIFY: 20bdea3e auto
// OFFSET: 0x00482890
inline bool fequal(float a, float b) {
    return fabsf(a - b) < FEQUAL_EPSILON;
}

// VERIFY: 1cf74ffc manual
// OFFSET: 0x004828C0
inline int32_t fnotequalz(float a, float b, float z) {
    return !(fabsf(a - b) < z);
}

// VERIFY: 334b4c2a manual
// OFFSET: 0x00482900
inline bool fnotequal(float a, float b) {
    return !(fabsf(a - b) < FEQUAL_EPSILON);
}

// VERIFY: 4074c5e8 auto
// OFFSET: 0x00482940
inline float fclamp(float value, float min, float max) {
    if (value < min) {
        return min;
    }

    if (max <= value) {
        return max;
    }

    return value;
}

// VERIFY: c85c4f7f manual
// OFFSET: 0x00493B60
inline uint32_t CeilToInt64(float r) {
    STORM_ASSERT(r >= 0.0f); // 12213: "r >= .0f", cmath.h:260
    return static_cast<uint32_t>(static_cast<int64_t>(r + 0.99995f));
}

// VERIFY: f84f50e9 manual
// OFFSET: 0x00493B90
inline uint32_t CMath::fuint_pi(float f) {
    if (f > 0.0f) {
        return static_cast<uint32_t>(f + 0.99995f);
    }

    return static_cast<int32_t>(f);
}

// VERIFY: 0a474f8f manual
// OFFSET: 0x00497A90
inline void ClampInPlace(float& value, float min, float max) {
    value = min > value ? min : (max <= value ? max : value);
}

// VERIFY: 6b3260e6 auto
// OFFSET: 0x004C1CF0
inline bool fequal8(float a, float b) {
    return fabsf(a - b) < FEQUAL8_EPSILON;
}

// VERIFY: 1209983f manual
// OFFSET: 0x00577370
inline int32_t CMath::ftrunc(float f) {
    return static_cast<int32_t>(f);
}

// VERIFY: 5b628ede manual
// OFFSET: 0x005773B0
inline int32_t CMath::fint_n(float f) {
    if (f > 0.0f) {
        return static_cast<uint32_t>(f + 0.5f);
    }

    return static_cast<int32_t>(f - 0.5f);
}

// VERIFY: 82e25c68 manual
// OFFSET: 0x005FE800
inline void CMath::split_(float x, float* frac, int32_t* whole) {
    if (x > 0.0f) {
        *whole = static_cast<int32_t>(static_cast<int64_t>(x));
    } else {
        *whole = static_cast<int32_t>(x) - 1;
    }

    *frac = x - *whole;
}

// VERIFY: 5575931b manual
// OFFSET: 0x006E9320
inline bool fnotequal8(float a, float b) {
    return !(fabsf(a - b) < FEQUAL8_EPSILON);
}

// VERIFY: a3991bed auto
// OFFSET: 0x006E9360
inline int32_t IsNaN(double value) {
    return _isnan(value);
}

// VERIFY: f348e946 auto
// OFFSET: 0x006F7A10
inline float CMath::sin_(float x) {
    float frac;
    int32_t whole;
    CMath::split_(x * ONE_OVER_PI - 0.5f, &frac, &whole);

    float result = 1.0f - frac * ((6.0f - 4.0f * frac) * frac);

    return (whole & 1) ? -result : result;
}

// VERIFY: 0fa97e20 auto
// OFFSET: 0x006F7A60
inline void CMath::sincos_(float x, float* s, float* c) {
    float turns = x * ONE_OVER_PI;
    float frac;
    int32_t whole;
    CMath::split_(turns - 0.5f, &frac, &whole);
    float value = 1.0f - frac * ((6.0f - 4.0f * frac) * frac);
    *s = (whole & 1) ? -value : value;
    CMath::split_(turns, &frac, &whole);
    value = 1.0f - frac * ((6.0f - 4.0f * frac) * frac);
    *c = (whole & 1) ? -value : value;
}

// VERIFY: cc462220 auto
// OFFSET: 0x007156C0
inline float CMath::normalizeAnglePi(float angle) {
    if (angle > PI) {
        return static_cast<float>(fmod(static_cast<double>(angle + PI), static_cast<double>(TWO_PI)) - PI);
    }

    if (angle < -PI) {
        return static_cast<float>(fmod(static_cast<double>(angle - PI), static_cast<double>(TWO_PI)) + PI);
    }

    return angle;
}

// VERIFY: 680421f4 auto
// OFFSET: 0x00783B10
inline double CMath::exp_(float x) {
    return CMath::exp2_(x * 1.442695f);
}

#endif
