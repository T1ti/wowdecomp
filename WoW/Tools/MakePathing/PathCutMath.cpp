#include "PathCutMath.h"
#include <cmath>
#include "PathingRules.h"

// See PathCutMath.h. A step is computed in double precision and then rounded or not: for a single operation on floats
// that gives what the operation in float does.

const CPathCutMath::VERSION CPathCutMath::s_versions[NUM_PATHTOOL_VERSIONS] = {
    { "1.0", PATH_WALKABLE_Z_1_0,
        KEPT_PRODUCT | KEPT_DOT | KEPT_SQUARE | KEPT_FAN_SQUARE | KEPT_SUM | KEPT_SQUARES | KEPT_LENGTH | KEPT_FACE_LENGTH | KEPT_INVERSE | KEPT_FAN_INVERSE | KEPT_ADDED | KEPT_LERP | KEPT_T
            | KEPT_SIDE },
    { "2.0", PATH_WALKABLE_Z,
        KEPT_PRODUCT | KEPT_DOT | KEPT_SQUARE | KEPT_FAN_SQUARE | KEPT_SUM | KEPT_SQUARES | KEPT_LENGTH | KEPT_FACE_LENGTH | KEPT_INVERSE | KEPT_FAN_INVERSE | KEPT_ADDED | KEPT_LERP | KEPT_T
            | KEPT_SIDE },
    { "2.4", PATH_WALKABLE_Z, KEPT_SQUARE | KEPT_SUM | KEPT_SQUARES | KEPT_LENGTH | KEPT_FACE_LENGTH | KEPT_FAN_INVERSE },
    { "3.0a", PATH_WALKABLE_Z, KEPT_SQUARE | KEPT_SUM | KEPT_SQUARES | KEPT_LENGTH | KEPT_FAN_INVERSE },
    { "3.0", PATH_WALKABLE_Z, KEPT_PRODUCT | KEPT_SQUARE | KEPT_FAN_SQUARE | KEPT_SUM | KEPT_LERP },
    { "3.3.5", PATH_WALKABLE_Z, KEPT_NONE },
};

const char* CPathCutMath::GetVersionName(PATHTOOL_VERSION version) {
    return s_versions[version].name;
}

bool CPathCutMath::FindVersion(const char* name, PATHTOOL_VERSION& version) {
    for (uint32_t i = 0; i < NUM_PATHTOOL_VERSIONS; i++) {
        if (!SStrCmpI(s_versions[i].name, name, STORM_MAX_STR)) {
            version = static_cast<PATHTOOL_VERSION>(i);
            return true;
        }
    }

    return false;
}

CPathCutMath::CPathCutMath(PATHTOOL_VERSION version) : m_walkableZ(s_versions[version].walkableZ), m_kept(s_versions[version].kept) {
}

double CPathCutMath::GetDot(double first, double second, double third) const {
    double sum = this->Round(this->Round(first, KEPT_PRODUCT) + this->Round(second, KEPT_PRODUCT), KEPT_PRODUCT);
    return this->Round(sum + this->Round(third, KEPT_PRODUCT), KEPT_DOT);
}

float CPathCutMath::GetDotXZY(const C3Vector& n, const C3Vector& p) const {
    return static_cast<float>(this->GetDot(static_cast<double>(n.x) * p.x, static_cast<double>(n.z) * p.z, static_cast<double>(n.y) * p.y));
}

double CPathCutMath::GetLength(float a, float b, float c, KEPT square, KEPT root) const {
    double sum = this->Round(this->Round(static_cast<double>(a) * a, square) + this->Round(static_cast<double>(b) * b, square), KEPT_SUM);
    return this->Round(sqrt(this->Round(sum + this->Round(static_cast<double>(c) * c, square), KEPT_SQUARES)), root);
}

// (b - a) x (c - a)
C3Vector CPathCutMath::GetCross(const C3Vector& a, const C3Vector& b, const C3Vector& c) const {
    C3Vector u = b - a;
    C3Vector v = c - a;
    return C3Vector(static_cast<float>(this->Round(static_cast<double>(u.y) * v.z, KEPT_PRODUCT) - this->Round(static_cast<double>(u.z) * v.y, KEPT_PRODUCT)),
        static_cast<float>(this->Round(static_cast<double>(u.z) * v.x, KEPT_PRODUCT) - this->Round(static_cast<double>(u.x) * v.z, KEPT_PRODUCT)),
        static_cast<float>(this->Round(static_cast<double>(u.x) * v.y, KEPT_PRODUCT) - this->Round(static_cast<double>(u.y) * v.x, KEPT_PRODUCT)));
}

static C3Vector Scale(const C3Vector& vector, double scale) {
    return C3Vector(static_cast<float>(vector.x * scale), static_cast<float>(vector.y * scale), static_cast<float>(vector.z * scale));
}

