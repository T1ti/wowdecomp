#include "PathPolygon.h"
#include <cmath>
#include <cstring>
#include "Engine/Source/Tempest/cmath.h"
#include "PathingRules.h"

void CPathPolygon::SetVertices(uint32_t count, const C3Vector* vertices) {
    this->SetCount(count);

    if (count) {
        memcpy(static_cast<void*>(this->m_data), vertices, count * sizeof(C3Vector));
    }
}

void CPathPolygon::RemoveVertex(uint32_t index) {
    STORM_ASSERT(index < this->m_count);
    this->m_count--;
    memmove(static_cast<void*>(&this->m_data[index]), &this->m_data[index + 1], (this->m_count - index) * sizeof(C3Vector));
}

void CPathPolygon::Swap(CPathPolygon& other) {
    uint32_t alloc = this->m_alloc;
    uint32_t count = this->m_count;
    C3Vector* data = this->m_data;
    this->m_alloc = other.m_alloc;
    this->m_count = other.m_count;
    this->m_data = other.m_data;
    other.m_alloc = alloc;
    other.m_count = count;
    other.m_data = data;
}

// ---- Tests

double GetPolygonArea(const CPathPolygon& polygon) {
    // From the first corner: the coordinates of a map are large.
    const C3Vector& origin = polygon[0];
    double x = 0.0;
    double y = 0.0;
    double z = 0.0;

    for (uint32_t i = 1; i + 1 < polygon.Count(); i++) {
        const C3Vector& p = polygon[i];
        const C3Vector& q = polygon[i + 1];
        double ax = static_cast<double>(p.x) - origin.x;
        double ay = static_cast<double>(p.y) - origin.y;
        double az = static_cast<double>(p.z) - origin.z;
        double bx = static_cast<double>(q.x) - origin.x;
        double by = static_cast<double>(q.y) - origin.y;
        double bz = static_cast<double>(q.z) - origin.z;
        x += ay * bz - az * by;
        y += az * bx - ax * bz;
        z += ax * by - ay * bx;
    }

    return 0.5 * sqrt(x * x + y * y + z * z);
}

double GetVertexDistance(const C3Vector& a, const C3Vector& b) {
    double x = static_cast<double>(a.x) - b.x;
    double y = static_cast<double>(a.y) - b.y;
    double z = static_cast<double>(a.z) - b.z;
    return sqrt(x * x + y * y + z * z);
}

double GetPolygonNormalZ(const CPathPolygon& polygon) {
    double x = 0.0;
    double y = 0.0;
    double z = 0.0;

    // Newell's sums
    for (uint32_t i = 0; i < polygon.Count(); i++) {
        const C3Vector& p = polygon[i];
        const C3Vector& q = polygon.GetNext(i);
        x += (static_cast<double>(p.y) - q.y) * (static_cast<double>(p.z) + q.z);
        y += (static_cast<double>(p.z) - q.z) * (static_cast<double>(p.x) + q.x);
        z += (static_cast<double>(p.x) - q.x) * (static_cast<double>(p.y) + q.y);
    }

    double length = sqrt(x * x + y * y + z * z);
    return length > 1e-30 ? z / length : 0.0;
}

// ---- Planes

// A triangle whose cross product is shorter (square yards) does not count for a made polygon's normal.
static const float FAN_MIN_CROSS = 0.001f;

// The squares are added in the order of the arguments. C3Vector::Normalize has z, y, x.
static float GetLength(float a, float b, float c) {
    return CMath::sqrt_(a * a + b * b + c * c);
}

// A made polygon's triangles are (corner i, corner i + 1, last corner).
static C3Vector GetFanCross(const CPathPolygon& polygon, uint32_t triangle) {
    const C3Vector& a = polygon[triangle];
    return C3Vector::Cross(polygon[triangle + 1] - a, polygon[polygon.Count() - 1] - a);
}

static bool GetMadeNormal(const CPathPolygon& polygon, C3Vector& normal) {
    // The total has to be known first: the areas are made twice, as few polygons have many triangles.
    uint32_t triangles = polygon.Count() - 2;
    float total = 0.0f;

    for (uint32_t i = 0; i < triangles; i++) {
        C3Vector cross = GetFanCross(polygon, i);
        float length = GetLength(cross.z, cross.y, cross.x);

        if (!(length < FAN_MIN_CROSS)) {
            total += length;
        }
    }

    if (!(total > 0.0f)) {
        return false;
    }

    float inverseTotal = 1.0f / total;
    C3Vector sum;

    for (uint32_t i = 0; i < triangles; i++) {
        C3Vector cross = GetFanCross(polygon, i);
        float length = GetLength(cross.z, cross.y, cross.x);

        if (!(length < FAN_MIN_CROSS)) {
            cross.Normalize();
            sum += cross * (length * inverseTotal);
        }
    }

    float length = GetLength(sum.x, sum.z, sum.y);

    if (!(length > 0.0f)) {
        return false;
    }

    normal = sum * (1.0f / length);
    return true;
}

