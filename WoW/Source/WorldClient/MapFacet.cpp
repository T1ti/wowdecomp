#include "CMap.h"
#include "WoW/Source/Object/ObjectClient/Types.h"
#include "WoW/Source/WorldClient/WorldLightingConstants.h"
#include "WoW/Common/MapDefs.h"
#include "Engine/Source/ShaderEffect/ShadowCache.h"
#if defined(_MSC_VER)
#include <cfloat>
#include <malloc.h>
#else
#include <alloca.h>
#endif
#include <cstring>
#include <cmath>
#include "Engine/Source/Base/Handle.h"
#include "Engine/Source/Base/ObjectAlloc.h"
#include "Engine/Source/Base/RCString.h"
#include "Engine/Source/Base/Status.h"
#include "Engine/Source/BlizzardCore/SFile2-Core.h"
#include "Engine/Source/Gx/CGxBuf.h"
#include "Engine/Source/Gx/CGxDevice/CGxDevice.h"
#include "Engine/Source/Gx/CGxPool.h"
#include "Engine/Source/Gx/CGxTexFlags.h"
#include "Engine/Source/Gx/CGxVertexPC.h"
#include "Engine/Source/Gxu/GxuLight.h"
#include "Engine/Source/Model2/M2Light.h"
#include "Engine/Source/Model2/M2Model.h"
#include "Engine/Source/Model2/M2Scene.h"
#include "Engine/Source/Os/Processor.h"
#include "Engine/Source/Os/System.h"
#include "Engine/Source/Os/TimeManager.h"
#include "Engine/Source/Services/AsyncFile.h"
#include "Engine/Source/Services/SysMessage.h"
#include "Engine/Source/Services/Texture.h"
#include "Engine/Source/ShaderEffect/CShaderEffect.h"
#include "Engine/Source/Storm/H/storm.h"
#include "Engine/Source/Storm/H/stpl.h"
#include "Engine/Source/Tempest/C2Vector.h"
#include "Engine/Source/Tempest/C33Matrix.h"
#include "Engine/Source/Tempest/C34Matrix.h"
#include "Engine/Source/Tempest/C3Segment.h"
#include "Engine/Source/Tempest/C3Vector.h"
#include "Engine/Source/Tempest/C44Matrix.h"
#include "Engine/Source/Tempest/C4Plane.h"
#include "Engine/Source/Tempest/CAaBox.h"
#include "Engine/Source/Tempest/CAaSphere.h"
#include "Engine/Source/Tempest/CFacet.h"
#include "Engine/Source/Tempest/CFrustum.h"
#include "Engine/Source/Tempest/CWFrustum.h"
#include "Engine/Source/Tempest/CImVector.h"
#include "Engine/Source/Tempest/cmath.h"
#include "Engine/Source/Tempest/CiRect.h"
#include "Engine/Source/Tempest/NTempest.h"
#include "WoW/Source/DB/DBClient/DBClient.h"
#include "WoW/Source/DB/Rec/LiquidMaterialRec.h"
#include "WoW/Source/DB/Rec/LiquidTypeRec.h"
#include "WoW/Source/LiquidSystem/Liquid.h"
#include "WoW/Source/Object/WGUID.h"
#include "WoW/Source/WorldClient/Barrier.h"
#include "WoW/Source/WorldClient/CChunkLiquid.h"
#include "WoW/Source/WorldClient/CMapBaseObjLink.h"
#include "WoW/Source/WorldCommon/WorldMath.h"
#include "WoW/Source/WorldClient/DayNight.h"
#include "WoW/Source/WorldClient/DayNight__DNInfo.h"
#include "WoW/Source/WorldClient/DetailDoodad.h"
#include "WoW/Source/WorldClient/FVBBList.h"
#include "WoW/Source/WorldClient/FrameTime.h"
#include "WoW/Source/WorldClient/CMapArea.h"
#include "WoW/Source/WorldClient/MapBaseObj.h"
#include "WoW/Source/WorldClient/CMapChunk.h"
#include "WoW/Source/WorldClient/MapChunkLiquid.h"
#include "WoW/Source/WorldClient/MapDoodadDef.h"
#include "WoW/Source/WorldClient/MapEntity.h"
#include "WoW/Source/WorldClient/MapLight.h"
#include "WoW/Source/WorldClient/MapLoad.h"
#include "WoW/Source/WorldClient/MapLowDetail.h"
#include "WoW/Source/WorldClient/CMapObj.h"
#include "WoW/Source/WorldClient/MapObjDef.h"
#include "WoW/Source/WorldClient/MapObjGroup.h"
#include "WoW/Source/WorldClient/MapRenderChunk.h"
#include "WoW/Source/WorldClient/Types.h"
#include "WoW/Source/WorldClient/WaterRipple.h"
#include "WoW/Source/WorldClient/World.h"
#include "WoW/Source/WorldClient/WorldView.h"
#include "WoW/Source/DB/Rec/GroundEffectTextureRec.h"
#include "WoW/Source/WorldClient/WorldParam.h"
#include "Engine/Source/Gx/Gx.h"
#include "WoW/Source/Console/ConsoleVar.h"
#include "WoW/Source/Game/GameClient/ProjectTex.h"
#include "WoW/Source/DB/Rec/TerrainTypeRec.h"

