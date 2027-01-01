#ifndef ENGINE_SOURCE_TEMPEST_CAASPHERE_H
#define ENGINE_SOURCE_TEMPEST_CAASPHERE_H

#include <cstddef>
#include <cstdint>
#include "Engine/Source/Tempest/C3Vector.h"
#include "Engine/Source/Tempest/CAaBox.h"

class CAaSphere {
    public:
    static CAaSphere BoundingAccurate(const CAaSphere* spheres, uint32_t count);
    static CAaBox FindExtrema(const CAaSphere* spheres, uint32_t count);

    /* 0000 */ C3Vector c;
    /* 000C */ float r;

    CAaSphere();
    CAaBox Box() const;
#if defined(WOWDECOMP_TOOL_FEATURES)
    float SquaredD(const C3Vector& p) const; // from the center to p: from 0.5.3 (0x00688A90)
#endif
};

#if defined(WOWDECOMP_TOOL_FEATURES)
inline float CAaSphere::SquaredD(const C3Vector& p) const {
    return (p - this->c).SquaredMag();
}
#endif

// VERIFY: 0e73d0a5 manual
// OFFSET: 0x006FC1E0
inline CAaSphere::CAaSphere() {
    this->r = 0.0f;
}

// VERIFY: 96f5035c manual
// OFFSET: 0x007FA140
inline CAaBox CAaSphere::Box() const {
    CAaBox result;
    result.b.x = this->c.x - this->r;
    result.b.y = this->c.y - this->r;
    result.b.z = this->c.z - this->r;
    result.t.x = this->c.x + this->r;
    result.t.y = this->c.y + this->r;
    result.t.z = this->c.z + this->r;
    return result;
}

#endif