bool CPathCutMath::GetMadeNormal(const CPathPolygon& polygon, C3Vector& normal) const {
    uint32_t triangles = polygon.Count() - 2;
    const C3Vector& last = polygon[polygon.Count() - 1];
    float total = 0.0f;

    for (uint32_t i = 0; i < triangles; i++) {
        C3Vector cross = this->GetCross(polygon[i], polygon[i + 1], last);
        double length = this->GetLength(cross.z, cross.y, cross.x, KEPT_FAN_SQUARE, KEPT_LENGTH);

        if (!(length < FAN_MIN_CROSS)) {
            total = static_cast<float>(total + this->Round(length, KEPT_ADDED));
        }
    }

    if (!(total > 0.0f)) {
        return false;
    }

    float inverseTotal = 1.0f / total;
    C3Vector sum;

    for (uint32_t i = 0; i < triangles; i++) {
        C3Vector cross = this->GetCross(polygon[i], polygon[i + 1], last);
        double length = this->GetLength(cross.z, cross.y, cross.x, KEPT_FAN_SQUARE, KEPT_LENGTH);

        if (!(length < FAN_MIN_CROSS)) {
            sum += Scale(cross, this->Round(1.0 / length, KEPT_FAN_INVERSE)) * (static_cast<float>(length) * inverseTotal);
        }
    }

    double length = this->GetLength(sum.x, sum.z, sum.y, KEPT_SQUARE, KEPT_LENGTH);

    if (!(length > 0.0)) {
        return false;
    }

    normal = Scale(sum, this->Round(1.0 / length, KEPT_INVERSE));
    return true;
}

bool CPathCutMath::GetPlane(const CPathPolygon& polygon, bool made, C4Plane& plane) const {
    if (this->m_kept == KEPT_NONE) {
        return GetPolygonPlane(polygon, made, plane);
    }

    if (made) {
        if (!this->GetMadeNormal(polygon, plane.n)) {
            return false;
        }
    } else {
        C3Vector cross = this->GetCross(polygon[0], polygon[1], polygon[2]);
        double length = this->GetLength(cross.z, cross.y, cross.x, KEPT_SQUARE, KEPT_FACE_LENGTH);

        if (!(length > 0.0)) {
            return false;
        }

        plane.n = Scale(cross, this->Round(1.0 / length, KEPT_INVERSE));
    }

    plane.d = -this->GetDotXZY(plane.n, polygon[0]);
    return true;
}

void CPathCutMath::GetEdges(const CPathPolygon& polygon, bool isCutFloor, TSGrowableArray<C4Plane>& planes) const {
    GetEdgePlanes(polygon, RAISED_CORNER_FIRST, planes);

    if (this->m_kept == KEPT_NONE) {
        return;
    }

    float sign = GetPolygonTurn(polygon);

    for (uint32_t i = 0; i < planes.Count(); i++) {
        C4Plane& plane = planes[i];

        if (!HasEdgePlane(plane)) {
            continue;
        }

        // The cross product of the edge and the way straight up from its first corner
        const C3Vector& a = polygon[i];
        const C3Vector& b = polygon.GetNext(i);
        float up = (a.z + PATH_ROOM) - a.z;
        float x = (b.x - a.x) * up;
        float y = (b.y - a.y) * up;
        double squares = this->Round(this->Round(static_cast<double>(x) * x, KEPT_SQUARE) + this->Round(static_cast<double>(y) * y, KEPT_SQUARE), KEPT_SQUARES);
        double inverse = this->Round(1.0 / this->Round(sqrt(squares), KEPT_LENGTH), KEPT_INVERSE);
        double nx = -y * inverse * sign;
        double ny = x * inverse * sign;
        plane.n.x = static_cast<float>(nx);
        plane.n.y = static_cast<float>(ny);

        if (!isCutFloor || !(this->m_kept & KEPT_SIDE)) {
            nx = plane.n.x;
            ny = plane.n.y;
        }

        plane.d = -static_cast<float>(this->Round(nx * a.x, KEPT_PRODUCT) + this->Round(ny * a.y, KEPT_PRODUCT));
    }
}

PATHCLIP_RESULT CPathCutMath::Clip(const CPathPolygon& polygon, const C4Plane& plane, float epsilon, CPathPolygon& result) const {
    if (this->m_kept == KEPT_NONE) {
        return ClipPolygon(polygon, plane, epsilon, result);
    }

    float distances[CPathPolygon::MAX_VERTICES];
    STORM_ASSERT_FATAL(polygon.Count() <= CPathPolygon::MAX_VERTICES);

    for (uint32_t i = 0; i < polygon.Count(); i++) {
        const C3Vector& p = polygon[i];
        distances[i] = static_cast<float>(this->GetDot(static_cast<double>(plane.n.x) * p.x, static_cast<double>(plane.n.y) * p.y, static_cast<double>(plane.n.z) * p.z) + plane.d);
    }

    return ClipPolygonByDistances(polygon, distances, epsilon, result, [this](const C3Vector& p, float distanceP, const C3Vector& q, float distanceQ) {
        double t = this->Round(distanceP / this->Round(static_cast<double>(distanceP) - distanceQ, KEPT_LERP), KEPT_T);
        const auto lerp = [this, t](float from, float to) {
            return static_cast<float>(from + this->Round(this->Round(static_cast<double>(to) - from, KEPT_LERP) * t, KEPT_LERP));
        };

        return C3Vector(lerp(p.x, q.x), lerp(p.y, q.y), lerp(p.z, q.z));
    });
}