// STATIC: 0x00ADFD90
static const int32_t s_flightBoundsTriangles[24] = { 3, 0, 4, 0, 1, 4, 1, 2, 4, 2, 5, 4, 5, 8, 4, 8, 7, 4, 7, 6, 4, 6, 3, 4 };

// STATIC: 0x00ADFDF0
static const float s_flightBoundsOffsets[9][2] = {
    { 0.0f, 0.0f },
    { 0.0f, -HALF_AREA_POLY_SIZE },
    { 0.0f, -MD_AREA_POLY_SIZE },
    { -HALF_AREA_POLY_SIZE, 0.0f },
    { -HALF_AREA_POLY_SIZE, -HALF_AREA_POLY_SIZE },
    { -HALF_AREA_POLY_SIZE, -MD_AREA_POLY_SIZE },
    { -MD_AREA_POLY_SIZE, 0.0f },
    { -MD_AREA_POLY_SIZE, -HALF_AREA_POLY_SIZE },
    { -MD_AREA_POLY_SIZE, -MD_AREA_POLY_SIZE },
};

// VERIFY: aa0cecc5 manual
// OFFSET: 0x007A3CF0
bool CMap::GetChunkLiquidFacets(CMapChunk* chunk, CAaBox* box, CiRect* rect, CChunkLiquid* liquid, World::FacetData* facets) {
    World::TriData::ResetPools();
    World::TriData triData;

    if (!liquid->GetTris(&triData, *box, *rect)) {
        return false;
    }

    return World::TriDataToFacetData(&triData, facets, WOWGUID{ 0 }) != 0;
}

// VERIFY: ff49ec1c manual
// OFFSET: 0x007A3D50
bool CMap::GetChunkLiquidFacets(CMapChunk* chunk, CWFrustum* frustum, CiRect* rect, CChunkLiquid* liquid, World::FacetData* facets) {
    World::TriData::ResetPools();
    World::TriData triData;

    if (!liquid->GetTris(&triData, *frustum, *rect)) {
        return false;
    }

    return World::TriDataToFacetData(&triData, facets, WOWGUID{ 0 }) != 0;
}

// VERIFY: 35b33716 manual
// OFFSET: 0x007A4270
CFacet* CMap::BuildImpassableFacets(World::FacetData* facets, C3Vector* up, C3Vector* edge, C3Vector* normal, C3Vector* origin) {
    float d = -(normal->z * origin->z + normal->x * origin->x + normal->y * origin->y);

    CFacet* facet = facets->facets.New();
    facet->plane.n = *normal;
    facet->plane.d = d;
    facet->vertices[0] = *origin;
    facet->vertices[1] = { origin->x + edge->x, origin->y + edge->y, origin->z + edge->z };
    facet->vertices[2] = { origin->x + edge->x + up->x, origin->y + edge->y + up->y, origin->z + edge->z + up->z };

    facet = facets->facets.New();
    facet->plane.n = *normal;
    facet->plane.d = d;
    facet->vertices[0] = *origin;
    facet->vertices[1] = { origin->x + edge->x + up->x, origin->y + edge->y + up->y, origin->z + edge->z + up->z };
    facet->vertices[2] = { origin->x + up->x, origin->y + up->y, origin->z + up->z };

    return facet;
}

