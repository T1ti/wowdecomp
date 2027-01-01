#ifndef ENGINE_SOURCE_TEMPEST_CFACET_H
#define ENGINE_SOURCE_TEMPEST_CFACET_H

#include <cstddef>
#include <cstdint>
#include "Engine/Source/Tempest/C3Vector.h"
#include "Engine/Source/Tempest/C4Plane.h"

struct CFacet {
    public:
    /* 0000 */ C4Plane plane;
    /* 0010 */ C3Vector vertices [3];

    CFacet(float value = 0.0f);
    CFacet(const C3Vector& v0, const C3Vector& v1, const C3Vector& v2);
    void Set(float value);
};

// VERIFY: 9b1e41ee manual
// OFFSET: 0x005FED80
inline CFacet::CFacet(float value) {
    this->plane.n.x = 0.0f;
    this->plane.n.y = 0.0f;
    this->plane.n.z = 1.0f;
    this->plane.d = 0.0f;
    this->Set(value);
}

#endif
