#include "WowEdit/Source/App/WowEditPick.h"

#ifdef WOWDECOMP_TOOL_FEATURES

#include <algorithm>
#include <cmath>
#include <cstring>
#include "Engine/Source/Model2/M2Model.h"
#include "Engine/Source/Model2/M2Scene.h"
#include "Engine/Source/Services/Camera.h"
#include "Engine/Source/Tempest/C2Vector.h"
#include "Engine/Source/Tempest/C3Segment.h"
#include "Engine/Source/Tempest/cmath.h"
#include "WoW/Source/WorldClient/CMap.h"
#include "WoW/Source/WorldClient/CMapObj.h"
#include "WoW/Source/WorldClient/CWorldMath.h"
#include "WoW/Source/WorldClient/MapBaseObj.h"
#include "WoW/Source/WorldClient/CMapChunk.h"
#include "WoW/Source/WorldClient/MapObjDef.h"
#include "WoW/Source/WorldClient/MapObjGroup.h"
#include "WoW/Source/WorldClient/Types.h"
#include "WoW/Source/WorldClient/WorldEditHooks.h"
#include "WoW/Common/MapDefs.h"

// See WowEditPick.h.

bool WowEditPickRay(float x, float y, const C3Vector& cameraPosition, C3Vector& start, C3Vector& end) {
    if (!(x >= 0.0f && x <= 1.0f && y >= 0.0f && y <= 1.0f)) {
        return false;
    }

    // Camera-relative, as the world's projection this frame.
    CameraGetLineSegment(x, y, &start, &end);
    start += cameraPosition;
    end += cameraPosition;
    return true;
}

static const CMapChunk* ChunkAt(const C3Vector& point) {
    if (!World::IsValidPosition(point, 0.0f)) {
        return nullptr;
    }

    const C2Vector xy(point.x, point.y);
    return CMap::GetChunkAtPosition(&xy);
}

float WowEditPickTerrain(const C3Vector& start, const C3Vector& end, const CMapChunk** chunk) {
    C3Vector hit;
    float distance = 1.0f;

    if (!World::Intersect(start, end, &hit, &distance, WORLD_QUERY_TERRAIN, nullptr)) {
        distance = 1.0f;
    }

    if (chunk) {
        *chunk = distance < 1.0f ? ChunkAt(hit) : nullptr;
    }

    return distance;
}

// ---- The terrain through its holes

// How far apart the samples along the ray are, in yards, and the most of them (past that they spread out), then the
// halvings that close in on the crossing between the last sample above the ground and the first below.
static const float THROUGH_HOLES_STEP = 1.0f;
static const int32_t THROUGH_HOLES_MAX_SAMPLES = 4096;
static const int32_t THROUGH_HOLES_HALVINGS = 16;

// The terrain's height at a point from the loaded chunk's heights, as if it had no holes: the cell's four triangles
// around its center vertex, as CMapChunk::CreateIndices builds them (left C TL BL, top C TR TL, right C BR TR, bottom
// C BL BR). False off the loaded terrain.
static bool HeightThroughHoles(float x, float y, float* height) {
    if (!(fabsf(x) < HALF_WORLD_SIZE && fabsf(y) < HALF_WORLD_SIZE)) {
        return false;
    }

    const C2Vector xy(x, y);
    const CMapChunk* chunk = CMap::GetChunkAtPosition(&xy);
    if (!chunk || !chunk->height) {
        return false;
    }

    // In cells from the chunk's top left corner: u along world -y (the columns), v along world -x (the rows).
    const float u = (chunk->topLeftCoords.y - y) / SMOLTILE_SIZE;
    const float v = (chunk->topLeftCoords.x - x) / SMOLTILE_SIZE;
    const int32_t col = std::min(TERRAIN_TILES_PER_CHUNK_AXIS - 1, std::max(0, static_cast<int32_t>(floorf(u))));
    const int32_t row = std::min(TERRAIN_TILES_PER_CHUNK_AXIS - 1, std::max(0, static_cast<int32_t>(floorf(v))));
    const float dx = std::min(1.0f, std::max(0.0f, u - col)) - 0.5f;
    const float dy = std::min(1.0f, std::max(0.0f, v - row)) - 0.5f;

    const float* cell = chunk->height + row * TERRAIN_CHUNK_VERTEX_ROW_STRIDE + col;
    const float topLeft = cell[0];
    const float topRight = cell[1];
    const float center = cell[TERRAIN_VERTICES_PER_CHUNK_AXIS];
    const float bottomLeft = cell[TERRAIN_CHUNK_VERTEX_ROW_STRIDE];
    const float bottomRight = cell[TERRAIN_CHUNK_VERTEX_ROW_STRIDE + 1];

    // Within the triangle toward the nearest edge: s from the center (0) to the edge (1), t along the edge from its first
    // corner (0) to its second (1); s * t is linear in dx and dy, so the height is the triangle's plane.
    float local = center;
    const float ax = fabsf(dx);
    const float ay = fabsf(dy);

    if (ax >= ay && ax > 0.0f) {
        const float first = dx < 0.0f ? topLeft : topRight;
        const float second = dx < 0.0f ? bottomLeft : bottomRight;
        const float s = 2.0f * ax;
        const float st = ax + dy;
        local = center + s * (first - center) + st * (second - first);
    } else if (ay > 0.0f) {
        const float first = dy < 0.0f ? topLeft : bottomLeft;
        const float second = dy < 0.0f ? topRight : bottomRight;
        const float s = 2.0f * ay;
        const float st = ay + dx;
        local = center + s * (first - center) + st * (second - first);
    }

    *height = chunk->topLeftCoords.z + local;
    return true;
}