// VERIFY: f65ff37c manual
// OFFSET: 0x007A43D0
void CMap::CreateImpassableFacets(CMapChunk* chunk, CAaBox* box, World::FacetData* facets) {
    C3Vector up = { 0.0f, 0.0f, 32000.0f };
    C3Vector origin = { 0.0f, 0.0f, 0.0f };
    C3Vector normal = { 0.0f, 0.0f, 0.0f };
    C3Vector edge = { 0.0f, 0.0f, 0.0f };

    if (chunk->bbox.b.y > box->b.y) {
        origin = { chunk->bbox.b.x, chunk->bbox.b.y, chunk->bbox.b.z };
        normal = { 0.0f, -1.0f, 0.0f };
        edge = { chunk->bbox.t.x - chunk->bbox.b.x, 0.0f, 0.0f };
        CMap::BuildImpassableFacets(facets, &up, &edge, &normal, &origin);
    }

    if (chunk->bbox.t.y < box->t.y) {
        origin = { chunk->bbox.t.x, chunk->bbox.t.y, chunk->bbox.b.z };
        normal = { 0.0f, 1.0f, 0.0f };
        edge = { chunk->bbox.b.x - chunk->bbox.t.x, 0.0f, 0.0f };
        CMap::BuildImpassableFacets(facets, &up, &edge, &normal, &origin);
    }

    if (chunk->bbox.b.x > box->b.x) {
        origin = { chunk->bbox.b.x, chunk->bbox.t.y, chunk->bbox.b.z };
        normal = { -1.0f, 0.0f, 0.0f };
        edge = { 0.0f, chunk->bbox.b.y - chunk->bbox.t.y, 0.0f };
        CMap::BuildImpassableFacets(facets, &up, &edge, &normal, &origin);
    }

    if (chunk->bbox.t.x < box->t.x) {
        origin = { chunk->bbox.t.x, chunk->bbox.b.y, chunk->bbox.b.z };
        normal = { 1.0f, 0.0f, 0.0f };
        edge = { 0.0f, chunk->bbox.t.y - chunk->bbox.b.y, 0.0f };
        CMap::BuildImpassableFacets(facets, &up, &edge, &normal, &origin);
    }
}

// VERIFY: 5c2f5676 manual
// OFFSET: 0x007A4590
bool CMap::CreateFlightBoundsFacets(int32_t areaX, int32_t areaY, CAaBox* box, World::FacetData* facets) {
    CMapArea* area = CMap::GetArea(areaX, areaY);

    if (!area || area->asyncObject) {
        return false;
    }

    const int16_t* heights = area->flyingBbox;

    if (!heights) {
        return true;
    }

    uint32_t first = facets->facets.Count();
    int16_t top = static_cast<int16_t>(static_cast<int32_t>(box->t.z + 1.0f));
    int32_t above[9];

    for (uint32_t i = 0; i < 9; i++) {
        above[i] = top < heights[i];
    }

    for (uint32_t tri = 0; tri < sizeof(s_flightBoundsTriangles) / sizeof(s_flightBoundsTriangles[0]); tri += 3) {
        int32_t i0 = s_flightBoundsTriangles[tri];
        int32_t i1 = s_flightBoundsTriangles[tri + 1];
        int32_t i2 = s_flightBoundsTriangles[tri + 2];

        if (above[i0] && above[i1] && above[i2]) {
            continue;
        }

        C3Vector v0(s_flightBoundsOffsets[i0][0] + area->topLeft2.x, s_flightBoundsOffsets[i0][1] + area->topLeft2.y, static_cast<float>(heights[i0]));
        C3Vector v1(s_flightBoundsOffsets[i1][0] + area->topLeft2.x, s_flightBoundsOffsets[i1][1] + area->topLeft2.y, static_cast<float>(heights[i1]));
        C3Vector v2(s_flightBoundsOffsets[i2][0] + area->topLeft2.x, s_flightBoundsOffsets[i2][1] + area->topLeft2.y, static_cast<float>(heights[i2]));
        CFacet* facet = facets->facets.New();
        facet->plane.From3Pos(v0, v1, v2);
        facet->vertices[0] = v0;
        facet->vertices[1] = v1;
        facet->vertices[2] = v2;
    }

    int16_t bottom = static_cast<int16_t>(static_cast<int32_t>(box->b.z - 1.0f));
    int32_t below[9];

    for (uint32_t i = 0; i < 9; i++) {
        below[i] = bottom > heights[9 + i];
    }

    for (uint32_t tri = 0; tri < sizeof(s_flightBoundsTriangles) / sizeof(s_flightBoundsTriangles[0]); tri += 3) {
        int32_t i0 = s_flightBoundsTriangles[tri];
        int32_t i1 = s_flightBoundsTriangles[tri + 1];
        int32_t i2 = s_flightBoundsTriangles[tri + 2];

        if (below[i0] && below[i1] && below[i2]) {
            continue;
        }

        C3Vector v0(s_flightBoundsOffsets[i0][0] + area->topLeft2.x, s_flightBoundsOffsets[i0][1] + area->topLeft2.y, static_cast<float>(heights[9 + i0]));
        C3Vector v1(s_flightBoundsOffsets[i1][0] + area->topLeft2.x, s_flightBoundsOffsets[i1][1] + area->topLeft2.y, static_cast<float>(heights[9 + i1]));
        C3Vector v2(s_flightBoundsOffsets[i2][0] + area->topLeft2.x, s_flightBoundsOffsets[i2][1] + area->topLeft2.y, static_cast<float>(heights[9 + i2]));
        CFacet* facet = facets->facets.New();
        facet->plane.From3Pos(v0, v2, v1);
        facet->vertices[0] = v0;
        facet->vertices[1] = v2;
        facet->vertices[2] = v1;
    }

    uint32_t count = facets->facets.Count();
    facets->facetIds.SetCount(count);

    if (count > first) {
        memset(&facets->facetIds.m_data[first], 0, sizeof(uint64_t) * (count - first));
    }

    return true;
}

