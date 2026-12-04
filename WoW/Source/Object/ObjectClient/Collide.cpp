#include "WoW/Source/Object/Types.h"
#include <cfloat>
#include <cmath>
#include <cstddef>
#include <cstring>
#include <new>
#include "Engine/Source/Base/CDataStore.h"
#include "Engine/Source/ConsoleBase/ConsoleVar.h"
#include "Engine/Source/ConsoleBase/IConsole.h"
#include "Engine/Source/Model2/M2Model.h"
#include "Engine/Source/Os/TimeManager.h"
#include "Engine/Source/Storm/H/storm.h"
#include "Engine/Source/Tempest/C2Vector.h"
#include "Engine/Source/Tempest/C33Matrix.h"
#include "Engine/Source/Tempest/C44Matrix.h"
#include "Engine/Source/Tempest/C4Plane.h"
#include "Engine/Source/Tempest/CAaBox.h"
#include "Engine/Source/Tempest/CFacet.h"
#include "Engine/Source/Tempest/cmath.h"
#include "WoW/Source/DB/Rec/VehicleRec.h"
#include "WoW/Source/Net/Types.h"
#include "WoW/Source/Object/CClientMoveUpdate.h"
#include "WoW/Source/Object/MovementGlobals.h"
#include "WoW/Source/Object/CMovementStatus.h"
#include "WoW/Source/Object/SplineMove.h"
#include "WoW/Source/Object/ObjectClient/GameObject_C.h"
#include "WoW/Source/Object/ObjectClient/Movement_C.h"
#include "WoW/Source/Object/ObjectClient/Player_C.h"
#include "WoW/Source/Object/ObjectClient/Unit_C.h"
#include "WoW/Source/Object/ObjectClient/Vehicle_C.h"
#include "WoW/Source/Object/ObjectClient/VehiclePassenger_C.h"
#include "WoW/Source/ObjectMgrClient/CClientObjCreate.h"
#include "WoW/Source/ObjectMgrClient/ObjectMgrClient.h"
#include "WoW/Source/UIUtil/InputControl.h"
#include "WoW/Source/WorldClient/World.h"
#include "WoW/Source/WowSvcs/WowSvcsClient/ClientServices.h"
#include "WoW/Source/DebugFeatures.h"
#include "WoW/Source/Object/Movement.h"

// STATIC: 0x00A37F3C
static const uint8_t s_volumeEdges[32] = { 0, 1, 0, 2, 0, 3, 0, 4, 1, 2, 2, 3, 3, 4, 4, 1, 1, 5, 2, 6, 3, 7, 4, 8, 5, 6, 6, 7, 7, 8, 8, 5 };

// STATIC: 0x00ADBA34
static World::FacetData s_moveFacets;

// STATIC: 0x00ADBA54
static World::FacetData s_liquidFacets;

// STATIC: 0x00CA1660
static CAaBox s_queryBox;


struct CClippedTriangle {
    /* 0000 */ C3Vector m_v [15];
    /* 00B4 */ int32_t m_flags [15];
    /* 00F0 */ int32_t m_count;

    CClippedTriangle() = default;
    CClippedTriangle(const CClippedTriangle& source);
};

#if defined(WOWDECOMP_ASSERTIONS)
// Assertion builds only. 12213 reads and grows CClippedTriangle through checked accessors (Collide.cpp:68 index,
// :130 Add, :52 copy constructor); the release reaches the arrays directly, so the checks stand alone here.
// INLINED (inferred)
static inline void CheckClippedIndex(const CClippedTriangle* poly, uint32_t index) {
    if (index >= static_cast<uint32_t>(poly->m_count)) {
        SErrPrepareAppFatal(__FILE__, __LINE__);
        SErrDisplayAppFatal("CClippedTriangle index violation: (0x%08x >= 0x%08x)", index, poly->m_count);
    }
}

// INLINED (inferred)
static inline void CheckClippedAdd(const CClippedTriangle* poly) {
    if (static_cast<uint32_t>(poly->m_count) >= ARRSIZE(poly->m_v)) {
        SErrPrepareAppFatal(__FILE__, __LINE__);
        SErrDisplayAppFatal("CClippedTriangle::Add overflow: already has 0x%08x verts (limit is 0x%08x)", poly->m_count, ARRSIZE(poly->m_v));
    }
}

// INLINED (inferred): the plane-normal length checks of ExtrudeTriangle (Collide.cpp:416) and ExtrudeQuad (:456,
// ComputeDistanceToMoveImpl here).
static inline void CheckExtrudeMagnitude(const char* function, float mag, float x, float y, float z) {
    if (!CMath::finite_(mag)) {
        SErrPrepareAppFatal(__FILE__, __LINE__);
        SErrDisplayAppFatal("%s: value error, mag=  (0x%08x -> %f) (%f,%f,%f)", function, *reinterpret_cast<const uint32_t*>(&mag), mag, x, y, z);
    }
}
#endif

// INLINED: 12213 inlines CMovement_C::ValidateWorldPosition here (Collide.cpp:1228), and its assert goes through the
// movement report (4.1 lists GetMoveFacets and PassengerMove among CMovementData_C::DisplayAssertion's callers).
static inline void ValidateCollisionPosition(const CMovement_C* mover, const C3Vector& position) { // (inferred)
    const bool valid = World::IsValidPosition(position.x, position.y, position.z, 0.0f);
#if defined(WOWDECOMP_ASSERTIONS)
    if (!valid) {
        mover->DisplayAssertion("CWorld::IsValidPosition(position)", __FILE__, __LINE__);
    }
#endif
    (void)mover;
    (void)valid;
}

// VERIFY: 4c1da1d0 auto
// OFFSET: 0x0075B560
static void Swap(C4Plane& a, C4Plane& b) {
    C4Plane temp = a;
    a = b;
    b = temp;
}

// VERIFY: 216c2ed6 manual
// OFFSET: 0x0075B610
CClippedTriangle::CClippedTriangle(const CClippedTriangle& source) {
#if defined(WOWDECOMP_ASSERTIONS)
    if (static_cast<uint32_t>(source.m_count) > ARRSIZE(source.m_v)) {
        SErrPrepareAppFatal(__FILE__, __LINE__);
        SErrDisplayAppFatal("CClippedTriangle() overflow: 0x%08x verts is too many (limit is 0x%08x)", source.m_count, ARRSIZE(source.m_v));
    }
#endif
    this->m_count = source.m_count;
    memcpy(this->m_v, source.m_v, sizeof(C3Vector) * source.m_count);
    memcpy(this->m_flags, source.m_flags, sizeof(int32_t) * source.m_count);
}

// VERIFY: 6455122b auto
// OFFSET: 0x0075B690
static BOOL IsSurfaceTooSteep(uint32_t facet) {
    return s_moveFacets.facets.m_data[facet].plane.n.z <= 0.64278764f;
}

// VERIFY: 8257420a manual
// OFFSET: 0x0075B6C0
static BOOL IsTooSteepForUnit(const CGUnit_C* unit, uint32_t facet) {
    if (unit->IsClientControlled()) {
        return !(s_moveFacets.facets.m_data[facet].plane.n.z > 0.64278764f);
    }

    return !(s_moveFacets.facets.m_data[facet].plane.n.z > 0.17364818f);
}

// VERIFY: 83e9ad0d manual
// OFFSET: 0x0075B710
static void ClipPolygonToPlane(CClippedTriangle* poly, int32_t planeIndex, const C4Plane& plane) {
    STORM_ASSERT(poly);

    float minDist = FLT_MAX;
    float maxDist = -FLT_MAX;
    int32_t vertexCount = poly->m_count;
    float vertexDist[15];
    STORM_ASSERT(vertexCount <= ARRSIZE(vertexDist));

    for (int32_t i = 0; i < vertexCount; i++) {
#if defined(WOWDECOMP_ASSERTIONS)
        CheckClippedIndex(poly, i);
#endif
        float d = -(poly->m_v[i].x * plane.n.x + poly->m_v[i].z * plane.n.z + poly->m_v[i].y * plane.n.y + plane.d);

#if defined(WOWDECOMP_ASSERTIONS)
        // Assertion builds only (12213 Collide.cpp:229).
        if (!CMath::finite_(d)) {
            SErrPrepareAppFatal(__FILE__, __LINE__);
            SErrDisplayAppFatal("ClipPolygonToPlane: value error, dist=  (0x%08x -> %f) (%f,%f,%f,%f) (%f,%f,%f)", *reinterpret_cast<const uint32_t*>(&d), d, plane.n.x, plane.n.y, plane.n.z, plane.d, poly->m_v[i].x, poly->m_v[i].y, poly->m_v[i].z);
        }
#endif

        if (d < minDist) {
            minDist = d;
        }

        if (d > maxDist) {
            maxDist = d;
        }

        vertexDist[i] = d;
    }

    if (minDist > -0.0013888889f) {
        return;
    }

    if (maxDist < 0.0013888889f) {
        poly->m_count = 0;
        return;
    }

    CClippedTriangle source(*poly);
    poly->m_count = 0;

    for (int32_t i = 0, prev = vertexCount - 1; i < vertexCount; prev = i, i++) {
        float cur = vertexDist[i];
        float prv = vertexDist[prev];

        if (prv >= 0.0f) {
            if (cur < 0.0f) {
                if (prv > 0.0013888889f) {
                    float t = prv / (cur - prv);
#if defined(WOWDECOMP_ASSERTIONS)
                    CheckClippedAdd(poly);
#endif
                    poly->m_flags[poly->m_count] = planeIndex;
                    poly->m_v[poly->m_count] = C3Vector(source.m_v[prev].x - (source.m_v[i].x - source.m_v[prev].x) * t, source.m_v[prev].y - (source.m_v[i].y - source.m_v[prev].y) * t, source.m_v[prev].z - (source.m_v[i].z - source.m_v[prev].z) * t);
                    poly->m_count++;
                }

                continue;
            }
        } else {
            if (cur < 0.0f) {
                continue;
            }

            if (cur > 0.0013888889f) {
                float t = prv / (cur - prv);
#if defined(WOWDECOMP_ASSERTIONS)
                CheckClippedAdd(poly);
#endif
                poly->m_flags[poly->m_count] = planeIndex;
                poly->m_v[poly->m_count] = C3Vector(source.m_v[prev].x - (source.m_v[i].x - source.m_v[prev].x) * t, source.m_v[prev].y - (source.m_v[i].y - source.m_v[prev].y) * t, source.m_v[prev].z - (source.m_v[i].z - source.m_v[prev].z) * t);
                poly->m_count++;
            }
        }

#if defined(WOWDECOMP_ASSERTIONS)
        CheckClippedAdd(poly);
#endif
        poly->m_flags[poly->m_count] = source.m_flags[i];
        poly->m_v[poly->m_count] = source.m_v[i];
        poly->m_count++;
    }

    if (static_cast<uint32_t>(poly->m_count) < 3) {
        poly->m_count = 0;
    }
}

// VERIFY: 8a756579 auto
// OFFSET: 0x0075BB00
static int32_t ClipPolygonToFrustum(CClippedTriangle& polygon, const CAaBox& box) {
    C4Plane plane;

    plane.n = C3Vector(-1.0f, 0.0f, 0.0f);
    plane.d = box.b.x;
    ClipPolygonToPlane(&polygon, -1, plane);

    if (!polygon.m_count) {
        return 0;
    }

    plane.n = C3Vector(1.0f, 0.0f, 0.0f);
    plane.d = -box.t.x;
    ClipPolygonToPlane(&polygon, -1, plane);

    if (!polygon.m_count) {
        return 0;
    }

    plane.n = C3Vector(0.0f, -1.0f, 0.0f);
    plane.d = box.b.y;
    ClipPolygonToPlane(&polygon, -1, plane);

    if (!polygon.m_count) {
        return 0;
    }

    plane.n = C3Vector(0.0f, 1.0f, 0.0f);
    plane.d = -box.t.y;
    ClipPolygonToPlane(&polygon, -1, plane);

    if (!polygon.m_count) {
        return 0;
    }

    plane.n = C3Vector(0.0f, 0.0f, -1.0f);
    plane.d = box.b.z;
    ClipPolygonToPlane(&polygon, -1, plane);

    if (!polygon.m_count) {
        return 0;
    }

    plane.n = C3Vector(0.0f, 0.0f, 1.0f);
    plane.d = -box.t.z;
    ClipPolygonToPlane(&polygon, -1, plane);

    return polygon.m_count != 0;
}

// VERIFY: ad914dd6 manual
// OFFSET: 0x0075BC50
static int32_t ExtrudeTriangle(const C3Vector* vertices, const uint8_t* indices, const C3Vector& normal, C4Plane* planes, const C3Vector& offset) {
    uint32_t next[3] = { 1, 2, 0 };
    uint32_t prev[3] = { 2, 0, 1 };

    for (uint32_t i = 0; i < 3; i++) {
        const C3Vector& v0 = vertices[indices[i]];
        float ax = (offset.x + v0.x) - v0.x;
        float ay = (offset.y + v0.y) - v0.y;
        float az = (offset.z + v0.z) - v0.z;
        const C3Vector& v1 = vertices[indices[next[i]]];
        float bx = v1.x - v0.x;
        float by = v1.y - v0.y;
        float bz = v1.z - v0.z;
        float nx = by * az - ay * bz;
        float ny = bz * ax - az * bx;
        float nz = bx * ay - ax * by;
        float lengthSq = nz * nz + ny * ny + nx * nx;

        if (lengthSq < 0.00000095367432f) {
            return 0;
        }

        float mag = CMath::sqrt_(lengthSq);
#if defined(WOWDECOMP_ASSERTIONS)
        CheckExtrudeMagnitude("ExtrudeTriangle", mag, nx, ny, nz);
#endif
        float scale = 1.0f / mag;
        C4Plane& plane = planes[i];
        plane.n.x = nx * scale;
        plane.n.y = ny * scale;
        plane.n.z = scale * nz;
        plane.d = -(plane.n.z * v0.z + plane.n.y * v0.y + plane.n.x * v0.x);

        const C3Vector& v2 = vertices[indices[prev[i]]];

        if (plane.n.y * (v2.y - v0.y) + (v2.z - v0.z) * plane.n.z + (v2.x - v0.x) * plane.n.x > 0.0f) {
            plane.n.x = -plane.n.x;
            plane.n.y = -plane.n.y;
            plane.n.z = -plane.n.z;
            plane.d = -plane.d;
        }
    }

    const C3Vector& base = vertices[indices[0]];
    float px = base.x + offset.x;
    float py = base.y + offset.y;
    float pz = base.z + offset.z;
    planes[3].n = normal;
    planes[3].d = -(px * normal.x + py * normal.y + pz * normal.z);
    return 1;
}

