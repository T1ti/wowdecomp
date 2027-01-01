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
#include "Engine/Source/Tempest/cmath.h"
#include "Engine/Source/Tempest/NTempest.h"

// STATIC: 0x00B2D6F4
static uint32_t s_planeAxes[3][2] = { { 1, 2 }, { 2, 0 }, { 0, 1 } };


// VERIFY: 5f23c9f8 manual
// OFFSET: 0x00982A40
bool NTempest::HitBoundingBox(const float* origin, const float* dir, const float* minB, const float* maxB, float* t, float* coord) {
    bool inside = true;
    uint8_t quadrant[3];
    float candidatePlane[3];
    float maxT[3];

    for (uint32_t i = 0; i < 3; i++) {
        if (origin[i] < minB[i]) {
            quadrant[i] = 1;
            candidatePlane[i] = minB[i];
            inside = false;
        } else if (origin[i] > maxB[i]) {
            quadrant[i] = 0;
            candidatePlane[i] = maxB[i];
            inside = false;
        } else {
            quadrant[i] = 2;
        }
    }

    if (inside) {
        *t = 0.0f;
        coord[0] = origin[0];
        coord[1] = origin[1];
        coord[2] = origin[2];
        return true;
    }

    for (uint32_t i = 0; i < 3; i++) {
        if (quadrant[i] != 2 && dir[i] != 0.0f) {
            maxT[i] = (candidatePlane[i] - origin[i]) / dir[i];
        } else {
            maxT[i] = -1.0f;
        }
    }

    uint32_t whichPlane = 0;

    for (uint32_t i = 1; i < 3; i++) {
        if (maxT[whichPlane] < maxT[i]) {
            whichPlane = i;
        }
    }

    if (maxT[whichPlane] < 0.0f) {
        return false;
    }

    *t = maxT[whichPlane];

    for (uint32_t i = 0; i < 3; i++) {
        if (whichPlane != i) {
            coord[i] = origin[i] + maxT[whichPlane] * dir[i];

            if (coord[i] < minB[i] || coord[i] > maxB[i]) {
                return false;
            }
        } else {
            coord[i] = candidatePlane[i];
        }
    }

    return true;
}

// VERIFY: cd40cde7 manual
// OFFSET: 0x00982C10
bool NTempest::Intersect2dBoxSphere(const float* minB, const float* maxB, const float* center, float radius, SolidIntersect mode) {
    float r2 = radius * radius;
    float dmin;
    float dmax;
    bool face;

    switch (mode) {
        case SOLID_NONE:
            dmin = 0.0f;
            dmax = 0.0f;
            face = false;

            for (uint32_t i = 0; i < 2; i++) {
                float a = (center[i] - minB[i]) * (center[i] - minB[i]);
                float b = (center[i] - maxB[i]) * (center[i] - maxB[i]);
                dmax += a > b ? a : b;

                if (center[i] < minB[i]) {
                    face = true;
                    dmin += a;
                } else if (center[i] > maxB[i]) {
                    face = true;
                    dmin += b;
                } else if ((a < b ? a : b) <= r2) {
                    face = true;
                }
            }

            return face && dmin <= r2 && r2 <= dmax;

        case SOLID_SPHERE:
            dmin = 0.0f;
            face = false;

            for (uint32_t i = 0; i < 2; i++) {
                if (center[i] < minB[i]) {
                    face = true;
                    dmin += (center[i] - minB[i]) * (center[i] - minB[i]);
                } else if (center[i] > maxB[i]) {
                    face = true;
                    dmin += (center[i] - maxB[i]) * (center[i] - maxB[i]);
                } else if (center[i] - minB[i] <= radius) {
                    face = true;
                } else if (maxB[i] - center[i] <= radius) {
                    face = true;
                }
            }

            return face && dmin <= r2;

        case SOLID_BOX:
            dmin = 0.0f;
            dmax = 0.0f;

            for (uint32_t i = 0; i < 2; i++) {
                float a = (center[i] - minB[i]) * (center[i] - minB[i]);
                float b = (center[i] - maxB[i]) * (center[i] - maxB[i]);
                dmax += a > b ? a : b;

                if (center[i] < minB[i]) {
                    dmin += a;
                } else if (center[i] > maxB[i]) {
                    dmin += b;
                }
            }

            return dmin <= r2 && r2 <= dmax;

        case SOLID_BOTH:
            dmin = 0.0f;

            for (uint32_t i = 0; i < 2; i++) {
                if (center[i] < minB[i]) {
                    dmin += (center[i] - minB[i]) * (center[i] - minB[i]);
                } else if (center[i] > maxB[i]) {
                    dmin += (center[i] - maxB[i]) * (center[i] - maxB[i]);
                }
            }

            return dmin <= r2;

        default:
            STORM_ASSERT(0);
            break;
    }

    return false;
}

