#ifndef ENGINE_SOURCE_TEMPEST_C3SEGMENT_H
#define ENGINE_SOURCE_TEMPEST_C3SEGMENT_H

#include <cstddef>
#include <cstdint>
#include "Engine/Source/Tempest/C3Vector.h"

struct C3Segment {
    /* 0000 */ C3Vector start;
    /* 000C */ C3Vector end;

    C3Vector Direction() const;
    C3Vector Point(float t) const;
};

// INLINED
inline C3Vector C3Segment::Direction() const {
    return this->end - this->start;
}

// VERIFY: 92f6ed53 auto
// OFFSET: 0x0078F4D0
inline C3Vector C3Segment::Point(float t) const {
    float y = (this->end.y - this->start.y) * t;
    float z = (this->end.z - this->start.z) * t;
    return C3Vector((this->end.x - this->start.x) * t + this->start.x, y + this->start.y, z + this->start.z);
}

#endif
