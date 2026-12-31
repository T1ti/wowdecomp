#include <cstdint>
#include <cstring>
#include <new>
#include "SBig.h"
#include "Engine/Source/Storm/H/storm.h"

static const uint64_t SMALL_BOUND = 0x100000000ULL; // (inferred)

// INLINED
inline uint32_t ExtractLowPart(uint64_t& value) {
    uint32_t low = static_cast<uint32_t>(value);
    value >>= 32;
    return low;
}

// INLINED
inline uint32_t ExtractLowPartSx(uint64_t& value) {
    uint32_t low = static_cast<uint32_t>(value);
    value >>= 32;

    if (value >= 0x80000000) {
        value |= 0xFFFFFFFF00000000ULL;
    }

    return low;
}

// INLINED
inline uint32_t ExtractLowPartLargeSum(uint64_t& value, uint64_t add) {
    value += add;
    uint32_t carry = value < add;
    uint32_t low = ExtractLowPart(value);
    value += static_cast<uint64_t>(carry) << 32;
    return low;
}

// INLINED
inline void InsertLowPart(uint64_t& value, uint32_t low) {
    value = (value << 32) + low;
}

// INLINED
inline uint64_t MakeLarge(uint32_t low, uint32_t high) {
    return low + (static_cast<uint64_t>(high) << 32);
}

// VERIFY: 336fa318 auto
// OFFSET: 0x0077ACF0
uint32_t BigBuffer::operator[](uint32_t index) const {
    return this->IsUsed(index) ? this->m_data[index + this->m_offset] : 0;
}

// VERIFY: 0e1a40be manual
// OFFSET: 0x0077AD10
static int32_t Compare(const BigBuffer& a, const BigBuffer& b) {
    int32_t result = 0;

    for (uint32_t i = 0; a.IsUsed(i) || b.IsUsed(i); ++i) {
        if (a[i] != b[i]) {
            result = b[i] < a[i] ? 1 : -1;
        }
    }

    return result;
}

// VERIFY: c8057a1f manual
// OFFSET: 0x0077ADD0
static uint32_t HighBitPos(const BigBuffer& a) {
    uint32_t index = a.Count();

    while (index) {
        --index;

        if (a[index]) {
            uint32_t mask = 0x80000000;

            for (uint32_t bit = 32; bit; mask >>= 1) {
                --bit;

                if (a[index] & mask) {
                    return bit + 32 * index;
                }
            }
        }
    }

    return 0;
}

// VERIFY: 651dfc15 auto
// OFFSET: 0x0077AE60
int32_t STORMAPI SBigCompare(const BigData* a, const BigData* b) {
    return Compare(a->Primary(), b->Primary());
}

// VERIFY: 11441f7a manual
// OFFSET: 0x0077AE80
BigStack::~BigStack() {
}

// VERIFY: f5cce634 manual
// OFFSET: 0x0077AEC0
void BigBuffer::GrowToFit(uint32_t index) {
    this->m_data.GrowToFit(index + this->m_offset, 1);
}

// VERIFY: 682c9785 auto
// OFFSET: 0x0077AF30
void BigBuffer::SetCount(uint32_t count) {
    this->m_data.SetCount(count + this->m_offset);
}

// VERIFY: ede94cab manual
// OFFSET: 0x0077AF80
void BigBuffer::Trim() const {
    while (this->Count() && !*this->m_data.Top()) {
        this->m_data.SetCount(this->m_data.Count() - 1);
    }
}

// VERIFY: d5065bc4 manual
// OFFSET: 0x0077AFF0
BigStack::BigStack() {
    this->m_used = 0;
}

// VERIFY: 5ff3c6ab manual
// OFFSET: 0x0077B020
static void Add(BigBuffer& a, const BigBuffer& b, const BigBuffer& c) {
    uint64_t carry = 0;
    uint32_t i = 0;

    for (; carry || b.IsUsed(i) || c.IsUsed(i); ++i) {
        carry += static_cast<uint64_t>(b[i]) + c[i];
        a[i] = ExtractLowPart(carry);
    }

    a.SetCount(i);
}

// VERIFY: 22a6a2d4 manual
// OFFSET: 0x0077B160
static void Div(BigBuffer& a, uint32_t* b, const BigBuffer& c, uint64_t d) {
    STORM_ASSERT(d <= SMALL_BOUND);

    a.SetCount(c.Count());

    uint64_t data = 0;
    uint32_t i = c.Count();

    while (i) {
        --i;
        InsertLowPart(data, c[i]);
        a[i] = static_cast<uint32_t>(data / d);
        data %= d;
    }

    a.Trim();
    *b = static_cast<uint32_t>(data);
}

// VERIFY: 897eab1f manual
// OFFSET: 0x0077B2B0
static void Mul(BigBuffer& a, const BigBuffer& b, uint64_t c) {
    STORM_ASSERT(c <= SMALL_BOUND);

    uint64_t carry = 0;
    uint32_t i = 0;

    for (; carry || b.IsUsed(i); ++i) {
        carry += b[i] * c;
        a[i] = ExtractLowPart(carry);
    }

    a.SetCount(i);
}

