#ifndef ENGINE_SOURCE_TEMPEST_C2VECTOR_H
#define ENGINE_SOURCE_TEMPEST_C2VECTOR_H

#include <cstddef>
#include <cstdint>
#include "Engine/Source/Tempest/cmath.h"

class C3Vector;

class C2Vector {
    public:
    /* 0000 */ float x;
    /* 0004 */ float y;

    C2Vector();
    C2Vector(float x, float y);
    C2Vector(const C3Vector& v);
    void Normalize();
    void NormalizeSafe();
};

// VERIFY: b7ad0a59 auto
// OFFSET: 0x004079C0
inline C2Vector::C2Vector() {
    this->x = 0.0f;
    this->y = 0.0f;
}

// VERIFY: 955bf3fe manual
// OFFSET: 0x0048B820
inline void C2Vector::NormalizeSafe() {
    float length = this->y * this->y + this->x * this->x;

    if (length > FEQUAL_EPSILON) {
        float scale = 1.0f / CMath::sqrt_(length);
        this->x = this->x * scale;
        this->y = scale * this->y;
    }
}

// VERIFY: 0582b503 manual
// OFFSET: 0x006FF6A0
inline void C2Vector::Normalize() {
    float scale = 1.0f / CMath::sqrt_(this->x * this->x + this->y * this->y);
    this->x = this->x * scale;
    this->y = scale * this->y;
}

// INLINED
inline C2Vector::C2Vector(float x, float y) {
    this->x = x;
    this->y = y;
}

#endif
