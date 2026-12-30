#ifndef ENGINE_SOURCE_TEMPEST_C34MATRIX_H
#define ENGINE_SOURCE_TEMPEST_C34MATRIX_H

#include <cstddef>
#include <cstdint>

class C3Vector;
class C4Quaternion;
class C4Vector;

class C34Matrix {
    public:
    /* 0000 */ float a0;
    /* 0004 */ float a1;
    /* 0008 */ float a2;
    /* 000C */ float b0;
    /* 0010 */ float b1;
    /* 0014 */ float b2;
    /* 0018 */ float c0;
    /* 001C */ float c1;
    /* 0020 */ float c2;
    /* 0024 */ float d0;
    /* 0028 */ float d1;
    /* 002C */ float d2;

    void RotateAroundZ(float angle);

#if defined(WOWDECOMP_TOOL_FEATURES)
    static C34Matrix Rotation(float angle, const C3Vector& axis, bool unit);

    C34Matrix() = default;
    C34Matrix(float a0, float a1, float a2, float b0, float b1, float b2, float c0, float c1, float c2, float d0, float d1, float d2);
    C34Matrix AffineInverse() const;
    C34Matrix AffineInverse(float scale) const;
    void Rotate(float angle, const C3Vector& axis, bool unit);
    void Rotate(const C4Quaternion& q);
    void Scale(const C3Vector& scale);
    void Scale(float scale);
    void Translate(const C3Vector& move);
    C34Matrix& operator+=(const C34Matrix& m);
    C34Matrix& operator-=(const C34Matrix& m);
    C34Matrix& operator*=(const C34Matrix& m);
    C34Matrix& operator*=(float s);
    C34Matrix& operator/=(float s);
#endif
};

C34Matrix operator*(const C34Matrix& l, const C34Matrix& r);

#if defined(WOWDECOMP_TOOL_FEATURES)
bool operator==(const C34Matrix& l, const C34Matrix& r);
bool operator!=(const C34Matrix& l, const C34Matrix& r);
C34Matrix operator+(const C34Matrix& l, const C34Matrix& r);
C34Matrix operator+(const C34Matrix& l, float s);
C34Matrix operator+(float s, const C34Matrix& r);
C34Matrix operator-(const C34Matrix& l, const C34Matrix& r);
C34Matrix operator-(const C34Matrix& l, float s);
C34Matrix operator*(const C34Matrix& l, float s);
C34Matrix operator*(float s, const C34Matrix& r);
C34Matrix operator/(const C34Matrix& l, float s);
C3Vector operator*(const C3Vector& v, const C34Matrix& m);
C3Vector operator*(const C34Matrix& m, const C3Vector& v);
C4Vector operator*(const C4Vector& v, const C34Matrix& m);
C4Vector operator*(const C34Matrix& m, const C4Vector& v);
C3Vector operator*=(C3Vector& v, const C34Matrix& m);
#endif

#endif