// VERIFY: 7d38609a manual
// OFFSET: 0x0075BE80
static int32_t ComputeDistanceToMoveImpl(const C3Vector* vertices, const C3Vector& normal, const C3Vector& move, C4Plane* planes, const uint8_t* indices) {
    for (uint32_t i = 0; i < 4; i++) {
        const C3Vector& v0 = vertices[indices[i]];
        float ax = (v0.x + move.x) - v0.x;
        float ay = (v0.y + move.y) - v0.y;
        float az = (v0.z + move.z) - v0.z;
        const C3Vector& v1 = vertices[indices[(i + 1) & 3]];
        float bx = v1.x - v0.x;
        float by = v1.y - v0.y;
        float bz = v1.z - v0.z;
        float nx = by * az - ay * bz;
        float ny = bz * ax - az * bx;
        float nz = bx * ay - ax * by;
        float lengthSq = nz * nz + ny * ny + nx * nx;

        if (lengthSq < 0.00000095367432f) {
            return 0;
        }

        float mag = CMath::sqrt_(lengthSq);
#if defined(WOWDECOMP_ASSERTIONS)
        CheckExtrudeMagnitude("ExtrudeQuad", mag, nx, ny, nz);
#endif
        float scale = 1.0f / mag;
        C4Plane& plane = planes[i];
        plane.n.x = nx * scale;
        plane.n.y = ny * scale;
        plane.n.z = scale * nz;
        plane.d = -(plane.n.z * v0.z + plane.n.y * v0.y + plane.n.x * v0.x);

        const C3Vector& v2 = vertices[indices[(i - 1) & 3]];

        if (plane.n.y * (v2.y - v0.y) + (v2.z - v0.z) * plane.n.z + (v2.x - v0.x) * plane.n.x > 0.0f) {
            plane.n.x = -plane.n.x;
            plane.n.y = -plane.n.y;
            plane.n.z = -plane.n.z;
            plane.d = -plane.d;
        }
    }

    const C3Vector& base = vertices[indices[0]];
    float px = base.x + move.x;
    float py = base.y + move.y;
    float pz = base.z + move.z;
    planes[4].n = normal;
    planes[4].d = -(px * normal.x + py * normal.y + pz * normal.z);
    return 1;
}

// VERIFY: 17a4a601 manual
// OFFSET: 0x0075C0B0
static int32_t ClipGenericPolygon(CClippedTriangle& polygon, const C4Plane* planes, uint32_t planeIndex, float* distance, const C3Vector& direction) {
    float best = *distance;
    int32_t behind = 1;
    const C4Plane& plane = planes[planeIndex];
    float denom = direction.z * plane.n.z + direction.y * plane.n.y + plane.n.x * direction.x;

    for (int32_t i = 0; i < polygon.m_count; i++) {
        float t = polygon.m_v[i].z * plane.n.z + polygon.m_v[i].x * plane.n.x + polygon.m_v[i].y * plane.n.y + plane.d;

        if (fabs(denom) >= 0.00000023841858f) {
            t = t / denom;
        }

        if (t < best) {
            best = t <= 0.0f ? 0.0f : t;
        }

        if (t > -0.00000095367432f) {
            behind = 0;
        }
    }

    if (behind) {
        for (uint32_t i = 0; i < 9; i++) {
            if (i != planeIndex) {
                ClipPolygonToPlane(&polygon, i, planes[i]);

                if (!polygon.m_count) {
                    return 0;
                }
            }
        }

        for (int32_t i = 0; i < polygon.m_count; i++) {
            float t = polygon.m_v[i].z * plane.n.z + polygon.m_v[i].x * plane.n.x + polygon.m_v[i].y * plane.n.y + plane.d;

            if (fabs(denom) >= 0.00000023841858f) {
                t = t / denom;
            }

            if (t > -0.027777778f) {
                behind = 0;
            }
        }

        if (behind) {
            return 0;
        }
    }

    if (best >= *distance) {
        return 0;
    }

    *distance = best;
    return 1;
}

// VERIFY: ae5e5bd7 manual
// OFFSET: 0x0075C5A0
static int32_t ClipMovementPyramid(World::FacetData* facets, const C3Vector& direction, const C4Plane* clipPlanes, uint32_t clipCount, const C4Plane* planes, uint32_t planeIndex, float* distance, uint32_t* facetIndex) {
    BOOL found = 0;
    CClippedTriangle polygon;
    polygon.m_count = 3;

    for (uint32_t i = 0; i < facets->facets.m_count; i++) {
        const CFacet& facet = facets->facets.m_data[i];

        if (facet.plane.n.z * direction.z + facet.plane.n.y * direction.y + facet.plane.n.x * direction.x > -0.0000099999997f) {
            continue;
        }

        memcpy(polygon.m_v, facet.vertices, sizeof(facet.vertices));
        polygon.m_count = 3;
        memset(polygon.m_flags, 0xFF, sizeof(int32_t) * 3);

        for (uint32_t j = 0; j < clipCount; j++) {
            ClipPolygonToPlane(&polygon, j, clipPlanes[j]);

            if (!polygon.m_count) {
                break;
            }
        }

        if (!polygon.m_count) {
            continue;
        }

        float d = FLT_MAX;

        if (ClipGenericPolygon(polygon, planes, planeIndex, &d, direction) && d <= *distance) {
            *distance = d;
            *facetIndex = i;
            found = 1;
        }
    }

    return found;
}

// VERIFY: 87ab8510 auto
// OFFSET: 0x0075C6F0
static int32_t PolygonAtPoint(const CClippedTriangle& polygon, const C3Vector& point) {
    for (uint32_t i = 0; i < static_cast<uint32_t>(polygon.m_count); i++) {
        float dy = point.y - polygon.m_v[i].y;
        float dz = point.z - polygon.m_v[i].z;
        float dx = point.x - polygon.m_v[i].x;

        if (dx * dx + dz * dz + dy * dy > 0.00077160494f) {
            return 0;
        }
    }

    return 1;
}

// VERIFY: 31d8651a manual
// OFFSET: 0x0075C750
static int32_t ClipCollisionBox(const CAaBox& box) {
    CClippedTriangle polygon;
    polygon.m_count = 3;

    for (uint32_t i = 0; i < s_moveFacets.facets.m_count; i++) {
        memcpy(polygon.m_v, s_moveFacets.facets.m_data[i].vertices, sizeof(s_moveFacets.facets.m_data[i].vertices));
        memset(polygon.m_flags, 0xFF, sizeof(int32_t) * 3);
        polygon.m_count = 3;

        if (ClipPolygonToFrustum(polygon, box)) {
            return 1;
        }
    }

    return 0;
}

// VERIFY: dd41383e manual
// OFFSET: 0x0075C800
static int32_t ClipBoxAgainstPlanes(const C3Vector& position, const C4Plane* planes, uint32_t count) {
    CClippedTriangle polygon;
    polygon.m_count = 3;

    for (uint32_t i = 0; i < s_moveFacets.facets.m_count; i++) {
        memcpy(polygon.m_v, s_moveFacets.facets.m_data[i].vertices, sizeof(s_moveFacets.facets.m_data[i].vertices));
        polygon.m_count = 3;
        memset(polygon.m_flags, 0xFF, sizeof(int32_t) * 3);

        for (uint32_t j = 0; j < count; j++) {
            ClipPolygonToPlane(&polygon, j, planes[j]);

            if (!polygon.m_count) {
                break;
            }
        }

        if (polygon.m_count && !PolygonAtPoint(polygon, position)) {
            return 1;
        }
    }

    return 0;
}

// VERIFY: 5ec7444f manual
// OFFSET: 0x0075C8F0
void CMovement_C::BuildCollisionVolumePlanes(const C3Vector& position, float height, float radius, C4Plane* planes) const {
    planes[0].n.x = -1.0f;
    planes[0].n.y = 0.0f;
    planes[0].n.z = 0.0f;
    planes[0].d = position.x - radius;

    planes[1].n.x = 1.0f;
    planes[1].n.y = 0.0f;
    planes[1].n.z = 0.0f;
    planes[1].d = -position.x - radius;

    planes[2].n.x = 0.0f;
    planes[2].n.y = 1.0f;
    planes[2].n.z = 0.0f;
    planes[2].d = -position.y - radius;

    planes[3].n.x = 0.0f;
    planes[3].n.y = -1.0f;
    planes[3].n.z = 0.0f;
    planes[3].d = position.y - radius;

    planes[4].n.x = 0.0f;
    planes[4].n.y = 0.0f;
    planes[4].n.z = 1.0f;
    planes[4].d = -position.z - height;

    planes[5].n = C3Vector(-0.87964189f, 0.0f, -0.4756366f);
    planes[5].d = position.z * 0.4756366f + position.x * 0.87964189f + position.y * 0.0f;

    planes[6].n = C3Vector(0.87964189f, 0.0f, -0.4756366f);
    planes[6].d = position.z * 0.4756366f - position.x * 0.87964189f + position.y * 0.0f;

    planes[7].n = C3Vector(0.0f, 0.87964189f, -0.4756366f);
    planes[7].d = position.z * 0.4756366f + position.x * 0.0f - position.y * 0.87964189f;

    planes[8].n = C3Vector(0.0f, -0.87964189f, -0.4756366f);
    planes[8].d = position.z * 0.4756366f + position.x * 0.0f + position.y * 0.87964189f;
}

// VERIFY: 44c1133a manual
// OFFSET: 0x0075CA80
void CMovement_C::BuildCollisionVolume(const C3Vector& position, float height, C4Plane* planes, C3Vector* points, uint8_t* faces) const {
    this->BuildCollisionVolumePlanes(position, height, this->m_collisionRadius, planes);

    float lowZ = this->m_collisionRadius * 1.849399f;

    points[0] = position;
    points[1] = C3Vector(position.x - this->m_collisionRadius, position.y - this->m_collisionRadius, lowZ + position.z);
    points[2] = C3Vector(position.x - this->m_collisionRadius, this->m_collisionRadius + position.y, lowZ + position.z);
    points[3] = C3Vector(this->m_collisionRadius + position.x, this->m_collisionRadius + position.y, lowZ + position.z);
    points[4] = C3Vector(this->m_collisionRadius + position.x, position.y - this->m_collisionRadius, lowZ + position.z);
    points[5] = C3Vector(position.x - this->m_collisionRadius, position.y - this->m_collisionRadius, height + position.z);
    points[6] = C3Vector(position.x - this->m_collisionRadius, this->m_collisionRadius + position.y, height + position.z);
    points[7] = C3Vector(this->m_collisionRadius + position.x, this->m_collisionRadius + position.y, height + position.z);
    points[8] = C3Vector(this->m_collisionRadius + position.x, position.y - this->m_collisionRadius, height + position.z);

    faces[0] = 1;
    faces[1] = 2;
    faces[2] = 6;
    faces[3] = 5;
    faces[4] = 3;
    faces[5] = 4;
    faces[6] = 8;
    faces[7] = 7;
    faces[8] = 2;
    faces[9] = 3;
    faces[10] = 7;
    faces[11] = 6;
    faces[12] = 4;
    faces[13] = 1;
    faces[14] = 5;
    faces[15] = 8;
    faces[16] = 5;
    faces[17] = 6;
    faces[18] = 7;
    faces[19] = 8;
    faces[20] = 0;
    faces[21] = 1;
    faces[22] = 2;
    faces[23] = 0;
    faces[24] = 3;
    faces[25] = 4;
    faces[26] = 0;
    faces[27] = 2;
    faces[28] = 3;
    faces[29] = 0;
    faces[30] = 4;
    faces[31] = 1;
}

// VERIFY: 366620da auto
// OFFSET: 0x0075CD00
void CMovement_C::BuildCollisionBox(const C3Vector& position, CAaBox& box) const {
    box.b = position;
    box.t = position;
    box.b.x = box.b.x - this->m_collisionRadius;
    box.b.y = box.b.y - this->m_collisionRadius;
    box.t.x = box.t.x + this->m_collisionRadius;
    box.t.y = box.t.y + this->m_collisionRadius;
    box.t.z = this->m_collisionHeight + box.t.z;
}

// VERIFY: d0f45239 manual
// OFFSET: 0x0075CD70
static void __stdcall DistanceToMovePyramid(World::FacetData* facets, const C3Vector& direction, float distance, const C3Vector& move, const C4Plane* volumePlanes, const C3Vector* volumePoints, const uint8_t* volumeFaces, uint32_t* facetIndex, C4Plane* hitPlanes, uint32_t* hitCount, float* hitDistance) {
    C4Plane extruded[4];

    for (uint32_t i = 0; i < 4; i++) {
        extruded[i].n = C3Vector(0.0f, 0.0f, 1.0f);
        extruded[i].d = 0.0f;
    }

    for (uint32_t i = 0; i < 4; i++) {
        const C4Plane& plane = volumePlanes[5 + i];

        if (plane.n.z * move.z + plane.n.x * move.x + plane.n.y * move.y <= 0.0f) {
            continue;
        }

        if (!ExtrudeTriangle(volumePoints, &volumeFaces[20 + 3 * i], plane.n, extruded, move)) {
            continue;
        }

        float d = distance;

        if (!ClipMovementPyramid(facets, direction, extruded, 3, volumePlanes, 5 + i, &d, facetIndex)) {
            continue;
        }

        if (d >= *hitDistance - 0.0013888889f) {
            if (*hitDistance + 0.0013888889f > d) {
                hitPlanes[*hitCount] = plane;
                ++*hitCount;
            }
        } else {
            hitPlanes[0] = plane;
            *hitCount = 1;
        }

        if (d < *hitDistance) {
            *hitDistance = d;

            if (*hitCount > 1) {
                Swap(hitPlanes[*hitCount - 1], hitPlanes[0]);
            }
        }
    }
}

// VERIFY: ddb278fe manual
// OFFSET: 0x0075CFE0
BOOL CMovement_C::IsFacetOverhead(uint32_t facet) const {
    float left = this->m_position.x - this->m_collisionRadius;
    float right = this->m_collisionRadius + this->m_position.x;
    float front = this->m_position.y - this->m_collisionRadius;
    float back = this->m_collisionRadius + this->m_position.y;
    float top = this->m_collisionHeight + this->m_position.z;
    C3Vector corners[4] = { C3Vector(left, front, top), C3Vector(right, front, top), C3Vector(left, back, top), C3Vector(right, back, top) };
    const CFacet& data = s_moveFacets.facets.m_data[facet];

    for (uint32_t i = 0; i < 4; i++) {
        if (fabs(corners[i].z * data.plane.n.z + corners[i].x * data.plane.n.x + corners[i].y * data.plane.n.y + data.plane.d) < 0.0013888889f) {
            return 1;
        }
    }

    return 0;
}

