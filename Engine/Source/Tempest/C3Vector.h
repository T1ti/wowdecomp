#ifndef ENGINE_SOURCE_TEMPEST_C3VECTOR_H
#define ENGINE_SOURCE_TEMPEST_C3VECTOR_H

#include <cstddef>
#include <cstdint>
#include "Engine/Source/Tempest/C2Vector.h"
#include "Engine/Source/Tempest/cmath.h"

class C2Vector;
class C4Vector;
class CImVector;

class C3Vector {
    public:
    enum EAxis {
        AXIS_X = 0,
        AXIS_Y = 1,
        AXIS_Z = 2,
        C3AXIS_X = 0,
        C3AXIS_Y = 1,
        C3AXIS_Z = 2
    };

    static C3Vector Cross(const C3Vector& a, const C3Vector& b);
    static float Distance(const C3Vector& a, const C3Vector& b);
    static float Dot(const C3Vector& l, const C3Vector& r);
    static C3Vector Max(const C3Vector& a, const C3Vector& b);
    static C3Vector Min(const C3Vector& a, const C3Vector& b);

    /* 0000 */ float x;
    /* 0004 */ float y;
    /* 0008 */ float z;

    C3Vector();
    C3Vector(float x, float y, float z);
    C3Vector(const C4Vector& v);
    C3Vector(const CImVector& color);
    EAxis MajorAxis() const;
    EAxis MinorAxis() const;
    void Maximize(const C3Vector& v);
    void Minimize(const C3Vector& v);
    void Normalize();
    void SafeNormalize();
    void FlushDenormals();
    float Mag() const;
    float SquaredMag() const;
    void Zero();
    C3Vector operator-() const;
    C3Vector& operator+=(const C3Vector& v);
    C3Vector& operator-=(const C3Vector& v);
    C3Vector& operator*=(float s);
    C3Vector& operator/=(float s);
};

C3Vector operator+(const C3Vector& l, const C3Vector& r);
C3Vector operator-(const C3Vector& l, const C3Vector& r);
C3Vector operator*(const C3Vector& l, float r);
bool operator==(const C3Vector& l, const C3Vector& r);
bool operator!=(const C3Vector& l, const C3Vector& r);
C3Vector operator%(const C3Vector& l, const C2Vector& r);

// INLINED
inline C3Vector::C3Vector() {
    this->x = 0.0f;
    this->y = 0.0f;
    this->z = 0.0f;
}

// INLINED
inline C3Vector::C3Vector(float x, float y, float z) {
    this->x = x;
    this->y = y;
    this->z = z;
}

// INLINED: 0.5.3 (0x00436AE0) and 0.9.1 name it. The sum in the order that 3.3.5a mostly has.
inline float C3Vector::Dot(const C3Vector& l, const C3Vector& r) {
    return l.z * r.z + l.y * r.y + l.x * r.x;
}

// VERIFY: 1302d485 manual
// OFFSET: 0x004C4DF0
inline C2Vector::C2Vector(const C3Vector& v) {
    this->x = v.x;
    this->y = v.y;
}

// 3.3.5a has the functions below beside their first callers all over the binary, where only the ones in C3Vector.cpp are
// together: they come from this header. The same goes for those of the other Tempest headers.

// VERIFY: 237e1aa1 auto
// OFFSET: 0x00407990
inline C3Vector operator+(const C3Vector& l, const C3Vector& r) {
    C3Vector result;
    result.x = l.x + r.x;
    result.y = l.y + r.y;
    result.z = l.z + r.z;
    return result;
}

// VERIFY: 1e8771a4 manual
// OFFSET: 0x00408260
inline void C3Vector::Zero() {
    this->x = 0.0f;
    this->y = 0.0f;
    this->z = 0.0f;
}

// VERIFY: a755af8a auto
// OFFSET: 0x00482970
inline C3Vector& C3Vector::operator+=(const C3Vector& v) {
    this->x = v.x + this->x;
    this->y = v.y + this->y;
    this->z = v.z + this->z;
    return *this;
}

// VERIFY: a9b58487 auto
// OFFSET: 0x004829A0
inline C3Vector operator-(const C3Vector& l, const C3Vector& r) {
    C3Vector result;
    result.x = l.x - r.x;
    result.y = l.y - r.y;
    result.z = l.z - r.z;
    return result;
}

// VERIFY: 023d5589 manual
// OFFSET: 0x004BF500
inline bool operator==(const C3Vector& l, const C3Vector& r) {
    return r.x == l.x && r.y == l.y && r.z == l.z;
}

// VERIFY: 935caed1 manual
// OFFSET: 0x004BF540
inline bool operator!=(const C3Vector& l, const C3Vector& r) {
    return r.x != l.x || r.y != l.y || r.z != l.z;
}

// VERIFY: c262d6dc auto
// OFFSET: 0x004C1D20
inline C3Vector C3Vector::operator-() const {
    C3Vector result;
    result.x = -this->x;
    result.y = -this->y;
    result.z = -this->z;
    return result;
}

// VERIFY: 681282c6 manual
// OFFSET: 0x004C3420
inline void C3Vector::Normalize() {
    float scale = 1.0f / CMath::sqrt_(this->z * this->z + this->y * this->y + this->x * this->x);
    this->x = this->x * scale;
    this->y = this->y * scale;
    this->z = scale * this->z;
}

