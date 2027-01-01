#ifndef WOW_SOURCE_WORLDCOMMON_WORLDMATH_H
#define WOW_SOURCE_WORLDCOMMON_WORLDMATH_H

#include <cstdint>
#include <windows.h>

class C2Vector;
class C33Matrix;
class C3Vector;
class C44Matrix;
class CAaBox;

class C4Plane;

// The world's geometry, in the library the client shared with the tools: it calls nothing of the client's. 0.5.3 builds
// it from WoW\Source\WorldCommon\WorldMath.cpp into WorldCommon.lib. 3.3.5 links it (0x7F9320 to 0x7F9C90) where 0.5.3
// linked WorldCommon.lib, after GameClient.lib and before MagicClient.lib, not in WorldClient's range.
class CWorldMath {
    public:
    static void TransformAABox(const C44Matrix& m, CAaBox& src, CAaBox& nBox);
    static void MakeAaBox(CAaBox& box, const C3Vector& center, const float* size);
    static void TransformAABoxInner(const float* row1, const float* row0, CAaBox& dst, CAaBox& src, const float* row2);
    static void TransformAABox(C33Matrix& m, CAaBox& src, CAaBox& nBox);
    static bool VectorIntersectAABox2(const CAaBox& box, const C3Vector& start, const C3Vector& end);
    static int32_t ComputeAaBoxOutcode(CAaBox* box, C3Vector* point);
    static float DistanceSquaredFromEdge(const C2Vector& a, const C2Vector& b, const C2Vector& point);
    static int32_t PointInPolygon(int32_t count, const C2Vector* points, const C2Vector& point, float* distance);
    static void ClipVertexListToPlane(const C3Vector* verts, uint32_t count, C3Vector* out, uint32_t& outCount, const C4Plane& plane, float epsilon, BOOL keepCoplanar);
};

#endif
