#include <cmath>
#include "Engine/Source/Storm/H/storm.h"
#include <cstddef>
#include <cstdint>
#include <cstring>
#include "Engine/Source/Tempest/C3Spline.h"
#include "Engine/Source/Tempest/C44Matrix.h"
#include "Engine/Source/Tempest/C3Spline_Bezier3.h"
#include "Engine/Source/Tempest/C34Matrix.h"
#include "Engine/Source/Tempest/CMath.h"
#include "Engine/Source/Tempest/C3Spline_CatmullRom.h"
#include "Engine/Source/Base/CDataStore.h"

// VERIFY: f58fcef3 manual
// OFFSET: 0x004096D0
C3Spline::C3Spline() {
    this->pointCount = 0;
    this->cachedSegLengthCount = 0;
}

// INLINED
float C3Spline::GetCachedSegLength(uint32_t index) const {
    STORM_ASSERT(index < cachedSegLengthCount);

    if (index >= 25) {
        return this->extraSegLength.m_data[index - 25];
    }

    return this->cachedSegLength[index];
}

// INLINED
void C3Spline::SetCachedSegLength(float length, uint32_t index) const {
    STORM_ASSERT(index < cachedSegLengthCount);

    if (index >= 25) {
        this->extraSegLength.m_data[index - 25] = length;
    } else {
        this->cachedSegLength[index] = length;
    }
}

// VERIFY: a8388e46 manual
// OFFSET: 0x004C36F0
const C3Vector& C3Spline::Point(uint32_t pointSub) const {
    STORM_ASSERT(pointSub < pointCount);

    if (pointSub >= 25) {
        return this->extraPoints.m_data[pointSub - 25];
    }

    return this->points[pointSub];
}

// VERIFY: 6a282ff5 manual
// OFFSET: 0x004C3720
float C3Spline::LengthBeforePoint(uint32_t index) {
    float length = 0.0f;

    if (index) {
        for (uint32_t i = 0; i < index - 1; i++) {
            length += this->GetCachedSegLength(i);
        }
    }

    return length;
}

// VERIFY: 73880b5b auto
// OFFSET: 0x004C3830
void C3Spline::SetPoints(const C3Vector* points, uint32_t count) {
    this->ISetPoints(points, count);

    if (this->pointCount > 3) {
        this->IValidateCache();
        this->cachedLength = this->ILength();
    }
}

// VERIFY: 6f441caf manual
// OFFSET: 0x004C3870
void C3Spline::Pos(float t, C3Vector& pos, EvalType type) {
    if (t <= 0.0f) {
        pos = this->points[0];
        return;
    }

    if (t >= 1.0f) {
        pos = this->Point(this->pointCount - 1);
        return;
    }

    if (type == EVAL_PARAMETRIC) {
        this->IPosParametric(t, pos);
    } else if (type == EVAL_ARCLENGTH) {
        this->IPosArclength(t, pos);
    }
}

// VERIFY: 42c46af7 manual
// OFFSET: 0x004C3920
void C3Spline::Vel(float t, C3Vector& vel, EvalType type) {
    float clamped;

    if (t < 0.0f) {
        clamped = 0.0f;
    } else if (t < 1.0f) {
        clamped = t;
    } else {
        clamped = 1.0f;
    }

    if (type == EVAL_PARAMETRIC) {
        this->IVelParametric(clamped, vel);
    } else if (type == EVAL_ARCLENGTH) {
        this->IVelArclength(clamped, vel);
    }
}

// VERIFY: dbee021c manual
// OFFSET: 0x004C3980
void C3Spline::Frame(float t, C44Matrix& frame, EvalType type) {
    float clamped;

    if (t < 0.0f) {
        clamped = 0.0f;
    } else if (t < 1.0f) {
        clamped = t;
    } else {
        clamped = 1.0f;
    }

    if (type == EVAL_ARCLENGTH) {
        this->IFrameArclength(clamped, frame);
    }
}