// VERIFY: 830bd17e manual
// OFFSET: 0x0077B3E0
static void Sub(BigBuffer& a, const BigBuffer& b, const BigBuffer& c) {
    uint64_t borrow = 0;
    uint32_t i = 0;

    for (; b.IsUsed(i) || c.IsUsed(i); ++i) {
        borrow += b[i] - static_cast<uint64_t>(c[i]);
        a[i] = ExtractLowPartSx(borrow);
    }

    a.SetCount(i);
}

// INLINED
inline void SetZero(BigBuffer& a) {
    a.Clear();
}

// VERIFY: 6eea81e3 manual
// OFFSET: 0x0077B530
static void SetOne(BigBuffer& a) {
    a.SetCount(1);
    a[0] = 1;
}

// VERIFY: e9adca71 manual
// OFFSET: 0x0077B590
static void Shl(BigBuffer& a, const BigBuffer& b, uint32_t c) {
    uint32_t cWords = c >> 5;
    uint32_t cBits = c & 0x1F;
    uint32_t aCount = b.Count() + cWords + 1;
    uint32_t aIndex = aCount;

    while (aIndex) {
        --aIndex;
        uint32_t value = 0;

        if (aIndex >= cWords) {
            value = b[aIndex - cWords] << cBits;

            if (aIndex > cWords) {
                if (cBits) {
                    value += b[aIndex - cWords - 1] >> (32 - cBits);
                }
            }
        }

        a[aIndex] = value;
    }

    a.SetCount(aCount);
    a.Trim();
}

// VERIFY: 47db10a2 manual
// OFFSET: 0x0077B700
static void Shr(BigBuffer& a, const BigBuffer& b, uint32_t c) {
    uint32_t cWords = c >> 5;
    uint32_t cBits = c & 0x1F;
    uint32_t i = 0;

    for (; b.IsUsed(i + cWords); ++i) {
        uint32_t value = b[i + cWords] >> cBits;

        if (cBits) {
            value += b[i + cWords + 1] << (32 - cBits);
        }

        a[i] = value;
    }

    a.SetCount(i);
}

// VERIFY: 11b22bb4 manual
// OFFSET: 0x0077B7F0
static void FromBinary(BigBuffer& a, const void* data, uint32_t bytes) {
    a.Clear();

    for (uint32_t i = 0; i < bytes; ++i) {
        uint32_t byte = static_cast<const uint8_t*>(data)[i];
        a[i >> 2] = ((i & 3) ? a[i >> 2] : 0) + (byte << (8 * (i & 3)));
    }
}

// VERIFY: fff4feab manual
// OFFSET: 0x0077B8B0
static void FromUnsigned(BigBuffer& a, uint32_t value) {
    a[0] = value;
    a.SetCount(1);
}

// VERIFY: d83c0bf3 manual
// OFFSET: 0x0077B910
static void ToBinaryAppend(TSGrowableArray<uint8_t>& output, const BigBuffer& a) {
    for (uint32_t i = 0; i < 4 * a.Count(); ++i) {
        uint32_t value = a[i >> 2] >> (8 * (i & 3));

        if (value || (i >> 2) + 1 < a.Count()) {
            *output.New() = static_cast<uint8_t>(value);
        }
    }
}

// INLINED
inline void ToBinary(TSGrowableArray<uint8_t>& output, const BigBuffer& a) {
    output.SetCount(0);
    ToBinaryAppend(output, a);
}

// VERIFY: 87a135f6 auto
// OFFSET: 0x0077B9E0
void STORMAPI SBigAdd(BigData* a, const BigData* b, const BigData* c) {
    Add(a->Primary(), b->Primary(), c->Primary());
}

// VERIFY: fb1a64d7 manual
// OFFSET: 0x0077BA00
void STORMAPI SBigBitLen(BigData* a, uint32_t* bits) {
    BigBuffer& buffer = a->Primary();
    buffer.Trim();

    uint32_t index = buffer.Count() - 1;
    uint32_t& high = buffer[index];
    uint32_t bit = 31;

    do {
        if ((1 << bit) & high) {
            break;
        }

        --bit;
    } while (bit);

    *bits = 32 * index + bit + 1;
}

// VERIFY: aa2a87ff auto
// OFFSET: 0x0077BA60
void STORMAPI SBigFromBinary(BigData* num, const void* data, uint32_t bytes) {
    FromBinary(num->Primary(), data, bytes);
}

// VERIFY: 44b810ee auto
// OFFSET: 0x0077BA80
void STORMAPI SBigFromUnsigned(BigData* num, uint32_t val) {
    FromUnsigned(num->Primary(), val);
}

// VERIFY: 24073771 auto
// OFFSET: 0x0077BAA0
void STORMAPI SBigSub(BigData* a, const BigData* b, const BigData* c) {
    Sub(a->Primary(), b->Primary(), c->Primary());
}