// VERIFY: 3ff8cd75 auto
// OFFSET: 0x00982F30
bool NTempest::Intersect(const C3Ray& ray, const CAaBox& box, float* t, C3Vector* hit) {
    float tStorage;
    C3Vector lp;

    if (!t) {
        t = &tStorage;
    }

    if (!hit) {
        hit = &lp;
    }

    return HitBoundingBox(&ray.origin.x, &ray.dir.x, &box.b.x, &box.t.x, t, &hit->x);
}

// VERIFY: 6c4fc904 auto
// OFFSET: 0x00982F80
bool NTempest::Intersect2d(const CAaBox& box, const CAaSphere& sphere, SolidIntersect mode) {
    return Intersect2dBoxSphere(&box.b.x, &box.t.x, &sphere.c.x, sphere.r, mode);
}

// VERIFY: 8023e072 manual
// OFFSET: 0x00982FB0
bool NTempest::Intersect(const C3Ray& ray, const C4Plane& plane, float* t, C3Vector* hit, float tolerance) {
    float denom = ray.dir.y * plane.n.y + ray.dir.z * plane.n.z + plane.n.x * ray.dir.x;

    if (fabs(denom) < 0.0001) {
        if (fabs(ray.origin.y * plane.n.y + ray.origin.z * plane.n.z + ray.origin.x * plane.n.x + plane.d) >= tolerance) {
            return false;
        }

        if (t) {
            *t = 0.0f;
        }

        if (hit) {
            *hit = ray.origin;
        }

        return true;
    }

    if (t || hit) {
        float dist = ray.origin.x * plane.n.x + plane.n.z * ray.origin.z + plane.n.y * ray.origin.y + plane.d;
        float param = fabs(dist) >= tolerance ? -(dist / denom) : 0.0f;

        if (t) {
            *t = param;
        }

        if (hit) {
            C3Vector point;
            point.x = param * ray.dir.x + ray.origin.x;
            point.y = ray.dir.y * param + ray.origin.y;
            point.z = param * ray.dir.z + ray.origin.z;
            *hit = point;
        }
    }

    return true;
}

// VERIFY: 7ccd8e19 manual
// OFFSET: 0x009830D0
bool NTempest::Intersect(const C3Vector& point, const C3Vector* verts, uint32_t count, C3Vector::EAxis axis) {
    STORM_ASSERT(axis <= C3Vector::C3AXIS_Z);

    uint32_t u = s_planeAxes[axis][0];
    uint32_t v = s_planeAxes[axis][1];
    const float* pt = &point.x;
    const float* vtx0 = &verts[count - 1].x;
    bool yflag0 = pt[v] <= vtx0[v];
    bool inside = false;

    for (uint32_t j = 0; j < count; j++) {
        const float* vtx1 = &verts[j].x;
        bool yflag1 = pt[v] <= vtx1[v];

        if (yflag0 != yflag1) {
            if (((vtx1[u] - pt[u]) * (vtx0[v] - vtx1[v]) <= (vtx0[u] - vtx1[u]) * (vtx1[v] - pt[v])) == yflag1) {
                inside = !inside;
            }
        }

        yflag0 = yflag1;
        vtx0 = vtx1;
    }

    return inside;
}