// VERIFY: 551adffe manual
// OFFSET: 0x004C39D0
void C3Spline::Evaluate(uint32_t seg, float t, const C44Matrix& basis, C3Vector& pos) {
    const float* row = &basis.a0;

    pos.x = 0.0f;
    pos.y = 0.0f;
    pos.z = 0.0f;

    for (uint32_t i = 0; i < 4; i++) {
        float weight = ((row[0] * t + row[1]) * t + row[2]) * t + row[3];
        const C3Vector& point = this->Point(seg + i);

        pos.x += weight * point.x;
        pos.y += point.y * weight;
        pos.z += weight * point.z;

        row += 4;
    }
}

// VERIFY: 791c078d manual
// OFFSET: 0x004C3A70
void C3Spline::EvaluateDer1(uint32_t seg, float t, const C44Matrix& basis, C3Vector& vel) {
    const float* row = &basis.a0;

    vel.x = 0.0f;
    vel.y = 0.0f;
    vel.z = 0.0f;

    for (uint32_t i = 0; i < 4; i++) {
        float weight = (row[0] * t + row[1]) * t + row[2];
        const C3Vector& point = this->Point(seg + i);

        vel.x += weight * point.x;
        vel.y += point.y * weight;
        vel.z += weight * point.z;

        row += 4;
    }
}

// VERIFY: a6dddf58 auto
// OFFSET: 0x004C3B10
float C3Spline::SegLength(uint32_t seg, const C44Matrix& basis) {
    float step = 0.05f;
    float length = 0.0f;
    C3Vector prev;
    C3Vector cur;

    this->Evaluate(seg, 0.0f, basis, prev);

    for (int32_t i = C3Spline::DEFAULT_STEPS; i; i--) {
        this->Evaluate(seg, step, basis, cur);

        float dx = cur.x - prev.x;
        float dy = cur.y - prev.y;
        float dz = cur.z - prev.z;
        prev = cur;

        length = CMath::sqrt_(dx * dx + dy * dy + dz * dz) + length;
        step = step + 0.05f;
    }

    return length;
}

// VERIFY: c8ceaa76 manual
// OFFSET: 0x004C3BD0
void C3Spline::ArclengthSegT(float t, const C44Matrix& basis, uint32_t segCount, uint32_t& seg, float& segT) const {
    if (segCount <= 1) {
        seg = 0;
        segT = t;
        return;
    }

    float target = this->cachedLength * t;
    float before = 0.0f;
    seg = 0;

    do {
        float after = this->GetCachedSegLength(seg) + before;

        if (after > target) {
            break;
        }

        before = after;
        seg++;
    } while (seg < segCount - 1);

    STORM_ASSERT(GetCachedSegLength(seg) > 0.0f);
    segT = (target - before) / this->GetCachedSegLength(seg);
}

// VERIFY: 735c6cce manual
// OFFSET: 0x004C3C80
float C3Spline::ILength(uint32_t segCount) {
    float length = 0.0f;

    for (uint32_t i = 0; i < segCount; i++) {
        length += this->GetCachedSegLength(i);
    }

    return length;
}

// VERIFY: 982a9f86 manual
// OFFSET: 0x004C3D80
void C3Spline::GetPoints(C3Vector* points, uint32_t count) {
    uint32_t n = count >= this->pointCount ? this->pointCount : count;

    for (uint32_t i = 0; i < n; i++) {
        if (i >= 25) {
            break;
        }

        points[i] = this->points[i];
    }

    if (n > 25) {
        memcpy(&points[25], this->extraPoints.m_data, sizeof(C3Vector) * (n - 25));
    }
}

// VERIFY: 1e5ef38f manual
// OFFSET: 0x004C4CD0
void C3Spline::ISetPoints(const C3Vector* points, uint32_t count) {
    this->pointCount = count;

    for (uint32_t i = 0; i < count; i++) {
        if (i >= 25) {
            break;
        }

        this->points[i] = points[i];
    }

    if (count <= 25) {
        this->extraPoints.SetCount(0);
    } else {
        this->extraPoints.Set(count - 25, &points[25]);
    }
}

