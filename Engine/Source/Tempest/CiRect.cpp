#include "Engine/Source/Tempest/CiRect.h"

#if defined(WOWDECOMP_TOOL_FEATURES)
CiRect CiRect::Intersection(const CiRect& l, const CiRect& r) {
    return l & r;
}

CiRect CiRect::Union(const CiRect& l, const CiRect& r) {
    return CiRect(l.minY < r.minY ? l.minY : r.minY, l.minX < r.minX ? l.minX : r.minX, l.maxY > r.maxY ? l.maxY : r.maxY, l.maxX > r.maxX ? l.maxX : r.maxX);
}

CiRect CiRect::Intersect(const CiRect& r) {
    return *this &= r;
}

CiRect CiRect::Unite(const CiRect& r) {
    *this = CiRect::Union(*this, r);
    return *this;
}

bool CiRect::NotEmpty() const {
    return this->minY < this->maxY && this->minX < this->maxX;
}
#endif