bool GetPolygonPlane(const CPathPolygon& polygon, bool made, C4Plane& plane) {
    if (made) {
        if (!GetMadeNormal(polygon, plane.n)) {
            return false;
        }

        plane.d = -DotXZY(plane.n, polygon[0]);
        return true;
    }

    C3Vector cross = C3Vector::Cross(polygon[1] - polygon[0], polygon[2] - polygon[0]);

    if (!(cross.SquaredMag() > 0.0f)) {
        return false;
    }

    plane.From3Pos(polygon[0], polygon[1], polygon[2]);
    return true;
}

bool GetSurfacePlane(const CPathPolygon& polygon, bool made, C4Plane& plane) {
    if (!GetPolygonPlane(polygon, made, plane)) {
        return false;
    }

    if (!made) {
        plane.d = -DotXYZ(plane.n, polygon[0]);
    }

    return true;
}

bool GetSurfacePoint(const CPathPolygon& polygon, bool made, C3Vector& point) {
    if (!made) {
        // The original's third: it moves the point by 1e-5 of its coordinates.
        point = (polygon[0] + polygon[1] + polygon[2]) * 0.33333f;
        return true;
    }

    // The centers of the triangles by their share of the area. Unlike the normal's, these areas add the squares x, z, y
    // and none is left out: the tool had two routines.
    static const float THIRD = 1.0f / 3.0f;
    uint32_t triangles = polygon.Count() - 2;
    const C3Vector& last = polygon[polygon.Count() - 1];
    float total = 0.0f;

    for (uint32_t i = 0; i < triangles; i++) {
        C3Vector cross = GetFanCross(polygon, i);
        total += GetLength(cross.x, cross.z, cross.y);
    }

    if (!(total > 0.0f)) {
        return false;
    }

    float inverseTotal = 1.0f / total;
    point = C3Vector();

    for (uint32_t i = 0; i < triangles; i++) {
        C3Vector cross = GetFanCross(polygon, i);
        float share = GetLength(cross.x, cross.z, cross.y) * inverseTotal;
        point += (polygon[i] + polygon[i + 1] + last) * THIRD * share;
    }

    return true;
}

void GetEdgePlanes(const CPathPolygon& polygon, RAISED_CORNER raised, TSGrowableArray<C4Plane>& planes) {
    uint32_t count = polygon.Count();
    double turn = 0.0;

    for (uint32_t i = 0; i < count; i++) {
        const C3Vector& p = polygon.GetPrevious(i);
        const C3Vector& q = polygon[i];
        turn += static_cast<double>(p.x) * q.y - static_cast<double>(q.x) * p.y;
    }

    float sign = turn > 0.0 ? 1.0f : -1.0f;
    planes.SetCount(count);

    for (uint32_t i = 0; i < count; i++) {
        const C3Vector& a = polygon[i];
        const C3Vector& b = polygon.GetNext(i);
        C4Plane& plane = planes[i];
        plane = MakePlane(0.0f, 0.0f, 0.0f, 0.0f);
        float ex = b.x - a.x;
        float ey = b.y - a.y;

        if (static_cast<double>(ex) * ex + static_cast<double>(ey) * ey <= 1e-12) {
            continue;
        }

        // The cross product of the edge and the way to the raised corner
        float z = raised == RAISED_CORNER_FIRST ? a.z : b.z;
        float up = (z + PATH_ROOM) - a.z;
        float ez = z - a.z;
        float nx = ex * up - ez * ex;
        float ny = ey * up - ez * ey;
        float inverse = 1.0f / CMath::sqrt_(nx * nx + ny * ny);
        plane.n.x = -ny * inverse * sign;
        plane.n.y = nx * inverse * sign;
        plane.d = -(plane.n.x * a.x + plane.n.y * a.y);
    }
}

// ---- Clips

PATHCLIP_RESULT ClipPolygon(const CPathPolygon& polygon, const C4Plane& plane, float epsilon, CPathPolygon& result) {
    float distances[CPathPolygon::MAX_VERTICES];
    uint32_t count = polygon.Count();
    bool front = false;
    bool behind = false;
    STORM_ASSERT_FATAL(count <= CPathPolygon::MAX_VERTICES);

    for (uint32_t i = 0; i < count; i++) {
        float distance = GetPlaneDistance(plane, polygon[i]);

        if (distance < epsilon && distance > -epsilon) {
            distance = 0.0f;
        }

        distances[i] = distance;
        front |= distance > 0.0f;
        behind |= distance < 0.0f;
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
            result.AddVertex(GetCrossing(polygon[i], distances[i], polygon[next], distances[next]));
        }
    }

    return result.Count() >= 3 && GetPolygonArea(result) > 1e-9 ? PATHCLIP_CUT : PATHCLIP_OUTSIDE;
}

bool FinishPolygon(CPathPolygon& polygon, bool isCutPart) {
    if (isCutPart && GetPolygonArea(polygon) < POLYGON_MIN_AREA) {
        return false;
    }

    // The edge there is after a corner went is tested next; a short closing edge loses the first corner.
    for (uint32_t i = 0; i < polygon.Count() && polygon.Count() >= 3;) {
        if (GetVertexDistance(polygon[i], polygon.GetNext(i)) < POLYGON_MIN_EDGE) {
            polygon.RemoveVertex(i + 1 == polygon.Count() ? 0 : i + 1);
        } else {
            i++;
        }
    }

    return polygon.Count() >= 3 && (isCutPart || GetPolygonArea(polygon) >= POLYGON_MIN_AREA);
}
