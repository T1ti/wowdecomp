#include <cmath>
#include "Engine/Source/Tempest/C34Matrix.h"
#if defined(WOWDECOMP_TOOL_FEATURES)
#include "Engine/Source/Tempest/C33Matrix.h"
#include "Engine/Source/Tempest/C3Vector.h"
#include "Engine/Source/Tempest/C4Quaternion.h"
#include "Engine/Source/Tempest/c4vector.h"
#include "Engine/Source/Tempest/cmath.h"
#endif

// VERIFY: bd72ae6c auto
// OFFSET: 0x00984310
C34Matrix operator*(const C34Matrix& l, const C34Matrix& r) {
    C34Matrix result;
    result.a0 = l.a1 * r.b0 + r.c0 * l.a2 + l.a0 * r.a0;
    result.a1 = r.c1 * l.a2 + l.a0 * r.a1 + l.a1 * r.b1;
    result.a2 = l.a1 * r.b2 + r.a2 * l.a0 + r.c2 * l.a2;
    result.b0 = l.b0 * r.a0 + r.c0 * l.b2 + r.b0 * l.b1;
    result.b1 = l.b0 * r.a1 + r.c1 * l.b2 + r.b1 * l.b1;
    result.b2 = l.b2 * r.c2 + l.b1 * r.b2 + l.b0 * r.a2;
    result.c0 = r.c0 * l.c2 + l.c1 * r.b0 + l.c0 * r.a0;
    result.c1 = l.c0 * r.a1 + r.c1 * l.c2 + r.b1 * l.c1;
    result.c2 = l.c2 * r.c2 + l.c1 * r.b2 + l.c0 * r.a2;
    result.d0 = l.d1 * r.b0 + l.d2 * r.c0 + r.a0 * l.d0 + r.d0;
    result.d1 = l.d2 * r.c1 + l.d1 * r.b1 + l.d0 * r.a1 + r.d1;
    result.d2 = l.d2 * r.c2 + l.d1 * r.b2 + r.a2 * l.d0 + r.d2;
    return result;
}

// VERIFY: 7cf7c9c4 manual
// OFFSET: 0x00984450
void C34Matrix::RotateAroundZ(float angle) {
    float c = cos(angle);
    float s = sin(angle);

    C34Matrix rotation;
    rotation.a0 = c;
    rotation.a1 = s;
    rotation.a2 = 0.0f;
    rotation.b0 = -s;
    rotation.b1 = c;
    rotation.b2 = 0.0f;
    rotation.c0 = 0.0f;
    rotation.c1 = 0.0f;
    rotation.c2 = 1.0f;
    rotation.d0 = 0.0f;
    rotation.d1 = 0.0f;
    rotation.d2 = 0.0f;

    *this = rotation * *this;
}

#if defined(WOWDECOMP_TOOL_FEATURES)

// Not in the 3.3.5a binary: names, signatures and bodies from 0.5.3. Most are still in Blizzard's Tempest in 2019 (the
// Warcraft III World Editor): the library had them all along, the linker left them out of the client.

C34Matrix::C34Matrix(float a0, float a1, float a2, float b0, float b1, float b2, float c0, float c1, float c2, float d0, float d1, float d2)
    : a0(a0), a1(a1), a2(a2), b0(b0), b1(b1), b2(b2), c0(c0), c1(c1), c2(c2), d0(d0), d1(d1), d2(d2) {
}

// A rotation with no move (name inferred: 0.5.3 writes the cells out).
static C34Matrix FromRotation(const C33Matrix& m) {
    return C34Matrix(m.a0, m.a1, m.a2, m.b0, m.b1, m.b2, m.c0, m.c1, m.c2, 0.0f, 0.0f, 0.0f);
}

C34Matrix C34Matrix::Rotation(float angle, const C3Vector& axis, bool unit) {
    return FromRotation(C33Matrix::Rotation(angle, axis, unit));
}

void C34Matrix::Rotate(float angle, const C3Vector& axis, bool unit) {
    *this = C34Matrix::Rotation(angle, axis, unit) * *this;
}

void C34Matrix::Rotate(const C4Quaternion& q) {
    *this = FromRotation(C33Matrix(q)) * *this;
}