// VERIFY: 9a5cc932 manual
// OFFSET: 0x006EBE80
C3Spline& C3Spline::operator=(const C3Spline& source) {
    this->cachedLength = source.cachedLength;

    for (uint32_t i = 0; i < 25; i++) {
        this->points[i] = source.points[i];
    }

    this->extraPoints = source.extraPoints;
    this->pointCount = source.pointCount;

    for (uint32_t i = 0; i < 25; i++) {
        this->cachedSegLength[i] = source.cachedSegLength[i];
    }

    this->extraSegLength = source.extraSegLength;
    this->cachedSegLengthCount = source.cachedSegLengthCount;

    return *this;
}

// VERIFY: 2d50a3f0 auto
// OFFSET: 0x008E5250
SPLINE_MODE C3Spline::GetSplineMode() {
    return MODE_LINEAR;
}

// VERIFY: aa7f98b5 auto
// OFFSET: 0x00946080
uint32_t C3Spline::IGetPoints(float t, C3Vector* points, uint32_t count) {
    return 0;
}

// STATIC: 0x00AC3778
static const C44Matrix s_bezier3Basis(-1.0f, 3.0f, -3.0f, 1.0f, 3.0f, -6.0f, 3.0f, 0.0f, -3.0f, 3.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f, 0.0f);

// VERIFY: dc9fe2ff manual
// OFFSET: 0x004C3E00
void C3Spline_Bezier3::ParametricSegT(float t, uint32_t& seg, float& segT) {
    float segCount = static_cast<float>(this->pointCount / 3);

    seg = CMath::fint_(segCount * t - 0.5f);
    segT = (t - 1.0f / segCount * seg) * segCount;
}

// VERIFY: 52f16011 manual
// OFFSET: 0x004C3E70
void C3Spline_Bezier3::EvaluateDer1(uint32_t seg, float t, C3Vector& vel) {
    // STATIC: 0x00B4A308
    static const C34Matrix s_bezier3Der1 = { -3.0f, 6.0f, -3.0f, 9.0f, -12.0f, 3.0f, -9.0f, 6.0f, 0.0f, 3.0f, 0.0f, 0.0f };

    C3Spline::EvaluateDer1(3 * seg, t, C44Matrix(s_bezier3Der1), vel);
}

// VERIFY: ab3e3930 auto
// OFFSET: 0x004C3F30
float C3Spline_Bezier3::ILength() {
    return C3Spline::ILength(this->pointCount / 3);
}

// VERIFY: acbe268f manual
// OFFSET: 0x004C3F50
void C3Spline_Bezier3::IValidateCache() {
    uint32_t segCount = this->pointCount / 3;

    for (uint32_t i = 0; i < segCount; i++) {
        this->SetCachedSegLength(C3Spline::SegLength(3 * i, s_bezier3Basis), i);
    }
}

// VERIFY: 6b4b8613 auto
// OFFSET: 0x004C4880
void C3Spline_Bezier3::IPosParametric(float t, C3Vector& pos) {
    uint32_t seg;
    float segT;

    this->ParametricSegT(t, seg, segT);
    C3Spline::Evaluate(3 * seg, segT, s_bezier3Basis, pos);
}

// VERIFY: f36e188f auto
// OFFSET: 0x004C48D0
void C3Spline_Bezier3::IPosArclength(float t, C3Vector& pos) {
    uint32_t seg;
    float segT;

    this->ArclengthSegT(t, s_bezier3Basis, this->pointCount / 3, seg, segT);
    C3Spline::Evaluate(3 * seg, segT, s_bezier3Basis, pos);
}

// VERIFY: a40845ff auto
// OFFSET: 0x004C4930
void C3Spline_Bezier3::IVelParametric(float t, C3Vector& vel) {
    uint32_t seg;
    float segT;

    this->ParametricSegT(t, seg, segT);
    this->EvaluateDer1(seg, segT, vel);
}

// VERIFY: 235feadf auto
// OFFSET: 0x004C4970
void C3Spline_Bezier3::IVelArclength(float t, C3Vector& vel) {
    uint32_t seg;
    float segT;

    this->ArclengthSegT(t, s_bezier3Basis, this->pointCount / 3, seg, segT);
    this->EvaluateDer1(seg, segT, vel);
}