// VERIFY: 36845b67 manual
// OFFSET: 0x0077BAC0
static void Div(BigBuffer& a, BigBuffer& b, const BigBuffer& c, const BigBuffer& d, BigStack& stack) {
    c.Trim();
    d.Trim();

    uint32_t cCount = c.Count();
    uint32_t dCount = d.Count();

    if (dCount > cCount) {
        b = c;
        SetZero(a);
        return;
    }

    if (dCount <= 1) {
        Div(a, &b[0], c, d[0]);
        b.SetCount(1);
        return;
    }

    uint32_t allocCount = 0;
    BigBuffer& cc = stack.Alloc(&allocCount);
    BigBuffer& dd = stack.Alloc(&allocCount);
    BigBuffer& work = stack.Alloc(&allocCount);

    uint32_t shift = 31 - (HighBitPos(d) & 0x1F);
    Shl(cc, c, shift);
    Shl(dd, d, shift);

    uint32_t t = dd[dCount - 1] + 1;
    uint32_t index = cCount - dCount + 1;
    a.SetCount(index);

    while (index) {
        --index;
        a.SetOffset(index);
        cc.SetOffset(index);

        if (t) {
            a[0] = static_cast<uint32_t>(MakeLarge(cc[dCount - 1], cc[dCount]) / t);
        } else {
            a[0] = cc[dCount];
        }

        if (a[0]) {
            Mul(work, dd, a[0]);
            Sub(cc, cc, work);
        }

        while (cc[dCount] || Compare(cc, dd) >= 0) {
            ++a[0];
            Sub(cc, cc, dd);
        }
    }

    Shr(b, cc, shift);
    b.Trim();
    stack.Free(allocCount);
}

// VERIFY: 1e6799f2 manual
// OFFSET: 0x0077BEE0
void STORMAPI SBigMod(BigData* a, const BigData* b, const BigData* c) {
    uint32_t allocCount = 0;
    BigBuffer& scratch = a->Stack().Alloc(&allocCount);
    Div(scratch, a->Primary(), b->Primary(), c->Primary(), a->Stack());
    a->Stack().Free(allocCount);
}

// VERIFY: 028bbc8d manual
// OFFSET: 0x0077BF20
void STORMAPI SBigNew(BigData** num) {
    *num = new (SMemAlloc(sizeof(BigData), __FILE__, __LINE__, 0)) BigData;
}

// VERIFY: 79d5340d manual
// OFFSET: 0x0077BF90
void STORMAPI SBigToBinaryBuffer(const BigData* num, void* data, uint32_t maxBytes, uint32_t* bytes) {
    TSGrowableArray<uint8_t>& output = num->Output();
    ToBinary(output, num->Primary());

    uint32_t count = maxBytes;

    if (output.Count() < maxBytes) {
        count = output.Count();
    }

    memcpy(data, output.Ptr(), count);

    if (bytes) {
        *bytes = count;
    }
}

// VERIFY: 9ea7a3ce manual
// OFFSET: 0x0077BFF0
static void Mul(BigBuffer& a, const BigBuffer& b, const BigBuffer& c, BigStack& stack) {
    BigBuffer& aa = stack.MakeDistinct(a, &a == &b || &a == &c);
    aa.Clear();

    for (uint32_t bIndex = 0; b.IsUsed(bIndex); ++bIndex) {
        uint64_t carry = 0;
        uint32_t cIndex = 0;

        for (; c.IsUsed(cIndex); ++cIndex) {
            carry += aa[bIndex + cIndex] + static_cast<uint64_t>(b[bIndex]) * c[cIndex];
            aa[bIndex + cIndex] = ExtractLowPart(carry);
        }

        aa[bIndex + cIndex] = ExtractLowPart(carry);
    }

    stack.UnmakeDistinct(a, aa);
}

// VERIFY: b51dbf98 manual
// OFFSET: 0x0077C330
static void Square(BigBuffer& a, const BigBuffer& b, BigStack& stack) {
    BigBuffer& aa = stack.MakeDistinct(a, &a == &b);
    aa.Clear();

    for (uint32_t i = 0; b.IsUsed(i); ++i) {
        uint64_t carry = 0;
        uint32_t j = 0;

        for (; j <= i; ++j) {
            uint64_t mul = static_cast<uint64_t>(b[i]) * b[j];
            uint64_t add = mul + aa[i + j];

            if (j < i) {
                carry += mul;
            }

            aa[i + j] = ExtractLowPartLargeSum(carry, add);
        }

        aa[i + j] = ExtractLowPart(carry);
    }

    stack.UnmakeDistinct(a, aa);
}

// VERIFY: 93c23957 manual
// OFFSET: 0x0077C6A0
void STORMAPI SBigDel(BigData* num) {
    delete num;
}

// VERIFY: 730b3f70 auto
// OFFSET: 0x0077C700
void STORMAPI SBigMul(BigData* a, const BigData* b, const BigData* c) {
    Mul(a->Primary(), b->Primary(), c->Primary(), a->Stack());
}