// VERIFY: 72d79c45 manual
// OFFSET: 0x0075D0A0
static int32_t WalkableFacetEnclosesPoint(uint32_t facet, const C3Vector& point) {
    C4Plane planes[4];

    for (uint32_t i = 0; i < 4; i++) {
        planes[i].n = C3Vector(0.0f, 0.0f, 1.0f);
        planes[i].d = 0.0f;
    }

    C3Vector up(0.0f, 0.0f, 1.0f);
    uint8_t indices[3] = { 0, 1, 2 };
    const CFacet& data = s_moveFacets.facets.m_data[facet];
    ExtrudeTriangle(data.vertices, indices, data.plane.n, planes, up);

    for (uint32_t i = 0; i < 3; i++) {
        if (planes[i].n.z * point.z + planes[i].n.x * point.x + planes[i].n.y * point.y + planes[i].d > 0.083333336f) {
            return 0;
        }
    }

    return 1;
}

// VERIFY: 6248f542 manual
// OFFSET: 0x0075D1C0
uint32_t CMovement_C::UseWalkableRedirection(uint32_t facet, int32_t* cleared) {
    if (cleared) {
        *cleared = 0;
    }

    float threshold = this->m_unit->IsClientControlled() ? 0.64278764f : 0.17364818f;

    if (threshold < s_moveFacets.facets.m_data[facet].plane.n.z) {
        if (WalkableFacetEnclosesPoint(facet, this->m_position)) {
            this->m_flags &= ~MOVEMENTFLAG_SPLINE_ELEVATION;
        }

        return 1;
    }

    if (s_moveFacets.facets.m_data[facet].plane.n.z < 0.0f && this->IsFacetOverhead(facet)) {
        if (this->m_flags & MOVEMENTFLAG_SPLINE_ELEVATION) {
            if (cleared) {
                *cleared = 1;
            }

            this->m_flags &= ~MOVEMENTFLAG_SPLINE_ELEVATION;
        }

        return -s_moveFacets.facets.m_data[facet].plane.n.z > 0.64278764f;
    }

    return this->m_flags & MOVEMENTFLAG_SPLINE_ELEVATION;
}

// VERIFY: c4ba2cd0 manual
// OFFSET: 0x0075D2D0
BOOL CMovement_C::IsFacetWall(uint32_t facet) const {
    const CFacet& data = s_moveFacets.facets.m_data[facet];

    if (data.plane.n.z > 0.64278764f) {
        return 0;
    }

    return data.plane.n.z >= 0.0f || -data.plane.n.z <= 0.64278764f;
}

// VERIFY: 2873d0d7 manual
// OFFSET: 0x0075D340
BOOL CMovement_C::IsSlopeFallable(uint32_t facet, const C3Vector& move) const {
    C3Vector point(this->m_position.x + move.x, this->m_position.y + move.y, this->m_position.z + move.z);
    float threshold = this->m_unit->IsClientControlled() ? 0.64278764f : 0.17364818f;
    return threshold < s_moveFacets.facets.m_data[facet].plane.n.z && WalkableFacetEnclosesPoint(facet, point);
}

// VERIFY: e09f1b08 auto
// OFFSET: 0x0075D3C0
void CMovement_C::MoveSplineMoverWithoutCollision(const C3Vector& position, uint32_t time, uint32_t elapsed) {
    float dx = position.x - this->m_position.x;
    float dy = position.y - this->m_position.y;
    float dz = position.z - this->m_position.z;
    float lengthSq = dz * dz + dy * dy + dx * dx;

    if (lengthSq > 0.00000023841858f) {
        float scale = CMath::sqrtinv_(lengthSq);
        dx = dx * scale;
        dy = dy * scale;
        dz = dz * scale;
    }

    float px = dy;
    float py = -dx;
    float lengthSq2D = py * py + dy * dy;

    if (lengthSq2D > 0.00000023841858f) {
        float scale = CMath::sqrtinv_(lengthSq2D);
        px = scale * dy;
        py = scale * py;
    }

    this->m_groundNormal.x = py * dz;
    this->m_groundNormal.y = -(dz * px);
    this->m_groundNormal.z = dy * px - dx * py;
    this->m_position = position;
    this->CallMoveEventHandlers(elapsed + time, 0, this->m_flags, this->m_moveFlags2, 0, 0);
}

// VERIFY: 8c383a35 manual
// OFFSET: 0x0075D4B0
static void ComputeSteepSurfacePushNormalHelper(uint32_t facet, const C3Vector& direction, C3Vector& edge, const C3Vector& point) {
    uint32_t next[3] = { 1, 2, 0 };
    float best = FLT_MAX;
    edge = C3Vector(0.0f, 0.0f, 0.0f);
    const CFacet& data = s_moveFacets.facets.m_data[facet];

    for (uint32_t i = 0; i < 3; i++) {
        const C3Vector& v = data.vertices[i];
        const C3Vector& w = data.vertices[next[i]];
        float ex = v.x - w.x;
        float ey = v.y - w.y;
        float ez = v.z - w.z;
        float length = CMath::sqrt_(ez * ez + ey * ey + ex * ex);

        if (fabs(length) < 0.00000023841858f) {
            continue;
        }

        float scale = 1.0f / length;
        C3Vector n(ex * scale, ey * scale, scale * ez);
        float distSq;

        if (fabs(direction.z * n.z + direction.y * n.y + direction.x * n.x - 1.0f) >= 0.00000095367432f) {
            float cx = direction.z * n.y - direction.y * n.z;
            float cy = n.z * direction.x - direction.z * n.x;
            float cz = n.x * direction.y - n.y * direction.x;
            float d = -(point.z * cz + point.y * cy + point.x * cx);
            float dist = cz * v.z + (cx * v.x + cy * v.y) + d;
            distSq = dist * dist;
        } else {
            float t = (v.x - point.x) * direction.x + (v.y - point.y) * direction.y + (v.z - point.z) * direction.z;
            float dx = v.x - (direction.x * t + point.x);
            float dy = v.y - (direction.y * t + point.y);
            float dz = v.z - (t * direction.z + point.z);
            distSq = dz * dz + dy * dy + dx * dx;
        }

        if (distSq < best) {
            best = distSq;
            edge = n;
        }
    }
}

// VERIFY: 00078aa3 auto
// OFFSET: 0x0075D680
static void IntersectPlanes(const C4Plane& plane0, const C4Plane& plane1, const C4Plane& plane2, C3Vector& point) {
    C33Matrix m(plane0.n.x, plane0.n.y, plane0.n.z, plane1.n.x, plane1.n.y, plane1.n.z, plane2.n.x, plane2.n.y, plane2.n.z);
    float d0 = -plane0.d;
    float d1 = -plane1.d;
    float d2 = -plane2.d;
    C33Matrix inverse = m.Inverse(m.Determinant());
    point.x = inverse.a0 * d0 + inverse.a1 * d1 + inverse.a2 * d2;
    point.y = inverse.b2 * d2 + inverse.b1 * d1 + inverse.b0 * d0;
    point.z = d1 * inverse.c1 + d2 * inverse.c2 + d0 * inverse.c0;
}

// VERIFY: 2f98d9fc manual
// OFFSET: 0x0075D740
int32_t CMovement_C::ComputeSteepSurfacePushNormalImpl(const C4Plane& plane) const {
    float top = this->m_collisionRadius * 1.849399f;
    C3Vector points[5];
    points[0] = this->m_position;
    points[1] = C3Vector(this->m_collisionRadius + this->m_position.x, this->m_collisionRadius + this->m_position.y, this->m_position.z + top);
    points[2] = C3Vector(this->m_position.x - this->m_collisionRadius, this->m_collisionRadius + this->m_position.y, this->m_position.z + top);
    points[3] = C3Vector(this->m_collisionRadius + this->m_position.x, -this->m_collisionRadius + this->m_position.y, this->m_position.z + top);
    points[4] = C3Vector(-this->m_collisionRadius + this->m_position.x, -this->m_collisionRadius + this->m_position.y, top + this->m_position.z);

    for (uint32_t i = 0; i < 5; i++) {
        if (fabs(fabs(points[i].x * plane.n.x + points[i].z * plane.n.z + points[i].y * plane.n.y + plane.d)) < 0.0013888889f) {
            return 1;
        }
    }

    return 0;
}

// VERIFY: 08eb7639 manual
// OFFSET: 0x0075D890
int32_t CMovement_C::PlaneIntersectsVolume(const C4Plane& plane) const {
    float top = this->m_collisionRadius * 1.849399f;
    C3Vector points[9];
    points[0] = this->m_position;
    points[1] = C3Vector(this->m_collisionRadius + this->m_position.x, this->m_collisionRadius + this->m_position.y, this->m_position.z + top);
    points[2] = C3Vector(-this->m_collisionRadius + this->m_position.x, this->m_collisionRadius + this->m_position.y, this->m_position.z + top);
    points[3] = C3Vector(this->m_collisionRadius + this->m_position.x, -this->m_collisionRadius + this->m_position.y, this->m_position.z + top);
    points[4] = C3Vector(-this->m_collisionRadius + this->m_position.x, -this->m_collisionRadius + this->m_position.y, top + this->m_position.z);
    points[5] = C3Vector(this->m_collisionRadius + this->m_position.x, this->m_collisionRadius + this->m_position.y, this->m_collisionHeight + this->m_position.z);
    points[6] = C3Vector(this->m_position.x - this->m_collisionRadius, this->m_collisionRadius + this->m_position.y, this->m_collisionHeight + this->m_position.z);
    points[7] = C3Vector(this->m_collisionRadius + this->m_position.x, -this->m_collisionRadius + this->m_position.y, this->m_collisionHeight + this->m_position.z);
    points[8] = C3Vector(-this->m_collisionRadius + this->m_position.x, -this->m_collisionRadius + this->m_position.y, this->m_collisionHeight + this->m_position.z);

    for (uint32_t i = 0; i < 32; i += 2) {
        const C3Vector& a = points[s_volumeEdges[i]];
        const C3Vector& b = points[s_volumeEdges[i + 1]];
        float distanceA = fabs(a.y * plane.n.y + a.z * plane.n.z + a.x * plane.n.x + plane.d);
        float distanceB = fabs(b.y * plane.n.y + b.z * plane.n.z + b.x * plane.n.x + plane.d);

        if (distanceA * distanceB < 0.0f) {
            return 1;
        }
    }

    return 0;
}

// VERIFY: 5e0b6fee manual
// OFFSET: 0x0075DB00
C3Vector CMovement_C::PushOffObstacleEdge(const C3Vector& point, const C3Vector& direction, uint32_t facet) const {
    const CFacet& data = s_moveFacets.facets.m_data[facet];

    C3Vector edge = data.vertices[1] - data.vertices[0];
    float lengthSq = edge.y * edge.y + edge.z * edge.z + edge.x * edge.x;

    if (lengthSq > 0.00000023841858f) {
        float scale = CMath::sqrtinv_(lengthSq);
        edge.x = edge.x * scale;
        edge.y = edge.y * scale;
        edge.z = edge.z * scale;
    }

    float t = (point.z - data.vertices[0].z) * edge.z + (point.y - data.vertices[0].y) * edge.y + (point.x - data.vertices[0].x) * edge.x;
    float dz = point.z - (t * edge.z + data.vertices[0].z);
    float dy = point.y - (edge.y * t + data.vertices[0].y);
    float dx = point.x - (t * edge.x + data.vertices[0].x);
    float best = dx * dx + dy * dy + dz * dz;

    C3Vector edge1 = data.vertices[2] - data.vertices[1];
    lengthSq = edge1.z * edge1.z + edge1.y * edge1.y + edge1.x * edge1.x;

    if (lengthSq > 0.00000023841858f) {
        float scale = CMath::sqrtinv_(lengthSq);
        edge1.x = edge1.x * scale;
        edge1.y = edge1.y * scale;
        edge1.z = scale * edge1.z;
    }

    t = (point.z - data.vertices[1].z) * edge1.z + (point.y - data.vertices[1].y) * edge1.y + (point.x - data.vertices[1].x) * edge1.x;
    dy = point.y - (edge1.y * t + data.vertices[1].y);
    dz = point.z - (edge1.z * t + data.vertices[1].z);
    dx = point.x - (edge1.x * t + data.vertices[1].x);
    float distance = dx * dx + (dz * dz + dy * dy);

    if (best > distance) {
        best = distance;
        edge = edge1;
    }

    C3Vector edge2 = data.vertices[0] - data.vertices[2];
    lengthSq = edge2.y * edge2.y + edge2.z * edge2.z + edge2.x * edge2.x;

    if (lengthSq > 0.00000023841858f) {
        float scale = CMath::sqrtinv_(lengthSq);
        edge2.x = edge2.x * scale;
        edge2.y = edge2.y * scale;
        edge2.z = scale * edge2.z;
    }

    t = (point.z - data.vertices[2].z) * edge2.z + (point.y - data.vertices[2].y) * edge2.y + (point.x - data.vertices[2].x) * edge2.x;
    dx = point.x - (edge2.x * t + data.vertices[2].x);
    dy = point.y - (edge2.y * t + data.vertices[2].y);
    dz = point.z - (edge2.z * t + data.vertices[2].z);

    if (dx * dx + dz * dz + dy * dy < best) {
        edge = edge2;
    }

    C3Vector push(data.plane.n.z * edge.y - data.plane.n.y * edge.z, edge.z * data.plane.n.x - data.plane.n.z * edge.x, edge.x * data.plane.n.y - edge.y * data.plane.n.x);

    if (direction.z * push.z + direction.y * push.y + push.x * direction.x < 0.0f) {
        push = C3Vector(-push.x, -push.y, -push.z);
    }

    return push;
}

// VERIFY: e400573b auto
// OFFSET: 0x0075DE40
static int32_t CheckFallingConditions(const C4Plane* planes, uint32_t count) {
    for (uint32_t i = 0; i < count; i++) {
        if (fabs(planes[i].n.z - 1.0f) < 0.00000095367432f) {
            return 1;
        }
    }

    return 0;
}

