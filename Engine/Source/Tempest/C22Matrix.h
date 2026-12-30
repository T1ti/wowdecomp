#ifndef ENGINE_SOURCE_TEMPEST_C22MATRIX_H
#define ENGINE_SOURCE_TEMPEST_C22MATRIX_H

#if defined(WOWDECOMP_TOOL_FEATURES)

#include <cmath>

// Not in the 3.3.5a binary: a 0.5.3 type, members and Rotation as there.
class C22Matrix {
    public:
    static C22Matrix Rotation(float angle) {
        float c = cosf(angle);
        float s = sinf(angle);
        return C22Matrix(c, s, -s, c);
    }

    /* 0000 */ float a0;
    /* 0004 */ float a1;
    /* 0008 */ float b0;
    /* 000C */ float b1;

    C22Matrix() : a0(1.0f), a1(0.0f), b0(0.0f), b1(1.0f) {
    }

    C22Matrix(float a0, float a1, float b0, float b1) : a0(a0), a1(a1), b0(b0), b1(b1) {
    }
};

#endif

#endif