// INLINED
inline void MulMod(BigBuffer& a, const BigBuffer& b, const BigBuffer& c, const BigBuffer& d, BigStack& stack) {
    uint32_t allocCount = 0;
    BigBuffer& temp = stack.Alloc(&allocCount);
    Mul(temp, b, c, stack);
    Div(temp, a, temp, d, stack);
    stack.Free(allocCount);
}

// VERIFY: 1a9c7b91 manual
// OFFSET: 0x0077C720
static void PowMod(BigBuffer& a, const BigBuffer& b, const BigBuffer& c, const BigBuffer& d, BigStack& stack) {
    c.Trim();

    if (!c.Count()) {
        SetOne(a);
        return;
    }

    uint32_t allocCount = 0;
    BigBuffer& temp = stack.Alloc(&allocCount);
    BigBuffer& b2 = stack.Alloc(&allocCount);
    BigBuffer& b3 = stack.Alloc(&allocCount);
    BigBuffer& aa = stack.MakeDistinct(a, &a == &b || &a == &c || &a == &d);

    MulMod(b2, b, b, d, stack);
    MulMod(b3, b2, b, d, stack);

    const BigBuffer* bPower[3] = { &b, &b2, &b3 };
    SetOne(aa);

    uint32_t cIndex = c.Count();

    while (cIndex) {
        --cIndex;
        uint32_t ci = c[cIndex];
        uint32_t ciBits = 32;

        if (cIndex + 1 == c.Count()) {
            while (!(ci & 0xC0000000)) {
                ci <<= 2;
                ciBits -= 2;
            }
        }

        for (uint32_t bit = 0; bit < ciBits; bit += 2) {
            Square(aa, aa, stack);
            Div(temp, aa, aa, d, stack);
            Square(aa, aa, stack);
            Div(temp, aa, aa, d, stack);

            if (ci >> 30) {
                MulMod(aa, aa, *bPower[(ci >> 30) - 1], d, stack);
            }

            ci <<= 2;
        }
    }

    stack.UnmakeDistinct(a, aa);
    stack.Free(allocCount);
}

// VERIFY: 07b073f1 auto
// OFFSET: 0x0077C980
void STORMAPI SBigPowMod(BigData* a, const BigData* b, const BigData* c, const BigData* d) {
    PowMod(a->Primary(), b->Primary(), c->Primary(), d->Primary(), a->Stack());
}

#if defined(WOWDECOMP_TOOL_FEATURES)
// The rest of the big number API. 3.3.5 only links what its login and signatures need; names, order of the
// arguments and bodies are those of 0.5.3 (0x0065E440-0x006610A0).
static const uint32_t SMALL_PRIMES[171] = {
    3, 5, 7, 11, 13, 17, 19, 23, 29, 31, 37, 41, 43, 47, 53, 59, 61, 67,
    71, 73, 79, 83, 89, 97, 101, 103, 107, 109, 113, 127, 131, 137, 139, 149, 151, 157,
    163, 167, 173, 179, 181, 191, 193, 197, 199, 211, 223, 227, 229, 233, 239, 241, 251, 257,
    263, 269, 271, 277, 281, 283, 293, 307, 311, 313, 317, 331, 337, 347, 349, 353, 359, 367,
    373, 379, 383, 389, 397, 401, 409, 419, 421, 431, 433, 439, 443, 449, 457, 461, 463, 467,
    479, 487, 491, 499, 503, 509, 521, 523, 541, 547, 557, 563, 569, 571, 577, 587, 593, 599,
    601, 607, 613, 617, 619, 631, 641, 643, 647, 653, 659, 661, 673, 677, 683, 691, 701, 709,
    719, 727, 733, 739, 743, 751, 757, 761, 769, 773, 787, 797, 809, 811, 821, 823, 827, 829,
    839, 853, 857, 859, 863, 877, 881, 883, 887, 907, 911, 919, 929, 937, 941, 947, 953, 967,
    971, 977, 983, 991, 997, 1009, 1013, 1019, 1021,
};

static const uint32_t FERMAT_WITNESS[1] = { 2 };

// (names inferred)
static const uint32_t MILLER_RABIN_WITNESSES = 6; // the first small primes
static const uint32_t RAND_WORDS = 2; // of Rand's seed
static const uint32_t DECIMAL = 10;
static const uint32_t STREAM_BASE = 255; // of a stream's length
static const uint8_t STREAM_LENGTH_END = 0xFF; // no digit of that base

static void Add(BigBuffer& a, const BigBuffer& b, uint32_t c) {
    uint64_t carry = c;
    uint32_t i = 0;

    for (; carry || b.IsUsed(i); ++i) {
        carry += b[i];
        a[i] = ExtractLowPart(carry);
    }

    a.SetCount(i);
}

static void Sub(BigBuffer& a, const BigBuffer& b, uint32_t c) {
    uint64_t borrow = 0 - static_cast<uint64_t>(c);
    uint32_t i = 0;

    for (; b.IsUsed(i); ++i) {
        borrow += b[i];
        a[i] = ExtractLowPartSx(borrow);
    }

    a.SetCount(i);
    STORM_ASSERT(!borrow);
}

