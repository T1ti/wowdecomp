#ifndef WOW_TOOLS_MAKEPATHING_PATHCUTMATH_H
#define WOW_TOOLS_MAKEPATHING_PATHCUTMATH_H

// The builds of the tool, and the arithmetic of their cut.
//
// A WMO's own floors were made once, when it was last exported, and the tool was built anew several times between 1.0
// and 3.3.5. Blizzard's tiles hold floors of all these builds. As far as they show, the builds differ in the slope limit
// and in which steps of the cut they round to float: an x87 program with 53 bits, one with SSE scalars, one that rounds
// at every statement, and one that rounds every operation (docs/PM4.md, "A model's own cut"). The versions' names say
// by when the WMOs were exported; they are inferred, as is the reason for the rounding.

#include <cstdint>
#include "PathPolygon.h"

enum PATHTOOL_VERSION {
    PATHTOOL_1_0, // WMOs unchanged since the release
    PATHTOOL_2_0, // ... since the beta of 2.0, build 5991
    PATHTOOL_2_4, // ... since 2.4, and the first ones of 3.0
    PATHTOOL_3_0A, // two WMOs of 3.0; its place in the order is a guess
    PATHTOOL_3_0, // 3.0
    PATHTOOL_3_3_5, // the patches after it, and all tiles

    NUM_PATHTOOL_VERSIONS,
};

class CPathCutMath {
    public:
    static const char* GetVersionName(PATHTOOL_VERSION version);
    // False when there is no such version
    static bool FindVersion(const char* name, PATHTOOL_VERSION& version);

    explicit CPathCutMath(PATHTOOL_VERSION version);

    // Smallest z of a walkable normal of a WMO's faces
    float GetWalkableZ() const {
        return this->m_walkableZ;
    }

    // GetPolygonPlane, GetEdgePlanes and ClipPolygon (PathPolygon.h) of the version. isCutFloor: the edges are those of
    // the floor that is cut, not of what is left of the cutter.
    bool GetPlane(const CPathPolygon& polygon, bool made, C4Plane& plane) const;
    void GetEdges(const CPathPolygon& polygon, bool isCutFloor, TSGrowableArray<C4Plane>& planes) const;
    PATHCLIP_RESULT Clip(const CPathPolygon& polygon, const C4Plane& plane, float epsilon, CPathPolygon& result) const;
    // n . p, added x, z, y
    float GetDotXZY(const C3Vector& n, const C3Vector& p) const;

    private:
    // The steps that a version leaves unrounded. Vectors, and what is stored of a plane or a polygon, never are.
    enum KEPT : uint32_t {
        KEPT_NONE = 0x0,
        KEPT_PRODUCT = 0x1, // the products of a dot or cross product, and all but its last sum
        KEPT_DOT = 0x2, // a dot product, before the plane's distance is added
        KEPT_SQUARE = 0x4, // the squares under a length's root
        KEPT_FAN_SQUARE = 0x8, // ... of the triangles of a made polygon
        KEPT_SUM = 0x10, // the first two of them added
        KEPT_SQUARES = 0x20, // all of them added
        KEPT_LENGTH = 0x40, // the root
        KEPT_FACE_LENGTH = 0x80, // ... of the normal of a model's triangle
        KEPT_INVERSE = 0x100, // 1 / length
        KEPT_FAN_INVERSE = 0x200, // ... of the triangles of a made polygon
        KEPT_ADDED = 0x400, // a triangle's area as it goes into the total
        KEPT_LERP = 0x800, // the steps of p + (q - p) * t, but for t
        KEPT_T = 0x1000, // t
        KEPT_SIDE = 0x2000, // the normal of an edge's plane of the cut floor, when the distance is made of it
    };

    struct VERSION {
        const char* name;
        float walkableZ;
        uint32_t kept;
    };

    static const VERSION s_versions[NUM_PATHTOOL_VERSIONS];

    float m_walkableZ;
    uint32_t m_kept;

    double Round(double value, KEPT step) const {
        return this->m_kept & step ? value : static_cast<float>(value);
    }

    double GetDot(double first, double second, double third) const;
    // The squares are added in the order of the arguments.
    double GetLength(float a, float b, float c, KEPT square, KEPT root) const;
    C3Vector GetCross(const C3Vector& a, const C3Vector& b, const C3Vector& c) const;
    bool GetMadeNormal(const CPathPolygon& polygon, C3Vector& normal) const;
};

#endif