// VERIFY: 4a5e4d0d auto
// OFFSET: 0x0075DE80
static int32_t GetBoxPushNormal(const C4Plane* planes, uint32_t count, C3Vector& normal) {
    if (!count || count > 4) {
        return 0;
    }

    for (uint32_t i = 0; i < count; i++) {
        if (fabs(planes[i].n.z - -0.4756366f) >= 0.00000095367432f) {
            return 0;
        }
    }

    switch (count) {
        case 1:
            normal = planes[0].n;
            break;

        case 2:
            normal.x = (planes[1].n.x + planes[0].n.x) * 0.638556f;
            normal.y = (planes[1].n.y + planes[0].n.y) * 0.638556f;
            normal.z = 0.638556f * (planes[1].n.z + planes[0].n.z);
            break;

        case 3: {
            uint32_t flatY[3];
            uint32_t flatX[3];
            uint32_t flatYCount = 0;
            uint32_t flatXCount = 0;

            for (uint32_t i = 0; i < 3; i++) {
                if (fabs(planes[i].n.y) < 0.00000095367432f) {
                    flatY[flatYCount++] = i;
                } else if (fabs(planes[i].n.x) < 0.00000095367432f) {
                    flatX[flatXCount++] = i;
                }
            }

            normal = planes[flatYCount == 1 ? flatY[0] : flatX[0]].n;
            break;
        }

        case 4:
            normal.x = 0.0f;
            normal.y = 0.0f;
            normal.z = 0.0f;
            break;
    }

    return 1;
}

// VERIFY: 193562a4 manual
// OFFSET: 0x0075E040
int32_t CMovement_C::CheckFallImpactThreshold(float timeFallen, float elapsed, const C3Vector& move, BOOL force) const {
    if (force) {
        return 1;
    }

    if (this->m_fallVelocity < 0.0f) {
        float peak = this->TimeToJumpPeak();

        if (elapsed + timeFallen < peak) {
            return 1;
        }

        if (timeFallen > peak) {
            return 0;
        }

        float distance = (peak - timeFallen) * this->m_currentSpeed;

        if (move.x * move.x + move.y * move.y < distance * distance) {
            return 1;
        }
    }

    return 0;
}

// VERIFY: db4836af manual
// OFFSET: 0x0075E0C0
C3Vector CMovement_C::CalcRunWalkWalkableObstaclePush(const C3Vector& move, float* scale, C3Vector normal, BOOL useAltNormal, const C3Vector& altNormal) const {
    if (useAltNormal && normal.z <= 0.64278764f && !(fabs(altNormal.z * altNormal.z + altNormal.y * altNormal.y + altNormal.x * altNormal.x) < 2.3841858e-7f)) {
        normal.x = -altNormal.x;
        normal.y = -altNormal.y;
        normal.z = -altNormal.z;
    }

    float push = (-normal.x * move.x + -normal.y * move.y + -normal.z * move.z) * *scale;
    float height;

    if (fabs(normal.z) < 2.3841858e-7f) {
        height = push >= 0.0f ? FLT_MAX : -FLT_MAX;
    } else {
        height = push / normal.z;
    }

    float result;

    if ((this->m_flags & MOVEMENTFLAG_SPLINE_ELEVATION) && height < 0.0f) {
        *scale = 0.0f;
        result = this->GetRemainingStepUpHeight();
    } else if (this->GetRemainingStepUpHeight() >= height) {
        result = height;

        if (height < -this->GetStepUpHeight()) {
            *scale = -(this->GetStepUpHeight() * (*scale / height));
            result = -this->GetStepUpHeight();
        }
    } else {
        *scale = this->GetRemainingStepUpHeight() * (*scale / height);
        result = this->GetRemainingStepUpHeight();
    }

    return C3Vector(0.0f * result, 0.0f * result, result);
}

// VERIFY: 5e433e2e manual
// OFFSET: 0x0075E250
C3Vector CMovement_C::CalcRunWalkBlockingObstaclePush(const C3Vector& move, float dt, float maxDistance, const C3Vector& normal) const {
    if (normal.z < 0.0f && -normal.z > 0.64278764f) {
        return C3Vector(0.0f, 0.0f, 0.0f);
    }

    C2Vector direction(normal);
    float lengthSq = direction.y * direction.y + direction.x * direction.x;

    if (lengthSq > 0.00000023841858f) {
        float scale = CMath::sqrtinv_(lengthSq);
        direction.x = direction.x * scale;
        direction.y = direction.y * scale;
    }

    float push = (-normal.x * move.x + -normal.y * move.y + -normal.z * move.z) * dt;
    float denominator = normal.y * direction.y + normal.x * direction.x + normal.z * 0.0f;
    float distance = fabs(denominator) < 0.00000023841858f ? push : push / denominator;
    float resultX = direction.x * (distance + 0.001f);
    float resultY = direction.y * (distance + 0.001f);

    C2Vector move2D(move);
    float moveX = move2D.x * dt;
    float moveY = dt * move2D.y;
    float totalX = moveX + resultX;
    float totalY = moveY + resultY;
    float totalSq = totalY * totalY + totalX * totalX;

    if (maxDistance * maxDistance < totalSq) {
        float scale = maxDistance / CMath::sqrt_(totalSq);
        resultX = totalX * scale - moveX;
        resultY = totalY * scale - moveY;
    }

    return C3Vector(resultX, resultY, 0.0f);
}

// VERIFY: 987977e3 manual
// OFFSET: 0x0075E3D0
uint32_t CMovement_C::GetFacetQueryFlags() const {
    uint32_t flags = WORLD_QUERY_COLLISION_MASK;

    if (!this->m_unit->IsClientControlled()) {
        flags = WORLD_QUERY_COLLISION_MASK | WORLD_QUERY_UNKNOWN_0x2000;
    }

    if (this->m_unit->IsLocalClientControlled()) {
        flags |= WORLD_QUERY_UNLOADED_AS_BOUNDS;
    }

    uint32_t moveFlags = this->m_flags;

    if ((moveFlags & MOVEMENTFLAG_WATERWALKING) && !(moveFlags & MOVEMENTFLAG_SWIMMING) && (-0.6457718f < this->m_pitch || (this->m_moveFlags2 & MOVEFLAG2_UNKNOWN_9))) {
        flags |= WORLD_QUERY_WATER_WALK_LIQUID;
    }

    if (moveFlags & MOVEMENTFLAG_FLYING) {
        flags |= WORLD_QUERY_FLIGHT_BOUNDS;

        if (!(this->m_moveFlags2 & MOVEFLAG2_CAN_TRANSITION_BETWEEN_SWIM_AND_FLY)) {
            flags |= WORLD_QUERY_LIQUID;
        }
    }

    CGUnit_C* unit = this->m_unit;

    if ((unit->m_obj->m_type & TYPE_PLAYER) && (static_cast<CGPlayer_C*>(unit)->m_player->playerFlags & PLAYER_FLAGS::PLAYER_FLAG_GHOST)) {
        flags |= WORLD_QUERY_IGNORE_DOORS;
    }

    return flags;
}

// VERIFY: 124c195e auto
// OFFSET: 0x0075E480
int32_t CMovement_C::CollisionBoxDoesntFit(const CAaBox& box) {
    uint32_t flags = this->GetFacetQueryFlags();
    s_queryBox = box;

    if (!World::GetFacets(&s_queryBox, &s_moveFacets, flags, nullptr)) {
        return 1;
    }

    return ClipCollisionBox(box);
}

// VERIFY: a677f218 manual
// OFFSET: 0x0075E500
int32_t CMovement_C::BoxDoesntFit(float height, float radius) {
    uint32_t flags = this->GetFacetQueryFlags();
    s_queryBox.b = C3Vector(-radius, -radius, 0.0f);
    s_queryBox.t = C3Vector(radius, radius, height);
    C3Vector position = CPassenger::GetPosition(this->m_position);
    s_queryBox.b.x = s_queryBox.b.x + position.x;
    s_queryBox.b.y = position.y + s_queryBox.b.y;
    s_queryBox.b.z = position.z + s_queryBox.b.z;
    s_queryBox.t.x = s_queryBox.t.x + position.x;
    s_queryBox.t.y = position.y + s_queryBox.t.y;
    s_queryBox.t.z = position.z + s_queryBox.t.z;

    if (!World::GetFacets(&s_queryBox, &s_moveFacets, flags, nullptr)) {
        return 1;
    }

    C4Plane planes[9];
    this->BuildCollisionVolumePlanes(this->m_position, height, radius, planes);
    return ClipBoxAgainstPlanes(this->m_position, planes, 9);
}

// VERIFY: a48843dc manual
// OFFSET: 0x0075E760
C3Vector CMovement_C::GetSteepSurfacePushNormal(uint32_t facet, const C4Plane* planes, uint32_t count) {
    if (count == 1) {
        if (this->PlaneIntersectsVolume(s_moveFacets.facets.m_data[facet].plane)) {
            return C3Vector(-planes[0].n.x, -planes[0].n.y, -planes[0].n.z);
        }
    } else if (count == 2) {
        float x = planes[1].n.z * planes[0].n.y - planes[0].n.z * planes[1].n.y;
        float y = planes[1].n.x * planes[0].n.z - planes[0].n.x * planes[1].n.z;
        float z = planes[0].n.x * planes[1].n.y - planes[1].n.x * planes[0].n.y;
        float scale = 1.0f / CMath::sqrt_(y * y + x * x + z * z);
        C3Vector direction(x * scale, y * scale, z * scale);
        const CFacet& data = s_moveFacets.facets.m_data[facet];

        if (fabs(direction.z) >= 0.00000095367432f && CMath::fnotequal(direction.y * data.plane.n.y + direction.z * data.plane.n.z + direction.x * data.plane.n.x, 0.0f) && (fabs(direction.z - 1.0f) < 0.00000095367432f || !this->ComputeSteepSurfacePushNormalImpl(data.plane))) {
            C3Vector point;
            IntersectPlanes(s_moveFacets.facets.m_data[facet].plane, planes[0], planes[1], point);
            C3Vector edge;
            ComputeSteepSurfacePushNormalHelper(facet, direction, edge, point);
            C3Vector normal = C3Vector::Cross(direction, edge);
            float length = CMath::sqrt_(normal.y * normal.y + normal.z * normal.z + normal.x * normal.x);

            if (fequal(length, 0.0f)) {
                return -planes[0].n;
            }

            normal /= length;

            if (planes[0].n.x * normal.x + normal.y * planes[0].n.y + planes[0].n.z * normal.z <= 0.0f) {
                return normal;
            }

            return C3Vector(-normal.x, -normal.y, -normal.z);
        }
    }

    return s_moveFacets.facets.m_data[facet].plane.n;
}

// VERIFY: 52bf037e auto
// OFFSET: 0x0075E9C0
C2Vector CMovement_C::CalcFallObstaclePush(const C3Vector& direction, float distance, float maxDistance, uint32_t facet, const C4Plane* planes, uint32_t numSidesHit) {
    STORM_ASSERT(numSidesHit > 0);

    C3Vector normal;

    if (this->IsFacetWall(facet)) {
        normal = this->GetSteepSurfacePushNormal(facet, planes, numSidesHit);
    } else {
        C3Vector point(direction.x * distance + this->m_position.x, direction.y * distance + this->m_position.y, distance * direction.z + this->m_position.z);
        normal = this->PushOffObstacleEdge(point, direction, facet);
    }

    C2Vector push(normal);
    float lengthSq = push.y * push.y + push.x * push.x;

    if (lengthSq > 0.00000023841858f) {
        float scale = CMath::sqrtinv_(lengthSq);
        push.x = push.x * scale;
        push.y = push.y * scale;
    }

    float d = (-normal.x * direction.x + -normal.y * direction.y + -normal.z * direction.z) * (maxDistance - distance);
    float denom = normal.x * push.x + normal.y * push.y + normal.z * 0.0f;
    float scale = fabs(denom) < 0.00000023841858f ? d : d / denom;
    return C2Vector(push.x * (scale + 0.001f), push.y * (scale + 0.001f));
}

// VERIFY: 98dc8a0f auto
// OFFSET: 0x0075EB00
float CMovement_C::GetTimeJustFallen(float elapsed, float timeFallen, C3Vector* move, float* distance, BOOL force, float speed) {
    int32_t impact = this->CheckFallImpactThreshold(timeFallen, elapsed, *move, force);
    float moveTime = 0.0f;

    if (speed > 9.5367432e-7f) {
        C2Vector move2D(*move);
        moveTime = CMath::sqrt_(move2D.x * move2D.x + move2D.y * move2D.y) / speed * elapsed;
    }

    float fallTime = this->CalcTimeFallen(this->m_fallStartZ - this->m_position.z - move->z, impact);

    if (!(timeFallen < fallTime)) {
        move->x = 0.0f;
        move->y = 0.0f;
        move->z = 0.0f;
        *distance = 0.0f;
        return 0.0f;
    }

    float remaining = fallTime - timeFallen;

    if (elapsed < remaining) {
        return elapsed;
    }

    if (moveTime > remaining) {
        float scale = remaining / moveTime;
        move->x = move->x * scale;
        move->y = scale * move->y;
        *distance = sqrt(move->x * move->x + move->y * move->y + move->z * move->z);
    }

    return remaining;
}

// VERIFY: d19c5dcd manual
// OFFSET: 0x0075EC10
static C3Vector __stdcall GetGroundNormal(const C4Plane* planes, uint32_t count) {
    CClippedTriangle polygon;
    polygon.m_count = 3;
    C3Vector sum;
    uint32_t hits = 0;

    for (uint32_t i = 0; i < s_moveFacets.facets.m_count; i++) {
        const CFacet& facet = s_moveFacets.facets.m_data[i];

        if (facet.plane.n.z <= 0.017452406f) {
            continue;
        }

        memcpy(polygon.m_v, facet.vertices, sizeof(facet.vertices));
        polygon.m_count = 3;
        memset(polygon.m_flags, 0xFF, sizeof(int32_t) * 3);

        for (uint32_t j = 0; j < count; j++) {
            ClipPolygonToPlane(&polygon, j, planes[j]);

            if (!polygon.m_count) {
                break;
            }
        }

        if (!polygon.m_count) {
            continue;
        }

        hits++;
        sum.x = s_moveFacets.facets.m_data[i].plane.n.x + sum.x;
        sum.y = s_moveFacets.facets.m_data[i].plane.n.y + sum.y;
        sum.z = s_moveFacets.facets.m_data[i].plane.n.z + sum.z;
    }

    if (!hits) {
        return C3Vector(0.0f, 0.0f, 1.0f);
    }

    float inverse = 1.0f / hits;
    float x = inverse * sum.x;
    float y = sum.y * inverse;
    float z = inverse * sum.z;
    float scale = 1.0f / CMath::sqrt_(z * z + y * y + x * x);
    return C3Vector(x * scale, y * scale, z * scale);
}