static void And(BigBuffer& a, const BigBuffer& b, const BigBuffer& c) {
    uint32_t i = 0;

    for (; b.IsUsed(i) || c.IsUsed(i); ++i) {
        a[i] = b[i] & c[i];
    }

    a.SetCount(i);
}

static void Or(BigBuffer& a, const BigBuffer& b, const BigBuffer& c) {
    uint32_t i = 0;

    for (; b.IsUsed(i) || c.IsUsed(i); ++i) {
        a[i] = b[i] | c[i];
    }

    a.SetCount(i);
}

static void Xor(BigBuffer& a, const BigBuffer& b, const BigBuffer& c) {
    uint32_t i = 0;

    for (; b.IsUsed(i) || c.IsUsed(i); ++i) {
        a[i] = b[i] ^ c[i];
    }

    a.SetCount(i);
}

static void Not(BigBuffer& a, const BigBuffer& b) {
    uint32_t i = 0;

    for (; b.IsUsed(i); ++i) {
        a[i] = ~b[i];
    }

    a.SetCount(i);
}

static int32_t Compare(const BigBuffer& a, uint32_t b) {
    a.Trim();

    if (a.Count() > 1) {
        return 1;
    }

    if (a[0] == b) {
        return 0;
    }

    return b < a[0] ? 1 : -1;
}

static int32_t IsEven(const BigBuffer& a) {
    return !a.Count() || !(a[0] & 1);
}

static int32_t IsOdd(const BigBuffer& a) {
    a.Trim();
    return a.Count() && (a[0] & 1);
}

static int32_t IsOne(const BigBuffer& a) {
    a.Trim();
    return a.Count() == 1 && a[0] == 1;
}

static int32_t IsZero(const BigBuffer& a) {
    a.Trim();
    return !a.Count();
}

static uint32_t LowBitPos(const BigBuffer& a) {
    for (uint32_t index = 0; index < a.Count(); ++index) {
        if (!a[index]) {
            continue;
        }

        for (uint32_t bit = 0; bit < 32; ++bit) {
            if (a[index] & (1u << bit)) {
                return 32 * index + bit;
            }
        }
    }

    return 0;
}

static void Set2Exp(BigBuffer& a, uint32_t b) {
    uint32_t words = b >> 5;
    uint32_t i = 0;

    for (; i < words; ++i) {
        a[i] = 0;
    }

    a[i] = 1u << (b & 0x1F);
    a.SetCount(i + 1);
}

static void Gcd(BigBuffer& a, const BigBuffer& b, const BigBuffer& c, BigStack& stack) {
    uint32_t allocCount = 0;
    BigBuffer& remainder = stack.Alloc(&allocCount);
    BigBuffer& divisor = stack.Alloc(&allocCount);

    // The copies are taken before a is written: a may be b or c.
    if (Compare(b, c) <= 0) {
        divisor = b;
        a = c;
    } else {
        divisor = c;
        a = b;
    }

    BigBuffer& quotient = stack.Alloc(&allocCount);

    while (!IsZero(divisor)) {
        Div(quotient, remainder, a, divisor, stack);
        a = divisor;
        divisor = remainder;
    }

    stack.Free(allocCount);
}

static void InvMod(BigBuffer& a, const BigBuffer& b, const BigBuffer& c, BigStack& stack) {
    uint32_t allocCount = 0;
    BigBuffer& v1 = stack.Alloc(&allocCount);
    BigBuffer& u3 = stack.Alloc(&allocCount);
    BigBuffer& v3 = stack.Alloc(&allocCount);
    BigBuffer& t1 = stack.Alloc(&allocCount);
    BigBuffer& t3 = stack.Alloc(&allocCount);

    u3 = b;
    v3 = c;
    SetOne(a);
    SetZero(v1);
    int32_t sign = 1;

    while (!IsZero(v3)) {
        Div(t1, t3, u3, v3, stack);
        Mul(t1, t1, v1, stack);
        Add(t1, a, t1);
        a = v1;
        v1 = t1;
        u3 = v3;
        v3 = t3;
        sign = -sign;
    }

    if (sign < 0) {
        Sub(a, c, a);
    }

    stack.Free(allocCount);
}

static void Pow(BigBuffer& a, const BigBuffer& b, uint32_t c, BigStack& stack) {
    uint32_t bit = c;

    for (uint32_t rest = c & (c - 1); rest; rest &= rest - 1) {
        bit = rest;
    }

    BigBuffer& aa = stack.MakeDistinct(a, &a == &b);
    aa = b;

    while (bit > 1) {
        Mul(aa, aa, aa, stack);
        bit >>= 1;

        if (bit & c) {
            Mul(aa, aa, b, stack);
        }
    }

    stack.UnmakeDistinct(a, aa);
}

