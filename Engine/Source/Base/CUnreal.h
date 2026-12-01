#ifndef ENGINE_SOURCE_BASE_CUNREAL_H
#define ENGINE_SOURCE_BASE_CUNREAL_H

#include <cstdint>

// Software float: IEEE single bits with integer-only arithmetic, so results are
// identical on every machine (12213: Engine/Source/Base/CUnreal.cpp).
class CUnreal {
    public:
    static constexpr int32_t EXPONENT_MASK = 0x7F800000;
    static CUnreal Ceil(const CUnreal& value);
    static uint32_t CountLeadingZeros(uint32_t value);
    static CUnreal Floor(const CUnreal& value);
    static CUnreal FromInt(int32_t value);
    static CUnreal FromRatio(int32_t numerator, int32_t denominator);
    static CUnreal Reciprocal(const CUnreal& a);
    static CUnreal Round(const CUnreal& value);

    /* 0000 */ uint32_t bits;
};

CUnreal operator*(const CUnreal& l, const CUnreal& r);
CUnreal operator+(const CUnreal& l, const CUnreal& r);

#endif
