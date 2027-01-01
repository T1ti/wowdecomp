#ifndef ENGINE_SOURCE_TEMPEST_C44MATRIX_H
#define ENGINE_SOURCE_TEMPEST_C44MATRIX_H

#include <cstddef>
#include <cstdint>
#include "Engine/Source/Tempest/C3Vector.h"
#include "Engine/Source/Tempest/c4vector.h"

class C33Matrix;
class C34Matrix;
class C4Quaternion;

class C44Matrix {
    public:
    static void FromQuaternion(const C4Quaternion& q, C44Matrix& m);
    static C44Matrix Rotation(float angle, const C3Vector& axis, bool normalized);
    static C44Matrix RotationAroundX(float angle);
    static C44Matrix RotationAroundY(float angle);
    static C44Matrix RotationAroundZ(float angle);

    /* 0000 */ float a0;
    /* 0004 */ float a1;
    /* 0008 */ float a2;
    /* 000C */ float a3;
    /* 0010 */ float b0;
    /* 0014 */ float b1;
    /* 0018 */ float b2;
    /* 001C */ float b3;
    /* 0020 */ float c0;
    /* 0024 */ float c1;
    /* 0028 */ float c2;
    /* 002C */ float c3;
    /* 0030 */ float d0;
    /* 0034 */ float d1;
    /* 0038 */ float d2;
    /* 003C */ float d3;

    C44Matrix();
    explicit C44Matrix(float scale);
    C44Matrix(float a0, float a1, float a2, float a3, float b0, float b1, float b2, float b3, float c0, float c1, float c2, float c3, float d0, float d1, float d2, float d3);
    C44Matrix(const C33Matrix& m);
    C44Matrix(const C34Matrix& m);
    C44Matrix(const C3Vector& x, const C3Vector& y, const C3Vector& z, const C3Vector& w);
    C44Matrix(const C4Quaternion& q);
    const C3Vector* Row0AsVec3() const;
    C3Vector* Row0AsVec3();
    const C3Vector* Row1AsVec3() const;
    C3Vector* Row1AsVec3();
    const C3Vector* Row2AsVec3() const;
    C3Vector* Row2AsVec3();
    const C3Vector* Row3AsVec3() const;
    C3Vector* Row3AsVec3();
    C44Matrix Adjoint() const;
    C44Matrix AffineInverse() const;
    C44Matrix AffineInverse(float scale) const;
    float Determinant() const;
    void Identity();
    C44Matrix Inverse() const;
    C44Matrix Inverse(float determinant) const;
    void Rotate(const C4Quaternion& q);
    void RotateAroundX(float angle);
    void RotateAroundY(float angle);
    void RotateAroundZ(float angle);
    void Scale(const C3Vector& scale);
    void Scale(float scale);
    void Translate(const C3Vector& move);
    C44Matrix Transpose() const;
    C44Matrix& operator*=(const C44Matrix& m);
    C44Matrix& operator*=(float s);
    C44Matrix& operator=(const C44Matrix& m);
    C44Matrix& operator=(const C4Quaternion& q);

#if defined(WOWDECOMP_TOOL_FEATURES)
    // From 0.5.3 (0x005BD470, 0x005BD4A0) and 0.9.1.
    C4Vector Col0() const;
    C4Vector Col1() const;
    C4Vector Col2() const;
    C4Vector Col3() const;
    C44Matrix Cofactors() const;
    C44Matrix& operator+=(const C44Matrix& m);
    C44Matrix& operator-=(const C44Matrix& m);
    C44Matrix& operator/=(float s);

    protected:
    static float Det(float a, float b, float c, float d, float e, float f, float g, float h, float i);
#endif
};

bool operator!=(const C44Matrix& l, const C44Matrix& r);
bool operator==(const C44Matrix& l, const C44Matrix& r);
C44Matrix operator*(const C44Matrix& l, const C44Matrix& r);
C44Matrix operator*(const C44Matrix& l, float s);
C3Vector operator*(const C3Vector& v, const C44Matrix& m);
C3Vector operator*(const C44Matrix& m, const C3Vector& v);
C4Vector operator*(const C4Vector& v, const C44Matrix& m);
C3Vector operator*=(C3Vector& v, const C44Matrix& m);
C44Matrix operator+(const C44Matrix& l, const C44Matrix& r);
C3Vector TransformDirection(const C3Vector& v, const C44Matrix& m);

#if defined(WOWDECOMP_TOOL_FEATURES)
C44Matrix operator+(const C44Matrix& l, float s);
C44Matrix operator+(float s, const C44Matrix& r);
C44Matrix operator-(const C44Matrix& l, const C44Matrix& r);
C44Matrix operator-(const C44Matrix& l, float s);
C44Matrix operator*(float s, const C44Matrix& r);
C44Matrix operator/(const C44Matrix& l, float s);
C4Vector operator*(const C44Matrix& m, const C4Vector& v);
#endif

// INLINED: 0.5.3 names them.
inline const C3Vector* C44Matrix::Row0AsVec3() const {
    return reinterpret_cast<const C3Vector*>(&this->a0);
}

