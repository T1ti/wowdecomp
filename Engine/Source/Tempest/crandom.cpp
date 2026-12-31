#include <cmath>
#include "Engine/Source/Tempest/cmath.h"
#include <cstdint>
#include <cstdlib>
#include "Engine/Source/Tempest/crandom.h"
#include "Engine/Source/Storm/H/storm.h"
#if defined(WOWDECOMP_TOOL_FEATURES)
#include "Engine/Source/Storm/H/stpl.h"
#endif

// STATIC: 0x009F1700
static const uint32_t s_rndTable[64] = {
    0x9927148E, 0x08C7AAFD, 0x1F3EE6D5, 0xDA55BBF6, 0x6A4AA075, 0xFF97BDE8, 0x9FBC9BDE, 0x46A18A81,
    0x63E30B6E, 0x5D6C7A76, 0xCA69D388, 0x25B947C3, 0x3FA2AB83, 0xBA7C41A6, 0x0195ACE5, 0xC109CF7E,
    0x717062D9, 0x0205DB8D, 0x54EF8724, 0x3037D4C6, 0x7BCB1BD0, 0xECD8E4B8, 0xDCADCE49, 0xC494A913,
    0x0DAE398F, 0x0EDD5218, 0x85F5FA78, 0x6DAFD258, 0x3B53B2A4, 0xBE50A551, 0x11F42DFC, 0xF1169848,
    0x663DDF86, 0x2F2E445E, 0x176B0736, 0xB64C298B, 0xE75F89E2, 0xE121A7CD, 0xED65C94D, 0x239CEEFE,
    0x04B77D33, 0x402A9A9E, 0xF35B10B3, 0x921C7782, 0x571E4E20, 0x8C067222, 0xFB732C67, 0xBF0AC259,
    0x0CF95C79, 0x68121A28, 0x42193474, 0xF884C0B1, 0x9D15F038, 0x6F3AF260, 0x91EB90B4, 0x61357F1D,
    0x5603325A, 0x932BC5A3, 0x434B0F80, 0x3CE0A8F7, 0x2664D196, 0x4FCC45D7, 0xB5E9B0C8, 0xEA31D600
};

// VERIFY: bd1b3a6b manual
// OFFSET: 0x00464580
uint32_t CRandom::uint32_(CRndSeed& seed) {
    uint32_t vls = seed.rndvls;
    uint32_t acc = seed.rndacc;

    int32_t i3 = static_cast<int32_t>(vls >> 24) - 4;
    int32_t i2 = static_cast<int32_t>((vls >> 16) & 0xFF) - 12;
    int32_t i1 = static_cast<int32_t>((vls >> 8) & 0xFF) - 24;
    int32_t i0 = static_cast<int32_t>(vls & 0xFF) - 28;

    if (i3 < 0) {
        i3 += 188;
    }

    if (i2 < 0) {
        i2 += 212;
    }

    if (i1 < 0) {
        i1 += 236;
    }

    if (i0 < 0) {
        i0 += 244;
    }

    const uint8_t* table = reinterpret_cast<const uint8_t*>(s_rndTable);
    uint32_t t3 = *reinterpret_cast<const uint32_t*>(table + i3);
    uint32_t t2 = *reinterpret_cast<const uint32_t*>(table + i2);
    uint32_t t1 = *reinterpret_cast<const uint32_t*>(table + i1);
    uint32_t t0 = *reinterpret_cast<const uint32_t*>(table + i0);

    acc += _rotl(t3, 1) ^ _rotl(t2, 2) ^ _rotl(t1, 3) ^ t0;

    seed.rndvls = (i3 << 24) | (i2 << 16) | (i1 << 8) | i0;
    seed.rndacc = acc;
    return acc;
}

// INLINED
CRndSeed::CRndSeed(uint32_t seed) {
    this->SetSeed(seed);
}

// VERIFY: d644d7cb manual
// OFFSET: 0x004C1510
void CRndSeed::SetSeed(uint32_t seed) {
    this->rndacc = seed;
    this->rndvls = ((seed % 59) << 10) | ((seed % 61) << 2) | ((seed % 53) << 18) | ((seed % 47) << 26);
}

// VERIFY: cab91f8f manual
// OFFSET: 0x004C1590
float CRandom::ufloat_(CRndSeed& seed) {
    uint32_t bits = (CRandom::uint32_(seed) & rmant) | rexp;

    return *reinterpret_cast<float*>(&bits) - 1.0f;
}