// VERIFY: 72cbfd7e manual
// OFFSET: 0x004C49C0
void C3Spline_Bezier3::IFrameArclength(float t, C44Matrix& frame) {
    uint32_t seg;
    float segT;

    this->ArclengthSegT(t, s_bezier3Basis, this->pointCount / 3, seg, segT);
    C3Spline::Evaluate(3 * seg, segT, s_bezier3Basis, *reinterpret_cast<C3Vector*>(&frame.d0));

    C3Vector vel(0.0f, 0.0f, 0.0f);
    this->EvaluateDer1(seg, segT, vel);

    float length = CMath::sqrt_(vel.z * vel.z + vel.y * vel.y + vel.x * vel.x);

    if (!(fabs(length) < 0.01f)) {
        float inv = 1.0f / length;
        vel.x = vel.x * inv;
        frame.a0 = vel.x;
        vel.y = vel.y * inv;
        frame.a1 = vel.y;
        vel.z = vel.z * inv;
        frame.a2 = vel.z;
    }

    frame.b0 = -frame.a1;
    frame.b1 = frame.a0;
    frame.b2 = 0.0f;

    float inv = 1.0f / CMath::sqrt_(frame.b0 * frame.b0 + frame.b1 * frame.b1);
    frame.b0 = inv * frame.b0;
    frame.b1 = inv * frame.b1;

    frame.c0 = -(frame.a2 * frame.b1);
    frame.c1 = frame.a2 * frame.b0;
    frame.c2 = frame.b1 * frame.a0 - frame.b0 * frame.a1;
}

// VERIFY: 3eb1cf44 manual
// OFFSET: 0x004C4D50
void C3Spline_Bezier3::ISetPoints(const C3Vector* points, uint32_t count) {
    uint32_t segCount = count / 3;
    this->cachedSegLengthCount = segCount;

    if (segCount > 25) {
        this->extraSegLength.SetCount(segCount - 25);
    }

    uint32_t nPoints = 3 * segCount - 3 + (segCount ? 4 : 0);
    STORM_ASSERT(nPoints <= count);
    C3Spline::ISetPoints(points, nPoints);
}

// STATIC: 0x00AC37B8
static const C44Matrix s_catmullRomBasis(-0.5f, 1.0f, -0.5f, 0.0f, 1.5f, -2.5f, 0.0f, 1.0f, -1.5f, 2.0f, 0.5f, 0.0f, 0.5f, -0.5f, 0.0f, 0.0f);

// STATIC: 0x00AC37F8
static const C34Matrix s_catmullRomDer1 = { -1.5f, 2.0f, -0.5f, 4.5f, -5.0f, 0.0f, -4.5f, 4.0f, 0.5f, 1.5f, -1.0f, 0.0f };

// VERIFY: e9bcea7f auto
// OFFSET: 0x00409740
C3Spline_CatmullRom::C3Spline_CatmullRom() {
    this->splineMode = MODE_CATMULLROM;
}

// VERIFY: 0afb68ad auto
// OFFSET: 0x00409760
SPLINE_MODE C3Spline_CatmullRom::GetSplineMode() {
    return this->splineMode;
}

// VERIFY: f3bb76de manual
// OFFSET: 0x004C3FD0
void C3Spline_CatmullRom::Evaluate(uint32_t seg, float t, C3Vector& pos) {
    if (this->splineMode != MODE_LINEAR) {
        C3Spline::Evaluate(seg, t, s_catmullRomBasis, pos);
        return;
    }

    const C3Vector& a = this->Point(seg + 1);
    const C3Vector& b = this->Point(seg + 2);
    const C3Vector& base = this->Point(seg + 1);

    C3Vector result((b.x - a.x) * t + base.x, (b.y - a.y) * t + base.y, (b.z - a.z) * t + base.z);
    pos = result;
}