// VERIFY: 2b594300 manual
// OFFSET: 0x007A4AF0
void CMap::AppendMapObjFacets(CMapDoodadDef* def, CAaBox* box, World::FacetData* facets) {
    uint32_t first = facets->facets.Count();

    def->model->GetCollisionFacets(*box, def->mat, facets->facets);

    uint32_t count = facets->facets.Count();
    facets->facetIds.SetCount(count);

    for (uint32_t i = first; i < count; i++) {
        facets->facetIds.m_data[i] = def->collisionGuid.m_guid;
    }
}

// VERIFY: e531c817 manual
// OFFSET: 0x007A4B80
void CMap::AppendDestructibleFacets(World::ObjectCollisionData* data, CAaBox* box, World::FacetData* facets, WOWGUID guid) {
    uint32_t first = facets->facets.Count();
    data->m_model->GetCollisionFacets(*box, data->m_mat, facets->facets);
    uint32_t count = facets->facets.Count();
    facets->facetIds.SetCount(count);

    for (uint32_t i = first; i < count; i++) {
        facets->facetIds.m_data[i] = guid.m_guid;
    }
}

// VERIFY: e2b4677b manual
// OFFSET: 0x007A4C10
void CMap::TestQueryAdd(const CFacet& facet, CImVector color, const C44Matrix* mat) {
    C44Matrix id;
    uint16_t base = static_cast<uint16_t>(CMap::debugVertexArray.Count());

    if (!mat) {
        mat = &id;
    }

    for (uint32_t i = 0; i < 3; i++) {
        CGxVertexPC* vertex = CMap::debugVertexArray.New();
        vertex->p = facet.vertices[i] * *mat;
        vertex->c = color;
    }

    *CMap::debugIndexArray.New() = base;
    *CMap::debugIndexArray.New() = base + 1;
    *CMap::debugIndexArray.New() = base + 2;
}

// VERIFY: 97cd8735 manual
// OFFSET: 0x007A4EE0
bool CMap::GetMapObjFacets(CFrustum* frustum, World::FacetData* facets, uint32_t flags, uint32_t* status) {
    bool result = false;

    for (CMapObjDef* def = CMap::mapObjDefHash.m_fulllist.Head(); def; def = CMap::mapObjDefHash.m_fulllist.Next(def)) {
        if ((def->flags & MAPOBJ_FLAG_NO_HITTEST) || !frustum->Cull(def->bbox)) {
            continue;
        }

        C3Vector corners[8];

        for (uint32_t i = 0; i < 8; i++) {
            corners[i] = frustum->corners[i] * def->invMat;
        }

        CWFrustum localFrustum(corners);
        CMapObj* owner = def->mapObj;

        if (owner) {
            World::TriData::ResetPools();
            World::TriData triData;
            result |= owner->GetTris(localFrustum, flags, &triData, def);
            World::TriDataToFacetData(&triData, facets, WOWGUID{ 0 });

            if (status) {
                *status |= World::TriData::statusFlags;
            }
        }
    }

    return result;
}

// VERIFY: 34c22451 manual
// OFFSET: 0x007A50C0
bool CMap::GetDoodadDefFacets(TSList<CMapBaseObjLink, TSGetExplicitLink<CMapBaseObjLink> >* linkList, CAaBox* box, World::FacetData* facets, uint32_t flags) {
    if (!(flags & WORLD_QUERY_DOODAD_MASK)) {
        return true;
    }

    for (CMapBaseObjLink* link = linkList->Head(); link; link = linkList->Next(link)) {
        CMapDoodadDef* doodadDef = static_cast<CMapDoodadDef*>(link->owner);
        STORM_ASSERT(doodadDef);

        if ((doodadDef->flags & MAPOBJ_FLAG_NO_HITTEST) || doodadDef->queryTag == CMap::s_queryTag || !doodadDef->model) {
            continue;
        }

        if (doodadDef->collisionGuid.m_guid ? !(flags & WORLD_QUERY_OBJECT_MASK) : !(flags & WORLD_QUERY_M2_MASK)) {
            continue;
        }

        CAaBox bbox = doodadDef->collideExt;

        if (!(doodadDef->flags & MAPOBJ_FLAG_PREPARED)) {
            doodadDef->staticFlags |= MAP_STATIC_FLAGS::MAP_STATIC_FLAG_STREAMING_LOAD_PENDING;
            CAaBox modelBox = doodadDef->model->m_shared->m_boundingBox;
            CWorldMath::TransformAABox(doodadDef->mat, modelBox, bbox);
        }

        if (box->Intersects(bbox)) {
            if (doodadDef->flags & MAPOBJ_FLAG_PREPARED) {
                CMap::AppendMapObjFacets(doodadDef, box, facets);
            } else {
                World::AddAaBoxFacets(&bbox, facets);
            }
        }

        doodadDef->queryTag = CMap::s_queryTag;
    }

    return true;
}