bool WowEditPickTerrainThroughHoles(const C3Vector& start, const C3Vector& end, C3Vector& point) {
    // The solid terrain bounds the search: a crossing through a hole can only be nearer.
    C3Vector hit;
    float limit = 1.0f;
    const bool solid = World::Intersect(start, end, &hit, &limit, WORLD_QUERY_TERRAIN, nullptr) && World::IsValidPosition(hit, 0.0f);
    if (!solid) {
        limit = 1.0f;
    }

    const C3Vector ray = end - start;
    const float length = ray.Mag() * limit;
    const int32_t samples = std::max(1, std::min(THROUGH_HOLES_MAX_SAMPLES, static_cast<int32_t>(length / THROUGH_HOLES_STEP)));
    float aboveAt = -1.0f; // the last sample above the ground, as a fraction of the ray

    for (int32_t i = 0; i <= samples; i++) {
        const float t = limit * static_cast<float>(i) / static_cast<float>(samples);
        const C3Vector sample = start + ray * t;
        float ground;

        if (!HeightThroughHoles(sample.x, sample.y, &ground)) {
            aboveAt = -1.0f;
            continue;
        }

        if (sample.z > ground) {
            aboveAt = t;
            continue;
        }

        if (aboveAt < 0.0f) {
            continue;
        }

        float low = aboveAt;
        float high = t;

        for (int32_t j = 0; j < THROUGH_HOLES_HALVINGS; j++) {
            const float middle = 0.5f * (low + high);
            const C3Vector probe = start + ray * middle;

            if (HeightThroughHoles(probe.x, probe.y, &ground) && probe.z > ground) {
                low = middle;
            } else {
                high = middle;
            }
        }

        point = start + ray * high;
        HeightThroughHoles(point.x, point.y, &point.z);
        return true;
    }

    if (solid) {
        point = hit;
    }

    return solid;
}

// ---- WMO faces by the side they face

// How far past a face that does not count the ray goes on, in yards.
static const float SKIPPED_FACE_STEP = 0.01f;
// The most faces that do not count along a ray in one group.
static const uint32_t MAX_SKIPPED_FACES = 64;

// The steepest ground a creature stands on: the cosine of 80 degrees. The client moves the units the server controls
// (creatures) with a limit of their own (Collide.cpp: IsTooSteepForUnit, IsSlopeFallable): they stand and land on
// surfaces up to 80 degrees steep, where the player (client controlled) slides off past 50 (cos 0.64278764).
static const float WALKABLE_COS = 0.17364818f;

static float Dot(const C3Vector& a, const C3Vector& b) {
    return a.x * b.x + a.y * b.y + a.z * b.z;
}

// The side a WMO face faces, by its winding: counterclockwise seen from the front. 3.3.5's WMOs bear it out: on 60 of
// their groups the winding and the vertex normals (MONR) agree on 99.7% of the faces, collision-only ones included.
static C3Vector FaceNormal(const CMapObjGroup* group, int32_t face) {
    const uint16_t* indices = &group->indices[3 * face];
    const C3Vector a = group->vertexList[indices[1]] - group->vertexList[indices[0]];
    const C3Vector b = group->vertexList[indices[2]] - group->vertexList[indices[0]];
    return C3Vector(a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x);
}

