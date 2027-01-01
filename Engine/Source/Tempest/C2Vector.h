#ifndef ENGINE_SOURCE_TEMPEST_C2VECTOR_H
#define ENGINE_SOURCE_TEMPEST_C2VECTOR_H

#include <cstddef>
#include <cstdint>
#include "Engine/Source/Tempest/cmath.h"

class C3Vector;

class C2Vector {
    public:
    static float Cross(const C2Vector& l, const C2Vector& r);
    static float Dot(const C2Vector& l, const C2Vector& r);

    /* 0000 */ float x;
    /* 0004 */ float y;

    C2Vector();
    C2Vector(float x, float y);
    C2Vector(const C3Vector& v);
    void Normalize();
    void SafeNormalize();
    float Mag() const;
    float SquaredMag() const;
    C2Vector operator-() const;
    C2Vector& operator*=(float s);
    C2Vector& operator/=(float s);
};

// VERIFY: b7ad0a59 auto
// OFFSET: 0x004079C0
inline C2Vector::C2Vector() {
    this->x = 0.0f;
    this->y = 0.0f;
}

// VERIFY: 955bf3fe manual
// OFFSET: 0x0048B820
inline void C2Vector::SafeNormalize() {
    float length = this->y * this->y + this->x * this->x;

    if (length > FEQUAL_EPSILON) {
        float scale = 1.0f / CMath::sqrt_(length);
        this->x = this->x * scale;
        this->y = scale * this->y;
    }
}

// VERIFY: 0582b503 manual
// OFFSET: 0x006FF6A0
inline void C2Vector::Normalize() {
    float scale = 1.0f / CMath::sqrt_(this->x * this->x + this->y * this->y);
    this->x = this->x * scale;
    this->y = scale * this->y;
}

// INLINED
inline C2Vector::C2Vector(float x, float y) {
    this->x = x;
    this->y = y;
}

// INLINED: the functions below are in 0.5.3's class and in no 3.3.5a build on their own.
inline float C2Vector::Cross(const C2Vector& l, const C2Vector& r) {
    return l.x * r.y - l.y * r.x;
}

inline float C2Vector::Dot(const C2Vector& l, const C2Vector& r) {
    return l.y * r.y + l.x * r.x;
}

inline float C2Vector::SquaredMag() const {
    return this->y * this->y + this->x * this->x;
}

inline float C2Vector::Mag() const {
    return CMath::sqrt_(this->SquaredMag());
}

inline C2Vector C2Vector::operator-() const {
    return C2Vector(-this->x, -this->y);
}

inline C2Vector& C2Vector::operator*=(float s) {
    this->x = this->x * s;
    this->y = this->y * s;
    return *this;
}

inline C2Vector& C2Vector::operator/=(float s) {
    float scale = 1.0f / s;
    this->x = this->x * scale;
    this->y = this->y * scale;
    return *this;
}

inline C2Vector operator+(const C2Vector& l, const C2Vector& r) {
    return C2Vector(l.x + r.x, l.y + r.y);
}

inline C2Vector operator-(const C2Vector& l, const C2Vector& r) {
    return C2Vector(l.x - r.x, l.y - r.y);
}

inline C2Vector operator*(const C2Vector& l, float r) {
    return C2Vector(l.x * r, l.y * r);
}

#endif