// VERIFY: a70c3daa auto
// OFFSET: 0x004C35A0
inline C3Vector& C3Vector::operator*=(float s) {
    this->x = this->x * s;
    this->y = this->y * s;
    this->z = s * this->z;
    return *this;
}

// VERIFY: 2eb2846f auto
// OFFSET: 0x004C35D0
inline C3Vector& C3Vector::operator/=(float s) {
    float scale = 1.0f / s;
    this->x = this->x * scale;
    this->y = scale * this->y;
    this->z = scale * this->z;
    return *this;
}

// VERIFY: 460f2c58 manual
// OFFSET: 0x004C3600
inline void C3Vector::SafeNormalize() {
    float length = this->z * this->z + this->y * this->y + this->x * this->x;

    if (length > FEQUAL_EPSILON) {
        float scale = CMath::sqrtinv_(length);
        this->x = this->x * scale;
        this->y = scale * this->y;
        this->z = scale * this->z;
    }
}

// VERIFY: 5d5f694d auto
// OFFSET: 0x005FEC70
inline C3Vector C3Vector::Cross(const C3Vector& a, const C3Vector& b) {
    C3Vector result;
    result.x = b.z * a.y - a.z * b.y;
    result.y = a.z * b.x - b.z * a.x;
    result.z = b.y * a.x - b.x * a.y;
    return result;
}

// VERIFY: 8d879f2a manual
// OFFSET: 0x00714D10
inline C3Vector C3Vector::Min(const C3Vector& a, const C3Vector& b) {
    C3Vector result;
    float z = b.z <= a.z ? b.z : a.z;
    float y = b.y <= a.y ? b.y : a.y;
    result.x = b.x <= a.x ? b.x : a.x;
    result.y = y;
    result.z = z;
    return result;
}

// VERIFY: 552b0392 manual
// OFFSET: 0x00714D70
inline C3Vector C3Vector::Max(const C3Vector& a, const C3Vector& b) {
    C3Vector result;
    float z = b.z >= a.z ? b.z : a.z;
    float y = b.y >= a.y ? b.y : a.y;
    result.x = b.x >= a.x ? b.x : a.x;
    result.y = y;
    result.z = z;
    return result;
}

// VERIFY: e6f533b8 auto
// OFFSET: 0x004C3650
inline C3Vector operator%(const C3Vector& l, const C2Vector& r) {
    C3Vector result;
    result.x = -(r.y * l.z);
    result.y = r.x * l.z;
    result.z = r.y * l.x - l.y * r.x;
    return result;
}

// VERIFY: cba1ea5b auto
// OFFSET: 0x005FECF0
inline float C3Vector::Distance(const C3Vector& a, const C3Vector& b) {
    float dy = a.y - b.y;
    float dz = a.z - b.z;
    float dx = a.x - b.x;
    return CMath::sqrt_(dx * dx + dz * dz + dy * dy);
}

// VERIFY: 9db61a8f auto
// OFFSET: 0x004BEC40
inline C3Vector operator*(const C3Vector& l, float r) {
    C3Vector result;
    result.x = l.x * r;
    result.y = l.y * r;
    result.z = r * l.z;
    return result;
}

// VERIFY: ac16577f auto
// OFFSET: 0x007E2CE0
inline void C3Vector::Minimize(const C3Vector& v) {
    *this = C3Vector::Min(*this, v);
}

// VERIFY: 1831a383 auto
// OFFSET: 0x007E2D20
inline void C3Vector::Maximize(const C3Vector& v) {
    *this = C3Vector::Max(*this, v);
}

// VERIFY: a2bee705 auto
// OFFSET: 0x00568680
inline C3Vector& C3Vector::operator-=(const C3Vector& v) {
    this->x = this->x - v.x;
    this->y = this->y - v.y;
    this->z = this->z - v.z;
    return *this;
}

// VERIFY: ae255bb1 auto
// OFFSET: 0x00978B70
inline void C3Vector::FlushDenormals() {
    if (0.0f != this->x && CMath::fequalz_(this->x, 0.0f, 0.00000001f)) {
        this->x = 0.0f;
    }

    if (0.0f != this->y && CMath::fequalz_(this->y, 0.0f, 0.00000001f)) {
        this->y = 0.0f;
    }

    if (0.0f != this->z && CMath::fequalz_(this->z, 0.0f, 0.00000001f)) {
        this->z = 0.0f;
    }
}

// INLINED
inline float C3Vector::SquaredMag() const {
    return this->y * this->y + this->x * this->x + this->z * this->z;
}

// INLINED
inline float C3Vector::Mag() const {
    return CMath::sqrt_(this->SquaredMag());
}

// INLINED: 0.9.1 names the two (0x006014C0, 0x005E78F0). One division for the three members, as operator/= has it.
inline C3Vector operator/(const C3Vector& l, float r) {
    float scale = 1.0f / r;
    return C3Vector(l.x * scale, l.y * scale, l.z * scale);
}

inline C3Vector operator*(const C3Vector& l, const C3Vector& r) {
    return C3Vector(l.x * r.x, l.y * r.y, l.z * r.z);
}

#endif
