#ifndef WOW_TOOLS_MAKEPATHING_PATHPOLYGON_H
#define WOW_TOOLS_MAKEPATHING_PATHPOLYGON_H

// The polygons of the pathing files and their arithmetic: planes, clips, the last touch.
//
// Every operation is rounded to float, and the order of a sum's terms is part of the result: Blizzard's files are
// reproduced to the last bit only this way (docs/PM4.md). Where a sum has the order of a Tempest function, that is what
// is called; the ones written out here have another. The tool is built for SSE, without contraction (/fp:precise).
// Tests that only decide (areas, lengths, slopes) are in double.
//
// x, y and z are a file's (WoW/Common/PathingDefs.h): z is the height.

#include <cstdint>
#include "Engine/Source/Storm/H/stpl.h"
#include "Engine/Source/Tempest/C3Vector.h"
#include "Engine/Source/Tempest/C4Plane.h"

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

// TSGrowableArray grows by a fixed step. Arrays that can get long double instead, or filling them copies them over and
// over.
template <class T>
inline T* NewElement(TSGrowableArray<T>& array) {
    if (array.m_count == array.m_alloc) {
        array.Reserve(array.m_alloc > 4 ? array.m_alloc : 4, 0);
    }

    return array.New();
}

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

inline C4Plane GetOpposite(const C4Plane& plane) {
    return MakePlane(-plane.n.x, -plane.n.y, -plane.n.z, -plane.d);
}

// ---- Tests

double GetPolygonArea(const CPathPolygon& polygon);
double GetVertexDistance(const C3Vector& a, const C3Vector& b);
// The z of its unit normal, by all its corners
double GetPolygonNormalZ(const CPathPolygon& polygon);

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

// 1 when the corners go round counterclockwise as seen from above, else -1
float GetPolygonTurn(const CPathPolygon& polygon);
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
    float t = distanceP / (distanceP - distanceQ);
    return C3Vector(p.x + (q.x - p.x) * t, p.y + (q.y - p.y) * t, p.z + (q.z - p.z) * t);
}

// Sutherland-Hodgman: the part of a polygon in front of a plane, which goes to result only when it is cut. A corner
// within epsilon is on the plane.
PATHCLIP_RESULT ClipPolygon(const CPathPolygon& polygon, const C4Plane& plane, float epsilon, CPathPolygon& result);

// The same by the corners' distances from the plane, which it changes. getCrossing: as GetCrossing
template <class T>
PATHCLIP_RESULT ClipPolygonByDistances(const CPathPolygon& polygon, float* distances, float epsilon, CPathPolygon& result, T getCrossing) {
    uint32_t count = polygon.Count();
    bool front = false;
    bool behind = false;

    for (uint32_t i = 0; i < count; i++) {
        if (distances[i] < epsilon && distances[i] > -epsilon) {
            distances[i] = 0.0f;
        }

        front |= distances[i] > 0.0f;
        behind |= distances[i] < 0.0f;
    }

    if (!behind) {
        return front ? PATHCLIP_INSIDE : PATHCLIP_ON_PLANE;
    }

    if (!front) {
        return PATHCLIP_OUTSIDE;
    }

    result.SetCount(0);

    for (uint32_t i = 0; i < count; i++) {
        uint32_t next = i + 1 == count ? 0 : i + 1;

        if (distances[i] >= 0.0f) {
            result.AddVertex(polygon[i]);
        }

        if ((distances[i] > 0.0f && distances[next] < 0.0f) || (distances[i] < 0.0f && distances[next] > 0.0f)) {
            result.AddVertex(getCrossing(polygon[i], distances[i], polygon[next], distances[next]));
        }
    }

    return result.Count() >= 3 && GetPolygonArea(result) > 1e-9 ? PATHCLIP_CUT : PATHCLIP_OUTSIDE;
}

// Every polygon goes through this: a model's face, a part of a cut, an output floor. An edge under POLYGON_MIN_EDGE
// loses its end, in one loop round the polygon. False when what is left is no polygon or under POLYGON_MIN_AREA; of a
// part of a cut the area counts before its edges go.
bool FinishPolygon(CPathPolygon& polygon, bool isCutPart);

#endif