void C34Matrix::Translate(const C3Vector& move) {
    this->d0 = this->b0 * move.y + this->c0 * move.z + move.x * this->a0 + this->d0;
    this->d1 = this->b1 * move.y + this->a1 * move.x + this->c1 * move.z + this->d1;
    this->d2 = this->b2 * move.y + this->a2 * move.x + this->c2 * move.z + this->d2;
}

void C34Matrix::Scale(const C3Vector& scale) {
    this->a0 *= scale.x;
    this->a1 *= scale.x;
    this->a2 *= scale.x;
    this->b0 *= scale.y;
    this->b1 *= scale.y;
    this->b2 *= scale.y;
    this->c0 *= scale.z;
    this->c1 *= scale.z;
    this->c2 *= scale.z;
}

void C34Matrix::Scale(float scale) {
    this->Scale(C3Vector(scale, scale, scale));
}

C34Matrix C34Matrix::AffineInverse() const {
    C34Matrix matrix(this->a0, this->b0, this->c0, this->a1, this->b1, this->c1, this->a2, this->b2, this->c2, 0.0f, 0.0f, 0.0f);
    matrix.Translate(C3Vector(-this->d0, -this->d1, -this->d2));
    return matrix;
}

// Of a matrix with the same scale on every axis.
C34Matrix C34Matrix::AffineInverse(float scale) const {
    if (fabs(scale - 1.0f) < 0.00000095367432f) {
        return this->AffineInverse();
    }

    C34Matrix matrix(this->a0, this->b0, this->c0, this->a1, this->b1, this->c1, this->a2, this->b2, this->c2, 0.0f, 0.0f, 0.0f);
    matrix.Scale(1.0f / (scale * scale));
    matrix.Translate(C3Vector(-this->d0, -this->d1, -this->d2));
    return matrix;
}

bool operator==(const C34Matrix& l, const C34Matrix& r) {
    return CMath::fequal_(l.a0, r.a0)
        && CMath::fequal_(l.a1, r.a1)
        && CMath::fequal_(l.a2, r.a2)
        && CMath::fequal_(l.b0, r.b0)
        && CMath::fequal_(l.b1, r.b1)
        && CMath::fequal_(l.b2, r.b2)
        && CMath::fequal_(l.c0, r.c0)
        && CMath::fequal_(l.c1, r.c1)
        && CMath::fequal_(l.c2, r.c2)
        && CMath::fequal_(l.d0, r.d0)
        && CMath::fequal_(l.d1, r.d1)
        && CMath::fequal_(l.d2, r.d2);
}

bool operator!=(const C34Matrix& l, const C34Matrix& r) {
    return !(l == r);
}

C34Matrix operator+(const C34Matrix& l, const C34Matrix& r) {
    C34Matrix result;
    result.a0 = l.a0 + r.a0;
    result.a1 = l.a1 + r.a1;
    result.a2 = l.a2 + r.a2;
    result.b0 = l.b0 + r.b0;
    result.b1 = l.b1 + r.b1;
    result.b2 = l.b2 + r.b2;
    result.c0 = l.c0 + r.c0;
    result.c1 = l.c1 + r.c1;
    result.c2 = l.c2 + r.c2;
    result.d0 = l.d0 + r.d0;
    result.d1 = l.d1 + r.d1;
    result.d2 = l.d2 + r.d2;
    return result;
}

C34Matrix operator+(const C34Matrix& l, float s) {
    C34Matrix result;
    result.a0 = l.a0 + s;
    result.a1 = l.a1 + s;
    result.a2 = l.a2 + s;
    result.b0 = l.b0 + s;
    result.b1 = l.b1 + s;
    result.b2 = l.b2 + s;
    result.c0 = l.c0 + s;
    result.c1 = l.c1 + s;
    result.c2 = l.c2 + s;
    result.d0 = l.d0 + s;
    result.d1 = l.d1 + s;
    result.d2 = l.d2 + s;
    return result;
}

C34Matrix operator+(float s, const C34Matrix& r) {
    return r + s;
}