// VERIFY: cee45fe5 manual
// OFFSET: 0x007A5240
void CMap::QueryDestructibleFacets(TSList<CMapBaseObjLink, TSGetExplicitLink<CMapBaseObjLink> >* list, CAaBox* box, World::FacetData* facets, uint32_t flags) {
    if (!World::s_objectCollisionCallback || !(flags & WORLD_QUERY_OBJECT_MASK)) {
        return;
    }

    for (CMapBaseObjLink* link = list->Head(); link; link = list->Next(link)) {
        CMapEntity* entity = static_cast<CMapEntity*>(link->owner);

        if (!(entity->staticFlags & MAP_STATIC_FLAGS::MAP_STATIC_FLAG_COLLIDABLE)) {
            break;
        }

        if (entity->queryTag == CMap::s_queryTag || (entity->staticFlags & MAP_STATIC_FLAGS::MAP_STATIC_FLAG_HIDDEN)) {
            continue;
        }

        World::ObjectCollisionData data;
        WOWGUID guid = WOWGUID{ entity->funcParam64 };

        if (World::s_objectCollisionCallback(&guid, entity->funcParam32, &data, flags) && box->Intersects(data.m_bounds)) {
            CMap::AppendDestructibleFacets(&data, box, facets, guid);
        }

        entity->queryTag = CMap::s_queryTag;
    }
}

// VERIFY: 784e1e63 manual
// OFFSET: 0x007A5330
bool CMap::GetChunkFacets(int32_t chunkX, int32_t chunkY, CiRect* subRect, CFrustum* frustum, World::FacetData* facetData, uint32_t flags) {
    STORM_ASSERT(facetData);

    uint32_t first = facetData->facets.Count();
    CMapArea* area = CMap::GetAreaForChunk(chunkX, chunkY);

    if (!area || area->asyncObject) {
        return false;
    }

    CMapChunk* chunk = area->GetChunk(chunkX, chunkY);

    if (!chunk) {
        return false;
    }

    CiRect rect;
    rect.minY = subRect->minY - 8 * chunkY;
    rect.minX = subRect->minX - 8 * chunkX;
    rect.maxY = subRect->maxY - 8 * chunkY;
    rect.maxX = subRect->maxX - 8 * chunkX;

    if (rect.minY < 0) {
        rect.minY = 0;
    }

    if (rect.minX < 0) {
        rect.minX = 0;
    }

    if (rect.maxY >= 8) {
        rect.maxY = 7;
    }

    if (rect.maxX >= 8) {
        rect.maxX = 7;
    }

    CWFrustum localFrustum(*frustum);
    localFrustum.Translate(C3Vector(-chunk->topLeftCoords.x, -chunk->topLeftCoords.y, -chunk->topLeftCoords.z));

    if (flags & WORLD_QUERY_TERRAIN) {
        chunk->Intersect(&rect, &localFrustum, &facetData->facets);
    }

    if (flags & WORLD_QUERY_LIQUID_MASK) {
        bool walkableOnly = (flags & WORLD_QUERY_WATER_WALK_LIQUID) && !(flags & WORLD_QUERY_LIQUID);

        for (CChunkLiquid* liquid = chunk->liquidsList.Head(); liquid; liquid = chunk->liquidsList.Next(liquid)) {
            if (!walkableOnly || (g_liquidTypeDB.GetRecord(liquid->type)->m_flags & LIQUID_TYPE_FLAG_WATER_WALKING)) {
                CMap::GetChunkLiquidFacets(chunk, &localFrustum, &rect, liquid, facetData);
            }
        }
    }

    if (flags & WORLD_QUERY_M2_MASK) {
        CAaBox box = CAaBox::Bounding(frustum->corners, 8);

        for (CMapBaseObjLink* link = chunk->doodadDefLinkList.Head(); link; link = chunk->doodadDefLinkList.Next(link)) {
            CMapDoodadDef* doodadDef = static_cast<CMapDoodadDef*>(link->owner);
            STORM_ASSERT(doodadDef);

            if ((doodadDef->flags & MAPOBJ_FLAG_NO_HITTEST) || !(doodadDef->flags & MAPOBJ_FLAG_PREPARED) || doodadDef->queryTag == CMap::s_queryTag) {
                continue;
            }

            CM2Model* model = doodadDef->model;

            if (model && box.Intersects(doodadDef->collideExt)) {
                model->GetCollisionFacets(box, doodadDef->mat, facetData->facets);
                doodadDef->queryTag = CMap::s_queryTag;
            }
        }
    }

    return first != facetData->facets.Count();
}