// Not in the 3.3.5a binary: only dice_'s many-rolls path reaches it, and 3.3.5a never passes more than one roll.
// Body from 12213 0x00A13480 (Box-Muller, keeps the second sample for the next call); name from 0.5.3.
float CRandom::realg_(CRndSeed& seed) {
    static float s_spare = 0.0f; // name inferred

    if (s_spare != 0.0f) {
        float value = s_spare;
        s_spare = 0.0f;
        return value;
    }

    uint32_t bits = (CRandom::uint32_(seed) & rmant) | rexp;
    float u = 2.0f - *reinterpret_cast<float*>(&bits);
    float angle = CRandom::ufloat_(seed) * TWO_PI;
    float s = sinf(angle);
    float c = cosf(angle);
    float r = CMath::sqrt_(static_cast<float>(CMath::log2_(u)) * LN_2 * -2.0f);

    s_spare = s * r;
    return r * c;
}

// Not in the 3.3.5a binary (see realg_ above). Body from 12213 0x00A13740; name and parameter order from 0.5.3.
float CRandom::realg_(float mean, float deviation, CRndSeed& seed) {
    return CRandom::realg_(seed) * deviation + mean;
}

// VERIFY: 1fb5680e manual
// OFFSET: 0x004C15C0
float CRandom::sfloat_(CRndSeed& seed) {
    uint32_t value = CRandom::uint32_(seed);
    uint32_t bits = (value & rmant) | rexp;
    float f = *reinterpret_cast<float*>(&bits);

    if (static_cast<int32_t>(value) >= 0) {
        return f - 2.0f;
    }

    return 2.0f - f;
}

// VERIFY: 4687ef93 manual
// OFFSET: 0x004C1600
uint32_t CRandom::dice_(uint32_t sides, CRndSeed& seed) {
    STORM_ASSERT(sides > 0);
    return static_cast<uint32_t>((static_cast<uint64_t>(sides) * CRandom::uint32_(seed)) >> 32);
}

// VERIFY: de69b9b7 manual
// OFFSET: 0x004C1620
C2Vector CRandom::C2Vector_(CRndSeed& seed) {
    float angle = CRandom::ufloat_(seed) * TWO_PI;
    float c = cos(angle);
    float s = sin(angle);

    C2Vector result;
    result.x = c;
    result.y = s;
    return result;
}

// VERIFY: f1a8f83a manual
// OFFSET: 0x004C1680
C3Vector CRandom::C3Vector_(CRndSeed& seed) {
    float z = CRandom::sfloat_(seed);
    float angle = CRandom::ufloat_(seed) * TWO_PI;
    STORM_ASSERT(z >= -1.0f && z <= 1.0f); // 12213: "z >= -_1 && z <= _1"
    float r = CMath::sqrt_(1.0f - z * z);
    float c = cos(angle);
    float s = sin(angle);

    return C3Vector(c * r, r * s, z);
}

// VERIFY: 2db79c5a manual
// OFFSET: 0x00982310
float __stdcall CRandom::ufloat_(float range, CRndSeed& seed) {
    return CRandom::ufloat_(seed) * range;
}

#if defined(WOWDECOMP_TOOL_FEATURES)

// Not in the 3.3.5a binary: names, signatures and bodies from 0.5.3. Most are still in Blizzard's Tempest in 2019 (the
// Warcraft III World Editor): the library had them all along, the linker left them out of the client.

static const double LTWO_PI = 6.28318530718; // 0.5.3 has no more digits
static const double LLN_2 = 0.6931471805599453;

static const uint32_t SEED_MULTIPLIER = 31277; // (name inferred)

uint32_t CRandom::Seed(const char* password) {
    STORM_ASSERT(password != nullptr);

    uint32_t length = SStrLen(password);
    uint32_t result = static_cast<uint8_t>(password[0]);

    for (uint32_t i = 1; i < length; i++) {
        result = (result ^ (SEED_MULTIPLIER * result)) + static_cast<uint8_t>(password[i]);
    }

    return result;
}

void CRndSeed::SetSeedFromString(const char* password) {
    this->SetSeed(CRandom::Seed(password));
}

// [1, 2): the high word first, then the low one (name inferred: 0.5.3 inlines it).
static double RandomMantissa(CRndSeed& seed) {
    uint64_t high = (CRandom::uint32_(seed) & lrmant) | lrexp;
    uint64_t bits = (high << 32) | CRandom::uint32_(seed);
    return *reinterpret_cast<double*>(&bits);
}

