#include "Engine/Source/Storm/H/storm.h"
#include <cfloat>
#include <cmath>
#include <cstdint>
#include "Engine/Source/Tempest/C2Vector.h"
#include "Engine/Source/Tempest/C3Ray.h"
#include "Engine/Source/Tempest/C3Segment.h"
#include "Engine/Source/Tempest/C3Vector.h"
#include "Engine/Source/Tempest/C4Plane.h"
#include "Engine/Source/Tempest/CAaBox.h"
#include "Engine/Source/Tempest/CAaSphere.h"
#include "Engine/Source/Tempest/CMath.h"
#include "Engine/Source/Tempest/NTempest.h"

// INLINED
static float Noise2D(int32_t x, int32_t y) {
    uint32_t n = static_cast<uint32_t>(x + y * 57);
    n = (n << 13) ^ n;

    return 1.0f - ((n * (n * n * 15731 + 789221) - 771171069) & 0x7FFFFFFF) * 9.3132257e-10f;
}

// VERIFY: 717d3809 manual
// OFFSET: 0x009852A0
static float SmoothNoise2D(int32_t x, int32_t y) {
    float sides = (Noise2D(x, y + 1) + Noise2D(x, y - 1) + Noise2D(x + 1, y) + Noise2D(x - 1, y)) * 0.125f;
    float corners = (Noise2D(x + 1, y + 1) + Noise2D(x - 1, y + 1) + Noise2D(x + 1, y - 1) + Noise2D(x - 1, y - 1)) * 0.0625f;
    float center = Noise2D(x, y) * 0.25f;

    return sides + corners + center;
}

// VERIFY: 539c8248 auto
// OFFSET: 0x009854D0
static float InterpolatedNoise2D(float x, float y) {
    float floorX = floor(x);
    float fractionX = x - floorX;
    float floorY = floor(y);

    int32_t ix = static_cast<int32_t>(floorX);
    int32_t iy = static_cast<int32_t>(floorY);

    float v00 = SmoothNoise2D(ix, iy);
    float v01 = SmoothNoise2D(ix, iy + 1);
    float v10 = SmoothNoise2D(ix + 1, iy);
    float bottom = v00 + (v10 - v00) * fractionX;
    float v11 = SmoothNoise2D(ix + 1, iy + 1);
    float top = v01 + (v11 - v01) * fractionX;

    return (top - bottom) * (y - floorY) + bottom;
}

// VERIFY: c57f24fc manual
// OFFSET: 0x0078F3E0
float NTempest::Distance(const CAaBox& box, const C3Vector& point) {
    float x = box.b.x <= point.x ? (box.t.x >= point.x ? point.x : box.t.x) : box.b.x;
    float y = box.b.y <= point.y ? (box.t.y >= point.y ? point.y : box.t.y) : box.b.y;
    float z = box.b.z <= point.z ? (box.t.z >= point.z ? point.z : box.t.z) : box.b.z;
    float dy = y - point.y;
    return CMath::sqrt_(dy * dy + (x - point.x) * (x - point.x) + (z - point.z) * (z - point.z));
}

// VERIFY: 0b6b7f8b manual
// OFFSET: 0x007B4830
float NTempest::DistanceSquared(const CAaBox& box, const C2Vector& point) {
    float x = box.b.x <= point.x ? (box.t.x >= point.x ? point.x : box.t.x) : box.b.x;
    float y = box.b.y <= point.y ? (box.t.y >= point.y ? point.y : box.t.y) : box.b.y;
    float dy = y - point.y;
    return (x - point.x) * (x - point.x) + dy * dy;
}

// VERIFY: d96a0cf4 manual
// OFFSET: 0x007B48C0
float NTempest::DistanceSquared(const CAaBox& box, const C3Vector& point) {
    float x = box.b.x <= point.x ? (box.t.x >= point.x ? point.x : box.t.x) : box.b.x;
    float y = box.b.y <= point.y ? (box.t.y >= point.y ? point.y : box.t.y) : box.b.y;
    float z = box.b.z <= point.z ? (box.t.z >= point.z ? point.z : box.t.z) : box.b.z;
    float dy = y - point.y;
    float dz = z - point.z;
    return dy * dy + (x - point.x) * (x - point.x) + dz * dz;
}

// VERIFY: 5f98cf71 manual
// OFFSET: 0x00984CE0
float NTempest::DistanceSquared(const C3Segment& segment, const C3Vector& point, float* t) {
    float dx = point.x - segment.start.x;
    float dy = point.y - segment.start.y;
    float dz = point.z - segment.start.z;
    float ex = segment.end.x - segment.start.x;
    float ey = segment.end.y - segment.start.y;
    float ez = segment.end.z - segment.start.z;

    float dot = ex * dx + ez * dz + ey * dy;
    float param;

    if (dot > 0.0f) {
        float length = ex * ex + ez * ez + ey * ey;

        if (dot <= length) {
            param = dot / length;
            ex = ex * param;
            ey = ey * param;
            ez = ez * param;
        } else {
            param = 1.0f;
        }

        dx = dx - ex;
        dy = dy - ey;
        dz = dz - ez;
    } else {
        param = 0.0f;
    }

    if (t) {
        *t = param;
    }

    return dz * dz + dy * dy + dx * dx;
}

