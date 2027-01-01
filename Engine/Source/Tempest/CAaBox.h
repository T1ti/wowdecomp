#ifndef ENGINE_SOURCE_TEMPEST_CAABOX_H
#define ENGINE_SOURCE_TEMPEST_CAABOX_H

#include <cstddef>
#include <cstdint>
#include "Engine/Source/Tempest/C3Vector.h"

class C44Matrix;

class CAaBox {
    public:
    static CAaBox Bounding(const C3Vector* points, uint32_t count);
    static CAaBox Transform(const CAaBox& box, const C44Matrix& m);

    /* 0000 */ C3Vector b;
    /* 000C */ C3Vector t;

    CAaBox() = default;
    CAaBox(const C3Vector& b, const C3Vector& t);
    explicit CAaBox(const C3Vector& point);
    bool ContainsPoint(const C3Vector& point) const;
    bool ContainsPointExclusive(const C3Vector& point) const;
    bool Intersects(const CAaBox& box) const;
    bool IntersectsXY(const CAaBox& box) const;
    bool IsEmpty() const;
    bool IsInverted() const;
    bool IsValid() const;
    void Expand(float amount);
    void Expand(const C3Vector& amount);
    C3Vector Center() const;
    C3Vector Diagonal() const;
#if defined(WOWDECOMP_TOOL_FEATURES)
    void Enclose(const C3Vector& d); // grows to hold it: from 0.5.3 (0x0069AC00)
    CAaBox Unite(const CAaBox& r); // operator|= under its name in 0.9.1
#endif
    void Set(float min, float max);
    CAaBox& operator*=(float scale);
    void operator+=(const C3Vector& v);
    CAaBox operator|=(const CAaBox& box);
};

CAaBox operator|(const CAaBox& l, const CAaBox& r);

// INLINED: 0.9.1 names it.
inline C3Vector CAaBox::Diagonal() const {
    return this->t - this->b;
}

#if defined(WOWDECOMP_TOOL_FEATURES)
inline void CAaBox::Enclose(const C3Vector& d) {
    this->b.Minimize(d);
    this->t.Maximize(d);
}

inline CAaBox CAaBox::Unite(const CAaBox& r) {
    return *this |= r;
}
#endif

// VERIFY: a822e7ee auto
// OFFSET: 0x004F5DE0
inline C3Vector CAaBox::Center() const {
    float y = this->t.y + this->b.y;
    float z = this->t.z + this->b.z;
    C3Vector center;
    center.x = (this->t.x + this->b.x) * 0.5f;
    center.y = y * 0.5f;
    center.z = 0.5f * z;
    return center;
}

// VERIFY: 0a872e55 auto
// OFFSET: 0x005FECB0
inline CAaBox& CAaBox::operator*=(float scale) {
    this->b.x = this->b.x * scale;
    this->b.y = this->b.y * scale;
    this->b.z = this->b.z * scale;
    this->t.x = this->t.x * scale;
    this->t.y = this->t.y * scale;
    this->t.z = scale * this->t.z;
    return *this;
}

// VERIFY: 230daf18 auto
// OFFSET: 0x006CB900
inline CAaBox::CAaBox(const C3Vector& point) {
    this->b = point;
    this->t = point;
}

// VERIFY: ab29f5db manual
// OFFSET: 0x006CB930
inline bool CAaBox::ContainsPointExclusive(const C3Vector& point) const {
    return this->b.x < point.x && this->b.y < point.y && this->b.z < point.z && this->t.x > point.x && this->t.y > point.y && this->t.z > point.z;
}

// VERIFY: c685adae auto
// OFFSET: 0x006FC150
inline void CAaBox::Expand(const C3Vector& amount) {
    this->b.x -= amount.x;
    this->b.y -= amount.y;
    this->b.z -= amount.z;
    this->t.x += amount.x;
    this->t.y += amount.y;
    this->t.z += amount.z;
}

// VERIFY: 1cc9efa2 auto
// OFFSET: 0x00705630
inline void CAaBox::operator+=(const C3Vector& v) {
    this->b.x = v.x + this->b.x;
    this->b.y = this->b.y + v.y;
    this->b.z = this->b.z + v.z;
    this->t.x = this->t.x + v.x;
    this->t.y = this->t.y + v.y;
    this->t.z = this->t.z + v.z;
}

// VERIFY: 1bea3dca manual
// OFFSET: 0x0070BCF0
inline bool CAaBox::IsValid() const {
    return this->t.x > this->b.x && this->t.y > this->b.y && this->t.z > this->b.z;
}

// VERIFY: 040a12ae manual
// OFFSET: 0x0070BD20
inline bool CAaBox::IsEmpty() const {
    return this->t.x <= this->b.x || this->t.y <= this->b.y || this->t.z <= this->b.z;
}

// VERIFY: f730ab05 auto
// OFFSET: 0x0070BD70
inline void CAaBox::Expand(float amount) {
    this->b.x = this->b.x - amount;
    this->b.y = this->b.y - amount;
    this->b.z = this->b.z - amount;
    this->t.x = this->t.x + amount;
    this->t.y = this->t.y + amount;
    this->t.z = amount + this->t.z;
}

// VERIFY: 6ac424a6 manual
// OFFSET: 0x00715080
inline void CAaBox::Set(float min, float max) {
    this->b = C3Vector(min, min, min);
    this->t = C3Vector(max, max, max);
}

// VERIFY: 0f1d380e manual
// OFFSET: 0x007150D0
inline CAaBox operator|(const CAaBox& l, const CAaBox& r) {
    C3Vector t = C3Vector::Max(l.t, r.t);
    C3Vector b = C3Vector::Min(l.b, r.b);

    CAaBox result;
    result.b = b;
    result.t = t;
    return result;
}

// VERIFY: 724307ab manual
// OFFSET: 0x00715130
inline CAaBox CAaBox::operator|=(const CAaBox& box) {
    *this = *this | box;
    return *this;
}

// VERIFY: 417ec50b manual
// OFFSET: 0x0075B5B0
inline bool CAaBox::ContainsPoint(const C3Vector& point) const {
    return this->b.x <= point.x && this->b.y <= point.y && this->b.z <= point.z && this->t.x >= point.x && this->t.y >= point.y && this->t.z >= point.z;
}

// VERIFY: 195b7d66 manual
// OFFSET: 0x0078F370
inline bool CAaBox::Intersects(const CAaBox& box) const {
    return this->t.x >= box.b.x && this->t.y >= box.b.y && this->t.z >= box.b.z && this->b.x <= box.t.x && this->b.y <= box.t.y && this->b.z <= box.t.z;
}

// VERIFY: 77b1dfb8 auto
// OFFSET: 0x0078F480
inline CAaBox::CAaBox(const C3Vector& b, const C3Vector& t) {
    this->b = b;
    this->t = t;
}

// VERIFY: 4ac67881 manual
// OFFSET: 0x007AE2B0
inline bool CAaBox::IntersectsXY(const CAaBox& box) const {
    return this->t.x >= box.b.x && this->t.y >= box.b.y && this->b.x <= box.t.x && this->b.y <= box.t.y;
}

// VERIFY: dacfd862 auto
// OFFSET: 0x007BD450
inline bool CAaBox::IsInverted() const {
    return this->b.x > this->t.x && this->b.y > this->t.y && this->b.z > this->t.z;
}

#endif