// VERIFY: 0c0e2026 manual
// OFFSET: 0x0075EE60
void CMovement_C::GroundNormal() {
    C4Plane planes[6];
    planes[0].n = C3Vector(1.0f, 0.0f, 0.0f);
    planes[0].d = -this->m_position.x - this->m_collisionRadius;
    planes[1].n = C3Vector(-1.0f, 0.0f, 0.0f);
    planes[1].d = this->m_position.x - this->m_collisionRadius;
    planes[2].n = C3Vector(0.0f, 1.0f, 0.0f);
    planes[2].d = -this->m_position.y - this->m_collisionRadius;
    planes[3].n = C3Vector(0.0f, -1.0f, 0.0f);
    planes[3].d = this->m_position.y - this->m_collisionRadius;
    planes[4].n = C3Vector(0.0f, 0.0f, 1.0f);
    planes[4].d = -this->m_position.z - this->m_collisionHeight;
    planes[5].n = C3Vector(0.0f, 0.0f, -1.0f);
    planes[5].d = this->m_position.z;
    this->m_groundNormal = ::GetGroundNormal(planes, 6);
}

// VERIFY: a537acac manual
// OFFSET: 0x0075EFE0
void CMovement_C::SnapToGroundIfCloseEnough() {
    if (!(this->m_flags & MOVEMENTFLAG_ROOT) || this->m_transportGUID.m_guid) {
        return;
    }

    C3Vector hit(0.0f, 0.0f, 0.0f);
    uint32_t flags = this->GetFacetQueryFlags() & ~WORLD_QUERY_OBJECT_COLLISION;
    float distance = 1.0f;
    C3Vector end(this->m_position.x, this->m_position.y, this->m_position.z - 0.2f);

    if (World::Intersect(this->m_position, end, &hit, &distance, flags, nullptr)) {
        this->m_position.z = hit.z;
        this->BuildCollisionBox(this->m_position, s_queryBox);

        if (World::GetFacets(&s_queryBox, &s_moveFacets, flags, nullptr)) {
            this->GroundNormal();
        }
    }
}

// VERIFY: bf3ee7a3 manual
// OFFSET: 0x0075F0A0
int32_t CMovement_C::ValidateTestVsFacetQuery(C3Vector move) const {
    C44Matrix transform;
    C3Vector position = this->m_position;

    if (this->m_transportGUID) {
        MovementGetTransportMtxX(this->m_transportGUID, &transform, *this->m_ownerGuid, __FILE__, __LINE__);
        position *= transform;
        C3Vector rotated;
        rotated.x = transform.c0 * move.z + transform.b0 * move.y + transform.a0 * move.x;
        rotated.y = move.z * transform.c1 + move.y * transform.b1 + transform.a1 * move.x;
        rotated.z = move.z * transform.c2 + move.y * transform.b2 + move.x * transform.a2;
        move = rotated;
    }

    CAaBox box;
    this->BuildCollisionBox(position, box);
    CAaBox moved(C3Vector(box.b.x + move.x, box.b.y + move.y, box.b.z + move.z), C3Vector(move.x + box.t.x, move.y + box.t.y, move.z + box.t.z));

    if (s_queryBox.ContainsPoint(moved.b) && s_queryBox.ContainsPoint(moved.t)) {
        return 1;
    }

    CAaBox query(C3Vector(moved.b.x - 0.16666667f, moved.b.y - 0.16666667f, moved.b.z - 0.16666667f), C3Vector(moved.t.x + 0.16666667f, moved.t.y + 0.16666667f, moved.t.z + 0.16666667f));
    query |= s_queryBox;

    if (!World::GetFacets(&box, &query, &s_moveFacets, this->GetFacetQueryFlags(), nullptr)) {
        return 0;
    }

    if (this->m_flags & MOVEMENTFLAG_SWIMMING) {
        World::GetFacets(&box, &query, &s_liquidFacets, WORLD_QUERY_LIQUID, nullptr);

        for (uint32_t i = 0; i < s_liquidFacets.facets.m_count; i++) {
            CFacet& facet = s_liquidFacets.facets.m_data[i];
            facet.plane.n.x = -facet.plane.n.x;
            facet.plane.n.y = -facet.plane.n.y;
            facet.plane.n.z = -facet.plane.n.z;
            facet.plane.d = -facet.plane.d;
        }
    } else {
        s_liquidFacets.facets.SetCount(0);
        s_liquidFacets.facetIds.m_count = 0;
    }

    s_queryBox = query;

    if (this->m_transportGUID) {
        C44Matrix inverse = transform.AffineInverse();

        for (uint32_t i = 0; i < s_moveFacets.facets.m_count; i++) {
            CFacet& facet = s_moveFacets.facets.m_data[i];
            facet.vertices[0] *= inverse;
            facet.vertices[1] *= inverse;
            facet.vertices[2] *= inverse;
            float x = inverse.b0 * facet.plane.n.y + inverse.c0 * facet.plane.n.z + facet.plane.n.x * inverse.a0;
            float y = facet.plane.n.x * inverse.a1 + inverse.b1 * facet.plane.n.y + inverse.c1 * facet.plane.n.z;
            float z = facet.plane.n.x * inverse.a2 + inverse.b2 * facet.plane.n.y + inverse.c2 * facet.plane.n.z;
            facet.plane.n.x = x;
            facet.plane.n.y = y;
            facet.plane.n.z = z;
            facet.plane.d = -(z * facet.vertices[0].z + y * facet.vertices[0].y + x * facet.vertices[0].x);
        }
    }

    return 1;
}

// VERIFY: db3a9a26 manual
// OFFSET: 0x0075F520
int32_t CMovement_C::GetCurrentHoverHeight(float* height, int32_t* noGround, uint64_t* facetId) const {
    C4Plane hitPlanes[7];

    for (uint32_t i = 0; i < 7; i++) {
        hitPlanes[i].n = C3Vector(0.0f, 0.0f, 1.0f);
        hitPlanes[i].d = 0.0f;
    }

    uint32_t hitCount = 0;
    C4Plane volumePlanes[9];

    for (uint32_t i = 0; i < 9; i++) {
        volumePlanes[i].n = C3Vector(0.0f, 0.0f, 1.0f);
        volumePlanes[i].d = 0.0f;
    }

    C3Vector volumePoints[9];
    uint8_t volumeFaces[32];

    if (noGround) {
        *noGround = 0;
    }

    if (facetId) {
        *facetId = 0;
    }

    float distance = this->m_hoverHeight + this->m_hoverHeight;
    *height = distance;
    C3Vector direction(0.0f, 0.0f, -1.0f);
    C3Vector move(0.0f, 0.0f, -distance);
    this->BuildCollisionVolume(this->m_position, this->m_collisionHeight, volumePlanes, volumePoints, volumeFaces);

    if (!this->ValidateTestVsFacetQuery(move)) {
        *height = 0.0f;
        return 0;
    }

    uint32_t index = s_moveFacets.facets.m_count;
    DistanceToMovePyramid(&s_moveFacets, direction, distance, move, volumePlanes, volumePoints, volumeFaces, &index, hitPlanes, &hitCount, height);

    if (index < s_moveFacets.facets.m_count) {
        if (facetId) {
            *facetId = s_moveFacets.facetIds.m_data[index];
        }

        if (this->m_hoverHeight > *height && IsTooSteepForUnit(this->m_unit, index)) {
            *height = this->m_hoverHeight;
        }
    } else if (noGround) {
        *noGround = 1;
    }

    if (*height < 0.0013888889f) {
        *height = 0.0f;
    }

    return 1;
}

// VERIFY: 03ee7346 manual
// OFFSET: 0x0075F9D0
int32_t CMovement_C::DistanceToMove(World::FacetData* facets, const C3Vector& direction, float distance, uint32_t* facetIndex, C4Plane* planes, uint32_t* planeCount, float* moveDistance, const C3Vector* position) const {
    *planeCount = 0;

    if (fabs(distance) < 0.00000095367432f) {
        *moveDistance = 0.0f;
        *facetIndex = facets->facets.m_count;
        return 1;
    }

    C4Plane volumePlanes[9];

    for (uint32_t i = 0; i < 9; i++) {
        volumePlanes[i].n = C3Vector(0.0f, 0.0f, 1.0f);
        volumePlanes[i].d = 0.0f;
    }

    C3Vector volumePoints[9];
    uint8_t volumeFaces[32];
    float height = this->m_collisionHeight;
    C3Vector start = position ? *position : this->m_position;

    if ((this->m_flags & MOVEMENTFLAG_SWIMMING) && facets == &s_liquidFacets) {
        height = height * 0.75f;
    }

    float scaled = distance;

    if (scaled <= 0.027777778f) {
        scaled = 0.027777778f;
    }

    C3Vector move(scaled * direction.x, direction.y * scaled, scaled * direction.z);
    this->BuildCollisionVolume(start, height, volumePlanes, volumePoints, volumeFaces);

    if (!position && !this->ValidateTestVsFacetQuery(move)) {
        *moveDistance = 0.0f;
        return 0;
    }

    *facetIndex = facets->facets.m_count;
    float hitDistance = distance;
    DistanceToMovePyramid(facets, direction, distance, move, volumePlanes, volumePoints, volumeFaces, facetIndex, planes, planeCount, &hitDistance);

    C4Plane sidePlanes[5];

    for (uint32_t i = 0; i < 5; i++) {
        sidePlanes[i].n = C3Vector(0.0f, 0.0f, 1.0f);
        sidePlanes[i].d = 0.0f;
    }

    for (uint32_t i = 0; i < 5; i++) {
        const C4Plane& plane = volumePlanes[i];

        if (plane.n.y * move.y + move.z * plane.n.z + move.x * plane.n.x <= 0.0f) {
            continue;
        }

        if (!ComputeDistanceToMoveImpl(volumePoints, plane.n, move, sidePlanes, &volumeFaces[4 * i])) {
            continue;
        }

        float d = distance;

        if (!ClipMovementPyramid(facets, direction, sidePlanes, 4, volumePlanes, i, &d, facetIndex)) {
            continue;
        }

        if (d >= hitDistance - 0.0013888889f) {
            if (hitDistance + 0.0013888889f > d) {
                planes[*planeCount] = plane;
                ++*planeCount;
            }
        } else {
            planes[0] = plane;
            *planeCount = 1;
        }

        if (d < hitDistance) {
            hitDistance = d;

            if (*planeCount > 1) {
                Swap(planes[*planeCount - 1], planes[0]);
            }
        }
    }

#ifdef WOWDECOMP_DEBUG_FEATURES
    // Debug feature: collision info coloring (0.5.3 FindObstacles / TraceSurface CollisionInfoColorFace calls).
    if (facets == &s_moveFacets) {
        CollisionInfoColorSweep(*facetIndex);
    }
#endif

    *moveDistance = hitDistance >= 0.0013888889f ? hitDistance : 0.0f;
    return 1;
}

// VERIFY: 802c4c4c manual
// OFFSET: 0x0075FF90
int32_t CMovement_C::GetMoveFacets(float distance, uint32_t elapsed, C3Vector direction) {
    C44Matrix transform;
    C3Vector position = this->m_position;

    if (this->m_transportGUID) {
        MovementGetTransportMtxX(this->m_transportGUID, &transform, *this->m_ownerGuid, __FILE__, __LINE__);
        position *= transform;
        C3Vector rotated;
        rotated.x = transform.c0 * direction.z + transform.b0 * direction.y + transform.a0 * direction.x;
        rotated.y = direction.z * transform.c1 + direction.y * transform.b1 + transform.a1 * direction.x;
        rotated.z = direction.z * transform.c2 + direction.y * transform.b2 + direction.x * transform.a2;
        direction = rotated;
    }

    ValidateCollisionPosition(this, position);
    CAaBox box;
    this->BuildCollisionBox(position, box);
    s_queryBox = box;
    C3Vector move(direction.x * distance, direction.y * distance, direction.z * distance);

    if (this->m_flags & MOVEMENTFLAG_FALLING) {
        move.z = move.z - this->RelDistanceFallen(elapsed + this->m_fallTimeMs);
    }

#if defined(WOWDECOMP_ASSERTIONS)
    // Assertion builds only: 12213 checks the moved position here (Collide.cpp:1413).
    this->CheckMoveVector(__FILE__, __LINE__, position, elapsed, move);
#endif

    uint32_t flags = this->m_flags;

    if (flags & MOVEMENTFLAG_FALLING) {
        CAaBox moved(C3Vector(move.x + s_queryBox.b.x, s_queryBox.b.y + move.y, s_queryBox.b.z + move.z), C3Vector(move.x + s_queryBox.t.x, move.y + s_queryBox.t.y, move.z + s_queryBox.t.z));
        s_queryBox |= moved;
        float spread = move.z * -1.1866661f;

        if (spread > 0.0f) {
            s_queryBox.b.x = s_queryBox.b.x - spread;
            s_queryBox.t.x = s_queryBox.t.x + spread;
            s_queryBox.b.y = s_queryBox.b.y - spread;
            s_queryBox.t.y = spread + s_queryBox.t.y;
        }
    } else if (flags & MOVEMENTFLAG_SWIMMING_OR_FLYING_MASK) {
        float half = distance * 0.5f;
        float cx = direction.x * half + position.x;
        float cy = direction.y * half + position.y;
        float cz = direction.z * half + position.z;
        float radius = this->m_collisionRadius * 1.4142135f;
        float height = radius;

        if (radius <= this->m_collisionHeight) {
            height = this->m_collisionHeight;
        }

        CAaBox moved(C3Vector(cx - half - radius, cy - half - radius, cz - half), C3Vector(cx + half + radius, cy + half + radius, half + cz + height));
        s_queryBox |= moved;
    } else {
        float reach = this->m_collisionRadius + 0.0013888889f;

        if (reach < this->GetStepUpHeight() * 1.1917536f) {
            reach = this->GetStepUpHeight() * 1.1917536f;
        }

        float extent = reach + distance;
        float ex = direction.x * extent;
        float ey = direction.y * extent;
        float ez = extent * direction.z;
        CAaBox moved(C3Vector(ex + s_queryBox.b.x, s_queryBox.b.y + ey, s_queryBox.b.z + ez), C3Vector(ex + s_queryBox.t.x, ey + s_queryBox.t.y, ez + s_queryBox.t.z));
        s_queryBox |= moved;

        float half = distance * 0.5f;
        float cx = direction.x * half + position.x;
        float cy = direction.y * half + position.y;
        float cz = direction.z * half + position.z;
        float r = half + this->m_collisionRadius * 1.4142135f;
        CAaBox around(C3Vector(cx - r, cy - r, cz), C3Vector(cx + r, r + cy, cz));
        s_queryBox |= around;

        float up = distance;
        float stepUp = this->GetStepUpHeight();

        if (distance < stepUp + stepUp) {
            float step = this->GetStepUpHeight();
            up = step + step;
        }

        s_queryBox.t.z = up + s_queryBox.t.z;
        s_queryBox.b.z = s_queryBox.b.z - (this->GetStepUpHeight() + distance * 1.1917536f);
    }

    s_queryBox.b.x = s_queryBox.b.x - 0.0013888889f;
    s_queryBox.b.y = s_queryBox.b.y - 0.0013888889f;
    s_queryBox.b.z = s_queryBox.b.z - 0.0013888889f;
    s_queryBox.t.x = s_queryBox.t.x + 0.0013888889f;
    s_queryBox.t.y = s_queryBox.t.y + 0.0013888889f;
    s_queryBox.t.z = s_queryBox.t.z + 0.0013888889f;

    if (!World::GetFacets(&box, &s_queryBox, &s_moveFacets, this->GetFacetQueryFlags(), nullptr)) {
        return 0;
    }

#ifdef WOWDECOMP_DEBUG_FEATURES
    // Debug feature: 0.5.3 GetMoveFacets fed the collision info display here (world space, before the transport
    // transform below).
    CollisionInfoSetFaces(*this->m_ownerGuid, s_moveFacets.facets);
    this->ShowCollisionBox(position, direction);
#endif

    if (this->m_flags & MOVEMENTFLAG_SWIMMING) {
        World::GetFacets(&box, &s_queryBox, &s_liquidFacets, WORLD_QUERY_LIQUID, nullptr);

        for (uint32_t i = 0; i < s_liquidFacets.facets.m_count; i++) {
            CFacet& facet = s_liquidFacets.facets.m_data[i];
            facet.plane.n.x = -facet.plane.n.x;
            facet.plane.n.y = -facet.plane.n.y;
            facet.plane.n.z = -facet.plane.n.z;
            facet.plane.d = -facet.plane.d;
        }
    } else {
        s_liquidFacets.facets.SetCount(0);
        s_liquidFacets.facetIds.m_count = 0;
    }

    if (this->m_transportGUID) {
        C44Matrix inverse = transform.AffineInverse();

        for (uint32_t i = 0; i < s_moveFacets.facets.m_count; i++) {
            CFacet& facet = s_moveFacets.facets.m_data[i];
            facet.vertices[0] *= inverse;
            facet.vertices[1] *= inverse;
            facet.vertices[2] *= inverse;
            float x = inverse.b0 * facet.plane.n.y + inverse.c0 * facet.plane.n.z + inverse.a0 * facet.plane.n.x;
            float y = inverse.b1 * facet.plane.n.y + inverse.c1 * facet.plane.n.z + inverse.a1 * facet.plane.n.x;
            float z = inverse.b2 * facet.plane.n.y + inverse.c2 * facet.plane.n.z + inverse.a2 * facet.plane.n.x;
            facet.plane.n.x = x;
            facet.plane.n.y = y;
            facet.plane.n.z = z;
            facet.plane.d = -(y * facet.vertices[0].y + z * facet.vertices[0].z + x * facet.vertices[0].x);
        }
    }

    return 1;
}

