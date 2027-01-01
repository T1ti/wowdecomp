#include <cstdint>
#include "Engine/Source/Storm/H/storm.h"
#include "Engine/Source/Tempest/C44Matrix.h"
#include "Engine/Source/Tempest/CAaBox.h"

// VERIFY: 2895a20e manual
// OFFSET: 0x00984860
CAaBox CAaBox::Transform(const CAaBox& box, const C44Matrix& m) {
    CAaBox result;
    result.b.x = m.d0;
    result.b.y = m.d1;
    result.b.z = m.d2;
    result.t.x = m.d0;
    result.t.y = m.d1;
    result.t.z = m.d2;

    const float* rows = &m.a0;

    for (uint32_t i = 0; i < 3; i++) {
        float* lo = &result.b.x + i;
        float* hi = &result.t.x + i;

        float e = box.b.x * rows[0 + i];
        float f = rows[0 + i] * box.t.x;

        if (f <= e) {
            *lo = f + *lo;
        } else {
            *lo = e + *lo;
            e = f;
        }

        *hi = e + *hi;

        e = box.b.y * rows[4 + i];
        f = box.t.y * rows[4 + i];

        if (f <= e) {
            *lo = f + *lo;
        } else {
            *lo = e + *lo;
            e = f;
        }

        *hi = e + *hi;

        e = rows[8 + i] * box.b.z;
        f = rows[8 + i] * box.t.z;

        if (f <= e) {
            *lo = f + *lo;
        } else {
            *lo = e + *lo;
            e = f;
        }

        *hi = e + *hi;
    }

    return result;
}

// VERIFY: d22b3ba3 manual
// OFFSET: 0x00984930
CAaBox CAaBox::Bounding(const C3Vector* vectors, uint32_t count) {
    CAaBox result;

    if (!count) {
        return result;
    }

    STORM_ASSERT(vectors != NULL);

    result.b = vectors[0];
    result.t = vectors[0];

    for (uint32_t i = 1; i < count; i++) {
        const C3Vector& point = vectors[i];

        if (result.b.x > point.x) {
            result.b.x = point.x;
        }

        if (result.b.y > point.y) {
            result.b.y = point.y;
        }

        if (result.b.z > point.z) {
            result.b.z = point.z;
        }

        if (result.t.x < point.x) {
            result.t.x = point.x;
        }

        if (result.t.y < point.y) {
            result.t.y = point.y;
        }

        if (result.t.z < point.z) {
            result.t.z = point.z;
        }
    }

    return result;
}
