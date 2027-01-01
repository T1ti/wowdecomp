#ifndef ENGINE_SOURCE_TEMPEST_CIMVECTOR_H
#define ENGINE_SOURCE_TEMPEST_CIMVECTOR_H

#include <cstddef>
#include <cstdint>
#include "Engine/Source/Tempest/C3Vector.h"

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
inline void CImVector::SetPinned(const C3Vector& color) {
    this->b = static_cast<uint8_t>(static_cast<int32_t>(color.z > 0.0f ? (color.z < 1.0f ? color.z * 255.0f + 0.5f : 255.0f) : 0.0f));
    this->g = static_cast<uint8_t>(static_cast<int32_t>(color.y > 0.0f ? (color.y < 1.0f ? color.y * 255.0f + 0.5f : 255.0f) : 0.0f));
    this->r = static_cast<uint8_t>(static_cast<int32_t>(color.x > 0.0f ? (color.x < 1.0f ? color.x * 255.0f + 0.5f : 255.0f) : 0.0f));
    this->a = 0xFF;
}

#endif