// VERIFY: c903d39d manual
// OFFSET: 0x007A55E0
bool CMap::GetMapObjFacets(CAaBox* queryBox, CAaBox* box, World::FacetData* facets, uint32_t flags, uint32_t* status) {
    CAaBox localBox;
    localBox.b = C3Vector(0.0f, 0.0f, 0.0f);
    localBox.t = C3Vector(0.0f, 0.0f, 0.0f);
    C3Vector center;
    center.x = (box->t.x + box->b.x) * 0.5f;
    center.y = (box->t.y + box->b.y) * 0.5f;
    center.z = 0.5f * (box->t.z + box->b.z);
    CAaBox centered;
    centered.b = box->b - center;
    centered.t = box->t - center;

    for (CDestructibleProxy* proxy = CMap::destructibleProxies.Head(); proxy; proxy = CMap::destructibleProxies.Next(proxy)) {
        C3Vector extent = box->Diagonal();
        float radius = CMath::sqrt_(extent.x * extent.x + (extent.y * extent.y + extent.z * extent.z)) + proxy->m_sphere.r;
        C3Vector delta = proxy->m_sphere.c - center;

        if (delta.SquaredMag() < radius * radius) {
            return false;
        }
    }

    for (CMapObjDef* def = CMap::mapObjDefHash.m_fulllist.Head(); def; def = CMap::mapObjDefHash.m_fulllist.Next(def)) {
        if (def->flags & MAPOBJ_FLAG_NO_HITTEST) {
            continue;
        }

        CMapObj* owner = def->mapObj;

        if (!owner) {
            continue;
        }

        if (box->t.x < def->bbox.b.x || box->t.y < def->bbox.b.y || box->t.z < def->bbox.b.z || box->b.x > def->bbox.t.x || box->b.y > def->bbox.t.y || box->b.z > def->bbox.t.z) {
            continue;
        }

        if (!owner->isGroupLoaded || !def->groupLinkList.Head()) {
            if (!(flags & WORLD_QUERY_UNLOADED_AS_BOUNDS) || def->bbox.Intersects(*queryBox)) {
                return false;
            }

            World::AddAaBoxFacets(&def->bbox, facets);
            continue;
        }

        C3Vector localCenter = center * def->invMat;
        C33Matrix rotation(def->invMat);
        CWorldMath::TransformAABox(rotation, centered, localBox);
        localBox.b += localCenter;
        localBox.t += localCenter;

        if (owner->TestBounds(localBox)) {
            if (flags & WORLD_QUERY_WMO_MASK) {
                World::TriData::ResetPools();
                World::TriData triData;
                owner->GetTris(localBox, flags, &triData, def);
                World::TriDataToFacetData(&triData, facets, def->objectGuid);

                if (status) {
                    *status |= World::TriData::statusFlags;
                }
            }

            if (flags & WORLD_QUERY_LIQUID_MASK) {
                owner->GetLiquidFacets(localBox, flags, facets, def);
            }
        }

        for (CMapBaseObjLink* link = def->groupLinkList.Head(); link; link = def->groupLinkList.Next(link)) {
            CMapObjDefGroup* group = static_cast<CMapObjDefGroup*>(link->owner);

            if (box->t.x < group->aaBox.b.x || box->t.y < group->aaBox.b.y || box->t.z < group->aaBox.b.z || box->b.x > group->aaBox.t.x || box->b.y > group->aaBox.t.y || box->b.z > group->aaBox.t.z) {
                continue;
            }

            if (owner->IsGroupLoaded(group->groupNum)) {
                if ((flags & WORLD_QUERY_DOODAD_MASK) && !CMap::GetDoodadDefFacets(&group->doodadDefLinkList, box, facets, flags)) {
                    return false;
                }

                if (flags & WORLD_QUERY_OBJECT_MASK) {
                    CMap::QueryDestructibleFacets(&group->entityLinkList, box, facets, flags);
                }
            } else {
                if (!(flags & WORLD_QUERY_UNLOADED_AS_BOUNDS)) {
                    return false;
                }

                World::AddAaBoxFacets(&group->aaBox, facets);
            }
        }
    }

    return true;
}

