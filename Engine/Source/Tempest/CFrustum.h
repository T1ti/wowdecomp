#ifndef ENGINE_SOURCE_TEMPEST_CFRUSTUM_H
#define ENGINE_SOURCE_TEMPEST_CFRUSTUM_H

#include <cstddef>
#include <cstdint>
#include "Engine/Source/Tempest/C3Vector.h"
#include "Engine/Source/Tempest/C4Plane.h"

class C44Matrix;
class CAaBox;
class CAaSphere;

enum FRUSTUM_CORNER : uint32_t {
    NEAR_LL = 0,
    NEAR_UL = 1,
    NEAR_UR = 2,
    NEAR_LR = 3,
    FAR_LL = 4,
    FAR_UL = 5,
    FAR_UR = 6,
    FAR_LR = 7,
    NUM_CORNERS = 8,
};

enum FRUSTUM_PLANE : uint32_t {
    P_TOP = 0,
    P_BOTTOM = 1,
    P_LEFT = 2,
    P_RIGHT = 3,
    P_FAR = 4,
    P_NEAR = 5,
    NUM_PLANES = 6,
};

enum WorldCullStatus : uint32_t {
    WorldCull_outside = 0,
    WorldCull_notOutside = 3,

    // Unused 0.5.3 definitions; current 3.3.5 status paths still emit only 0 or 3.
    // WorldCull_inside = 1,
    // WorldCull_intersect = 2,
    // WorldCull_count = 4,
};

class CFrustum {
    public:
    /* 0000 */ C4Plane planes[NUM_PLANES];
    /* 0060 */ C3Vector corners[NUM_CORNERS];
    /* 00C0 */ C3Vector lookPos;
    /* 00CC */ C3Vector lookAt;
    /* 00D8 */ C3Vector lookUp;
    /* 00E4 */ float fovy;
    /* 00E8 */ float aspect;
    /* 00EC */ float minz;
    /* 00F0 */ float maxz;

    CFrustum();
    CFrustum(const C3Vector* corners);
    void CalcPlanesFromCorners();
    void CalcPlanesFromCorners(const C3Vector* corners);
    WorldCullStatus Cull(const CAaBox& box);
    WorldCullStatus Cull(const CAaSphere& sphere);
    void Cull(const C3Vector& point, uint8_t& outside) const;
    WorldCullStatus Cull(const C3Vector& center, float radius);
    WorldCullStatus CullInv(const CAaBox& box);
    void Extents(CAaBox& box);
    void InvertPlanes();
    void SwapCorners();
    void Transform(const C44Matrix& m);
    void Translate(const C3Vector& v);
    CFrustum& operator=(const CFrustum& source);
};

// VERIFY: 0ece7724 manual
// OFFSET: 0x00601650
inline CFrustum::CFrustum() {
    for (uint32_t i = 0; i < NUM_PLANES; i++) {
        this->planes[i].n.x = 0.0f;
        this->planes[i].n.y = 0.0f;
        this->planes[i].d = 0.0f;
        this->planes[i].n.z = 1.0f;
    }

    for (uint32_t i = 0; i < NUM_CORNERS; i++) {
        this->corners[i].x = 0.0f;
        this->corners[i].y = 0.0f;
        this->corners[i].z = 0.0f;
    }

    this->lookPos.x = 0.0f;
    this->lookPos.y = 0.0f;
    this->lookPos.z = 0.0f;
    this->lookAt.x = 0.0f;
    this->lookAt.y = 0.0f;
    this->lookAt.z = 0.0f;
    this->lookUp.x = 0.0f;
    this->lookUp.y = 0.0f;
    this->lookUp.z = 0.0f;
}

// VERIFY: 1bd5200d auto
// OFFSET: 0x00790020
inline CFrustum& CFrustum::operator=(const CFrustum& source) {
    if (this != &source) {
        for (uint32_t i = 0; i < NUM_PLANES; i++) {
            this->planes[i] = source.planes[i];
        }

        for (uint32_t i = 0; i < NUM_CORNERS; i++) {
            this->corners[i] = source.corners[i];
        }

        this->lookPos = source.lookPos;
        this->lookAt = source.lookAt;
        this->lookUp = source.lookUp;
        this->fovy = source.fovy;
        this->aspect = source.aspect;
        this->minz = source.minz;
        this->maxz = source.maxz;
    }

    return *this;
}

// VERIFY: cc1bdc3a manual
// OFFSET: 0x007BA960
inline void CFrustum::InvertPlanes() {
    for (uint32_t i = 0; i < NUM_PLANES; i++) {
        this->planes[i].n.x = -this->planes[i].n.x;
        this->planes[i].n.y = -this->planes[i].n.y;
        this->planes[i].n.z = -this->planes[i].n.z;
        this->planes[i].d = -this->planes[i].d;
    }
}

// VERIFY: aa9403a2 auto
// OFFSET: 0x007BAAA0
inline void CFrustum::SwapCorners() {
    C3Vector corner = this->corners[NEAR_LL];
    this->corners[NEAR_LL] = this->corners[NEAR_LR];
    this->corners[NEAR_LR] = corner;

    corner = this->corners[NEAR_UL];
    this->corners[NEAR_UL] = this->corners[NEAR_UR];
    this->corners[NEAR_UR] = corner;

    corner = this->corners[FAR_LL];
    this->corners[FAR_LL] = this->corners[FAR_LR];
    this->corners[FAR_LR] = corner;

    corner = this->corners[FAR_UL];
    this->corners[FAR_UL] = this->corners[FAR_UR];
    this->corners[FAR_UR] = corner;
}

#endif