// VERIFY: 4286b6ab manual
// OFFSET: 0x00760720
void CMovement_C::PassengerMove(uint32_t time, uint32_t elapsed, float distance, const C3Vector& direction, const C44Matrix& transportMatrix) {
    STORM_ASSERT(m_transportGUID);

    C3Vector position = this->m_position * transportMatrix;
    ValidateCollisionPosition(this, position);
    CAaBox box;
    box.b = C3Vector(0.0f, 0.0f, 0.0f);
    box.t = C3Vector(0.0f, 0.0f, 0.0f);
    this->BuildCollisionBox(position, box);
    s_queryBox = box;
    CAaBox moved;
    moved.b.x = box.b.x + direction.x * distance;
    moved.b.y = box.b.y + direction.y * distance;
    moved.b.z = box.b.z + direction.z * distance;
    moved.t.x = box.t.x + direction.x * distance;
    moved.t.y = box.t.y + direction.y * distance;
    moved.t.z = box.t.z + direction.z * distance;
    s_queryBox |= moved;
    uint32_t flags = this->m_unit->IsClientControlled() ? (WORLD_QUERY_M2_COLLISION | WORLD_QUERY_WMO_COLLISION | WORLD_QUERY_TERRAIN) : (WORLD_QUERY_M2_COLLISION | WORLD_QUERY_WMO_COLLISION | WORLD_QUERY_TERRAIN | WORLD_QUERY_UNKNOWN_0x2000);
    CGUnit_C* unit = this->m_unit;

    if ((unit->m_obj->m_type & TYPE_PLAYER) && (static_cast<CGPlayer_C*>(unit)->m_player->playerFlags & PLAYER_FLAGS::PLAYER_FLAG_GHOST)) {
        flags |= WORLD_QUERY_IGNORE_DOORS;
    }

    if (!World::GetFacets(&box, &s_queryBox, &s_moveFacets, flags, nullptr)) {
        return;
    }

    C4Plane planes[7];

    for (uint32_t i = 0; i < 7; i++) {
        planes[i].n = C3Vector(0.0f, 0.0f, 1.0f);
        planes[i].d = 0.0f;
    }

    uint32_t facetIndex;
    uint32_t planeCount;
    float moveDist;
    this->DistanceToMove(&s_moveFacets, direction, distance, &facetIndex, planes, &planeCount, &moveDist, &position);

    if (facetIndex == s_moveFacets.facets.m_count) {
        return;
    }

    if (this->IsSplineMover()) {
        return;
    }

    CGGameObject_C* transport = static_cast<CGGameObject_C*>(ClntObjMgrObjectPtr(this->m_transportGUID, TYPE_GAMEOBJECT, __FILE__, __LINE__));
    uint32_t eventTime = static_cast<uint32_t>(static_cast<int64_t>(moveDist / distance * static_cast<float>(elapsed) + 0.5f)) + transport->m_transportTimeOffset - elapsed + time;
    uint32_t transportTime = transport->GetBaseObject()->GetSequenceTimeFromRealTime(eventTime);
    CMovementGlobals* globals = MovementGetGlobals();
    uint32_t savedTime = globals->m_transportTime;
    globals->m_transportTime2 = savedTime;
    globals->m_transportTime = transportTime;
    C44Matrix inverse = transportMatrix.AffineInverse();
    C3Vector localDir = TransformDirection(direction, inverse);
    C3Vector move(localDir.x * moveDist, localDir.y * moveDist, localDir.z * moveDist);
    this->m_position.x = move.x + this->m_position.x;
    this->m_position.y = move.y + this->m_position.y;
    this->m_position.z = move.z + this->m_position.z;
    this->m_fallStartZ = move.z + this->m_fallStartZ;
    this->ForceSetTransport(WOWGUID(), 0xFF, 0);
    this->QueueFallEvent(eventTime);
    globals->m_transportTime2 = globals->m_transportTime;
    globals->m_transportTime = savedTime;
}

// VERIFY: 394468db manual
// OFFSET: 0x00760B40
uint32_t CMovement_C::Swim(uint32_t time, uint32_t elapsed, float distance, C3Vector direction) {
    if (this->m_transportGUID && this->m_link.IsLinked() && this->SetTransport(WOWGUID())) {
        return 0;
    }

    if (!elapsed) {
        return 0;
    }

    if (fabs(distance) < 0.00000095367432f) {
        return elapsed;
    }

    C4Plane planes[7];

    for (uint32_t i = 0; i < 7; i++) {
        planes[i].n = C3Vector(0.0f, 0.0f, 1.0f);
        planes[i].d = 0.0f;
    }

    uint32_t facetIndex;
    float total = static_cast<float>(elapsed);
    float consumed = 0.0f;
    float remaining = distance;
    int32_t stuck = 0;
    int32_t hitSolid = 0;
    int32_t moved = 0;
    uint32_t planeCount;
    float moveDist;

    if (!this->DistanceToMove(&s_moveFacets, direction, distance, &facetIndex, planes, &planeCount, &moveDist, nullptr)) {
        return elapsed;
    }

    while (true) {
        World::FacetData* facets = &s_moveFacets;

        if (facetIndex < s_moveFacets.facets.m_count) {
            hitSolid = 1;
        } else {
            if (!hitSolid && !this->IsGravityDisabled()) {
                if (!this->DistanceToMove(&s_liquidFacets, direction, remaining, &facetIndex, planes, &planeCount, &moveDist, nullptr)) {
                    return elapsed;
                }

                facets = &s_liquidFacets;
            }

            if (facetIndex == facets->facets.m_count) {
                C3Vector move(direction.x * moveDist, direction.y * moveDist, moveDist * direction.z);
                this->m_position += move;
                goto done;
            }
        }

        {
            this->m_position.x = direction.x * moveDist + this->m_position.x;
            this->m_position.y = direction.y * moveDist + this->m_position.y;
            this->m_position.z = direction.z * moveDist + this->m_position.z;
            float progress = (total - consumed) * (moveDist / remaining);
            float left = remaining - moveDist;

            if (progress + 0.00000095367432f <= 1.0f) {
                if (++stuck > 5) {
                    goto anchors;
                }
            } else {
                stuck = 1;
                consumed = consumed + progress;
            }

            if (!hitSolid && (this->m_flags & MOVEMENTFLAG_ASCENDING)) {
                if (CMath::fnotequal(total, consumed)) {
                    moved = 1;
                }

                this->Jump(1);
                goto done;
            }

            if (total - consumed < 1.0f) {
                if (CMath::fnotequal(total, consumed)) {
                    goto anchors;
                }

                goto done;
            }

            const CFacet& facet = facets->facets.m_data[facetIndex];
            moved = 1;
            float push = (-facet.plane.n.y * direction.y + -facet.plane.n.z * direction.z + -facet.plane.n.x * direction.x) * left + 0.001f;
            float x = direction.x * left + facet.plane.n.x * push;
            float y = facet.plane.n.y * push + direction.y * left;
            float z = facet.plane.n.z * push + left * direction.z;
            direction = C3Vector(x, y, z);
            remaining = CMath::sqrt_(y * y + z * z + x * x);

            if (fabs(remaining) < 0.00000095367432f) {
                goto anchors;
            }

            float scale = 1.0f / remaining;
            direction.x = x * scale;
            direction.y = scale * direction.y;
            direction.z = scale * direction.z;

            if (!this->DistanceToMove(&s_moveFacets, direction, remaining, &facetIndex, planes, &planeCount, &moveDist, nullptr)) {
                return elapsed;
            }
        }
    }

done:
    if (!moved) {
        return elapsed;
    }

anchors:
    this->UpdateAnchors(0);
    return elapsed;
}

// VERIFY: beee8c35 manual
// OFFSET: 0x00760FC0
CMovement_C::FALL_RESULT CMovement_C::TryFallingDown(float timeFallen, C3Vector* move, float* distance, C2Vector* push, uint64_t* facetId, int32_t* onSlope, int32_t* landed) {
    *landed = 0;
    *onSlope = 0;
    float length = *distance;

    if (fabs(length) < 0.00000023841858f) {
        *facetId = 0;
        return FALL_RESULT_CLEAR;
    }

    C4Plane planes[7];

    for (uint32_t i = 0; i < 7; i++) {
        planes[i].n = C3Vector(0.0f, 0.0f, 1.0f);
        planes[i].d = 0.0f;
    }

    C3Vector direction(move->x * (1.0f / length), move->y * (1.0f / length), 1.0f / length * move->z);
    uint32_t facetIndex;
    uint32_t planeCount;

    if (!this->DistanceToMove(&s_moveFacets, direction, length, &facetIndex, planes, &planeCount, distance, nullptr)) {
        move->x = 0.0f;
        move->y = 0.0f;
        move->z = 0.0f;
        return FALL_RESULT_BLOCKED;
    }

    if (facetIndex == s_moveFacets.facets.m_count) {
        *facetId = 0;
        return FALL_RESULT_CLEAR;
    }

    float d = *distance;
    move->x = direction.x * d;
    move->y = direction.y * d;
    move->z = d * direction.z;
    *facetId = s_moveFacets.facetIds.m_data[facetIndex];

    if (this->IsSlopeFallable(facetIndex, *move)) {
        *onSlope = 1;
        return FALL_RESULT_HIT;
    }

    if (direction.z > 0.0f) {
        float peak = this->TimeToJumpPeak() - timeFallen;

        if (peak >= 0.0f && peak * this->m_currentSpeed >= *distance && CheckFallingConditions(planes, planeCount)) {
            *landed = 1;
            *facetId = 0;
            return FALL_RESULT_HIT;
        }
    }

    *push = this->CalcFallObstaclePush(direction, *distance, length, facetIndex, planes, planeCount);
    return FALL_RESULT_HIT;
}