static float RandomMantissaF(CRndSeed& seed) { // (name inferred)
    uint32_t bits = (CRandom::uint32_(seed) & rmant) | rexp;
    return *reinterpret_cast<float*>(&bits);
}

float CRandom::reale_(CRndSeed& seed) {
    return static_cast<float>(CMath::log2_(2.0f - RandomMantissaF(seed)) * -LN_2);
}

float CRandom::reale_(float mean, CRndSeed& seed) {
    return CRandom::reale_(seed) * mean;
}

double CRandom::lreale_(CRndSeed& seed) {
    return CMath::log2_(2.0 - RandomMantissa(seed)) * -LLN_2;
}

double CRandom::lreale_(double mean, CRndSeed& seed) {
    return CRandom::lreale_(seed) * mean;
}

double CRandom::lrealg_(CRndSeed& seed) {
    static double cache = 0.0;

    if (cache != 0.0) {
        double value = cache;
        cache = 0.0;
        return value;
    }

    double u = 2.0 - RandomMantissa(seed);
    double angle = (RandomMantissa(seed) - 1.0) * LTWO_PI;
    double r = sqrt(CMath::log2_(u) * (-2.0 * LLN_2));

    cache = sin(angle) * r;
    return r * cos(angle);
}

double CRandom::lrealg_(double mean, double deviation, CRndSeed& seed) {
    return CRandom::lrealg_(seed) * deviation + mean;
}

void CRandom::array_(uint32_t* buf, uint32_t count, CRndSeed& seed) {
    STORM_ASSERT(buf != nullptr);

    for (uint32_t i = 0; i < count; i++) {
        buf[i] = CRandom::uint32_(seed);
    }
}

void CRandom::array_(int32_t* buf, uint32_t count, CRndSeed& seed) {
    CRandom::array_(reinterpret_cast<uint32_t*>(buf), count, seed);
}

void CRandom::array_(C2Vector* buf, uint32_t count, CRndSeed& seed) {
    STORM_ASSERT(buf != nullptr);

    for (uint32_t i = 0; i < count; i++) {
        buf[i] = CRandom::C2Vector_(seed);
    }
}

void CRandom::array_(C3Vector* buf, uint32_t count, CRndSeed& seed) {
    STORM_ASSERT(buf != nullptr);

    for (uint32_t i = 0; i < count; i++) {
        buf[i] = CRandom::C3Vector_(seed);
    }
}

void CRandom::array_(float* buf, uint32_t count, CRndSeed& seed) {
    STORM_ASSERT(buf != nullptr);

    for (uint32_t i = 0; i < count; i++) {
        buf[i] = CRandom::ufloat_(seed);
    }
}

void CRandom::arrayp_(float* buf, uint32_t count, CRndSeed& seed) {
    STORM_ASSERT(buf != nullptr);

    for (uint32_t i = 0; i < count; i++) {
        buf[i] = 2.0f - RandomMantissaF(seed);
    }
}

void CRandom::arrays_(float* buf, uint32_t count, CRndSeed& seed) {
    STORM_ASSERT(buf != nullptr);

    for (uint32_t i = 0; i < count; i++) {
        buf[i] = CRandom::sfloat_(seed);
    }
}

void CRandom::arraye_(float* buf, uint32_t count, CRndSeed& seed) {
    STORM_ASSERT(buf != nullptr);

    for (uint32_t i = 0; i < count; i++) {
        buf[i] = CRandom::reale_(seed);
    }
}

void CRandom::arraye_(float* buf, uint32_t count, float mean, CRndSeed& seed) {
    STORM_ASSERT(buf != nullptr);

    for (uint32_t i = 0; i < count; i++) {
        buf[i] = CRandom::reale_(mean, seed);
    }
}

void CRandom::arrayg_(float* buf, uint32_t count, CRndSeed& seed) {
    STORM_ASSERT(buf != nullptr);

    for (uint32_t i = 0; i < count; i++) {
        buf[i] = CRandom::realg_(seed);
    }
}

void CRandom::arrayg_(float* buf, uint32_t count, float mean, float deviation, CRndSeed& seed) {
    STORM_ASSERT(buf != nullptr);

    for (uint32_t i = 0; i < count; i++) {
        buf[i] = CRandom::realg_(mean, deviation, seed);
    }
}