// VERIFY: 855783c5 auto
// OFFSET: 0x00983490
bool NTempest::Intersect(const C3Ray& ray, const C3Vector* verts, const uint16_t* indices, float* t, C2Vector* uv, float tolerance) {
    float minBound = -tolerance;
    float maxBound = tolerance + 1.0f;

    const C3Vector& v0 = verts[indices[0]];
    const C3Vector& v1 = verts[indices[1]];
    const C3Vector& v2 = verts[indices[2]];

    float e1x = v1.x - v0.x;
    float e1y = v1.y - v0.y;
    float e1z = v1.z - v0.z;
    float e2x = v2.x - v0.x;
    float e2y = v2.y - v0.y;
    float e2z = v2.z - v0.z;

    float px = ray.dir.y * e2z - ray.dir.z * e2y;
    float py = ray.dir.z * e2x - e2z * ray.dir.x;
    float pz = e2y * ray.dir.x - e2x * ray.dir.y;
    float det = e1z * pz + py * e1y + px * e1x;

    if (det > -0.000001 && det < 0.000001) {
        return false;
    }

    float inv = 1.0f / det;
    float sx = ray.origin.x - v0.x;
    float sy = ray.origin.y - v0.y;
    float sz = ray.origin.z - v0.z;

    float u = (py * sy + pz * sz + sx * px) * inv;

    if (minBound > u || u > maxBound) {
        return false;
    }

    float qx = e1z * sy - sz * e1y;
    float qy = sz * e1x - e1z * sx;
    float qz = e1y * sx - e1x * sy;

    float v = (ray.dir.z * qz + ray.dir.y * qy + ray.dir.x * qx) * inv;

    if (minBound > v || v + u > maxBound) {
        return false;
    }

    if (t) {
        *t = inv * (qz * e2z + qy * e2y + qx * e2x);
    }

    if (uv) {
        uv->x = u;
        uv->y = v;
    }

    return true;
}

// VERIFY: 94d97d2a auto
// OFFSET: 0x009836B0
bool NTempest::Intersect(const C3Ray& ray, const C3Vector* verts, const uint32_t* indices, float* t, C2Vector* uv, float tolerance) {
    STORM_ASSERT(verts);

    float minBound = -tolerance;
    float maxBound = tolerance + 1.0f;

    const C3Vector& v0 = verts[indices[0]];
    const C3Vector& v1 = verts[indices[1]];
    const C3Vector& v2 = verts[indices[2]];

    float e1x = v1.x - v0.x;
    float e1y = v1.y - v0.y;
    float e1z = v1.z - v0.z;
    float e2x = v2.x - v0.x;
    float e2y = v2.y - v0.y;
    float e2z = v2.z - v0.z;

    float px = ray.dir.y * e2z - ray.dir.z * e2y;
    float py = ray.dir.z * e2x - e2z * ray.dir.x;
    float pz = e2y * ray.dir.x - e2x * ray.dir.y;
    float det = e1z * pz + py * e1y + px * e1x;

    if (det > -0.000001 && det < 0.000001) {
        return false;
    }

    float inv = 1.0f / det;
    float sx = ray.origin.x - v0.x;
    float sy = ray.origin.y - v0.y;
    float sz = ray.origin.z - v0.z;

    float u = (py * sy + pz * sz + sx * px) * inv;

    if (minBound > u || u > maxBound) {
        return false;
    }

    float qx = e1z * sy - sz * e1y;
    float qy = sz * e1x - e1z * sx;
    float qz = e1y * sx - e1x * sy;

    float v = (ray.dir.z * qz + ray.dir.y * qy + ray.dir.x * qx) * inv;

    if (minBound > v || v + u > maxBound) {
        return false;
    }

    if (t) {
        *t = inv * (qz * e2z + qy * e2y + qx * e2x);
    }

    if (uv) {
        uv->x = u;
        uv->y = v;
    }

    return true;
}
