#ifndef ENGINE_SOURCE_TEMPEST_C4VECTOR_H
#define ENGINE_SOURCE_TEMPEST_C4VECTOR_H

#include <cstddef>
#include <cstdint>
#include "Engine/Source/Storm/H/storm.h"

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
    void NormalizeSafe();
    float& operator[](uint32_t sub) {
        STORM_ASSERT(sub < eComponents);
        return (&x)[sub];
    }
};

#endif