void CRandom::array_(double* buf, uint32_t count, CRndSeed& seed) {
    STORM_ASSERT(buf != nullptr);

    for (uint32_t i = 0; i < count; i++) {
        buf[i] = RandomMantissa(seed) - 1.0;
    }
}

void CRandom::arrayp_(double* buf, uint32_t count, CRndSeed& seed) {
    STORM_ASSERT(buf != nullptr);

    for (uint32_t i = 0; i < count; i++) {
        buf[i] = 2.0 - RandomMantissa(seed);
    }
}

void CRandom::arrays_(double* buf, uint32_t count, CRndSeed& seed) {
    STORM_ASSERT(buf != nullptr);

    for (uint32_t i = 0; i < count; i++) {
        uint32_t value = CRandom::uint32_(seed);
        uint64_t bits = (static_cast<uint64_t>((value & lrmant) | lrexp) << 32) | CRandom::uint32_(seed);
        double f = *reinterpret_cast<double*>(&bits);
        buf[i] = static_cast<int32_t>(value) >= 0 ? f - 2.0 : 2.0 - f;
    }
}

void CRandom::arraye_(double* buf, uint32_t count, CRndSeed& seed) {
    STORM_ASSERT(buf != nullptr);

    for (uint32_t i = 0; i < count; i++) {
        buf[i] = CRandom::lreale_(seed);
    }
}

void CRandom::arraye_(double* buf, uint32_t count, double mean, CRndSeed& seed) {
    STORM_ASSERT(buf != nullptr);

    for (uint32_t i = 0; i < count; i++) {
        buf[i] = CRandom::lreale_(mean, seed);
    }
}

void CRandom::arrayg_(double* buf, uint32_t count, CRndSeed& seed) {
    STORM_ASSERT(buf != nullptr);

    for (uint32_t i = 0; i < count; i++) {
        buf[i] = CRandom::lrealg_(seed);
    }
}

void CRandom::arrayg_(double* buf, uint32_t count, double mean, double deviation, CRndSeed& seed) {
    STORM_ASSERT(buf != nullptr);

    for (uint32_t i = 0; i < count; i++) {
        buf[i] = CRandom::lrealg_(mean, deviation, seed);
    }
}

// 0.5.3 writes the loop out for each type (name inferred).
template <class T>
static void Shuffle(T* buf, uint32_t count, CRndSeed& seed) {
    STORM_ASSERT(buf != nullptr);

    for (uint32_t i = 1; i < count; i++) {
        TSSwap(buf[i], buf[CRandom::dice_(i + 1, seed)]);
    }
}

void CRandom::shuffle_(char* str, CRndSeed& seed) {
    STORM_ASSERT(str != nullptr);
    CRandom::shuffle_(str, SStrLen(str), seed);
}

void CRandom::shuffle_(char* buf, uint32_t count, CRndSeed& seed) {
    Shuffle(buf, count, seed);
}

void CRandom::shuffle_(uint8_t* buf, uint32_t count, CRndSeed& seed) {
    Shuffle(buf, count, seed);
}

void CRandom::shuffle_(int16_t* buf, uint32_t count, CRndSeed& seed) {
    Shuffle(buf, count, seed);
}

void CRandom::shuffle_(uint16_t* buf, uint32_t count, CRndSeed& seed) {
    Shuffle(buf, count, seed);
}

void CRandom::shuffle_(int32_t* buf, uint32_t count, CRndSeed& seed) {
    Shuffle(buf, count, seed);
}

void CRandom::shuffle_(uint32_t* buf, uint32_t count, CRndSeed& seed) {
    Shuffle(buf, count, seed);
}

void CRandom::shuffle_(float* buf, uint32_t count, CRndSeed& seed) {
    Shuffle(buf, count, seed);
}

void CRandom::shuffle_(double* buf, uint32_t count, CRndSeed& seed) {
    Shuffle(buf, count, seed);
}

static const uint32_t RNDTABLE_BITS = 6; // of an index into s_rndTable
static const uint32_t RNDTABLE_MASK = ARRSIZE(s_rndTable) - 1;

uint32_t CRandom::lattice_(int32_t x) {
    uint32_t v = static_cast<uint32_t>(x);
    v ^= _rotl(v, 11) ^ _rotl(v, 21);
    uint32_t result = 0;

    for (int32_t i = 0; i < 4; i++) {
        result ^= _rotl(s_rndTable[(v >> (RNDTABLE_BITS * i)) & RNDTABLE_MASK], i);
    }

    return result;
}

