#ifndef ENGINE_SOURCE_TEMPEST_CIRECT_H
#define ENGINE_SOURCE_TEMPEST_CIRECT_H

#include <cstddef>
#include <cstdint>

class CiRect {
    public:
    /* 0000 */ int32_t minY;
    /* 0004 */ int32_t minX;
    /* 0008 */ int32_t maxY;
    /* 000C */ int32_t maxX;

    CiRect();
    CiRect(int32_t minY, int32_t minX, int32_t maxY, int32_t maxX);
    CiRect operator&=(const CiRect& r);
#if defined(WOWDECOMP_TOOL_FEATURES)
    // operator& and |, and an empty rectangle, under their names in 0.5.3 and 0.9.1.
    static CiRect Intersection(const CiRect& l, const CiRect& r);
    static CiRect Union(const CiRect& l, const CiRect& r);
    CiRect Intersect(const CiRect& r);
    CiRect Unite(const CiRect& r);
    bool NotEmpty() const;
#endif
};

CiRect operator&(const CiRect& l, const CiRect& r);

// INLINED
inline CiRect::CiRect() {
    this->minY = 0;
    this->minX = 0;
    this->maxY = 0;
    this->maxX = 0;
}

// INLINED
inline CiRect::CiRect(int32_t minY, int32_t minX, int32_t maxY, int32_t maxX) {
    this->minY = minY;
    this->minX = minX;
    this->maxY = maxY;
    this->maxX = maxX;
}

#endif
