#ifndef ENGINE_SOURCE_TEMPEST_C33MATRIX_H
#define ENGINE_SOURCE_TEMPEST_C33MATRIX_H

#include <cstddef>
#include <cstdint>
#include "Engine/Source/Tempest/C3Vector.h"

class C2Vector;
class C44Matrix;
class C4Quaternion;

class C33Matrix {
    public:
    static C33Matrix Rotation(float angle);
    static C33Matrix Rotation(float angle, const C3Vector& axis, bool normalized);

    /* 0000 */ float a0;
    /* 0004 */ float a1;
    /* 0008 */ float a2;
    /* 000C */ float b0;
    /* 0010 */ float b1;
    /* 0014 */ float b2;
    /* 0018 */ float c0;
    /* 001C */ float c1;
    /* 0020 */ float c2;

    C33Matrix() = default;
    C33Matrix(float a0, float a1, float a2, float b0, float b1, float b2, float c0, float c1, float c2);
    C33Matrix(const C44Matrix& m);
    C33Matrix(const C4Quaternion& q);
    C33Matrix Adjoint() const;
    float Determinant() const;
    void FromEulerAnglesZYX(float yaw, float pitch, float roll);
    C33Matrix Inverse(float determinant) const;
    void Rotate(float angle, const C3Vector& axis, bool normalized);
    void RotateAroundY(float angle);
    void Scale(const C3Vector& scale);
    void Scale(float scale);
    void Scale(float x, float y, float z);
    C3Vector* Row0AsVec3();
    C3Vector* Row1AsVec3();
    C3Vector* Row2AsVec3();
    C3Vector Row0() const;
    C3Vector Row1() const;
    C3Vector Row2() const;
    bool ToEulerAnglesZYX(float& yaw, float& pitch, float& roll) const;

#if defined(WOWDECOMP_TOOL_FEATURES)
    C33Matrix Cofactors() const;
    void Rotate(float angle);
    void Rotate(const C4Quaternion& q);
    void Scale(const C2Vector& scale);
    void Scale(float x, float y);
    void Translate(const C2Vector& move);

    // The three angles are given in the order of the name, about the axes it names, as ToEulerAnglesZYX and its pair.
    // To...: false at a gimbal lock, where the last angle is 0.
    void FromEulerAnglesXYZ(float yaw, float pitch, float roll);
    void FromEulerAnglesXZY(float yaw, float pitch, float roll);
    void FromEulerAnglesYXZ(float yaw, float pitch, float roll);
    void FromEulerAnglesYZX(float yaw, float pitch, float roll);
    void FromEulerAnglesZXY(float yaw, float pitch, float roll);
    bool ToEulerAnglesXYZ(float& yaw, float& pitch, float& roll) const;
    bool ToEulerAnglesXZY(float& yaw, float& pitch, float& roll) const;
    bool ToEulerAnglesYXZ(float& yaw, float& pitch, float& roll) const;
    bool ToEulerAnglesYZX(float& yaw, float& pitch, float& roll) const;
    bool ToEulerAnglesZXY(float& yaw, float& pitch, float& roll) const;
#endif
};

C33Matrix operator*(const C33Matrix& l, const C33Matrix& r);
C33Matrix operator*(const C33Matrix& l, float s);
C3Vector operator*(const C3Vector& v, const C33Matrix& m);
C3Vector operator*=(C3Vector& v, const C33Matrix& m);

#if defined(WOWDECOMP_TOOL_FEATURES)
C3Vector operator*(const C33Matrix& m, const C3Vector& v);
C33Matrix operator/(const C33Matrix& l, float s);
#endif

// INLINED: 0.9.1 names the three (CSimpleCamera's Forward, Right and Up).
inline C3Vector C33Matrix::Row0() const {
    return C3Vector(this->a0, this->a1, this->a2);
}

inline C3Vector C33Matrix::Row1() const {
    return C3Vector(this->b0, this->b1, this->b2);
}

inline C3Vector C33Matrix::Row2() const {
    return C3Vector(this->c0, this->c1, this->c2);
}

// INLINED: 0.5.3 names them.
inline C3Vector* C33Matrix::Row0AsVec3() {
    return reinterpret_cast<C3Vector*>(&this->a0);
}

inline C3Vector* C33Matrix::Row1AsVec3() {
    return reinterpret_cast<C3Vector*>(&this->b0);
}

inline C3Vector* C33Matrix::Row2AsVec3() {
    return reinterpret_cast<C3Vector*>(&this->c0);
}

// VERIFY: 954b78ec auto
// OFFSET: 0x004C1D40
inline C33Matrix::C33Matrix(float a0, float a1, float a2, float b0, float b1, float b2, float c0, float c1, float c2) {
    this->a0 = a0;
    this->a1 = a1;
    this->a2 = a2;
    this->b0 = b0;
    this->b1 = b1;
    this->b2 = b2;
    this->c0 = c0;
    this->c1 = c1;
    this->c2 = c2;
}

// VERIFY: 50c0b42d auto
// OFFSET: 0x0050F520
inline C3Vector operator*=(C3Vector& v, const C33Matrix& m) {
    float y = m.c1 * v.z + m.b1 * v.y + m.a1 * v.x;
    float z = m.c2 * v.z + m.b2 * v.y + m.a2 * v.x;
    v.x = m.c0 * v.z + m.b0 * v.y + v.x * m.a0;
    v.y = y;
    v.z = z;
    return v;
}

// VERIFY: 447150a9 auto
// OFFSET: 0x005FED20
inline C3Vector operator*(const C3Vector& v, const C33Matrix& m) {
    C3Vector result;
    result.x = m.b0 * v.y + m.c0 * v.z + v.x * m.a0;
    result.y = m.b1 * v.y + m.a1 * v.x + m.c1 * v.z;
    result.z = m.b2 * v.y + m.a2 * v.x + m.c2 * v.z;
    return result;
}

#endif
