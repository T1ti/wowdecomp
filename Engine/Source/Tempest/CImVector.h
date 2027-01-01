#ifndef ENGINE_SOURCE_TEMPEST_CIMVECTOR_H
#define ENGINE_SOURCE_TEMPEST_CIMVECTOR_H

#include <cstddef>
#include <cstdint>
#include "Engine/Source/Tempest/C3Vector.h"
#include "Engine/Source/Tempest/cmath.h"

class CImVector {
    public:
    /* 0000 */ uint8_t b;
    /* 0001 */ uint8_t g;
    /* 0002 */ uint8_t r;
    /* 0003 */ uint8_t a;

    CImVector();
    CImVector(uint8_t b, uint8_t g, uint8_t r, uint8_t a);
    // src over this one, but for the alpha: t from 0 to 256, and to 255, which is all of src. Names from 0.5.3 (0x0052CED0,
    // 0x006BDFD0).
    void BlendRGB255_(int32_t t, const CImVector* src);
    void BlendRGB_(uint32_t t, const CImVector* src);
    void Set(float a, float r, float g, float b);
    CImVector& operator=(const C3Vector& color);
    // From 0..1 per channel, pinned at both ends and rounded, with an opaque alpha (name inferred).
    void SetPinned(const C3Vector& color);
    // The four channels at once (name inferred).
    bool operator==(const CImVector& other) const;
    bool operator!=(const CImVector& other) const;
};

// INLINED
inline CImVector::CImVector() {
    this->b = 0;
    this->g = 0;
    this->r = 0;
    this->a = 0;
}

// INLINED
inline CImVector::CImVector(uint8_t b, uint8_t g, uint8_t r, uint8_t a) {
    this->b = b;
    this->g = g;
    this->r = r;
    this->a = a;
}

// INLINED
inline bool CImVector::operator==(const CImVector& other) const {
    return *reinterpret_cast<const uint32_t*>(this) == *reinterpret_cast<const uint32_t*>(&other);
}

// INLINED
inline bool CImVector::operator!=(const CImVector& other) const {
    return *reinterpret_cast<const uint32_t*>(this) != *reinterpret_cast<const uint32_t*>(&other);
}

// INLINED
inline void CImVector::SetPinned(const C3Vector& color) {
    this->b = static_cast<uint8_t>(static_cast<int32_t>(color.z > 0.0f ? (color.z < 1.0f ? color.z * 255.0f + 0.5f : 255.0f) : 0.0f));
    this->g = static_cast<uint8_t>(static_cast<int32_t>(color.y > 0.0f ? (color.y < 1.0f ? color.y * 255.0f + 0.5f : 255.0f) : 0.0f));
    this->r = static_cast<uint8_t>(static_cast<int32_t>(color.x > 0.0f ? (color.x < 1.0f ? color.x * 255.0f + 0.5f : 255.0f) : 0.0f));
    this->a = 0xFF;
}

// VERIFY: 29546a0f manual
// OFFSET: 0x0048BD20
inline void CImVector::Set(float a, float r, float g, float b) {
    this->a = static_cast<uint8_t>(static_cast<int32_t>(a * 255.0f + 0.5f));
    this->r = static_cast<uint8_t>(static_cast<int32_t>(r * 255.0f + 0.5f));
    this->g = static_cast<uint8_t>(static_cast<int32_t>(g * 255.0f + 0.5f));
    this->b = static_cast<uint8_t>(static_cast<int32_t>(b * 255.0f + 0.5f));
}

// VERIFY: 6899672e manual
// OFFSET: 0x0057E480
inline void CImVector::BlendRGB_(uint32_t t, const CImVector* src) {
    uint8_t r = this->r + ((t * (src->r - this->r)) >> 8);
    uint8_t g = this->g + ((t * (src->g - this->g)) >> 8);
    uint8_t b = this->b + ((t * (src->b - this->b)) >> 8);
    this->r = r;
    this->g = g;
    this->b = b;
}

// VERIFY: abf2e53e auto
// OFFSET: 0x006ACC50
inline void CImVector::BlendRGB255_(int32_t t, const CImVector* src) {
    uint32_t& value = *reinterpret_cast<uint32_t*>(this);

    if (t == 255) {
        value = (value & 0xFF000000) | (*reinterpret_cast<const uint32_t*>(src) & 0x00FFFFFF);
        return;
    }

    uint8_t r = this->r + ((static_cast<uint32_t>(src->r - this->r) * t) >> 8);
    uint8_t g = this->g + ((static_cast<uint32_t>(src->g - this->g) * t) >> 8);
    uint8_t b = this->b + ((static_cast<uint32_t>(src->b - this->b) * t) >> 8);

    value = (value & 0xFF000000) | (r << 16) | (g << 8) | b;
}

#endif
