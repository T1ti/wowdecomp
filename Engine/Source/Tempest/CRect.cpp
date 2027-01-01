#include "Engine/Source/Tempest/C2Vector.h"
#include "Engine/Source/Tempest/CRect.h"

#if defined(WOWDECOMP_TOOL_FEATURES)
CRect CRect::Intersection(const CRect& l, const CRect& r) {
    return l & r;
}

CRect CRect::Union(const CRect& l, const CRect& r) {
    return l | r;
}

CRect CRect::Intersect(const CRect& r) {
    return *this &= r;
}

CRect CRect::Unite(const CRect& r) {
    *this = CRect::Union(*this, r);
    return *this;
}

bool CRect::NotEmpty() const {
    return this->minY < this->maxY && this->minX < this->maxX;
}
#endif