C34Matrix operator-(const C34Matrix& l, const C34Matrix& r) {
    C34Matrix result;
    result.a0 = l.a0 - r.a0;
    result.a1 = l.a1 - r.a1;
    result.a2 = l.a2 - r.a2;
    result.b0 = l.b0 - r.b0;
    result.b1 = l.b1 - r.b1;
    result.b2 = l.b2 - r.b2;
    result.c0 = l.c0 - r.c0;
    result.c1 = l.c1 - r.c1;
    result.c2 = l.c2 - r.c2;
    result.d0 = l.d0 - r.d0;
    result.d1 = l.d1 - r.d1;
    result.d2 = l.d2 - r.d2;
    return result;
}

C34Matrix operator-(const C34Matrix& l, float s) {
    C34Matrix result;
    result.a0 = l.a0 - s;
    result.a1 = l.a1 - s;
    result.a2 = l.a2 - s;
    result.b0 = l.b0 - s;
    result.b1 = l.b1 - s;
    result.b2 = l.b2 - s;
    result.c0 = l.c0 - s;
    result.c1 = l.c1 - s;
    result.c2 = l.c2 - s;
    result.d0 = l.d0 - s;
    result.d1 = l.d1 - s;
    result.d2 = l.d2 - s;
    return result;
}

C34Matrix operator*(const C34Matrix& l, float s) {
    C34Matrix result;
    result.a0 = l.a0 * s;
    result.a1 = l.a1 * s;
    result.a2 = l.a2 * s;
    result.b0 = l.b0 * s;
    result.b1 = l.b1 * s;
    result.b2 = l.b2 * s;
    result.c0 = l.c0 * s;
    result.c1 = l.c1 * s;
    result.c2 = l.c2 * s;
    result.d0 = l.d0 * s;
    result.d1 = l.d1 * s;
    result.d2 = l.d2 * s;
    return result;
}

C34Matrix operator*(float s, const C34Matrix& r) {
    return r * s;
}

C34Matrix operator/(const C34Matrix& l, float s) {
    STORM_ASSERT(s != 0.0f);
    return l * (1.0f / s);
}

C34Matrix& C34Matrix::operator+=(const C34Matrix& m) {
    *this = *this + m;
    return *this;
}

C34Matrix& C34Matrix::operator-=(const C34Matrix& m) {
    *this = *this - m;
    return *this;
}

C34Matrix& C34Matrix::operator*=(const C34Matrix& m) {
    *this = *this * m;
    return *this;
}

C34Matrix& C34Matrix::operator*=(float s) {
    *this = *this * s;
    return *this;
}

C34Matrix& C34Matrix::operator/=(float s) {
    *this = *this / s;
    return *this;
}

C3Vector operator*(const C3Vector& v, const C34Matrix& m) {
    return C3Vector(
        m.a0 * v.x + m.b0 * v.y + m.c0 * v.z + m.d0,
        m.a1 * v.x + m.b1 * v.y + m.c1 * v.z + m.d1,
        m.a2 * v.x + m.b2 * v.y + m.c2 * v.z + m.d2);
}

C3Vector operator*(const C34Matrix& m, const C3Vector& v) {
    return C3Vector(
        m.a0 * v.x + m.a1 * v.y + m.a2 * v.z,
        m.b0 * v.x + m.b1 * v.y + m.b2 * v.z,
        m.c0 * v.x + m.c1 * v.y + m.c2 * v.z);
}

C4Vector operator*(const C4Vector& v, const C34Matrix& m) {
    C4Vector result;
    result.x = m.a0 * v.x + m.b0 * v.y + m.c0 * v.z + m.d0 * v.w;
    result.y = m.a1 * v.x + m.b1 * v.y + m.c1 * v.z + m.d1 * v.w;
    result.z = m.a2 * v.x + m.b2 * v.y + m.c2 * v.z + m.d2 * v.w;
    result.w = v.w;
    return result;
}

C4Vector operator*(const C34Matrix& m, const C4Vector& v) {
    C4Vector result;
    result.x = m.a0 * v.x + m.a1 * v.y + m.a2 * v.z;
    result.y = m.b0 * v.x + m.b1 * v.y + m.b2 * v.z;
    result.z = m.c0 * v.x + m.c1 * v.y + m.c2 * v.z;
    result.w = m.d0 * v.x + m.d1 * v.y + m.d2 * v.z + v.w;
    return result;
}

C3Vector operator*=(C3Vector& v, const C34Matrix& m) {
    v = v * m;
    return v;
}

#endif