// Which WMO faces a ray can stop on.
enum WMOFACES {
    // Those it meets from the front (see-through WMOs: a wall seen from behind is not drawn).
    WMOFACES_FRONT,
    // Those a creature can stand on, from either side: facing up, at most as steep as the client lets one walk (the top
    // of a bridge, not its underside nor a wall).
    WMOFACES_WALKABLE,
};

// CMap::VectorIntersect's WMO pass, for the faces that count: a face that does not lets the ray go on
// (CMapObjGroup::Intersect again, from just past it). With see-through WMOs, the groups they leave out are not tested.
// The nearest face nearer than *distance (which it lowers) wins.
static bool IntersectMapObjFaces(const C3Vector& start, const C3Vector& end, uint32_t flags, WMOFACES faces, float* distance, CMapObjDef** hitDef) {
    const uint16_t ignoreFlags = static_cast<uint16_t>(CMapObj::CreateWmoIgnoreFlags(flags));
    C3Vector s = start;
    C3Vector e = end;
    bool found = false;

    for (CMapObjDef* def = CMap::mapObjDefHash.m_fulllist.Head(); def; def = CMap::mapObjDefHash.m_fulllist.Next(def)) {
        CMapObj* mapObj = def->mapObj;

        if ((def->flags & MAPOBJ_FLAG_NO_HITTEST) || !mapObj || !mapObj->isGroupLoaded || !CWorldMath::VectorIntersectAABox2(def->bbox, s, e)) {
            continue;
        }

        const C3Vector localStart = start * def->invMat;
        const C3Vector localEnd = end * def->invMat;
        const C3Vector direction = localEnd - localStart;
        const float length = CMath::sqrt_(Dot(direction, direction));
        // The world's up in the WMO's space.
        const C3Vector up = C3Vector(0.0f, 0.0f, 1.0f) * def->invMat - C3Vector(0.0f, 0.0f, 0.0f) * def->invMat;

        if (length <= 0.0f) {
            continue;
        }

        const uint32_t groupCount = def->defGroups.m_count == 0xFFFFFFFF ? def->defGroups.m_dynamic.m_count : def->defGroups.m_count;

        for (uint32_t i = 0; i < groupCount; i++) {
            if (!mapObj->IsGroupLoaded(i) || WorldEditHidesMapObjGroup(mapObj, i) || !CWorldMath::VectorIntersectAABox2(def->defGroups[i]->aaBox, s, e)) {
                continue;
            }

            CMapObjGroup* group = mapObj->GetGroup(i, 0);
            float from = 0.0f;

            for (uint32_t skipped = 0; skipped < MAX_SKIPPED_FACES && from < *distance; skipped++) {
                C3Segment segment;
                segment.start = localStart + direction * from;
                segment.end = localEnd;
                float t = (*distance - from) / (1.0f - from);
                int32_t face = -1;

                if (!group->Intersect(segment, &t, 0, ignoreFlags, &face) || face < 0) {
                    break;
                }

                const float at = from + t * (1.0f - from);
                const C3Vector normal = FaceNormal(group, face);

                if (faces == WMOFACES_FRONT ? Dot(normal, direction) < 0.0f : Dot(normal, up) > WALKABLE_COS * CMath::sqrt_(Dot(normal, normal) * Dot(up, up))) {
                    *distance = at;
                    *hitDef = def;
                    found = true;
                    break;
                }

                from = at + SKIPPED_FACE_STEP / length;
            }
        }
    }

    return found;
}

