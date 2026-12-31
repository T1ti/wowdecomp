#ifndef ENGINE_SOURCE_TEMPEST_C4PLANE_H
#define ENGINE_SOURCE_TEMPEST_C4PLANE_H

#include <cstddef>
#include <cstdint>
#include "Engine/Source/Tempest/C3Vector.h"

class C4Plane {
    public:
    /* 0000 */ C3Vector n;
    /* 000C */ float d;

    C4Plane();
    float DistSigned(const C3Vector& p) const;
    void From3Pos(const C3Vector& p0, const C3Vector& p1, const C3Vector& p2);
};

// INLINED: 0.9.1 names it.
inline float C4Plane::DistSigned(const C3Vector& p) const {
    return C3Vector::Dot(this->n, p) + this->d;
}

#endif