uint32_t CRandom::lattice_(int32_t x, int32_t y) {
    return CRandom::lattice_(static_cast<int32_t>(x ^ _rotl(CRandom::lattice_(y), 4)));
}

uint32_t CRandom::lattice_(int32_t x, int32_t y, int32_t z) {
    return CRandom::lattice_(static_cast<int32_t>(x ^ _rotl(CRandom::lattice_(y, z), 4)));
}

uint32_t CRandom::lattice_(int32_t x, int32_t y, int32_t z, int32_t w) {
    return CRandom::lattice_(static_cast<int32_t>(x ^ _rotl(CRandom::lattice_(y, z, w), 4)));
}

void CRandom::lattice2_(int32_t x, uint32_t* vtx) {
    STORM_ASSERT(vtx != nullptr);
    vtx[0] = CRandom::lattice_(x);
    vtx[1] = CRandom::lattice_(x + 1);
}

void CRandom::lattice3_(int32_t x, uint32_t* vtx) {
    STORM_ASSERT(vtx != nullptr);

    for (int32_t i = 0; i < 3; i++) {
        vtx[i] = CRandom::lattice_(x - 1 + i);
    }
}

void CRandom::lattice4_(int32_t x, int32_t y, uint32_t* vtx) {
    STORM_ASSERT(vtx != nullptr);

    for (int32_t i = 0; i < 4; i++) {
        vtx[i] = CRandom::lattice_(x + (i & 1), y + (i >> 1));
    }
}

void CRandom::lattice9_(int32_t x, int32_t y, uint32_t* vtx) {
    STORM_ASSERT(vtx != nullptr);

    for (int32_t i = 0; i < 9; i++) {
        vtx[i] = CRandom::lattice_(x - 1 + i % 3, y - 1 + i / 3);
    }
}

void CRandom::lattice8_(int32_t x, int32_t y, int32_t z, uint32_t* vtx) {
    STORM_ASSERT(vtx != nullptr);

    for (int32_t i = 0; i < 8; i++) {
        vtx[i] = CRandom::lattice_(x + (i & 1), y + ((i >> 1) & 1), z + (i >> 2));
    }
}

void CRandom::lattice27_(int32_t x, int32_t y, int32_t z, uint32_t* vtx) {
    STORM_ASSERT(vtx != nullptr);

    for (int32_t i = 0; i < 27; i++) {
        vtx[i] = CRandom::lattice_(x - 1 + i % 3, y - 1 + (i / 3) % 3, z - 1 + i / 9);
    }
}

// Four bits of a lattice number as a slope, -1 to 1.
static const float fr4s[16] = {
    -1.0f, -0.8667f, -0.7333f, -0.6000f, -0.4667f, -0.3333f, -0.2000f, -0.0667f,
    0.0667f, 0.2000f, 0.3333f, 0.4667f, 0.6000f, 0.7333f, 0.8667f, 1.0f
};

// The difference of two of them as a value, 0 to 1, from -15: index it from the middle.
static const float s_fr4u[31] = {
    -1.0f, -0.9333f, -0.8667f, -0.8000f, -0.7333f, -0.6667f, -0.6000f, -0.5333f,
    -0.4667f, -0.4000f, -0.3333f, -0.2667f, -0.2000f, -0.1333f, -0.0667f, 0.0f,
    0.0667f, 0.1333f, 0.2000f, 0.2667f, 0.3333f, 0.4000f, 0.4667f, 0.5333f,
    0.6000f, 0.6667f, 0.7333f, 0.8000f, 0.8667f, 0.9333f, 1.0f
};

static const float* const fr4u = &s_fr4u[15];

// The difference of two of them as a slope, from -15: index it from the middle.
static const float s_fr4d[31] = {
    -2.0f, -1.8667f, -1.7333f, -1.6000f, -1.4667f, -1.3333f, -1.2000f, -1.0667f,
    -0.9333f, -0.8000f, -0.6667f, -0.5333f, -0.4000f, -0.2667f, -0.1333f, 0.0f,
    0.1333f, 0.2667f, 0.4000f, 0.5333f, 0.6667f, 0.8000f, 0.9333f, 1.0667f,
    1.2000f, 1.3333f, 1.4667f, 1.6000f, 1.7333f, 1.8667f, 2.0f
};

