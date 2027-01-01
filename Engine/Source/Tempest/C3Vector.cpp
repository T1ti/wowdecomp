#include <cmath>
#include "Engine/Source/Tempest/C3Vector.h"
#include "Engine/Source/Tempest/C2Vector.h"
#include "Engine/Source/Tempest/c4vector.h"
#include "Engine/Source/Tempest/CImVector.h"
#include "Engine/Source/Tempest/cmath.h"

// VERIFY: 0c1cd6c4 manual
// OFFSET: 0x00982950
C3Vector::C3Vector(const C4Vector& v) {
    this->x = v.x;
    this->y = v.y;
    this->z = v.z;
}

// VERIFY: 6a482f8d manual
// OFFSET: 0x00982970
C3Vector::C3Vector(const CImVector& color) {
    this->x = color.r * ONE_OVER_255;
    this->y = color.g * ONE_OVER_255;
    this->z = ONE_OVER_255 * color.b;
}

// VERIFY: 6cb56de3 manual
// OFFSET: 0x009829B0
C3Vector::EAxis C3Vector::MajorAxis() const {
    float y = fabs(this->y);
    float x = fabs(this->x);
    float z = fabs(this->z);

    if (x <= y) {
        if (y > z) {
            return C3AXIS_Y;
        }
    } else if (x > z) {
        return C3AXIS_X;
    }

    return C3AXIS_Z;
}

// VERIFY: 8564aa4a manual
// OFFSET: 0x009829F0
C3Vector::EAxis C3Vector::MinorAxis() const {
    float y = fabs(this->y);
    float x = fabs(this->x);
    float z = fabs(this->z);

    if (x >= y) {
        if (y <= z) {
            return C3AXIS_Y;
        }

        return C3AXIS_Z;
    }

    if (x >= z) {
        return C3AXIS_Z;
    }

    return C3AXIS_X;
}