// VERIFY: 8938b491 manual
// OFFSET: 0x007612B0
uint32_t CMovement_C::FallDown(uint32_t time, uint32_t elapsed, C3Vector move, BOOL notify) {
    float timeFallen = 0.0f;
    float totalTime = elapsed * 0.001f;
    float startTime = 0.001f * static_cast<float>(this->m_fallTimeMs);
    int32_t stuck = 0;
    uint64_t transport = 0;
    C2Vector push(0.0f, 0.0f);
    int32_t slid = 0;
    int32_t flattened = 0;
    C2Vector move2D(move);
    C2Vector savedDir2D = this->m_moveDir2D;
    C3Vector savedDir = this->m_moveDir;
    int32_t landed = 0;
    float length = CMath::sqrt_(move.y * move.y + move.x * move.x + move.z * move.z);
    float length2D = CMath::sqrt_(move2D.y * move2D.y + move2D.x * move2D.x);
    float savedSpeed = this->m_currentSpeed;
    float vertical = fabs(move.z);
    C2Vector start(this->m_position);
    int32_t iterations = 0;
    float startLength2D = length2D;
    float endTime;
    int32_t onSlope;

    while (true) {
        if (fabs(length) < 0.00000095367432f) {
            endTime = totalTime;
            goto finish;
        }

        {
            float distance = length;
            float scale = 1.0f / length;
            C3Vector direction(move.x * scale, move.y * scale, move.z * scale);
            float fallTime = startTime + timeFallen;
            FALL_RESULT result = this->TryFallingDown(fallTime, &move, &distance, &push, &transport, &onSlope, &landed);

            if (result == FALL_RESULT_BLOCKED) {
                uint32_t skip = static_cast<uint32_t>((totalTime - timeFallen) * 1000.0f);
                this->m_anchorElapsedMs -= skip;
                this->m_fallTimeMs -= skip;
                this->SkipTime(skip);
                endTime = totalTime;
                goto finish;
            }

            float dt = result ? this->GetTimeJustFallen(totalTime - timeFallen, fallTime, &move, &distance, landed, length2D) : totalTime - timeFallen;
            this->m_position.x = this->m_position.x + move.x;
            this->m_position.y = this->m_position.y + move.y;
            this->m_position.z = this->m_position.z + move.z;
            timeFallen = timeFallen + dt;

            if (landed) {
                this->m_flags |= MOVEMENTFLAG_FALLING_FAR;
                endTime = timeFallen;
                this->m_fallTimeMs = 0;
                this->m_fallVelocity = 0.0f;
                this->m_fallStartZ = this->m_position.z;
                goto finish;
            }

            if (onSlope) {
                goto stop;
            }

            if (timeFallen + 0.0005f >= totalTime) {
                endTime = totalTime;
                goto finish;
            }

            slid = 1;
            float left = length - distance;

            if (dt > 0.0005f) {
                stuck = 1;
            } else if (++stuck > 5) {
                if (flattened || !CMath::fnotequal(length2D, 0.0f)) {
                    goto stop;
                }

                stuck = 0;
                iterations++;
                this->m_currentSpeed = 0.0f;
                flattened = 1;
                move.x = 0.0f;
                move.y = 0.0f;
                move.z = direction.z * left;
                length = fabs(move.z);
                continue;
            }

            move.x = direction.x * left + push.x;
            move.y = direction.y * left + push.y;
            move.z = left * direction.z;

            if (iterations) {
                C2Vector position(this->m_position);
                float tx = position.x - start.x;
                float ty = position.y - start.y;
                C2Vector next(move);
                float dy = next.y + ty;
                float dx = next.x + tx;
                float distSq = dx * dx + dy * dy;

                if ((startLength2D + 0.00000095367432f) * (startLength2D + 0.00000095367432f) < distSq && vertical * 1.1866661f * (vertical * 1.1866661f) < distSq) {
                    goto stop;
                }
            }

            move2D = C2Vector(move);
            length2D = CMath::sqrt_(move2D.y * move2D.y + move2D.x * move2D.x);

            if (fabs(length2D) < 0.00000095367432f) {
                this->m_currentSpeed = 0.0f;
            } else {
                float inverse = 1.0f / length2D;
                move2D.x = move2D.x * inverse;
                move2D.y = move2D.y * inverse;
                float speed = (move2D.x * this->m_moveDir2D.x + move2D.y * this->m_moveDir2D.y) * this->m_currentSpeed;
                this->m_currentSpeed = speed;

                if (!(speed > 0.0f) && !(0.0f == speed)) {
                    this->m_currentSpeed = 0.0f;
                }
            }

            iterations++;
            this->m_moveDir2D = move2D;
            length = CMath::sqrt_(move.y * move.y + move.x * move.x + move.z * move.z);
            this->m_moveDir = C3Vector(this->m_moveDir2D.x, this->m_moveDir2D.y, 0.0f);
        }
    }

stop:
    this->StopFalling();
    endTime = timeFallen;

finish:
    uint32_t used = static_cast<uint32_t>(endTime * 1000.0f);

    if (!landed) {
        this->m_fallTimeMs += used;
    }

    if (notify) {
        if (landed) {
            this->SendFallReset(used + time);
        }

        uint32_t flags = this->m_flags;

        if (flags & MOVEMENTFLAG_FALLING) {
            if (!(flags & (MOVEMENTFLAG_FALLING_FAR | MOVEMENTFLAG_SAFE_FALL))) {
                if (0.0f == this->m_fallVelocity) {
                    if (this->m_fallTimeMs >= 500) {
                        this->m_flags = flags | MOVEMENTFLAG_FALLING_FAR;
                    }
                } else if (!(this->m_fallStartZ - 0.11111111f < this->m_position.z)) {
                    this->m_flags = flags | MOVEMENTFLAG_FALLING_FAR;
                }
            }

            if (this->IsJumping() && (this->m_flags & MOVEMENTFLAG_HORIZONTAL_MOVE_MASK)) {
                this->m_currentSpeed = savedSpeed;
                this->m_moveDir2D = savedDir2D;
                this->m_moveDir = savedDir;
            }

            if (transport) {
                WOWGUID guid;
                guid.m_guid = transport;
                this->SetTransport(guid);
            }
        } else {
            if (transport) {
                WOWGUID guid;
                guid.m_guid = transport;
                this->SetTransport(guid);
            }

            if (this->HandlePendingActions()) {
                return used;
            }
        }
    }

    if (slid) {
        this->UpdateAnchors(0);
    }

    return used;
}

// VERIFY: 730a0c34 auto
// OFFSET: 0x007618B0
uint32_t CMovement_C::Fall(uint32_t time, uint32_t timeIncrement, float distance, const C2Vector& direction) {
    if ((this->m_transportGUID && this->m_link.IsLinked() && this->SetTransport(WOWGUID())) || !timeIncrement) {
        return 0;
    }

    float fallen = this->RelDistanceFallen(timeIncrement + this->m_fallTimeMs);
    C3Vector move(direction.x * distance, distance * direction.y, -fallen);

    if (fabs(CMath::sqrt_(move.y * move.y + move.z * move.z + move.x * move.x)) < 0.00000023841858f) {
        this->m_fallTimeMs += timeIncrement;
        return timeIncrement;
    }

    uint32_t timeUsed;

    if (s_moveFacets.facets.m_count) {
        timeUsed = this->FallDown(time, timeIncrement, move, 1);
        STORM_ASSERT(timeUsed <= timeIncrement);
    } else {
        this->m_position.x = move.x + this->m_position.x;
        this->m_position.y = move.y + this->m_position.y;
        this->m_position.z = move.z + this->m_position.z;
        this->m_fallTimeMs += timeIncrement;
        this->UpdateFallingFar();
        timeUsed = timeIncrement;
    }

    this->m_groundNormal = C3Vector(0.0f, 0.0f, 1.0f);
    return timeUsed;
}

// VERIFY: 1467b615 auto
// OFFSET: 0x007619C0
int32_t CMovement_C::WillPassObstacle(const C2Vector& direction, const C3Vector& position, float height) {
    uint32_t time = static_cast<uint32_t>(CMath::sqrt_((height + height) * 0.051837362f) * 1000.0f);
    MoveState state;
    this->SaveMoveState(state);
    this->StartFalling(0.0f);
    float fallen = this->RelDistanceFallen(time);
    C3Vector move(this->m_moveDir2D.x, this->m_moveDir2D.y, -fallen);

    for (uint32_t t = 0; t < time; t += this->FallDown(0, time - t, move, 0)) {
        if (!(this->m_flags & MOVEMENTFLAG_FALLING)) {
            break;
        }
    }

    this->RestoreMoveState(state);
    C2Vector from(position);
    C2Vector to(this->m_position);
    float dx = to.x - from.x;
    float dy = to.y - from.y;
    float length = CMath::sqrt_(dy * dy + dx * dx);
    return length >= this->m_collisionRadius && dx * (1.0f / length) * direction.x + dy * (1.0f / length) * direction.y > 0.98480773f;
}

// VERIFY: 095a88eb manual
// OFFSET: 0x00761B00
int32_t CMovement_C::AttemptStepUp(const C2Vector& direction, C3Vector normal) {
    C3Vector saved = this->m_position;
    C4Plane planes[7];

    for (uint32_t i = 0; i < 7; i++) {
        planes[i].n = C3Vector(0.0f, 0.0f, 1.0f);
        planes[i].d = 0.0f;
    }

    C2Vector move = direction;
    float reach = this->m_collisionRadius + 0.0013888889f;

    if (reach < this->GetStepUpHeight() * 1.1917536f) {
        reach = this->GetStepUpHeight() * 1.1917536f;
    }

    uint32_t facetIndex;
    uint32_t planeCount;
    float moveDist;

    if (normal.z <= 0.64278764f && normal.z >= 0.0f) {
        float scale = 1.0f / CMath::sqrt_(normal.x * normal.x + normal.y * normal.y);
        move.x = -(normal.x * scale);
        move.y = -(normal.y * scale);
        C3Vector probe(move.x, move.y, 0.0f);

        if (!this->DistanceToMove(&s_moveFacets, probe, reach, &facetIndex, planes, &planeCount, &moveDist, nullptr)) {
            return 0;
        }

        if (facetIndex == s_moveFacets.facets.m_count || s_moveFacets.facets.m_data[facetIndex].plane.n != normal) {
            move = direction;
        }
    }

    C3Vector up(0.0f, 0.0f, 1.0f);
    float upDist;

    if (!this->DistanceToMove(&s_moveFacets, up, this->GetRemainingStepUpHeight(), &facetIndex, planes, &planeCount, &upDist, nullptr)) {
        return 0;
    }

    float rise = upDist;

    if (this->m_flags & MOVEMENTFLAG_SPLINE_ELEVATION) {
        rise = this->m_position.z - this->m_stepUpStartZ + upDist;
    }

    if (fabs(rise) < 0.00000023841858f) {
        this->m_flags &= ~MOVEMENTFLAG_SPLINE_ELEVATION;
        return 1;
    }

    this->m_position.z = upDist + this->m_position.z;
    C3Vector forward(move.x, move.y, 0.0f);

    if (!this->DistanceToMove(&s_moveFacets, forward, reach, &facetIndex, planes, &planeCount, &moveDist, nullptr)) {
        return 0;
    }

    this->m_position.x = move.x * moveDist + this->m_position.x;
    this->m_position.y = move.y * moveDist + this->m_position.y;

    int32_t cleared;

    if (CMath::fnotequal(moveDist, reach) && this->UseWalkableRedirection(facetIndex, &cleared)) {
        float remaining = reach - moveDist;
        C3Vector boxNormal;
        int32_t hasBox = GetBoxPushNormal(planes, planeCount, boxNormal);
        C3Vector moveDir(move.x, move.y, 0.0f);
        C3Vector push = this->CalcRunWalkWalkableObstaclePush(moveDir, &remaining, s_moveFacets.facets.m_data[facetIndex].plane.n, hasBox, boxNormal);
        C3Vector slide(move.x * remaining + push.x, remaining * move.y + push.y, push.z);
        float length = CMath::sqrt_(slide.x * slide.x + slide.y * slide.y + push.z * push.z);

        if (fnotequal(length, 0.0f)) {
            slide /= length;
            float slideDist;

            if (!this->DistanceToMove(&s_moveFacets, slide, length, &facetIndex, planes, &planeCount, &slideDist, nullptr)) {
                return 0;
            }

            slide *= slideDist;
            C2Vector flat(slide);
            moveDist = CMath::sqrt_(flat.y * flat.y + flat.x * flat.x) + moveDist;
            this->m_position += slide;
            upDist = slide.z + upDist;
        }
    }

    if (facetIndex != s_moveFacets.facets.m_count && this->m_collisionRadius >= moveDist) {
        this->m_flags &= ~MOVEMENTFLAG_SPLINE_ELEVATION;
        this->m_position = saved;
        return 1;
    }

    C3Vector down(0.0f, 0.0f, -1.0f);
    float downDist;

    if (!this->DistanceToMove(&s_moveFacets, down, upDist, &facetIndex, planes, &planeCount, &downDist, nullptr)) {
        return 0;
    }

    this->m_position.z = this->m_position.z - downDist;

    if (facetIndex == s_moveFacets.facets.m_count || !IsSurfaceTooSteep(facetIndex) || this->WillPassObstacle(move, saved, upDist - downDist)) {
        this->m_position = saved;

        if (!(this->m_flags & MOVEMENTFLAG_SPLINE_ELEVATION)) {
            this->m_stepUpStartZ = saved.z;
        }

        this->m_flags |= MOVEMENTFLAG_SPLINE_ELEVATION;
        return 1;
    }

    this->m_flags &= ~MOVEMENTFLAG_SPLINE_ELEVATION;
    this->m_position = saved;
    return 1;
}