static const float* const fr4d = &s_fr4d[15];

// The weights of a cubic between two points of the grid (the three names are 0.5.3's locals).
struct SNoiseCurve {
    float p; // of the second value less the first
    float d0; // of the slope at the first
    float d1; // of the slope at the second

    explicit SNoiseCurve(float t) {
        float tt = t * t;
        this->p = (3.0f - (t + t)) * tt;
        this->d0 = (t - 2.0f) * tt + t;
        this->d1 = tt * t - tt;
    }

    float Blend(float v0, float v1, float slope0, float slope1) const {
        return (v1 - v0) * this->p + slope0 * this->d0 + slope1 * this->d1 + v0;
    }
};

// A value and its slopes along the two other axes, and along both, from one point of the grid to the next.
struct SNoiseEdge {
    float value;
    float slopeA;
    float slopeB;
    float slopeAB;
};

// What each four bits of a lattice number are in three dimensions, by the lowest one.
static const uint32_t NOISE_MASK = 0xF;

enum NOISE_BITS {
    NOISE_XYZ = 0,
    NOISE_YZ = 4,
    NOISE_XZ = 8,
    NOISE_Z = 12,
    NOISE_XY = 16,
    NOISE_Y = 20,
    NOISE_X = 24,
    NOISE_VALUE = 28
};

static float BlendSlope(uint32_t v0, uint32_t v1, uint32_t bits, uint32_t slopeBits, const SNoiseCurve& curve) {
    uint32_t s0 = (v0 >> bits) & NOISE_MASK;
    uint32_t s1 = (v1 >> bits) & NOISE_MASK;
    return fr4d[static_cast<int32_t>(s1 - s0)] * curve.p + fr4s[(v0 >> slopeBits) & NOISE_MASK] * curve.d0 + fr4s[(v1 >> slopeBits) & NOISE_MASK] * curve.d1 + fr4s[s0];
}

static float BlendValue(uint32_t v0, uint32_t v1, uint32_t slopeBits, const SNoiseCurve& curve) {
    uint32_t s0 = v0 >> NOISE_VALUE;
    uint32_t s1 = v1 >> NOISE_VALUE;
    return fr4u[static_cast<int32_t>(s1 - s0)] * curve.p + fr4s[(v0 >> slopeBits) & NOISE_MASK] * curve.d0 + fr4s[(v1 >> slopeBits) & NOISE_MASK] * curve.d1 + fr4u[s0];
}

static SNoiseEdge EdgeAlongX(uint32_t v0, uint32_t v1, const SNoiseCurve& x) {
    return { BlendValue(v0, v1, NOISE_X, x), BlendSlope(v0, v1, NOISE_Y, NOISE_XY, x), BlendSlope(v0, v1, NOISE_Z, NOISE_XZ, x), BlendSlope(v0, v1, NOISE_YZ, NOISE_XYZ, x) };
}

static SNoiseEdge EdgeAlongZ(uint32_t v0, uint32_t v1, const SNoiseCurve& z) {
    return { BlendValue(v0, v1, NOISE_Z, z), BlendSlope(v0, v1, NOISE_X, NOISE_XZ, z), BlendSlope(v0, v1, NOISE_Y, NOISE_YZ, z), BlendSlope(v0, v1, NOISE_XY, NOISE_XYZ, z) };
}

// What a sum is scaled by around the middle, to stay from 0 to 1 (names inferred).
static const float NOISE1_SCALE = 0.75f;
static const float NOISE3_SCALE = 0.625f;

static float SmoothNoise(float n, float scale) {
    n = n * scale + (1.0f - scale) * 0.5f;
    return (3.0f - (n + n)) * (n * n);
}

// The grid point before x, and how far x is past it.
static float SplitNoise(double x, int32_t& whole) {
    whole = static_cast<int32_t>(x);

    if (x < 0.0) {
        whole--;
    }

    return static_cast<float>(x - static_cast<double>(whole));
}

// In one and two dimensions a lattice number has its value in the high bits and slopes of equal size below.
enum {
    NOISE1_VALUE_BITS = 16,
    NOISE1_SLOPE_BITS = 16,
    NOISE2_VALUE_BITS = 11,
    NOISE2_SLOPE_BITS = 7,
    NOISE2_XY = 0,
    NOISE2_X = 7,
    NOISE2_Y = 14
};

