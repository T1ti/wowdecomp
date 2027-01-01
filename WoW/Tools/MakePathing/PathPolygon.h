#ifndef WOW_TOOLS_MAKEPATHING_PATHPOLYGON_H
#define WOW_TOOLS_MAKEPATHING_PATHPOLYGON_H

// The polygons of the pathing files and their arithmetic: planes, clips, the last touch.
//
// Every operation is rounded to float, and the order of a sum's terms is part of the result: Blizzard's files are
// reproduced to the last bit only this way (docs/PM4.md). Where a sum has the order of a Tempest function, that is what
// is called; the ones written out here have another. The tool is built for SSE, without contraction (/fp:precise).
//
// x, y and z are a file's (WoW/Common/PathingDefs.h): z is the height.

#include <cmath>
#include <cstdint>
#include "Engine/Source/Storm/H/stpl.h"
#include "Engine/Source/Tempest/C3Vector.h"
#include "Engine/Source/Tempest/C4Plane.h"
#include "Engine/Source/Tempest/cmath.h"

class CPathPolygon : public TSGrowableArray<C3Vector> {
    public:
    // Far more than a flat polygon with corners worth keeping can have; clips have room for as many.
    enum {
        MAX_VERTICES = 1024,
    };

    CPathPolygon() = default;

    CPathPolygon(const CPathPolygon& source) : TSGrowableArray<C3Vector>() {
        this->SetVertices(source.m_count, source.m_data);
    }

    CPathPolygon& operator=(const CPathPolygon& source) {
        if (this != &source) {
            this->SetVertices(source.m_count, source.m_data);
        }

        return *this;
    }

    C3Vector& operator[](uint32_t index) {
        STORM_ASSERT(index < this->m_count);
        return this->m_data[index];
    }

    const C3Vector& operator[](uint32_t index) const {
        STORM_ASSERT(index < this->m_count);
        return this->m_data[index];
    }

    const C3Vector& GetNext(uint32_t index) const {
        return this->m_data[index + 1 == this->m_count ? 0 : index + 1];
    }

    const C3Vector& GetPrevious(uint32_t index) const {
        return this->m_data[index ? index - 1 : this->m_count - 1];
    }

    void AddVertex(const C3Vector& vertex) {
        *this->New() = vertex;
    }

    // Keeps the memory it has
    void SetVertices(uint32_t count, const C3Vector* vertices);
    void RemoveVertex(uint32_t index);
    void Swap(CPathPolygon& other);
};

// The three products added as the names say
inline float DotXYZ(const C3Vector& a, const C3Vector& b) {
    return a.x * b.x + a.y * b.y + a.z * b.z;
}

inline float DotXZY(const C3Vector& a, const C3Vector& b) {
    return a.x * b.x + a.z * b.z + a.y * b.y;
}

inline float GetPlaneDistance(const C4Plane& plane, const C3Vector& point) {
    return DotXYZ(plane.n, point) + plane.d;
}

inline C4Plane MakePlane(float x, float y, float z, float distance) {
    C4Plane plane;
    plane.n = C3Vector(x, y, z);
    plane.d = distance;
    return plane;
}

// The top of the room over a floor, facing down
C4Plane GetRoomCeiling(const C3Vector& normal, const C3Vector& corner);

inline C4Plane GetOpposite(const C4Plane& plane) {
    return MakePlane(-plane.n.x, -plane.n.y, -plane.n.z, -plane.d);
}

// ---- Tests

// The cross products of its triangles added up: along its normal, twice its area long
C3Vector GetPolygonCross(const CPathPolygon& polygon);
float GetPolygonArea(const CPathPolygon& polygon);

// Nearer than distance on every axis
inline bool IsNearVertex(const C3Vector& a, const C3Vector& b, float distance) {
    return CMath::fequalz_(a.x, b.x, distance) && CMath::fequalz_(a.y, b.y, distance) && CMath::fequalz_(a.z, b.z, distance);
}

// The z of its unit normal, by all its corners
float GetPolygonNormalZ(const CPathPolygon& polygon);

// ---- Planes

// made: whether a merge or a cut made the polygon. The plane of a model's triangle is C4Plane::From3Pos of its first
// three corners, also when the tile's border made it a quad. That of a made polygon is the mean of its triangles', by
// area. False without area.
bool GetPolygonPlane(const CPathPolygon& polygon, bool made, C4Plane& plane);
// The same plane as the files have it (MSUR): of a model's triangle the distance is summed in another order.
bool GetSurfacePlane(const CPathPolygon& polygon, bool made, C4Plane& plane);
// The path graph's point of a polygon (MSCN)
bool GetSurfacePoint(const CPathPolygon& polygon, bool made, C3Vector& point);

inline float GetPlaneHeight(const C4Plane& plane, float x, float y) {
    return -(plane.n.x * x + plane.n.y * y + plane.d) / plane.n.z;
}

// An edge's plane goes through its two corners and one of them raised: the choice shows in the last bit.
enum RAISED_CORNER {
    RAISED_CORNER_FIRST = 0,
    RAISED_CORNER_SECOND = 1,
};

// An upright plane through each edge, facing in; without a normal for an edge without length
void GetEdgePlanes(const CPathPolygon& polygon, RAISED_CORNER raised, TSGrowableArray<C4Plane>& planes);

inline bool HasEdgePlane(const C4Plane& plane) {
    return plane.n.x != 0.0f || plane.n.y != 0.0f;
}

// ---- Clips

enum PATHCLIP_RESULT {
    PATHCLIP_OUTSIDE, // no corner in front, or nothing with an area
    PATHCLIP_ON_PLANE, // all corners on the plane
    PATHCLIP_INSIDE, // no corner behind
    PATHCLIP_CUT,
};

// Where the edge from p to q crosses a plane, by their distances from it
inline C3Vector GetCrossing(const C3Vector& p, float distanceP, const C3Vector& q, float distanceQ) {
    return p + (q - p) * (distanceP / (distanceP - distanceQ));
}

// The part of a polygon in front of a plane, which goes to result only when it is cut. A corner within epsilon is on the
// plane. These are the steps of the client's CWorldMath::ClipVertexListToPlane (0x007F9650) one by one, but the client's
// adds a distance up in another order (z, x, y), with which Blizzard's files do not come out, and holds 32 corners in
// static memory.
PATHCLIP_RESULT ClipPolygon(const CPathPolygon& polygon, const C4Plane& plane, float epsilon, CPathPolygon& result);

// The same in place; scratch takes what the polygon was.
inline PATHCLIP_RESULT ClipPolygonTo(CPathPolygon& polygon, const C4Plane& plane, float epsilon, CPathPolygon& scratch) {
    PATHCLIP_RESULT result = ClipPolygon(polygon, plane, epsilon, scratch);

    if (result == PATHCLIP_CUT) {
        polygon.Swap(scratch);
    }

    return result;
}

// Every polygon goes through this: a model's face, a part of a cut, an output floor. An edge under POLYGON_MIN_EDGE
// loses its end, in one loop round the polygon. False when what is left is no polygon or under POLYGON_MIN_AREA; of a
// part of a cut the area counts before its edges go.
bool FinishPolygon(CPathPolygon& polygon, bool isCutPart);

#endif