// VERIFY: cc14d44a manual
// OFFSET: 0x007620F0
uint32_t CMovement_C::TraceSurface(uint32_t time, uint32_t elapsed, float distance, const C2Vector& direction) {
    if (fabs(distance) < 0.00000095367432f) {
        return elapsed;
    }

    if (!s_moveFacets.facets.m_count) {
        return this->StartFalling(0.0f) ? 0 : elapsed;
    }

    C4Plane planes[7];

    for (uint32_t i = 0; i < 7; i++) {
        planes[i].n = C3Vector(0.0f, 0.0f, 1.0f);
        planes[i].d = 0.0f;
    }

    float total = static_cast<float>(elapsed);
    float timeLeft = total;
    float timeUsed = 0.0f;
    int32_t stuck = 0;
    int32_t cleared = 0;
    int32_t moved = 0;
    float remaining = distance;
    float length2D = distance;
    C2Vector dir2D = direction;
    float climbBudget = distance / this->m_collisionRadius;
    C3Vector moveDir(direction.x, direction.y, 0.0f);
    uint32_t facetIndex;
    uint32_t planeCount;
    float moveDist;
    WOWGUID transport;

    if (!this->DistanceToMove(&s_moveFacets, moveDir, distance, &facetIndex, planes, &planeCount, &moveDist, nullptr)) {
        return elapsed;
    }

    while (true) {
        C3Vector step(moveDir.x * moveDist, moveDir.y * moveDist, moveDir.z * moveDist);

        if (climbBudget >= step.z) {
            climbBudget = climbBudget - step.z;
        } else {
            moved = 1;
            float scale = climbBudget / step.z;
            step.x = step.x * scale;
            step.y = step.y * scale;
            step.z = step.z * scale;
            moveDist = moveDist * scale;
            climbBudget = 0.0f;
        }

        this->m_position.x = step.x + this->m_position.x;
        this->m_position.y = step.y + this->m_position.y;
        this->m_position.z = step.z + this->m_position.z;

        if (facetIndex >= s_moveFacets.facets.m_count) {
            timeUsed = timeLeft + timeUsed;
            float left = total - timeUsed;

            if (left >= 1.0f) {
                timeLeft = left;
                dir2D = direction;
                remaining = left / total * distance;
                moveDir = C3Vector(direction.x, direction.y, 0.0f);
                goto next;
            }

            C3Vector down(0.0f, 0.0f, -1.0f);
            float downDist;

            if (!this->DistanceToMove(&s_moveFacets, down, distance * 1.849399f, &facetIndex, planes, &planeCount, &downDist, nullptr)) {
                return elapsed;
            }

            this->m_position.z = this->m_position.z - downDist;

            if (facetIndex == s_moveFacets.facets.m_count) {
                transport = WOWGUID();

                if (this->m_flags & MOVEMENTFLAG_SPLINE_ELEVATION) {
                    goto finish;
                }
            } else {
                transport.m_guid = s_moveFacets.facetIds.m_data[facetIndex];

                if (!IsSurfaceTooSteep(facetIndex)) {
                    this->m_flags &= ~MOVEMENTFLAG_SPLINE_ELEVATION;
                    goto finish;
                }

#ifdef WOWDECOMP_DEBUG_FEATURES
                // Debug feature: 0.5.3 CheckSurfaceObstacles colored too-steep facets as blocking.
                CollisionInfoColorFace(facetIndex, FACET_BLOCKING);
#endif

                const CFacet& facet = s_moveFacets.facets.m_data[facetIndex];

                if ((this->m_flags & MOVEMENTFLAG_SPLINE_ELEVATION) && facet.plane.n.y * dir2D.y + facet.plane.n.x * dir2D.x <= -0.0000099999997f) {
                    goto finish;
                }
            }

            goto fall;
        }

        {
            transport.m_guid = s_moveFacets.facetIds.m_data[facetIndex];
            float timeStep = moveDist / remaining * timeLeft;
            remaining = remaining - moveDist;
            C2Vector flat(step);
            length2D = length2D - CMath::sqrt_(flat.y * flat.y + flat.x * flat.x);

            if (timeStep < 1.0f) {
                if (++stuck > 5) {
                    moved = 1;
                    goto finish;
                }
            } else {
                stuck = 1;
            }

            timeUsed = timeUsed + timeStep;
            timeLeft = timeLeft - timeStep;

            if (total - timeUsed < 1.0f) {
                if (CMath::fnotequal(total, timeUsed)) {
                    moved = 1;
                }

                goto finish;
            }

            C3Vector normal = s_moveFacets.facets.m_data[facetIndex].plane.n;
            C3Vector push;
            C3Vector boxNormal;
            int32_t hasBox;

            if (this->UseWalkableRedirection(facetIndex, &cleared)) {
                hasBox = GetBoxPushNormal(planes, planeCount, boxNormal);
            } else {
#ifdef WOWDECOMP_DEBUG_FEATURES
                // Debug feature: 0.5.3 CheckSurfaceObstacles colored obstructing (non-walkable) facets as blocking.
                CollisionInfoColorFace(facetIndex, FACET_BLOCKING);
#endif

                if (cleared) {
                    goto fall;
                }

                moved = 1;
                hasBox = GetBoxPushNormal(planes, planeCount, boxNormal);
                uint32_t wasStepping = this->m_flags & MOVEMENTFLAG_SPLINE_ELEVATION;

                if (!this->AttemptStepUp(dir2D, normal)) {
                    return elapsed;
                }

                if (!(this->m_flags & MOVEMENTFLAG_SPLINE_ELEVATION)) {
                    if (wasStepping) {
                        goto fall;
                    }

                    push = this->CalcRunWalkBlockingObstaclePush(moveDir, remaining, length2D, normal);
                    goto slide;
                }
            }

            {
                float before = remaining;
                push = this->CalcRunWalkWalkableObstaclePush(moveDir, &remaining, normal, hasBox, boxNormal);
                timeLeft = remaining / before * timeLeft;
            }

        slide:

            C3Vector next(moveDir.x * remaining + push.x, moveDir.y * remaining + push.y, remaining * moveDir.z + push.z);
            moveDir = next;
            remaining = CMath::sqrt_(next.y * next.y + next.z * next.z + next.x * next.x);

            if (remaining < 0.001f) {
                moved = 1;
                goto finish;
            }

            dir2D = C2Vector(moveDir);
            float scale = 1.0f / remaining;
            moveDir.x = moveDir.x * scale;
            moveDir.y = moveDir.y * scale;
            moveDir.z = scale * moveDir.z;
            float previous = length2D;
            length2D = CMath::sqrt_(dir2D.y * dir2D.y + dir2D.x * dir2D.x);

            if (fabs(length2D) >= 0.00000023841858f) {
                float inverse = 1.0f / length2D;
                dir2D.x = dir2D.x * inverse;
                dir2D.y = dir2D.y * inverse;
            }

            if (previous - length2D > 0.00000095367432f) {
                moved = 1;
            }

            if ((this->m_flags & MOVEMENTFLAG_SPLINE_ELEVATION) && next.z > 0.00000095367432f) {
                float top = next.z + this->m_position.z;

                if (this->GetStepUpHeight() + this->m_stepUpStartZ < top) {
                    float allowed = this->GetStepUpHeight() + this->m_stepUpStartZ - this->m_position.z;
                    remaining = allowed / next.z * remaining;

                    if (CMath::fnotequal(allowed, next.z)) {
                        moved = 1;
                    }

                    if (remaining < 0.001f) {
                        goto fall;
                    }
                }
            }
        }

    next:
        if (!this->DistanceToMove(&s_moveFacets, moveDir, remaining, &facetIndex, planes, &planeCount, &moveDist, nullptr)) {
            return elapsed;
        }
    }

finish:
    if (cleared) {
        goto fall;
    }

    if (facetIndex >= s_moveFacets.facets.m_count) {
        if (this->m_flags & MOVEMENTFLAG_SPLINE_ELEVATION) {
            return elapsed;
        }

        goto fall;
    }

    if (moved) {
        this->UpdateAnchors(0);
    }

    this->SetTransport(transport);
    return elapsed;

fall:
    this->StartFalling(0.0f);
    return elapsed;
}

// VERIFY: 90ecaafa manual
// OFFSET: 0x00762980
uint32_t CMovement_C::HoverMove(uint32_t time, uint32_t elapsed, float distance, C3Vector direction) {
    if (!elapsed) {
        return 0;
    }

    float hoverHeight;
    int32_t noGround;
    uint64_t facetId;

    if (!this->GetCurrentHoverHeight(&hoverHeight, &noGround, &facetId)) {
        return elapsed;
    }

    if (noGround && this->TryStartFalling()) {
        uint32_t result = this->Fall(time, elapsed, distance, C2Vector(direction));

        if (result) {
            return result;
        }
    }

    float total = static_cast<float>(elapsed);
    float climb = total * 0.001f * 3.5f;
    float mx = direction.x * distance;
    float my = direction.y * distance;
    float mz = distance * direction.z;
    float delta = this->m_hoverHeight - hoverHeight;

    if (-climb <= delta) {
        if (delta < climb) {
            climb = delta;
        }
    } else {
        climb = -climb;
    }

    mz = mz + climb;
    distance = CMath::sqrt_(my * my + mx * mx + mz * mz);

    if (fabs(distance) >= 0.00000023841858f) {
        float scale = 1.0f / distance;
        direction.x = mx * scale;
        direction.y = my * scale;
        direction.z = mz * scale;
    }

    if (fabs(distance) < 0.00000095367432f) {
        return elapsed;
    }

    C4Plane planes[7];

    for (uint32_t i = 0; i < 7; i++) {
        planes[i].n = C3Vector(0.0f, 0.0f, 1.0f);
        planes[i].d = 0.0f;
    }

    uint32_t stuck = 0;
    float consumed = 0.0f;
    int32_t moved = 0;
    uint32_t facetIndex;
    uint32_t planeCount;
    float moveDist;

    if (!this->DistanceToMove(&s_moveFacets, direction, distance, &facetIndex, planes, &planeCount, &moveDist, nullptr)) {
        return elapsed;
    }

    while (true) {
        if (facetIndex >= s_moveFacets.facets.m_count) {
            C3Vector move(direction.x * moveDist, direction.y * moveDist, moveDist * direction.z);
            this->m_position += move;
            goto done;
        }

        {
            if (s_moveFacets.facetIds.m_data[facetIndex]) {
                facetId = s_moveFacets.facetIds.m_data[facetIndex];
            }

            this->m_position.x = direction.x * moveDist + this->m_position.x;
            this->m_position.y = direction.y * moveDist + this->m_position.y;
            this->m_position.z = direction.z * moveDist + this->m_position.z;
            float left = distance - moveDist;
            float progress = (total - consumed) * (moveDist / distance);
            distance = left;

            if (progress + 0.00000095367432f <= 1.0f) {
                if (++stuck > 5) {
                    goto anchors;
                }
            } else {
                stuck = 1;
                consumed = consumed + progress;
            }

            if (total - consumed < 1.0f) {
                if (CMath::fnotequal(total, consumed)) {
                    goto anchors;
                }

                goto done;
            }

            C3Vector slide(direction.x * left, direction.y * left, left * direction.z);
            C3Vector normal = s_moveFacets.facets.m_data[facetIndex].plane.n;
            C3Vector push;

            if (this->UseWalkableRedirection(facetIndex, nullptr)) {
                const CFacet& facet = s_moveFacets.facets.m_data[facetIndex];
                float p = (-facet.plane.n.y * direction.y + -facet.plane.n.z * direction.z + -facet.plane.n.x * direction.x) * left + 0.001f;
                push = C3Vector(facet.plane.n.x * p, facet.plane.n.y * p, p * facet.plane.n.z);
            } else {
                push = this->CalcRunWalkBlockingObstaclePush(direction, left, CMath::sqrt_(slide.y * slide.y + slide.x * slide.x), normal);
            }

            moved = 1;
            float x = slide.x + push.x;
            float y = slide.y + push.y;
            float z = slide.z + push.z;
            direction = C3Vector(x, y, z);
            distance = CMath::sqrt_(y * y + z * z + x * x);

            if (fabs(distance) < 0.00000095367432f) {
                goto anchors;
            }

            float scale = 1.0f / distance;
            direction.x = x * scale;
            direction.y = scale * direction.y;
            direction.z = scale * direction.z;

            if (!this->DistanceToMove(&s_moveFacets, direction, distance, &facetIndex, planes, &planeCount, &moveDist, nullptr)) {
                return elapsed;
            }
        }
    }

done:
    if (!moved) {
        goto transport;
    }

anchors:
    this->UpdateAnchors(0);

transport:
    WOWGUID guid;
    guid.m_guid = facetId;
    this->SetTransport(guid);
    return elapsed;
}

// VERIFY: 9ba90a88 manual
// OFFSET: 0x00762E00
uint32_t CMovement_C::CollideRequestMove(uint32_t time, uint32_t timeElapsed, C3Vector move) {
    if (!timeElapsed) {
        return 0;
    }

    C3Vector target(this->m_position.x + move.x, this->m_position.y + move.y, this->m_position.z + move.z);

    if (!World::IsValidPosition(target.x, target.y, target.z, this->m_collisionRadius + 71.375595f)) {
        return timeElapsed;
    }

    float vertical = this->CanCollideWhileFlying() ? move.z : 0.0f;
    float length = CMath::sqrt_(move.y * move.y + move.x * move.x + vertical * vertical);
    float speed = length / (timeElapsed * 0.001f);
    C3Vector direction;

    if (fabs(length) >= 0.00000095367432f) {
        direction.x = move.x * (1.0f / length);
        direction.y = move.y * (1.0f / length);
        direction.z = 1.0f / length * vertical;
    }

    uint32_t timeUsed = 0;
    int32_t onSpline = 0;
    uint32_t step;

    while (true) {
        uint32_t flags = this->m_flags;

        if (!(flags & (MOVEMENTFLAG_MOVING_MASK | MOVEMENTFLAG_HOVER)) || (flags & MOVEMENTFLAG_ROOT)) {
            goto groundNormal;
        }

        step = timeElapsed - timeUsed;
        uint32_t stepTime = time + timeUsed;
        float stepDist = step * 0.001f * speed;

        if (!this->GetMoveFacets(stepDist, step, direction)) {
            break;
        }

        uint32_t oldFlags2 = this->m_moveFlags2;
        uint32_t oldFlags = this->m_flags;
        int32_t jumping = this->IsJumping();
        WOWGUID oldTransport = this->m_transportGUID;
        float oldSpeed = this->m_currentSpeed;
        uint32_t used;

        if (this->CanCollideWhileFlying()) {
            used = this->Swim(stepTime, step, stepDist, direction);
        } else if (this->m_flags & MOVEMENTFLAG_FALLING) {
            used = this->Fall(stepTime, step, stepDist, C2Vector(direction));
        } else if (this->m_flags & MOVEMENTFLAG_HOVER) {
            used = this->HoverMove(stepTime, step, stepDist, direction);
        } else {
            used = this->TraceSurface(stepTime, step, stepDist, C2Vector(direction));
        }

        timeUsed += used;
        int32_t transportChanged = oldTransport != this->m_transportGUID;
        this->CallMoveEventHandlers(time + timeUsed, timeElapsed - timeUsed, oldFlags, oldFlags2, jumping, transportChanged);

        if (transportChanged || (!(this->m_flags & MOVEMENTFLAG_FALLING) && (oldFlags & MOVEMENTFLAG_FALLING))) {
            uint32_t unused = step - used;

            if (this->m_anchorElapsedMs >= unused) {
                this->m_anchorElapsedMs = this->m_anchorElapsedMs - unused;
            } else {
                this->m_anchorElapsedMs = 0;
            }

            goto groundNormal;
        }

        if (!this->IsSplineMover() && this->m_currentSpeed != oldSpeed) {
            this->CalcCurrentSpeed(0);
            goto groundNormal;
        }

        if (!this->m_anchorElapsedMs && (this->m_flags & MOVEMENTFLAG_HORIZONTAL_MOVE_MASK)) {
            STORM_ASSERT(timeUsed <= timeElapsed);
            this->m_anchorElapsedMs = timeElapsed - timeUsed;
        }

        if (timeUsed >= timeElapsed) {
            goto groundNormal;
        }
    }

    if (this->IsSplineMover()) {
        this->MoveSplineMoverWithoutCollision(target, time, timeElapsed);
        onSpline = 1;
    } else {
        this->SkipTime(step);
        this->m_anchorElapsedMs -= step;
    }

    timeUsed = timeElapsed;

    if (onSpline) {
        goto done;
    }

groundNormal:
    if (!this->m_spline || (this->m_spline->flags & SPLINEFLAG_NO_SPLINE) || !(this->m_spline->flags & SPLINEFLAG_FLYING)) {
        this->GroundNormal();
    }

done:
    this->ValidateWorldPosition(CPassenger::GetPosition(this->m_position));
    return timeUsed;
}