static const uint32_t FLOAT_MANT_BITS = 23; // rmant's
static const uint32_t FLOAT_EXP_2 = 0x40000000; // the exponent of the floats from 2 to 4, as rexp is from 1 to 2

// The high bits, 0 to 1
static float ValueFromBits(uint32_t v, uint32_t count) {
    return static_cast<float>(v >> (32 - count)) * (1.0f / static_cast<float>(1 << count));
}

// The bits from the first one up as a float from 2 to 4, less 3: a slope. 0.5.3 leaves the 3 in and takes it off the sum.
static float SlopeFromBits(uint32_t v, uint32_t first, uint32_t count) {
    uint32_t bits = (((v >> first) << (FLOAT_MANT_BITS - count)) & rmant) | FLOAT_EXP_2;
    return *reinterpret_cast<float*>(&bits) - 3.0f;
}

float CRandom::noise_(double x) {
    int32_t xi;
    SNoiseCurve curve(SplitNoise(x, xi));
    uint32_t vtx[2];
    CRandom::lattice2_(xi, vtx);

    float n = curve.Blend(ValueFromBits(vtx[0], NOISE1_VALUE_BITS), ValueFromBits(vtx[1], NOISE1_VALUE_BITS),
        SlopeFromBits(vtx[0], 0, NOISE1_SLOPE_BITS), SlopeFromBits(vtx[1], 0, NOISE1_SLOPE_BITS));

    return SmoothNoise(n, NOISE1_SCALE);
}

float CRandom::noise_(double x, double y) {
    int32_t xi;
    int32_t yi;
    SNoiseCurve curveX(SplitNoise(x, xi));
    SNoiseCurve curveY(SplitNoise(y, yi));
    uint32_t vtx[4];
    CRandom::lattice4_(xi, yi, vtx);

    float value[2];
    float slope[2];

    for (int32_t i = 0; i < 2; i++) {
        uint32_t v0 = vtx[2 * i];
        uint32_t v1 = vtx[2 * i + 1];
        value[i] = curveX.Blend(ValueFromBits(v0, NOISE2_VALUE_BITS), ValueFromBits(v1, NOISE2_VALUE_BITS),
            SlopeFromBits(v0, NOISE2_X, NOISE2_SLOPE_BITS), SlopeFromBits(v1, NOISE2_X, NOISE2_SLOPE_BITS));
        slope[i] = curveX.Blend(SlopeFromBits(v0, NOISE2_Y, NOISE2_SLOPE_BITS), SlopeFromBits(v1, NOISE2_Y, NOISE2_SLOPE_BITS),
            SlopeFromBits(v0, NOISE2_XY, NOISE2_SLOPE_BITS), SlopeFromBits(v1, NOISE2_XY, NOISE2_SLOPE_BITS));
    }

    // SmoothNoise with NOISE3_SCALE, but multiplied into its constants and rounded, as 0.5.3 has it.
    static const float OFFSET = 0.3f; // (1 - scale) / (2 * scale)
    static const float SQUARE = 1.17188f; // 3 * scale^2
    static const float CUBE = 0.48828f; // 2 * scale^3
    float n = curveY.Blend(value[0], value[1], slope[0], slope[1]) + OFFSET;
    return (SQUARE - n * CUBE) * (n * n);
}

float CRandom::noise_(double x, double y, double z) {
    int32_t xi;
    int32_t yi;
    int32_t zi;
    SNoiseCurve curveX(SplitNoise(x, xi));
    SNoiseCurve curveY(SplitNoise(y, yi));
    SNoiseCurve curveZ(SplitNoise(z, zi));
    uint32_t vtx[8];
    CRandom::lattice8_(xi, yi, zi, vtx);

    SNoiseEdge edge[4];

    for (int32_t i = 0; i < 4; i++) {
        edge[i] = EdgeAlongX(vtx[2 * i], vtx[2 * i + 1], curveX);
    }

    float value0 = curveZ.Blend(edge[0].value, edge[2].value, edge[0].slopeB, edge[2].slopeB);
    float value1 = curveZ.Blend(edge[1].value, edge[3].value, edge[1].slopeB, edge[3].slopeB);
    float slope0 = curveZ.Blend(edge[0].slopeA, edge[2].slopeA, edge[0].slopeAB, edge[2].slopeAB);
    float slope1 = curveZ.Blend(edge[1].slopeA, edge[3].slopeA, edge[1].slopeAB, edge[3].slopeAB);

    return SmoothNoise(curveY.Blend(value0, value1, slope0, slope1), NOISE3_SCALE);
}