// Trial division, Miller-Rabin with the first six small primes, then one Fermat test. 2 counts as even, not as a prime.
static int32_t IsPrime(const BigBuffer& a, BigStack& stack) {
    uint32_t allocCount = 0;
    BigBuffer& a1 = stack.Alloc(&allocCount);
    BigBuffer& m = stack.Alloc(&allocCount);
    BigBuffer& t = stack.Alloc(&allocCount);
    BigBuffer& witness = stack.Alloc(&allocCount);

    a.Trim();
    int32_t prime = !IsZero(a) && (a[0] & 1);

    for (uint32_t i = 0; prime && i < ARRSIZE(SMALL_PRIMES); ++i) {
        uint32_t remainder;
        Div(t, &remainder, a, SMALL_PRIMES[i]);

        if (!remainder && !IsOne(t)) {
            prime = 0;
        }
    }

    if (prime) {
        Sub(a1, a, 1u);
        m = a1;
        uint32_t b = LowBitPos(m);

        if (b) {
            Shr(m, m, b);
        }

        for (uint32_t i = 0; prime && i < MILLER_RABIN_WITNESSES; ++i) {
            FromUnsigned(witness, SMALL_PRIMES[i]);

            if (Compare(witness, a) >= 0) {
                break;
            }

            PowMod(t, witness, m, a, stack);

            if (IsOne(t)) {
                continue;
            }

            for (uint32_t j = 1; Compare(t, a1); ++j) {
                if (j == b) {
                    prime = 0;
                    break;
                }

                MulMod(t, t, t, a, stack);

                if (IsOne(t)) {
                    prime = 0;
                    break;
                }
            }
        }

        for (uint32_t i = 0; prime && i < ARRSIZE(FERMAT_WITNESS); ++i) {
            FromUnsigned(witness, FERMAT_WITNESS[i]);
            PowMod(t, witness, a, a, stack);

            if (Compare(t, witness)) {
                prime = 0;
            }
        }
    }

    stack.Free(allocCount);
    return prime;
}

// Finds a prime of the given number of bits, with its two high bits set, from the random number c. a - 1 has no
// common divisor with d (the public exponent) unless d is one.
static void FindPrime(BigBuffer& a, uint32_t bits, const BigBuffer& c, const BigBuffer& d, BigStack& stack) {
    uint32_t allocCount = 0;
    BigBuffer& range = stack.Alloc(&allocCount);
    BigBuffer& high = stack.Alloc(&allocCount);
    BigBuffer& temp = stack.Alloc(&allocCount);

    Set2Exp(range, bits - 2);
    Set2Exp(high, bits - 1);
    Add(high, high, range);
    Div(temp, a, c, range, stack);
    Add(a, a, high);

    if (IsEven(a)) {
        Add(a, a, 1u);
    }

    Add(high, high, range);
    Sub(high, high, 2u);

    while (true) {
        if (IsPrime(a, stack)) {
            if (IsOne(d)) {
                break;
            }

            Sub(temp, a, 1u);
            Gcd(temp, temp, d, stack);

            if (IsOne(temp)) {
                break;
            }
        }

        Add(a, a, 2u);

        if (Compare(a, high) > 0) {
            Sub(a, a, range);
        }
    }

    stack.Free(allocCount);
}

// A repeatable generator, not a secure one: the result is below d, and the seed advances.
static void Rand(BigBuffer& a, const BigBuffer& d, BigBuffer& seed, BigStack& stack) {
    static const uint8_t initSeed[RAND_WORDS * sizeof(uint32_t)] = { 0xB5, 0x3B, 0x12, 0x1F, 0xE5, 0x55, 0x9A, 0x15 };
    static const uint8_t initMul[RAND_WORDS * sizeof(uint32_t)] = { 0x50, 0x46, 0x00, 0x00, 0x69, 0x90, 0x00, 0x00 };

    uint32_t allocCount = 0;
    BigBuffer& mul = stack.Alloc(&allocCount);
    BigBuffer& temp = stack.Alloc(&allocCount);
    BigBuffer& aa = stack.MakeDistinct(a, &a == &d || &a == &seed);
    BigBuffer& ss = stack.MakeDistinct(seed, &seed == &d);

    ss.Trim();
    int32_t useInitSeed = ss.Count() < RAND_WORDS;
    ss.SetCount(RAND_WORDS);

    if (useInitSeed) {
        memcpy(&ss[0], initSeed, sizeof(initSeed));
    }

    mul.SetCount(RAND_WORDS);
    memcpy(&mul[0], initMul, sizeof(initMul));

    d.Trim();
    aa.Clear();

    for (uint32_t i = 0; i < d.Count(); ++i) {
        Mul(ss, ss, mul, stack);
        Shr(temp, ss, 16);
        Add(ss, temp, ss);
        ss.SetCount(RAND_WORDS);
        Shl(aa, aa, 32);
        Add(aa, aa, ss);
        Shr(temp, ss, 32);
        Add(aa, aa, temp);
    }

    Div(temp, aa, aa, d, stack);
    stack.UnmakeDistinct(seed, ss);
    stack.UnmakeDistinct(a, aa);
    stack.Free(allocCount);
}

