#include "WowEdit/Source/App/WowEditPick.h"

#ifdef WOWDECOMP_TOOL_FEATURES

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

// ---- WMO faces by the side they face

// How far past a face that does not count the ray goes on, in yards.
static const float SKIPPED_FACE_STEP = 0.01f;
// The most faces that do not count along a ray in one group.
static const uint32_t MAX_SKIPPED_FACES = 64;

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
    // Those facing up, from either side (the ground: a floor, the top of a bridge, not its underside).
    WMOFACES_UP,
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

                if (faces == WMOFACES_FRONT ? Dot(normal, direction) < 0.0f : Dot(normal, up) > 0.0f) {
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

// The terrain, the WMOs' collision faces that face up, and the M2s' collision (which the M2 hit test meets from
// either side: under an M2 bridge, its underside).
bool WowEditPickGround(const C3Vector& start, const C3Vector& end, C3Vector& point, float* distance) {
    float t = WowEditPickTerrain(start, end);
    CMapObjDef* def = nullptr;
    IntersectMapObjFaces(start, end, WORLD_QUERY_WMO_COLLISION, WMOFACES_UP, &t, &def);
    IntersectModelsOnly(start, end, WORLD_QUERY_M2_COLLISION, &t);

    if (t >= 1.0f) {
        return false;
    }

    point = start + (end - start) * t;

    if (distance) {
        *distance = t;
    }

    return true;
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