// The M2s CMap::VectorIntersect finds by the map objects' groups, with no WMO face in the way (the WMO pass above
// does those), then those on the chunks the ray crosses (CMap::VectorIntersectTerrain). The owner of the nearest hit
// nearer than *distance (which it lowers), or null.
static CMapBaseObj* IntersectModelsOnly(const C3Vector& start, const C3Vector& end, uint32_t m2Flags, float* distance) {
    C3Vector s = start;
    C3Vector e = end;
    CM2Scene* scene = World::s_m2Scene;
    CMapBaseObj* owner = nullptr;
    float t = *distance;

    CMap::s_queryTag++;
    scene->m_lastHit.m_model = nullptr;

    if (CMap::VectorIntersect(&s, &e, m2Flags, MAPOBJ_FLAG_NO_HITTEST, &t, nullptr, nullptr, nullptr, nullptr) && scene->m_lastHit.m_model && t < *distance) {
        *distance = t;
        owner = static_cast<CMapBaseObj*>(scene->m_lastHitOwner);
    }

    scene->m_lastHit.m_model = nullptr;
    t = *distance;

    if (CMap::VectorIntersectTerrain(&s, &e, &t, m2Flags, nullptr) && scene->m_lastHit.m_model && t < *distance) {
        *distance = t;
        owner = static_cast<CMapBaseObj*>(scene->m_lastHitOwner);
    }

    return owner;
}

// ---- Ground

// How far past the first surface the view sees there a cursor's ground may be, in yards: a collision floor just under
// a drawn one, the foot of the wall the cursor is on.
static const float VISIBLE_GROUND_MARGIN = 1.0f;
// How far beside the ray the rays that find a surface's slope go, in yards.
static const float SLOPE_PROBE = 0.25f;
// The most M2 collision faces too steep to stand on that a ray goes through.
static const uint32_t MAX_STEEP_MODEL_FACES = 8;

static float Length(const C3Vector& v) {
    return CMath::sqrt_(Dot(v, v));
}

// The M2s' collision: those CMap::VectorIntersect finds by the map objects' groups (no WMO flag: no WMO face counts),
// then those on the chunks the ray crosses. The second pass (CM2Scene::EndHitTestCollisionWorld) leaves the M2 scene's
// last hit as it was, so only the distance tells. The nearest hit before 'limit', or 1.
static float IntersectModelCollision(const C3Vector& start, const C3Vector& end, float limit) {
    C3Vector s = start;
    C3Vector e = end;
    float t = limit;
    float hit = t;

    CMap::s_queryTag++;

    if (CMap::VectorIntersect(&s, &e, WORLD_QUERY_M2_COLLISION, MAPOBJ_FLAG_NO_HITTEST, &hit, nullptr, nullptr, nullptr, nullptr) && hit < t) {
        t = hit;
    }

    hit = t;

    if (CMap::VectorIntersectTerrain(&s, &e, &hit, WORLD_QUERY_M2_COLLISION, nullptr) && hit < t) {
        t = hit;
    }

    return t < limit ? t : 1.0f;
}

static float IntersectTerrainBefore(const C3Vector& start, const C3Vector& end, float limit) {
    const float t = WowEditPickTerrain(start, end);
    return t < limit ? t : 1.0f;
}

// Whether a creature can stand where a ray meets the terrain or an M2's collision at 't', which tell no face: the
// plane through that hit and those of two rays beside it (the same test, up to 'limit'), facing the ray's start. Where
// a ray beside it misses (an edge), it can.
static bool IsWalkableAt(float (*intersect)(const C3Vector&, const C3Vector&, float), const C3Vector& start, const C3Vector& end, float t, float limit) {
    const C3Vector direction = end - start;
    const float length = Length(direction);

    if (length <= 0.0f) {
        return true;
    }

    // Two directions square to the ray: across it level, then up along its plane (across the world's x axis for a
    // vertical ray).
    C3Vector across(direction.y, -direction.x, 0.0f);

    if (Length(across) < 0.001f * length) {
        across = C3Vector(1.0f, 0.0f, 0.0f);
    }

    across = across * (SLOPE_PROBE / Length(across));
    C3Vector along(direction.y * across.z - direction.z * across.y, direction.z * across.x - direction.x * across.z, direction.x * across.y - direction.y * across.x);
    along = along * (SLOPE_PROBE / Length(along));

    const C3Vector point = start + direction * t;
    const float reach = limit < 1.0f ? limit : 1.0f;
    const float t1 = intersect(start + across, end + across, reach);
    const float t2 = intersect(start + along, end + along, reach);

    if (t1 >= 1.0f || t2 >= 1.0f) {
        return true;
    }

    const C3Vector a = start + across + direction * t1 - point;
    const C3Vector b = start + along + direction * t2 - point;
    C3Vector normal(a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x);
    const float normalLength = Length(normal);

    if (normalLength <= 0.0f) {
        return true;
    }

    if (Dot(normal, direction) > 0.0f) {
        normal = normal * -1.0f;
    }

    return normal.z > WALKABLE_COS * normalLength;
}

