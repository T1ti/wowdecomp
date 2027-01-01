#include <cmath>
#include "Engine/Source/Tempest/c4vector.h"
#include "Engine/Source/Tempest/CImVector.h"
#include "Engine/Source/Tempest/cmath.h"

// VERIFY: f1de32d2 manual
// OFFSET: 0x00984C90
C4Vector::C4Vector(const CImVector& color) {
    this->x = color.r * ONE_OVER_255;
    this->y = color.g * ONE_OVER_255;
    this->z = color.b * ONE_OVER_255;
    this->w = ONE_OVER_255 * color.a;
}