// VERIFY: f0c48125 manual
// OFFSET: 0x004C40B0
float C3Spline_CatmullRom::SegLength(uint32_t seg) {
    if (this->splineMode != MODE_LINEAR) {
        return C3Spline::SegLength(seg, s_catmullRomBasis);
    }

    const C3Vector& a = this->Point(seg + 1);
    const C3Vector& b = this->Point(seg + 2);

    float dy = b.y - a.y;
    float dz = b.z - a.z;
    float dx = b.x - a.x;

    return CMath::sqrt_(dx * dx + dz * dz + dy * dy);
}

// VERIFY: 6f5dd97e manual
// OFFSET: 0x004C4140
void C3Spline_CatmullRom::ParametricSegT(float t, uint32_t& seg, float& segT) {
    float segCount = static_cast<float>(this->pointCount - 3);

    seg = CMath::fint_(segCount * t - 0.5f);
    segT = (t - 1.0f / segCount * seg) * segCount;
}

// VERIFY: 90d58011 auto
// OFFSET: 0x004C41B0
float C3Spline_CatmullRom::ILength() {
    return C3Spline::ILength(this->pointCount - 3);
}

// VERIFY: a9242506 manual
// OFFSET: 0x004C41C0
void C3Spline_CatmullRom::IValidateCache() {
    uint32_t segCount = this->pointCount - 3;

    for (uint32_t i = 0; i < segCount; i++) {
        this->SetCachedSegLength(this->SegLength(i), i);
    }
}

// VERIFY: 093a92f1 auto
// OFFSET: 0x004C4230
void C3Spline_CatmullRom::IPosArclength(float t, C3Vector& pos) {
    uint32_t seg;
    float segT;

    this->ArclengthSegT(t, s_catmullRomBasis, this->pointCount - 3, seg, segT);
    this->Evaluate(seg, segT, pos);
}

// VERIFY: 20c0de0e auto
// OFFSET: 0x004C4280
void C3Spline_CatmullRom::IPosParametric(float t, C3Vector& pos) {
    uint32_t seg;
    float segT;

    this->ParametricSegT(t, seg, segT);
    this->Evaluate(seg, segT, pos);
}

// VERIFY: 7e41051b auto
// OFFSET: 0x004C42C0
void C3Spline_CatmullRom::IVelArclength(float t, C3Vector& vel) {
    float clamped;

    if (t < 0.0f) {
        clamped = 0.0f;
    } else if (t < 1.0f) {
        clamped = t;
    } else {
        clamped = 1.0f;
    }

    uint32_t seg;
    float segT;

    this->ArclengthSegT(clamped, s_catmullRomBasis, this->pointCount - 3, seg, segT);
    C3Spline::EvaluateDer1(seg, segT, C44Matrix(s_catmullRomDer1), vel);
}

// VERIFY: f98a7b11 auto
// OFFSET: 0x004C4340
void C3Spline_CatmullRom::IVelParametric(float t, C3Vector& vel) {
    float clamped;

    if (t < 0.0f) {
        clamped = 0.0f;
    } else if (t < 1.0f) {
        clamped = t;
    } else {
        clamped = 1.0f;
    }

    uint32_t seg;
    float segT;

    this->ParametricSegT(clamped, seg, segT);
    C3Spline::EvaluateDer1(seg, segT, C44Matrix(s_catmullRomDer1), vel);
}