// The nearest ground before 'limit': the terrain and the M2s' collision where a creature can stand there, the WMOs'
// walkable collision faces. Steeper surfaces let the ray go on.
static float IntersectGround(const C3Vector& start, const C3Vector& end, float limit) {
    float t = IntersectTerrainBefore(start, end, limit);

    if (t < 1.0f && !IsWalkableAt(IntersectTerrainBefore, start, end, t, limit)) {
        t = 1.0f;
    }

    float best = t < limit ? t : limit;
    CMapObjDef* def = nullptr;
    IntersectMapObjFaces(start, end, WORLD_QUERY_WMO_COLLISION, WMOFACES_WALKABLE, &best, &def);

    const float length = Length(end - start);
    float from = 0.0f;

    for (uint32_t skipped = 0; skipped < MAX_STEEP_MODEL_FACES && from < best && length > 0.0f; skipped++) {
        const C3Vector s = start + (end - start) * from;
        const float hit = IntersectModelCollision(s, end, (best - from) / (1.0f - from));

        if (hit >= 1.0f) {
            break;
        }

        const float at = from + hit * (1.0f - from);

        if (IsWalkableAt(IntersectModelCollision, start, end, at, limit)) {
            best = at;
            break;
        }

        from = at + SKIPPED_FACE_STEP / length;
    }

    return best < limit ? best : 1.0f;
}

static bool GroundPoint(const C3Vector& start, const C3Vector& end, float t, C3Vector& point, float* distance) {
    if (t >= 1.0f) {
        return false;
    }

    point = start + (end - start) * t;

    if (distance) {
        *distance = t;
    }

    return true;
}

bool WowEditPickGround(const C3Vector& start, const C3Vector& end, C3Vector& point, float* distance) {
    return GroundPoint(start, end, IntersectGround(start, end, 1.0f), point, distance);
}

// What the view sees first there: the terrain, the WMOs as drawn (a face from its front; with see-through WMOs, not
// the walls they leave out), the M2s' collision (not their leaves and grass, which a creature stands in).
bool WowEditPickCursorGround(const C3Vector& start, const C3Vector& end, C3Vector& point, float* distance) {
    const float length = Length(end - start);
    float visible = WowEditPickTerrain(start, end);
    CMapObjDef* def = nullptr;
    IntersectMapObjFaces(start, end, WORLD_QUERY_WMO_RENDER, WMOFACES_FRONT, &visible, &def);
    const float model = IntersectModelCollision(start, end, visible);
    visible = model < visible ? model : visible;

    if (visible >= 1.0f || length <= 0.0f) {
        return false;
    }

    const float limit = visible + VISIBLE_GROUND_MARGIN / length;
    return GroundPoint(start, end, IntersectGround(start, end, limit < 1.0f ? limit : 1.0f), point, distance);
}

// ---- Map objects

