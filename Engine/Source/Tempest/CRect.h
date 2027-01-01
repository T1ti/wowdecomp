#ifndef ENGINE_SOURCE_TEMPEST_CRECT_H
#define ENGINE_SOURCE_TEMPEST_CRECT_H

#include <cstddef>
#include <cstdint>
#include "Engine/Source/Tempest/C2Vector.h"

class C2Vector;

class CRect {
    public:
    /* 0000 */ float minY;
    /* 0004 */ float minX;
    /* 0008 */ float maxY;
    /* 000C */ float maxX;

    float Width() const;
    float Height() const;
    bool ContainsPoint(const C2Vector& point) const;
    bool IsPointInside(const C2Vector& point) const;
    CRect operator&=(const CRect& r);
#if defined(WOWDECOMP_TOOL_FEATURES)
    // operator& and |, and an empty rectangle, under their names in 0.5.3 and 0.9.1.
    static CRect Intersection(const CRect& l, const CRect& r);
    static CRect Union(const CRect& l, const CRect& r);
    CRect Intersect(const CRect& r);
    CRect Unite(const CRect& r);
    bool NotEmpty() const;
#endif
};

bool operator!=(const CRect& l, const CRect& r);
CRect operator&(const CRect& l, const CRect& r);
CRect operator+(const CRect& l, const CRect& r);
CRect operator/(const CRect& l, const CRect& r);
CRect operator|(const CRect& l, const CRect& r);

// INLINED
inline float CRect::Width() const {
    return this->maxX - this->minX;
}

// INLINED
inline float CRect::Height() const {
    return this->maxY - this->minY;
}

// VERIFY: 58e5bdcd auto
// OFFSET: 0x0047FC40
inline bool CRect::ContainsPoint(const C2Vector& point) const {
    return this->minX < point.x && this->maxX > point.x && this->minY < point.y && this->maxY > point.y;
}

// VERIFY: 9e372182 manual
// OFFSET: 0x00488D40
inline bool CRect::IsPointInside(const C2Vector& point) const {
    return this->minX <= point.x && this->maxX >= point.x && this->minY <= point.y && this->maxY >= point.y;
}

// VERIFY: d0f2b73f auto
// OFFSET: 0x0048ED60
inline CRect operator&(const CRect& l, const CRect& r) {
    float maxX = r.maxX <= l.maxX ? r.maxX : l.maxX;
    float maxY = r.maxY <= l.maxY ? r.maxY : l.maxY;
    float minX = r.minX >= l.minX ? r.minX : l.minX;

    CRect result;
    result.minY = r.minY >= l.minY ? r.minY : l.minY;
    result.minX = minX;
    result.maxY = maxY;
    result.maxX = maxX;
    return result;
}

// VERIFY: e12283dd auto
// OFFSET: 0x0048EDE0
inline CRect CRect::operator&=(const CRect& r) {
    *this = *this & r;
    return *this;
}

// VERIFY: b5d6979a manual
// OFFSET: 0x0078F2F0
inline CRect operator|(const CRect& l, const CRect& r) {
    float maxX = r.maxX >= l.maxX ? r.maxX : l.maxX;
    float maxY = r.maxY >= l.maxY ? r.maxY : l.maxY;
    float minX = r.minX <= l.minX ? r.minX : l.minX;

    CRect result;
    result.minY = r.minY <= l.minY ? r.minY : l.minY;
    result.minX = minX;
    result.maxY = maxY;
    result.maxX = maxX;
    return result;
}

// VERIFY: cb7d68e7 manual
// OFFSET: 0x007A6DA0
inline CRect operator+(const CRect& l, const CRect& r) {
    CRect result;
    result.minY = l.minY + r.minY;
    result.minX = l.minX + r.minX;
    result.maxY = l.maxY + r.maxY;
    result.maxX = l.maxX + r.maxX;
    return result;
}

// VERIFY: a12d3dd3 manual
// OFFSET: 0x007A6DD0
inline CRect operator/(const CRect& l, const CRect& r) {
    CRect result;
    result.minY = l.minY / r.minY;
    result.minX = l.minX / r.minX;
    result.maxY = l.maxY / r.maxY;
    result.maxX = l.maxX / r.maxX;
    return result;
}

// VERIFY: bfdfabff auto
// OFFSET: 0x004F5D90
inline bool operator!=(const CRect& l, const CRect& r) {
    return r.minY != l.minY || r.minX != l.minX || r.maxY != l.maxY || r.maxX != l.maxX;
}

#endif