// VERIFY: 92053872 manual
// OFFSET: 0x007A5A60
bool CMap::GetChunkFacets(int32_t chunkX, int32_t chunkY, CiRect* subRect, CAaBox* queryBox, CAaBox* box, World::FacetData* facetData, uint32_t flags) {
    STORM_ASSERT(facetData);

    uint32_t first = facetData->facets.Count();
    int32_t areaIndex = CMap::GetAreaIndex((chunkX >> MAP_CHUNK_TO_AREA_SHIFT) & MAP_AREA_INDEX_MASK, (chunkY >> MAP_CHUNK_TO_AREA_SHIFT) & MAP_AREA_INDEX_MASK);
    CMapArea* area = CMap::m_areaTable[areaIndex];

    if (area && !area->asyncObject) {
        CMapChunk* chunk = area->GetChunk(chunkX, chunkY);

        if (!chunk) {
            return false;
        }

        if (chunk->flags & MAPOBJ_FLAG_IMPASSABLE) {
            CMap::CreateImpassableFacets(chunk, box, facetData);
        }

        CiRect rect;
        rect.minY = subRect->minY - 8 * chunkY;
        rect.minX = subRect->minX - 8 * chunkX;
        rect.maxY = subRect->maxY - 8 * chunkY;
        rect.maxX = subRect->maxX - 8 * chunkX;

        if (rect.minY < 0) {
            rect.minY = 0;
        }

        if (rect.minX < 0) {
            rect.minX = 0;
        }

        if (rect.maxY >= 8) {
            rect.maxY = 7;
        }

        if (rect.maxX >= 8) {
            rect.maxX = 7;
        }

        CAaBox localBox;
        localBox.b = box->b - chunk->topLeftCoords;
        localBox.t = box->t - chunk->topLeftCoords;

        if (flags & WORLD_QUERY_TERRAIN) {
            chunk->Intersect(&rect, &localBox, &facetData->facets);
        }

        if (flags & WORLD_QUERY_LIQUID_MASK) {
            bool walkableOnly = (flags & WORLD_QUERY_WATER_WALK_LIQUID) && !(flags & WORLD_QUERY_LIQUID);

            for (CChunkLiquid* liquid = chunk->liquidsList.Head(); liquid; liquid = chunk->liquidsList.Next(liquid)) {
                if (!walkableOnly || (g_liquidTypeDB.GetRecord(liquid->type)->m_flags & LIQUID_TYPE_FLAG_WATER_WALKING)) {
                    CMap::GetChunkLiquidFacets(chunk, &localBox, &rect, liquid, facetData);
                }
            }
        }

        uint32_t count = facetData->facets.Count();
        facetData->facetIds.SetCount(count);

        if (count > first) {
            memset(&facetData->facetIds.m_data[first], 0, sizeof(uint64_t) * (count - first));
        }

        if ((flags & WORLD_QUERY_DOODAD_MASK) && !CMap::GetDoodadDefFacets(&chunk->doodadDefLinkList, box, facetData, flags)) {
            return false;
        }

        if (flags & WORLD_QUERY_OBJECT_MASK) {
            CMap::QueryDestructibleFacets(&chunk->entityLinkList, box, facetData, flags);
        }

        return true;
    }

    if (!(CMap::m_areaInfo[areaIndex].flags & SMAreaInfo::FLAG_EXISTS)) {
        return true;
    }

    if (!(flags & WORLD_QUERY_UNLOADED_AS_BOUNDS)) {
        return false;
    }

    CAaBox cellBox = *box;
    cellBox.b.x = (chunkY + 1) * -MD_CHUNK_POLY_SIZE + HALF_WORLD_SIZE;
    cellBox.b.y = (chunkX + 1) * -MD_CHUNK_POLY_SIZE + HALF_WORLD_SIZE;
    cellBox.b.z = box->b.z - 1000.0f;
    cellBox.t.x = chunkY * -MD_CHUNK_POLY_SIZE + HALF_WORLD_SIZE;
    cellBox.t.y = -MD_CHUNK_POLY_SIZE * chunkX + HALF_WORLD_SIZE;
    cellBox.t.z = box->t.z + 1000.0f;

    if (cellBox.Intersects(*queryBox)) {
        return false;
    }

    World::AddAaBoxFacets(&cellBox, facetData);
    return true;
}