inline C3Vector* C44Matrix::Row0AsVec3() {
    return reinterpret_cast<C3Vector*>(&this->a0);
}

inline const C3Vector* C44Matrix::Row1AsVec3() const {
    return reinterpret_cast<const C3Vector*>(&this->b0);
}

inline C3Vector* C44Matrix::Row1AsVec3() {
    return reinterpret_cast<C3Vector*>(&this->b0);
}

inline const C3Vector* C44Matrix::Row2AsVec3() const {
    return reinterpret_cast<const C3Vector*>(&this->c0);
}

inline C3Vector* C44Matrix::Row2AsVec3() {
    return reinterpret_cast<C3Vector*>(&this->c0);
}

inline const C3Vector* C44Matrix::Row3AsVec3() const {
    return reinterpret_cast<const C3Vector*>(&this->d0);
}

inline C3Vector* C44Matrix::Row3AsVec3() {
    return reinterpret_cast<C3Vector*>(&this->d0);
}

// VERIFY: b9812d24 manual
// OFFSET: 0x00407F40
inline C44Matrix::C44Matrix() {
    this->a0 = 1.0f;
    this->a1 = 0.0f;
    this->a2 = 0.0f;
    this->a3 = 0.0f;
    this->b0 = 0.0f;
    this->b2 = 0.0f;
    this->b3 = 0.0f;
    this->c0 = 0.0f;
    this->c1 = 0.0f;
    this->c3 = 0.0f;
    this->d0 = 0.0f;
    this->d1 = 0.0f;
    this->d2 = 0.0f;
    this->b1 = 1.0f;
    this->c2 = 1.0f;
    this->d3 = 1.0f;
}

// VERIFY: d44fd3fc manual
// OFFSET: 0x00407F80
inline C44Matrix& C44Matrix::operator=(const C44Matrix& m) {
    this->a0 = m.a0;
    this->a1 = m.a1;
    this->a2 = m.a2;
    this->a3 = m.a3;
    this->b0 = m.b0;
    this->b1 = m.b1;
    this->b2 = m.b2;
    this->b3 = m.b3;
    this->c0 = m.c0;
    this->c1 = m.c1;
    this->c2 = m.c2;
    this->c3 = m.c3;
    this->d0 = m.d0;
    this->d1 = m.d1;
    this->d2 = m.d2;
    this->d3 = m.d3;
    return *this;
}

// VERIFY: cbb36d4b auto
// OFFSET: 0x004E26F0
inline C44Matrix::C44Matrix(float scale) {
    this->a0 = scale;
    this->a1 = 0.0f;
    this->a2 = 0.0f;
    this->a3 = 0.0f;
    this->b0 = 0.0f;
    this->b1 = scale;
    this->b2 = 0.0f;
    this->b3 = 0.0f;
    this->c0 = 0.0f;
    this->c1 = 0.0f;
    this->c2 = scale;
    this->c3 = 0.0f;
    this->d0 = 0.0f;
    this->d1 = 0.0f;
    this->d2 = 0.0f;
    this->d3 = 1.0f;
}

// VERIFY: bcc62f69 auto
// OFFSET: 0x0057C2A0
inline void C44Matrix::Identity() {
    this->d3 = 1.0f;
    this->c2 = 1.0f;
    this->b1 = 1.0f;
    this->a0 = 1.0f;
    this->d2 = 0.0f;
    this->d1 = 0.0f;
    this->d0 = 0.0f;
    this->c3 = 0.0f;
    this->c1 = 0.0f;
    this->c0 = 0.0f;
    this->b3 = 0.0f;
    this->b2 = 0.0f;
    this->b0 = 0.0f;
    this->a3 = 0.0f;
    this->a2 = 0.0f;
    this->a1 = 0.0f;
}

// VERIFY: 9912ac4c auto
// OFFSET: 0x0057C2E0
inline C3Vector TransformDirection(const C3Vector& v, const C44Matrix& m) {
    C3Vector result;
    result.x = m.c0 * v.z + m.b0 * v.y + v.x * m.a0;
    result.y = m.c1 * v.z + m.b1 * v.y + m.a1 * v.x;
    result.z = m.c2 * v.z + m.b2 * v.y + m.a2 * v.x;
    return result;
}

// VERIFY: 80d7997d auto
// OFFSET: 0x006A43A0
inline C44Matrix C44Matrix::Inverse() const {
    return this->Inverse(this->Determinant());
}

// VERIFY: d0f80fc6 auto
// OFFSET: 0x0078FBD0
inline C44Matrix::C44Matrix(const C3Vector& x, const C3Vector& y, const C3Vector& z, const C3Vector& w) {
    this->a0 = x.x;
    this->a1 = x.y;
    this->a2 = x.z;
    this->a3 = 0.0f;
    this->b0 = y.x;
    this->b1 = y.y;
    this->b2 = y.z;
    this->b3 = 0.0f;
    this->c0 = z.x;
    this->c1 = z.y;
    this->c2 = z.z;
    this->c3 = 0.0f;
    this->d0 = w.x;
    this->d1 = w.y;
    this->d2 = w.z;
    this->d3 = 1.0f;
}

#endif