static void FromStr(BigBuffer& a, const char* str) {
    SetZero(a);

    while (*str) {
        Mul(a, a, DECIMAL);
        Add(a, a, static_cast<uint32_t>(*str++ - '0'));
    }
}

static void ToStr(TSGrowableArray<uint8_t>& output, const BigBuffer& a, BigStack& stack) {
    uint32_t allocCount = 0;
    BigBuffer& temp = stack.Alloc(&allocCount);
    temp = a;
    output.SetCount(0);

    do {
        uint32_t remainder;
        Div(temp, &remainder, temp, DECIMAL);
        *output.New() = static_cast<uint8_t>(remainder + '0');
    } while (Compare(temp, 0u));

    uint32_t count = output.Count();

    for (uint32_t i = 0; i < count >> 1; ++i) {
        TSSwap(output[i], output[count - i - 1]);
    }

    *output.New() = 0;
    stack.Free(allocCount);
}

// A stream holds the number of data bytes in base 255, lowest digit first, then 0xFF, then the data.
static void EncodeDataBytes(TSGrowableArray<uint8_t>& output, uint32_t dataBytes) {
    for (; dataBytes; dataBytes /= STREAM_BASE) {
        *output.New() = static_cast<uint8_t>(dataBytes % STREAM_BASE);
    }

    *output.New() = STREAM_LENGTH_END;
}

// 0.5.3 reads the digits back highest first, the other way round from EncodeDataBytes (0x0065FF90), so a stream of
// 255 bytes or more did not come back. The digits are read in the written order here.
static void DecodeDataBytes(const uint8_t* data, uint32_t maxBytes, uint32_t* offset, uint32_t* dataBytes) {
    *offset = 0;
    *dataBytes = 0;
    uint32_t place = 1;

    while (*offset < maxBytes) {
        uint8_t digit = data[(*offset)++];

        if (digit == STREAM_LENGTH_END) {
            break;
        }

        *dataBytes += digit * place;
        place *= STREAM_BASE;
    }

    if (*dataBytes > maxBytes - *offset) {
        *dataBytes = maxBytes - *offset;
    }
}

static void FromStream(BigBuffer& a, const void* data, uint32_t maxBytes, uint32_t* bytes) {
    uint32_t offset;
    uint32_t dataBytes;
    DecodeDataBytes(static_cast<const uint8_t*>(data), maxBytes, &offset, &dataBytes);
    FromBinary(a, static_cast<const uint8_t*>(data) + offset, dataBytes);

    if (bytes) {
        *bytes = offset + dataBytes;
    }
}

// 0.5.3 does not clear the data it measured (0x00660EA0), which left a copy of it before the length.
static void ToStream(TSGrowableArray<uint8_t>& output, const BigBuffer& a) {
    ToBinary(output, a);
    uint32_t dataBytes = output.Count();
    output.SetCount(0);
    EncodeDataBytes(output, dataBytes);
    ToBinaryAppend(output, a);
}

void STORMAPI SBigAnd(BigData* a, const BigData* b, const BigData* c) {
    And(a->Primary(), b->Primary(), c->Primary());
}

void STORMAPI SBigCopy(BigData* a, const BigData* b) {
    a->Primary() = b->Primary();
}

void STORMAPI SBigDec(BigData* a, const BigData* b) {
    Sub(a->Primary(), b->Primary(), 1u);
}

void STORMAPI SBigDiv(BigData* a, const BigData* b, const BigData* c) {
    uint32_t allocCount = 0;
    BigBuffer& remainder = a->Stack().Alloc(&allocCount);
    Div(a->Primary(), remainder, b->Primary(), c->Primary(), a->Stack());
    a->Stack().Free(allocCount);
}

void STORMAPI SBigFindPrime(BigData* a, uint32_t bits, const BigData* c, const BigData* d) {
    FindPrime(a->Primary(), bits, c->Primary(), d->Primary(), a->Stack());
}

void STORMAPI SBigFromStr(BigData* num, const char* str) {
    FromStr(num->Primary(), str);
}

void STORMAPI SBigFromStream(BigData* num, const void* data, uint32_t maxBytes, uint32_t* bytes) {
    FromStream(num->Primary(), data, maxBytes, bytes);
}

void STORMAPI SBigGcd(BigData* a, const BigData* b, const BigData* c) {
    Gcd(a->Primary(), b->Primary(), c->Primary(), a->Stack());
}

void STORMAPI SBigInc(BigData* a, const BigData* b) {
    Add(a->Primary(), b->Primary(), 1u);
}

void STORMAPI SBigInvMod(BigData* a, const BigData* b, const BigData* c) {
    InvMod(a->Primary(), b->Primary(), c->Primary(), a->Stack());
}

int32_t STORMAPI SBigIsEven(const BigData* a) {
    return IsEven(a->Primary());
}

int32_t STORMAPI SBigIsOdd(const BigData* a) {
    return IsOdd(a->Primary());
}

int32_t STORMAPI SBigIsOne(const BigData* a) {
    return IsOne(a->Primary());
}