// The slope of a SNoiseCurve::Blend at p (name inferred: 0.5.3 writes it out).
static float BlendDerivative(float p, float v0, float v1, float slope0, float slope1) {
    float pp = p - p * p;
    float q = p - 3.0f * pp;
    return slope0 * (q - (p + p) + 1.0f) + (v1 - v0) * 6.0f * pp + slope1 * q;
}

// d.x is off in 0.5.3 and in Warcraft III, and here as there: they take the slopes along x for the ones along y, and the
// other way round. d.y and d.z are right.
float CRandom::noise_(double x, double y, double z, C3Vector& d) {
    int32_t xi;
    int32_t yi;
    int32_t zi;
    SNoiseCurve curveX(SplitNoise(x, xi));
    SNoiseCurve curveY(SplitNoise(y, yi));
    SNoiseCurve curveZ(SplitNoise(z, zi));
    uint32_t vtx[8];
    CRandom::lattice8_(xi, yi, zi, vtx);

    SNoiseEdge edgeX[4];
    SNoiseEdge edgeZ[4];

    for (int32_t i = 0; i < 4; i++) {
        edgeX[i] = EdgeAlongX(vtx[2 * i], vtx[2 * i + 1], curveX);
        edgeZ[i] = EdgeAlongZ(vtx[i], vtx[i + 4], curveZ);
    }

    float value0 = curveZ.Blend(edgeX[0].value, edgeX[2].value, edgeX[0].slopeB, edgeX[2].slopeB);
    float value1 = curveZ.Blend(edgeX[1].value, edgeX[3].value, edgeX[1].slopeB, edgeX[3].slopeB);
    float slope0 = curveZ.Blend(edgeX[0].slopeA, edgeX[2].slopeA, edgeX[0].slopeAB, edgeX[2].slopeAB);
    float slope1 = curveZ.Blend(edgeX[1].slopeA, edgeX[3].slopeA, edgeX[1].slopeAB, edgeX[3].slopeAB);

    d.x = BlendDerivative(curveX.p,
        curveY.Blend(edgeZ[0].value, edgeZ[2].value, edgeZ[0].slopeA, edgeZ[2].slopeA),
        curveY.Blend(edgeZ[1].value, edgeZ[3].value, edgeZ[1].slopeA, edgeZ[3].slopeA),
        curveY.Blend(edgeZ[0].slopeB, edgeZ[2].slopeB, edgeZ[0].slopeAB, edgeZ[2].slopeAB),
        curveY.Blend(edgeZ[1].slopeB, edgeZ[3].slopeB, edgeZ[1].slopeAB, edgeZ[3].slopeAB));
    d.y = BlendDerivative(curveY.p, value0, value1, slope0, slope1);
    d.z = BlendDerivative(curveZ.p,
        curveY.Blend(edgeX[0].value, edgeX[1].value, edgeX[0].slopeA, edgeX[1].slopeA),
        curveY.Blend(edgeX[2].value, edgeX[3].value, edgeX[2].slopeA, edgeX[3].slopeA),
        curveY.Blend(edgeX[0].slopeB, edgeX[1].slopeB, edgeX[0].slopeAB, edgeX[1].slopeAB),
        curveY.Blend(edgeX[2].slopeB, edgeX[3].slopeB, edgeX[2].slopeAB, edgeX[3].slopeAB));

    return SmoothNoise(curveY.Blend(value0, value1, slope0, slope1), NOISE3_SCALE);
}

float CRandom::turbulence_(double x, double y, double z, C3Vector& d, uint32_t unused) {
    static const double MAX_SCALE = 16.0; // of the last octave
    static const float TOTAL_WEIGHT = 1.0f + 1.0f / 2 + 1.0f / 4 + 1.0f / 8 + 1.0f / 16;
    float n = CRandom::noise_(x, y, z, d);
    float weight = 0.5f;

    for (double scale = 2.0; scale <= MAX_SCALE; scale += scale) {
        C3Vector td;
        n += CRandom::noise_(x * scale, y * scale, z * scale, td) * weight;
        d.x += td.x;
        d.y += td.y;
        d.z += td.z;
        weight *= 0.5f;
    }

    return n * (1.0f / TOTAL_WEIGHT);
}

#endif