// VERIFY: 8d53c44f manual
// OFFSET: 0x00984DB0
float NTempest::DistanceFromPolygonEdge(const C3Vector& point, const C3Vector* verts, uint32_t count) {
    float best = FLT_MAX;
    uint32_t prev = count - 1;

    for (uint32_t i = 0; i < count; i++) {
        C3Segment segment;
        segment.start = verts[prev];
        segment.end = verts[i];

        float distance = CMath::sqrt_(DistanceSquared(segment, point, nullptr));

        if (best > distance) {
            best = distance;
        }

        prev = i;
    }

    return best;
}

// VERIFY: 57ad6a2c manual
// OFFSET: 0x00984E50
float NTempest::DistanceFromPolygon(const C3Vector& point, const C3Vector* verts, uint32_t count, const C4Plane& plane) {
    C3Vector hit = point;
    float dist = point.x * plane.n.x + plane.n.y * point.y + plane.n.z * point.z + plane.d;

    if (dist > 0.001) {
        C3Vector end;
        end.x = point.x - plane.n.x;
        end.y = point.y - plane.n.y;
        end.z = point.z - plane.n.z;
        Intersect(C3Ray::FromStartEnd(point, end, false), plane, nullptr, &hit, 0.01f);
    } else if (dist < -0.001) {
        C3Vector end;
        end.x = point.x + plane.n.x;
        end.y = plane.n.y + point.y;
        end.z = plane.n.z + point.z;
        Intersect(C3Ray::FromStartEnd(point, end, false), plane, nullptr, &hit, 0.01f);
    }

    if (Intersect(hit, verts, count, plane.n.MajorAxis())) {
        return fabs(point.x * plane.n.x + plane.n.y * point.y + plane.n.z * point.z + plane.d);
    }

    return DistanceFromPolygonEdge(point, verts, count);
}

// VERIFY: 390a47ef auto
// OFFSET: 0x00984F60
void RGBtoHSV(const C3Vector& rgb, C3Vector& hsv) {
    C3Vector::EAxis major = rgb.MajorAxis();
    C3Vector::EAxis minor = rgb.MinorAxis();
    const float* c = &rgb.x;

    hsv.z = c[major];
    hsv.y = c[major] == 0.0f ? 0.0f : (c[major] - c[minor]) / c[major];

    if (hsv.y == 0.0f) {
        hsv.x = -1.0f;
        return;
    }

    float delta = c[major] - c[minor];

    switch (major) {
        case C3Vector::C3AXIS_X:
            hsv.x = (rgb.y - rgb.z) / delta;
            break;

        case C3Vector::C3AXIS_Y:
            hsv.x = (rgb.z - rgb.x) / delta + 2.0f;
            break;

        case C3Vector::C3AXIS_Z:
            hsv.x = (rgb.x - rgb.y) / delta + 4.0f;
            break;
    }

    hsv.x = hsv.x * 60.0f;

    if (hsv.x < 0.0f) {
        hsv.x = hsv.x + 360.0f;
    }
}

// VERIFY: 2bd375fc auto
// OFFSET: 0x00985030
void HSVtoRGB(const C3Vector& hsv, C3Vector& rgb) {
    if (hsv.y == 0.0f) {
        rgb = C3Vector(hsv.z, hsv.z, hsv.z);
        return;
    }

    float hue = hsv.x;

    if (hue >= 360.0f) {
        hue = hue - 360.0f;
    }

    float sector = hue * 0.016666668f;
    int32_t index = CMath::fint_(sector - 0.5f);

    if (index > 5) {
        index = 5;
    }

    float fraction = sector - index;
    float saturation = hsv.y >= 1.0f ? 1.0f : hsv.y;
    float q = (1.0f - saturation * fraction) * hsv.z;
    float p = (1.0f - saturation) * hsv.z;
    float t = (1.0f - saturation * (1.0f - fraction)) * hsv.z;

    switch (index) {
        case 0:
            rgb.x = hsv.z;
            rgb.y = t;
            rgb.z = p;
            break;

        case 1:
            rgb.x = q;
            rgb.y = hsv.z;
            rgb.z = p;
            break;

        case 2:
            rgb.x = p;
            rgb.y = hsv.z;
            rgb.z = t;
            break;

        case 3:
            rgb.x = p;
            rgb.y = q;
            rgb.z = hsv.z;
            break;

        case 4:
            rgb.x = t;
            rgb.y = p;
            rgb.z = hsv.z;
            break;

        case 5:
            rgb.x = hsv.z;
            rgb.y = p;
            rgb.z = q;
            break;

        default:
            STORM_ASSERT(!("HSVtoRGB(): invalid hue")); // 3.0 (cimvector.cpp): "!(\"HSVtoRGB(): invalid hue\")"
            break;
    }
}

// VERIFY: 3f7b870d manual
// OFFSET: 0x00985580
float PerlinNoise2D(float x, float y, int32_t octaves) {
    float amplitude = 1.0f;
    float total = 0.0f;

    for (int32_t i = 0; i < octaves; i++) {
        float frequency = static_cast<float>(1 << i);
        total = InterpolatedNoise2D(x * frequency, y * frequency) * amplitude + total;
        amplitude = amplitude * 0.5f;
    }

    return total;
}