// CMap::Intersect's passes with the terrain left out: the WMOs and the M2s CMap::VectorIntersect finds (by the map
// objects' groups), then the M2s on the chunks the ray crosses (CMap::VectorIntersectTerrain without
// WORLD_QUERY_TERRAIN tests only their doodads), each only nearer than the last hit. The M2 hit's owner is the M2
// scene's (CM2Scene::EndHitTest), reset before each pass as CMap::Intersect does.
bool WowEditPickMapObject(const C3Vector& start, const C3Vector& end, bool wmos, bool m2s, float* distance, WowEditMapObjectHit& hit) {
    hit.mapObjDef = nullptr;
    hit.doodad = nullptr;

    const uint32_t m2Flags = m2s ? WORLD_QUERY_M2_RENDER : 0;
    const uint32_t objectFlags = m2Flags | (wmos ? WORLD_QUERY_WMO_RENDER : 0);

    if (!objectFlags) {
        return false;
    }

    // See-through WMOs: the WMOs as drawn, then the M2s with no WMO face in the way.
    if (WorldEditGetSeeThroughMapObjs()) {
        CMapObjDef* def = nullptr;

        if (wmos && IntersectMapObjFaces(start, end, WORLD_QUERY_WMO_RENDER, WMOFACES_FRONT, distance, &def)) {
            hit.mapObjDef = def;
        }

        if (m2Flags) {
            if (CMapBaseObj* owner = IntersectModelsOnly(start, end, m2Flags, distance)) {
                hit.mapObjDef = nullptr;
                hit.doodad = owner;
            }
        }

        if (hit.doodad && !(hit.doodad->GetType() & CMapBaseObj::Type_DoodadDef)) {
            hit.doodad = nullptr;
        }

        return hit.mapObjDef || hit.doodad;
    }

    C3Vector s = start;
    C3Vector e = end;
    CM2Scene* scene = World::s_m2Scene;
    bool found = false;

    CMap::s_queryTag++;
    scene->m_lastHit.m_model = nullptr;
    CMapObj* mapObj = nullptr;
    CMapObjDef* mapObjDef = nullptr;
    CMapObjDefGroup* mapObjDefGroup = nullptr;

    if (CMap::VectorIntersect(&s, &e, objectFlags, MAPOBJ_FLAG_NO_HITTEST, distance, nullptr, &mapObj, &mapObjDef, &mapObjDefGroup)) {
        if (scene->m_lastHit.m_model) {
            hit.doodad = static_cast<CMapBaseObj*>(scene->m_lastHitOwner);
        } else {
            hit.mapObjDef = mapObjDef;
        }

        found = true;
    }

    if (m2Flags) {
        scene->m_lastHit.m_model = nullptr;

        if (CMap::VectorIntersectTerrain(&s, &e, distance, m2Flags, nullptr) && scene->m_lastHit.m_model) {
            hit.mapObjDef = nullptr;
            hit.doodad = static_cast<CMapBaseObj*>(scene->m_lastHitOwner);
            found = true;
        }
    }

    // Only placed doodads: the owner of an M2 hit is a CMapDoodadDef, or a game object's entity the editor has none of.
    if (hit.doodad && !(hit.doodad->GetType() & CMapBaseObj::Type_DoodadDef)) {
        hit.doodad = nullptr;
    }

    return found && (hit.mapObjDef || hit.doodad);
}

void WowEditBeginModelPick() {
    World::s_m2Scene->BeginHitTest();
}

void WowEditAddModelPick(CM2Model* model, void* owner) {
    model->AddToHitList(CM2Model::HIT_TEST_RENDER, 0, owner);
}

// In the M2 scene's view space, as CMap::VectorIntersect ends its model pass.
void* WowEditEndModelPick(const C3Vector& start, const C3Vector& end, float* distance) {
    const C3Vector viewStart = start * CWorldScene::camTransportView;
    const C3Vector viewEnd = end * CWorldScene::camTransportView;
    float t = *distance;
    void* owner = World::s_m2Scene->EndHitTest(viewStart, viewEnd, t, 0);

    if (!owner || t >= *distance) {
        return nullptr;
    }

    *distance = t;
    return owner;
}

bool WowEditPickLocation(const C3Vector& start, const C3Vector& end, WowEditLocation& location) {
    memset(&location.model, 0, sizeof(location.model));
    location.distance = 1.0f;
    location.chunk = nullptr;

    // See-through WMOs: the game's hit test from just before what the view sees there, which is then the first thing
    // it meets (a WMO face from its front).
    C3Vector from = start;
    float skipped = 0.0f;

    if (WorldEditGetSeeThroughMapObjs()) {
        float t = WowEditPickTerrain(start, end);
        WowEditMapObjectHit hit;
        WowEditPickMapObject(start, end, true, true, &t, hit);
        const C3Vector direction = end - start;
        const float length = CMath::sqrt_(Dot(direction, direction));

        if (t >= 1.0f || length <= 0.0f) {
            return false;
        }

        skipped = t - SKIPPED_FACE_STEP / length;
        skipped = skipped > 0.0f ? skipped : 0.0f;
        from = start + direction * skipped;
    }

    if (!World::Intersect(from, end, &location.point, &location.distance, WORLD_QUERY_RENDER_HIT_TEST_MASK | WORLD_QUERY_TERRAIN, &location.model)) {
        return false;
    }

    location.distance = skipped + location.distance * (1.0f - skipped);

    // CMap::Intersect fills the debug info when a model is hit and leaves it when the terrain pass then finds the
    // terrain nearer: the same terrain test alone tells which one the point is on.
    if (WowEditPickTerrain(start, end) <= location.distance) {
        location.model.m_type = World::HitTestDebug::TYPE_NONE;
        location.model.m_numModels = 0;
        location.model.m_numParents = 0;
    }

    location.chunk = ChunkAt(location.point);
    return true;
}

#endif