int32_t STORMAPI SBigIsPrime(const BigData* a) {
    return IsPrime(a->Primary(), a->Stack());
}

int32_t STORMAPI SBigIsZero(const BigData* a) {
    return IsZero(a->Primary());
}

void STORMAPI SBigMulMod(BigData* a, const BigData* b, const BigData* c, const BigData* d) {
    MulMod(a->Primary(), b->Primary(), c->Primary(), d->Primary(), a->Stack());
}

void STORMAPI SBigNot(BigData* a, const BigData* b) {
    Not(a->Primary(), b->Primary());
}

void STORMAPI SBigOr(BigData* a, const BigData* b, const BigData* c) {
    Or(a->Primary(), b->Primary(), c->Primary());
}

void STORMAPI SBigPow(BigData* a, const BigData* b, uint32_t c) {
    Pow(a->Primary(), b->Primary(), c, a->Stack());
}

void STORMAPI SBigRand(BigData* a, const BigData* b, BigData* seed) {
    Rand(a->Primary(), b->Primary(), seed->Primary(), a->Stack());
}

void STORMAPI SBigSet2Exp(BigData* a, uint32_t b) {
    Set2Exp(a->Primary(), b);
}

void STORMAPI SBigSetOne(BigData* a) {
    SetOne(a->Primary());
}

void STORMAPI SBigSetZero(BigData* a) {
    SetZero(a->Primary());
}

void STORMAPI SBigShl(BigData* a, const BigData* b, uint32_t c) {
    Shl(a->Primary(), b->Primary(), c);
}

void STORMAPI SBigShr(BigData* a, const BigData* b, uint32_t c) {
    Shr(a->Primary(), b->Primary(), c);
}

void STORMAPI SBigSquare(BigData* a, const BigData* b) {
    Square(a->Primary(), b->Primary(), a->Stack());
}

void STORMAPI SBigToBinaryArray(const BigData* num, TSGrowableArray<uint8_t>* array, int32_t append) {
    TSGrowableArray<uint8_t>& output = num->Output();
    ToBinary(output, num->Primary());

    if (append) {
        array->Add(output.Count(), output.Ptr());
    } else {
        array->Set(output.Count(), output.Ptr());
    }
}

void STORMAPI SBigToBinaryPtr(const BigData* num, const void** data, uint32_t* bytes) {
    TSGrowableArray<uint8_t>& output = num->Output();
    ToBinary(output, num->Primary());
    *data = output.Ptr();

    if (bytes) {
        *bytes = output.Count();
    }
}

void STORMAPI SBigToStrArray(const BigData* num, TSGrowableArray<char>* array, int32_t append) {
    TSGrowableArray<uint8_t>& output = num->Output();
    ToStr(output, num->Primary(), num->Stack());

    if (append) {
        array->Add(output.Count(), reinterpret_cast<const char*>(output.Ptr()));
    } else {
        array->Set(output.Count(), reinterpret_cast<const char*>(output.Ptr()));
    }
}

void STORMAPI SBigToStrBuffer(const BigData* num, char* str, uint32_t chars) {
    TSGrowableArray<uint8_t>& output = num->Output();
    ToStr(output, num->Primary(), num->Stack());
    SStrCopy(str, reinterpret_cast<const char*>(output.Ptr()), chars);
}

void STORMAPI SBigToStrPtr(const BigData* num, const char** str) {
    TSGrowableArray<uint8_t>& output = num->Output();
    ToStr(output, num->Primary(), num->Stack());
    *str = reinterpret_cast<const char*>(output.Ptr());
}

void STORMAPI SBigToStreamArray(const BigData* num, TSGrowableArray<uint8_t>* array, int32_t append) {
    TSGrowableArray<uint8_t>& output = num->Output();
    ToStream(output, num->Primary());

    if (append) {
        array->Add(output.Count(), output.Ptr());
    } else {
        array->Set(output.Count(), output.Ptr());
    }
}

void STORMAPI SBigToStreamBuffer(const BigData* num, void* data, uint32_t maxBytes, uint32_t* bytes) {
    TSGrowableArray<uint8_t>& output = num->Output();
    ToStream(output, num->Primary());

    uint32_t count = maxBytes;

    if (output.Count() < maxBytes) {
        count = output.Count();
    }

    memcpy(data, output.Ptr(), count);

    if (bytes) {
        *bytes = count;
    }
}

void STORMAPI SBigToStreamPtr(const BigData* num, const void** data, uint32_t* bytes) {
    TSGrowableArray<uint8_t>& output = num->Output();
    ToStream(output, num->Primary());
    *data = output.Ptr();

    if (bytes) {
        *bytes = output.Count();
    }
}

void STORMAPI SBigToUnsigned(const BigData* num, uint32_t* val) {
    *val = num->Primary()[0];
}

void STORMAPI SBigXor(BigData* a, const BigData* b, const BigData* c) {
    Xor(a->Primary(), b->Primary(), c->Primary());
}
#endif
