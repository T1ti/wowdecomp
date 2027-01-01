#ifndef ENGINE_SOURCE_TEMPEST_C4VECTOR_H
#define ENGINE_SOURCE_TEMPEST_C4VECTOR_H

#include <cstddef>
#include <cstdint>
#include "Engine/Source/Storm/H/storm.h"
#include "Engine/Source/Tempest/cmath.h"

class CImVector;

class C4Vector {
    public:
    enum {
        eComponents = 4
    };

    /* 0000 */ float x;
    /* 0004 */ float y;
    /* 0008 */ float z;
    /* 000C */ float w;

    C4Vector() = default;
    C4Vector(float x, float y, float z, float w) : x(x), y(y), z(z), w(w) {}
    C4Vector(const CImVector& color);
    void SafeNormalize();
    float& operator[](uint32_t sub) {
        STORM_ASSERT(sub < eComponents);
        return (&x)[sub];
    }
};

// VERIFY: 42d2cfec manual
// OFFSET: 0x00979110
inline void C4Vector::SafeNormalize() {
    float length = this->w * this->w + this->z * this->z + this->y * this->y + this->x * this->x;

    if (length > FEQUAL_EPSILON) {
        float scale = 1.0f / CMath::sqrt_(length);
        this->x = this->x * scale;
        this->y = this->y * scale;
        this->z = scale * this->z;
        this->w = scale * this->w;
    }
}

#endif