// VERIFY: 041a89f8 manual
// OFFSET: 0x007A5DD0
bool CMap::QueryFacets(CFrustum* frustum, World::FacetData* facetData, uint32_t flags, uint32_t* count) {
    STORM_ASSERT(facetData);

    CMap::s_queryTag++;
    facetData->facets.SetCount(0);
    CAaBox box = CAaBox::Bounding(frustum->corners, 8);
    float topX = -(box.t.x - HALF_WORLD_SIZE);
    float topY = -(box.t.y - HALF_WORLD_SIZE);
    float bottomX = -(box.b.x - HALF_WORLD_SIZE);
    float bottomY = -(box.b.y - HALF_WORLD_SIZE);
    // 12213: "tLocation.minx >= 0.0f && tLocation.miny >= 0.0f"
    STORM_ASSERT(topY >= 0.0f && topX >= 0.0f);
    // 12213: "tLocation.maxx < ((64*16)*((150.0f/36.0f)*8)) && tLocation.maxy < ((64*16)*((150.0f/36.0f)*8))"
    STORM_ASSERT(bottomY < 2.0f * HALF_WORLD_SIZE && bottomX < 2.0f * HALF_WORLD_SIZE);

    CiRect rect;
    rect.maxX = CMath::fint_(bottomY * OO_COORD_TO_SUBCHUNK - 0.5f);
    rect.maxY = CMath::fint_(bottomX * OO_COORD_TO_SUBCHUNK - 0.5f);
    rect.minX = CMath::fint_(topY * OO_COORD_TO_SUBCHUNK - 0.5f);
    rect.minY = CMath::fint_(topX * OO_COORD_TO_SUBCHUNK - 0.5f);

    for (int32_t y = rect.minY >> 3; y <= rect.maxY >> 3; y++) {
        for (int32_t x = rect.minX >> 3; x <= rect.maxX >> 3; x++) {
            CMap::GetChunkFacets(x, y, &rect, frustum, facetData, flags);
        }
    }

    CMap::GetMapObjFacets(frustum, facetData, flags, count);
    return facetData->facets.Count() != 0;
}

// VERIFY: f40f6721 manual
// OFFSET: 0x007A5F20
bool CMap::GetFacets(CAaBox* queryBox, CAaBox* box, World::FacetData* facetData, uint32_t flags, uint32_t* status) {
    STORM_ASSERT(facetData);

    CMap::mapGetFacetsCount++;
    CMap::s_queryTag++;
    facetData->facets.SetCount(0);

    if (!CMap::GetMapObjFacets(queryBox, box, facetData, flags, status)) {
        return false;
    }

    if (CMap::bDungeon) {
        return true;
    }

    float topX = -(box->t.x - HALF_WORLD_SIZE);
    float topY = -(box->t.y - HALF_WORLD_SIZE);
    float bottomX = -(box->b.x - HALF_WORLD_SIZE);

    if (topY < 0.0f) {
#if defined(WOWDECOMP_ASSERTIONS)
        // Assertion builds only (12213 MapFacet.cpp:407).
        SErrPrepareAppFatal(__FILE__, __LINE__);
        SErrDisplayAppFatal("Request for facets off edge of map: (%g,%g,%g,%g)", box->b.x, box->b.y, box->t.x, box->t.y);
#endif
        return false;
    }

    float bottomY = -(box->b.y - HALF_WORLD_SIZE);

    if (topX < 0.0f || bottomY >= WORLD_SIZE || bottomX >= WORLD_SIZE) {
#if defined(WOWDECOMP_ASSERTIONS)
        // Assertion builds only (12213 MapFacet.cpp:407).
        SErrPrepareAppFatal(__FILE__, __LINE__);
        SErrDisplayAppFatal("Request for facets off edge of map: (%g,%g,%g,%g)", box->b.x, box->b.y, box->t.x, box->t.y);
#endif
        return false;
    }

    CiRect rect;
    rect.maxX = CMath::fint_(bottomY * OO_COORD_TO_SUBCHUNK - 0.5f);
    rect.maxY = CMath::fint_(bottomX * OO_COORD_TO_SUBCHUNK - 0.5f);
    rect.minX = CMath::fint_(topY * OO_COORD_TO_SUBCHUNK - 0.5f);
    rect.minY = CMath::fint_(topX * OO_COORD_TO_SUBCHUNK - 0.5f);
    bool result = true;

    for (int32_t y = rect.minY >> 3; y <= rect.maxY >> 3; y++) {
        for (int32_t x = rect.minX >> 3; x <= rect.maxX >> 3; x++) {
            if (!CMap::GetChunkFacets(x, y, &rect, queryBox, box, facetData, flags)) {
                result = false;
            }
        }
    }

    if (flags & WORLD_QUERY_FLIGHT_BOUNDS) {
        for (int32_t y = (rect.minY >> MAP_CELL_TO_CHUNK_SHIFT) >> MAP_CHUNK_TO_AREA_SHIFT; y <= (rect.maxY >> MAP_CELL_TO_CHUNK_SHIFT) >> MAP_CHUNK_TO_AREA_SHIFT; y++) {
            for (int32_t x = (rect.minX >> MAP_CELL_TO_CHUNK_SHIFT) >> MAP_CHUNK_TO_AREA_SHIFT; x <= (rect.maxX >> MAP_CELL_TO_CHUNK_SHIFT) >> MAP_CHUNK_TO_AREA_SHIFT; x++) {
                if (!CMap::CreateFlightBoundsFacets(x, y, box, facetData)) {
                    result = false;
                }
            }
        }
    }

    return result;
}
