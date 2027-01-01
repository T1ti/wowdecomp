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

// VERIFY: 77db94c7 manual
// OFFSET: 0x005FEE40
inline C4Plane::C4Plane() {
    this->n.x = 0.0f;
    this->n.y = 0.0f;
    this->n.z = 1.0f;
    this->d = 0.0f;
}

// VERIFY: 1c5486e7 manual
// OFFSET: 0x007912C0
inline void C4Plane::From3Pos(const C3Vector& p0, const C3Vector& p1, const C3Vector& p2) {
    float ex = p2.x - p0.x;
    float ey = p2.y - p0.y;
    float ez = p2.z - p0.z;
    float fx = p1.x - p0.x;
    float fy = p1.y - p0.y;
    float fz = p1.z - p0.z;

    this->n.x = fy * ez - fz * ey;
    this->n.y = fz * ex - ez * fx;
    this->n.z = ey * fx - ex * fy;

    this->n.Normalize();
    this->d = -(this->n.z * p0.z + this->n.x * p0.x + this->n.y * p0.y);
}

#endif