// VERIFY: 9b45b540 manual
// OFFSET: 0x004C43B0
void C3Spline_CatmullRom::IFrameArclength(float t, C44Matrix& frame) {
    uint32_t seg;
    float segT;

    this->ArclengthSegT(t, s_catmullRomBasis, this->pointCount - 3, seg, segT);
    this->Evaluate(seg, segT, *reinterpret_cast<C3Vector*>(&frame.d0));

    const C3Vector& a = this->Point(seg + 1);
    const C3Vector& b = this->Point(seg + 2);

    C3Vector dir(b.x - a.x, b.y - a.y, b.z - a.z);
    float dirSq = dir.z * dir.z + dir.y * dir.y + dir.x * dir.x;

    if (dirSq > 0.00000023841858f) {
        float inv = 1.0f / CMath::sqrt_(dirSq);
        dir.x = dir.x * inv;
        dir.y = dir.y * inv;
        dir.z = inv * dir.z;
    }

    if (this->splineMode != MODE_LINEAR) {
        C3Vector vel(0.0f, 0.0f, 0.0f);
        C3Spline::EvaluateDer1(seg, segT, C44Matrix(s_catmullRomDer1), vel);

        float velSq = vel.z * vel.z + vel.y * vel.y + vel.x * vel.x;

        if (velSq > 0.0001f) {
            float inv = 1.0f / CMath::sqrt_(velSq);
            vel.x = vel.x * inv;
            vel.y = vel.y * inv;
            vel.z = inv * vel.z;

            if (vel.z * dir.z + vel.y * dir.y + vel.x * dir.x < 0.5f) {
                frame.a0 = dir.x;
                frame.a1 = dir.y;
                frame.a2 = dir.z;
            } else {
                frame.a0 = vel.x;
                frame.a1 = vel.y;
                frame.a2 = vel.z;
            }
        }
    } else {
        frame.a0 = dir.x;
        frame.a1 = dir.y;
        frame.a2 = dir.z;
    }

    frame.b0 = -frame.a1;
    frame.b1 = frame.a0;
    frame.b2 = 0.0f;

    float sideSq = frame.b1 * frame.b1 + frame.b0 * frame.b0;

    if (sideSq > 0.00000023841858f) {
        float inv = 1.0f / CMath::sqrt_(sideSq);
        frame.b0 = inv * frame.b0;
        frame.b1 = inv * frame.b1;
    }

    frame.c0 = -(frame.a2 * frame.b1);
    frame.c1 = frame.a2 * frame.b0;
    frame.c2 = frame.a0 * frame.b1 - frame.a1 * frame.b0;
}

// VERIFY: 936d407a manual
// OFFSET: 0x004C4600
uint32_t C3Spline_CatmullRom::IGetPoints(float t, C3Vector* points, uint32_t count) {
    uint32_t pointCount = this->pointCount;
    uint32_t seg;
    float segT;

    this->ArclengthSegT(t, s_catmullRomBasis, pointCount - 3, seg, segT);

    uint32_t remaining = pointCount - seg - 3;

    if (!points) {
        return remaining;
    }

    if (remaining >= count) {
        remaining = count;
    }

    for (uint32_t i = 0; i < remaining; i++) {
        points[i] = this->Point(seg + 2 + i);
    }

    return remaining;
}

// VERIFY: ad1247b6 auto
// OFFSET: 0x004C4DA0
void C3Spline_CatmullRom::ISetPoints(const C3Vector* pts, uint32_t count) {
    if (count) {
        STORM_ASSERT(count > 3);
#if defined(WOWDECOMP_ASSERTIONS)
        for (uint32_t i = 1; i + 2 < count; i++) {
            STORM_ASSERT(CMath::fnotequal_((pts[i+1] - pts[i]).SquaredMag(), 0.0f));
        }
#endif
        uint32_t segCount = count - 3;
        this->cachedSegLengthCount = segCount;

        if (segCount > 25) {
            this->extraSegLength.SetCount(segCount - 25);
        }
    } else {
        this->cachedSegLengthCount = 0;
        this->extraSegLength.SetCount(0);
    }

    C3Spline::ISetPoints(pts, count);
}

// VERIFY: 4e0fa75c manual
// OFFSET: 0x004F4AE0
// 12213 inlines this from SplineMove.h; its assert names the point count numPoints.
CDataStore& operator>>(CDataStore& msg, C3Spline_CatmullRom& spline) {
    uint32_t numPoints = 0;
    msg.Get(numPoints);

    void* points;
    msg.GetDataInSitu(points, sizeof(C3Vector) * numPoints);

    uint8_t mode;
    msg.Get(mode);
    spline.splineMode = static_cast<SPLINE_MODE>(mode);

    if (numPoints) {
        bool splinePointsFitInPacket = msg.IsValid();
        STORM_ASSERT(splinePointsFitInPacket); // 12213 (SplineMove.h:135) also prints numPoints

        if (splinePointsFitInPacket) {
            spline.SetPoints(static_cast<const C3Vector*>(points), numPoints);
        }
    }

    return msg;
}
