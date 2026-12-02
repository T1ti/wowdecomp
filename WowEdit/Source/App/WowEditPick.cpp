#include "WowEdit/Source/App/WowEditPick.h"

#ifdef WOWDECOMP_TOOL_FEATURES

#include <cstring>
#include "Engine/Source/Model2/M2Model.h"
#include "Engine/Source/Model2/M2Scene.h"
#include "Engine/Source/Services/Camera.h"
#include "Engine/Source/Tempest/C2Vector.h"
#include "WoW/Source/WorldClient/CMap.h"
#include "WoW/Source/WorldClient/MapBaseObj.h"
#include "WoW/Source/WorldClient/CMapChunk.h"
#include "WoW/Source/WorldClient/MapObjDef.h"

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

    if (!World::Intersect(start, end, &location.point, &location.distance, WORLD_QUERY_RENDER_HIT_TEST_MASK | WORLD_QUERY_TERRAIN, &location.model)) {
        return false;
    }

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
