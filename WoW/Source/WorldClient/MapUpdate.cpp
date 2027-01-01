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
#ifdef WOWDECOMP_TOOL_FEATURES
#include "WoW/Source/WorldClient/WorldEditHooks.h"
#endif
#include "WoW/Source/WorldClient/WorldView.h"
#include "WoW/Source/DB/Rec/GroundEffectTextureRec.h"
#include "WoW/Source/WorldClient/WorldParam.h"
#include "Engine/Source/Gx/Gx.h"
#include "WoW/Source/Console/ConsoleVar.h"
#include "WoW/Source/Game/GameClient/ProjectTex.h"
#include "WoW/Source/DB/Rec/TerrainTypeRec.h"
#include "MapDoodadDef.h"
#include "Engine/Source/Model2/M2Data.h"
#include "Engine/Source/Model2/M2Shared.h"
#include "WoW/Source/WorldClient/CMap.h"
#include "MapObjDef.h"
#include "Engine/Source/Services/ParticleSystem2.h"

// INLINED (name inferred)
static void AddAreaToSortList(CMapAreaEntry* entries, int32_t& sortCount, int32_t maxCount, CMapArea* area) {
    STORM_ASSERT(area);
    const C2Vector pos(World::s_currentWorldPos.x, World::s_currentWorldPos.y);
    entries[sortCount].m_area = area;
    entries[sortCount].m_dist = NTempest::DistanceSquared(area->bounds, pos);
    ++sortCount;
    STORM_ASSERT(sortCount < maxCount);
}

// VERIFY: 7a5c5c66 manual
// OFFSET: 0x007B47F0
static int32_t CompareAreaEntries(const void* a, const void* b) {
    const CMapAreaEntry* entryA = static_cast<const CMapAreaEntry*>(a);
    const CMapAreaEntry* entryB = static_cast<const CMapAreaEntry*>(b);

    if (entryB->m_dist > entryA->m_dist) {
        return -1;
    }

    return entryB->m_dist < entryA->m_dist;
}

// VERIFY: 9faa97d5 manual
// OFFSET: 0x007B4960
CMapArea* CMap::GetAreaAtPosition(const C2Vector* pos) {
    float tx = -(pos->y - HALF_WORLD_SIZE);
    float ty = -(pos->x - HALF_WORLD_SIZE);
    // 12213: "tx > 0.0f && tx < ((64*16)*((150.0f/36.0f)*8))"
    STORM_ASSERT(tx > 0.0f && tx < 2.0f * HALF_WORLD_SIZE);
    // 12213: "ty > 0.0f && ty < ((64*16)*((150.0f/36.0f)*8))"
    STORM_ASSERT(ty > 0.0f && ty < 2.0f * HALF_WORLD_SIZE);

    return CMap::GetArea(CMath::fint_(tx * 0.001875f - 0.5f), CMath::fint_(ty * 0.001875f - 0.5f));
}

// VERIFY: 8231832c manual
// OFFSET: 0x007B49C0
CMapChunk* CMap::GetChunkAtPosition(const C2Vector* pos) {
    float tx = -(pos->y - HALF_WORLD_SIZE);
    float ty = -(pos->x - HALF_WORLD_SIZE);
    // 12213: "tx > 0.0f && tx < ((64*16)*((150.0f/36.0f)*8))"
    STORM_ASSERT(tx > 0.0f && tx < 2.0f * HALF_WORLD_SIZE);
    // 12213: "ty > 0.0f && ty < ((64*16)*((150.0f/36.0f)*8))"
    STORM_ASSERT(ty > 0.0f && ty < 2.0f * HALF_WORLD_SIZE);

    int32_t chunkY = CMath::fint_(ty * OO_COORD_TO_CHUNK - 0.5f);
    int32_t chunkX = CMath::fint_(tx * OO_COORD_TO_CHUNK - 0.5f);
    CMapArea* area = CMap::GetAreaForChunk(chunkX, chunkY);

    if (!area) {
        return nullptr;
    }

    return area->GetChunk(chunkX, chunkY);
}

// VERIFY: b6f5c768 auto
// OFFSET: 0x007B4A50
void CMap::SnapBaseObjToSubChunk(CMapBaseObj* baseObj, const C3Vector* position, float facing) {
    C44Matrix rotation = C44Matrix::RotationAroundZ(facing);
    CAaBox bounds(C3Vector(0.0f, 0.0f, 0.0f), C3Vector(0.0f, 0.0f, 0.0f));

    if (baseObj->GetType() & CMapBaseObj::Type_MapObjDef) {
        static_cast<CMapObjDef*>(baseObj)->mapObj->GetBounds(&bounds);
    } else {
        bounds = static_cast<CMapStaticEntity*>(baseObj)->model->GetBoundingBox();
    }

    float centerX = (bounds.t.x + bounds.b.x) * 0.5f;
    float centerY = (bounds.t.y + bounds.b.y) * 0.5f;
    float centerZ = (bounds.t.z + bounds.b.z) * 0.5f;
    bounds.t.x = bounds.t.x - centerX;
    bounds.t.y = bounds.t.y - centerY;
    bounds.t.z = bounds.t.z - centerZ;
    bounds.b.x = bounds.b.x - centerX;
    bounds.b.y = bounds.b.y - centerY;
    bounds.b.z = bounds.b.z - centerZ;
    CAaBox rotated(C3Vector(0.0f, 0.0f, 0.0f), C3Vector(0.0f, 0.0f, 0.0f));
    CWorldMath::TransformAABox(rotation, bounds, rotated);
    C3Vector* snapped = const_cast<C3Vector*>(position);
    float x = snapped->x + rotated.t.x;
    float y = snapped->y + rotated.t.y;
    int32_t cellX = CMath::fint_((x + SMOLTILE_SIZE) * OO_COORD_TO_SUBCHUNK - 0.5f);
    int32_t cellY = CMath::fint_((y + SMOLTILE_SIZE) * OO_COORD_TO_SUBCHUNK - 0.5f);
    snapped->x = snapped->x - (x - cellX * SMOLTILE_SIZE);
    snapped->y = snapped->y - (y - SMOLTILE_SIZE * cellY);
}

// VERIFY: f1ab17a0 manual
// OFFSET: 0x007B4BC0
void CMap::UpdateBarriers() {
    int32_t mode = CWorldScene::s_barrier.m_mode;
    int32_t minX = CWorld::gbChunkRect.minX >> MAP_CHUNK_TO_AREA_SHIFT;
    int32_t maxX = CWorld::gbChunkRect.maxX >> MAP_CHUNK_TO_AREA_SHIFT;
    int32_t minY = CWorld::gbChunkRect.minY >> MAP_CHUNK_TO_AREA_SHIFT;
    int32_t maxY = CWorld::gbChunkRect.maxY >> MAP_CHUNK_TO_AREA_SHIFT;

    if (!mode) {
        return;
    }

    for (int32_t y = minY; y <= maxY; y++) {
        for (int32_t x = minX; x <= maxX; x++) {
            int32_t index = CMap::GetAreaIndex(x, y);

            if (!(CMap::m_areaInfo[index].flags & SMAreaInfo::FLAG_EXISTS)) {
                continue;
            }

            CMapArea* area = CMap::m_areaTable[index];

            if (!area || area->asyncObject) {
                continue;
            }

            CMapArea* neighbor = CMap::m_areaTable[index - 1];

            if (!neighbor || neighbor->asyncObject || mode == 2) {
                C2Vector start(area->bounds.b.x, area->bounds.t.y);
                C2Vector end(area->bounds.t.x, area->bounds.t.y);
                CWorldScene::s_barrier.AddAxisAlignedWall(start, end, 40.0f);
                mode = CWorldScene::s_barrier.m_mode;
            }

            neighbor = CMap::m_areaTable[index - MAP_AREAS_PER_AXIS];

            if (!neighbor || neighbor->asyncObject || mode == 2) {
                C2Vector start(area->bounds.t.x, area->bounds.t.y);
                C2Vector end(area->bounds.t.x, area->bounds.b.y);
                CWorldScene::s_barrier.AddAxisAlignedWall(start, end, 40.0f);
                mode = CWorldScene::s_barrier.m_mode;
            }

            neighbor = CMap::m_areaTable[index + 1];

            if (!neighbor || neighbor->asyncObject || mode == 2) {
                C2Vector start(area->bounds.t.x, area->bounds.b.y);
                C2Vector end(area->bounds.b.x, area->bounds.b.y);
                CWorldScene::s_barrier.AddAxisAlignedWall(start, end, 40.0f);
                mode = CWorldScene::s_barrier.m_mode;
            }

            neighbor = CMap::m_areaTable[index + MAP_AREAS_PER_AXIS];

            if (!neighbor || neighbor->asyncObject || mode == 2) {
                C2Vector start(area->bounds.b.x, area->bounds.b.y);
                C2Vector end(area->bounds.b.x, area->bounds.t.y);
                CWorldScene::s_barrier.AddAxisAlignedWall(start, end, 40.0f);
                mode = CWorldScene::s_barrier.m_mode;
            }
        }
    }
}

// VERIFY: 9eee5402 auto
// OFFSET: 0x007B4DF0
void CMap::UpdateArea(int32_t addToScene, CMapArea* area, CiRect* chunkRect, int32_t depth) {
    if (chunkRect->minX > CWorld::gbChunkRect.maxX || chunkRect->minY > CWorld::gbChunkRect.maxY || chunkRect->maxX < CWorld::gbChunkRect.minX || chunkRect->maxY < CWorld::gbChunkRect.minY) {
        area->PurgeChunks(chunkRect);
    } else if (depth == 2) {
        area->Update(addToScene, chunkRect);
    } else {
        CiRect rect;
        rect.minY = chunkRect->minY;
        rect.minX = chunkRect->minX;
        rect.maxY = chunkRect->minY + ((chunkRect->maxY - chunkRect->minY) >> 1);
        rect.maxX = chunkRect->minX + ((chunkRect->maxX - chunkRect->minX) >> 1);
        CMap::UpdateArea(addToScene, area, &rect, depth + 1);

        rect.minX = ((chunkRect->maxX - chunkRect->minX) >> 1) + chunkRect->minX + 1;
        rect.maxX = chunkRect->maxX;
        CMap::UpdateArea(addToScene, area, &rect, depth + 1);

        rect.minY = ((chunkRect->maxY - chunkRect->minY) >> 1) + chunkRect->minY + 1;
        rect.maxY = chunkRect->maxY;
        CMap::UpdateArea(addToScene, area, &rect, depth + 1);

        rect.minX = chunkRect->minX;
        rect.maxX = chunkRect->minX + ((chunkRect->maxX - chunkRect->minX) >> 1);
        CMap::UpdateArea(addToScene, area, &rect, depth + 1);
    }
}

// VERIFY: 4012bf37 manual
// OFFSET: 0x007B4FA0
void CMapDoodadDef::ExtendBounds(CMapDoodadDef* doodadDef, CMapBaseObj* parent) {
    if (parent->GetType() & CMapBaseObj::Type_Chunk) {
        CMapChunk* chunk = static_cast<CMapChunk*>(parent);
        chunk->bbox.t.z = doodadDef->bbox.t.z < chunk->bbox.t.z ? chunk->bbox.t.z : doodadDef->bbox.t.z;
    } else if (parent->GetType() & CMapBaseObj::Type_MapObjDefGroup) {
        CMapObjDefGroup* mapObjDefGroup = static_cast<CMapObjDefGroup*>(parent);
        mapObjDefGroup->aaBox |= doodadDef->bbox;

        STORM_ASSERT(mapObjDefGroup->m_parentLinkList.Head()->ref->GetType() & CMapBaseObj::Type_MapObjDef);
        CMapBaseObjLink* link = mapObjDefGroup->m_parentLinkList.Head();
        static_cast<CMapObjDef*>(link->ref)->bbox |= doodadDef->bbox;
    }
}

// VERIFY: a9b440d7 manual
// OFFSET: 0x007B50B0
uint32_t CMap::ComputeMapObjLoadProgress(CMapChunk* chunk, float* progress, uint32_t total) {
    CAaBox box;
    box.b.x = 0.0f;
    box.b.y = 0.0f;
    box.b.z = 0.0f;
    box.t.x = 0.0f;
    box.t.y = 0.0f;
    box.t.z = 0.0f;
    *progress = 0.0f;
    float scale = 0.0f;

    if (total) {
        scale = 1.0f / static_cast<float>(total);
    }

    TSList<CMapBaseObjLink, TSGetExplicitLink<CMapBaseObjLink> >* list;

    if (CMap::bDungeon) {
        box.b.x = World::s_currentWorldPos.x - 16.666666f;
        box.b.y = World::s_currentWorldPos.y - 16.666666f;
        box.b.z = World::s_currentWorldPos.z - 16.666666f;
        box.t.x = World::s_currentWorldPos.x + 16.666666f;
        box.t.y = World::s_currentWorldPos.y + 16.666666f;
        box.t.z = World::s_currentWorldPos.z + 16.666666f;
        list = &CMap::mapObjDefLinkList;
    } else {
        if (!chunk) {
            return 0;
        }

        box = chunk->bbox;
        box.b.z = World::s_currentWorldPos.z - 16.666666f;
        box.t.z = World::s_currentWorldPos.z + 16.666666f;
        list = &chunk->mapObjDefLinkList;
    }

    uint32_t remaining = 0;

    for (CMapBaseObjLink* link = list->Head(); link; link = list->Next(link)) {
        CMapObjDef* mapObjDef = static_cast<CMapObjDef*>(link->owner);

        if (!(mapObjDef->flags & MAPOBJ_FLAG_PREPARED) || !box.Intersects(mapObjDef->bbox)) {
            continue;
        }

        for (CMapBaseObjLink* groupLink = mapObjDef->groupLinkList.Head(); groupLink; groupLink = mapObjDef->groupLinkList.Next(groupLink)) {
            CMapObjDefGroup* defGroup = static_cast<CMapObjDefGroup*>(groupLink->owner);

            if (box.t.x < defGroup->aaBox.b.x || box.t.y < defGroup->aaBox.b.y || box.t.z < defGroup->aaBox.b.z || box.b.x > defGroup->aaBox.t.x || box.b.y > defGroup->aaBox.t.y || box.b.z > defGroup->aaBox.t.z) {
                continue;
            }

            if (!(defGroup->flags & MAPOBJ_FLAG_PREPARED)) {
                if (!mapObjDef->mapObj->IsGroupLoading(defGroup->groupNum)) {
                    continue;
                }

                CMapObjGroup* group = mapObjDef->mapObj->GetGroup(defGroup->groupNum, 0);

                if (group && group->distToCamera > 0.0f) {
                    group->distToCamera = 0.0f;
                }

                remaining++;
                continue;
            }

            int32_t pending = 0;

            for (CMapBaseObjLink* doodadLink = defGroup->doodadDefLinkList.Head(); doodadLink; doodadLink = defGroup->doodadDefLinkList.Next(doodadLink)) {
                CMapDoodadDef* doodadDef = static_cast<CMapDoodadDef*>(doodadLink->owner);

                if ((!doodadDef->model || !(doodadDef->flags & MAPOBJ_FLAG_PREPARED)) && !(doodadDef->staticFlags & MAP_STATIC_FLAGS::MAP_STATIC_FLAG_STREAMING_LOAD_PENDING)) {
                    doodadDef->staticFlags |= MAP_STATIC_FLAGS::MAP_STATIC_FLAG_STREAMING_LOAD_PENDING;

                    if (!pending) {
                        pending = 1;
                    }
                }
            }

            if (pending) {
                remaining++;
            }
        }
    }

    *progress += static_cast<float>(total - remaining) * scale;
    return remaining;
}

// VERIFY: f7ac6b15 manual
// OFFSET: 0x007B53B0
void CMap::ClearChunkSortList() {
    CMapChunk* chunk = CMap::mapChunkUpdateList.Head();

    while (chunk) {
        CMapChunk* next = CMap::mapChunkUpdateList.Next(chunk);
        chunk->sortListLink.Unlink();
        chunk = next;
    }
}

// VERIFY: fa65766b manual
// OFFSET: 0x007B5420
void CMap::ProcessChunkLiquidUpdateList() {
    CChunkLiquid* liquid = CMap::mapChunkLiquidUpdateList.Head();

    while (liquid) {
        CChunkLiquid* next = CMap::mapChunkLiquidUpdateList.Next(liquid);
        liquid->UpdateResourcePurging();

        if (liquid->resPurgeTimer < 0.0f) {
            liquid->updateLink.Unlink();
        }

        liquid = next;
    }
}

// VERIFY: cd78794a manual
// OFFSET: 0x007B54A0
void CMap::ProcessDetailDoodadUpdateList() {
    CDetailDoodadInst* inst = CMap::mapDetailDoodadUpdateList.Head();

    while (inst) {
        CDetailDoodadInst* next = CMap::mapDetailDoodadUpdateList.Next(inst);

        if (++inst->age > 10) {
            if (inst->HasBatches()) {
                inst->FreeBuffers();
            }

            if (inst->age > 20) {
                CDetailDoodad::FreeInst(inst);
            }
        }

        inst = next;
    }
}

// VERIFY: 21d0bf10 auto
// OFFSET: 0x007B5500
void CMap::ProcessRenderChunkUpdateList() {
    CMapRenderChunk* renderChunk = CMap::mapRenderChunkUpdateList.Head();
#ifdef WOWDECOMP_TOOL_FEATURES
    const WorldEditView* editorView = WorldEditGetView();
#endif

    while (renderChunk) {
        renderChunk->m_lastUpdateTime = FrameTime::s_tickTimeSec + renderChunk->m_lastUpdateTime;
        CMapRenderChunk* next = CMap::mapRenderChunkUpdateList.Next(renderChunk);

#ifdef WOWDECOMP_TOOL_FEATURES
        bool expired = renderChunk->m_lastUpdateTime > 2.0f;
        // Out of the editor's terrain, once it has not been drawn for a few frames: the buffers are locked with
        // D3DLOCK_NOOVERWRITE, so a buffer the GPU may still be drawing from must not go straight to another chunk.
        if (!expired && editorView && renderChunk->m_lastUpdateTime > 0.25f) {
            const CMapChunk* first = renderChunk->m_chunks[0];
            const CMapChunk* second = renderChunk->m_chunks[1];
            expired = (!first || !editorView->IncludesTerrain(first->bbox2)) &&
                      (!second || !editorView->IncludesTerrain(second->bbox2));
        }
        if (expired) {
#else
        if (renderChunk->m_lastUpdateTime > 2.0f) {
#endif
            renderChunk->FreeBuf();
        }

        if (!renderChunk->m_buf) {
            renderChunk->m_renderChunkLink.Unlink();
        }

        renderChunk = next;
    }
}

// VERIFY: a5870e86 manual
// OFFSET: 0x007B5590
void CMap::PrepareEntitys(int32_t addToScene) {
    if (!addToScene) {
        return;
    }

    for (CMapEntity* entity = CMap::entityList.Head(); entity; entity = CMap::entityList.Next(entity)) {
        if (!(entity->staticFlags & MAP_STATIC_FLAGS::MAP_STATIC_FLAG_HIDDEN)) {
            CWorldScene::AddEntityToSortTable(entity);
        }
    }
}

// VERIFY: 8dd6d44c manual
// OFFSET: 0x007B55E0
void CMapDoodadDef::ExtendChunkBounds() {
    for (CMapBaseObjLink* link = this->m_parentLinkList.Head(); link; link = this->m_parentLinkList.Next(link)) {
        CMapDoodadDef::ExtendBounds(this, link->ref);
    }
}

// VERIFY: c3245130 manual
// OFFSET: 0x007B5630
void CMap::PrepareMapDoodadDefs() {
    int32_t streaming = SFile::IsStreamingMode();
    CMapDoodadDef* doodadDef = CMap::doodadDefList.Head();

    while (doodadDef) {
        CM2Model* model = doodadDef->model;
        CMapDoodadDef* next = CMap::doodadDefList.Next(doodadDef);

        if (!model || model->IsLoaded(0, 0)) {
            if (!(doodadDef->staticFlags & MAP_STATIC_FLAGS::MAP_STATIC_FLAG_EXTERNAL)) {
                doodadDef->UpdateBounds();

                if (!(doodadDef->flags & MAPOBJ_FLAG_INTERIOR) && CMap::QueryShadow(&doodadDef->position)) {
                    doodadDef->diffuseLightScale = 0.5f;
                }

                doodadDef->ExtendChunkBounds();
                doodadDef->flags = static_cast<MapObjFlag>(doodadDef->flags | MAPOBJ_FLAG_PREPARED | MAPOBJ_FLAG_UNPLACED);
            }

            doodadDef->doodadDefLink.Unlink();
        } else if (streaming && (doodadDef->staticFlags & MAP_STATIC_FLAGS::MAP_STATIC_FLAG_STREAMING_LOAD_PENDING)) {
            doodadDef->model->LinkToAsyncHead(1);
            doodadDef->staticFlags &= ~MAP_STATIC_FLAGS::MAP_STATIC_FLAG_STREAMING_LOAD_PENDING;
        }

        doodadDef = next;
    }
}

// VERIFY: d3ebe146 manual
// OFFSET: 0x007B5740
void CMap::UpdateDoodadDefBounds(CMapDoodadDef* doodadDef) {
    STORM_ASSERT(doodadDef);

    CM2Model* model = doodadDef->model;
    doodadDef->flags = static_cast<MapObjFlag>(doodadDef->flags | MAPOBJ_FLAG_UNPLACED);

    if (model) {
        if (model->IsLoaded(0, 0)) {
            doodadDef->UpdateBounds();
            doodadDef->flags = static_cast<MapObjFlag>(doodadDef->flags | MAPOBJ_FLAG_PREPARED);
        } else {
            doodadDef->bbox = doodadDef->model->m_shared->m_boundingBox;
            doodadDef->bbox.b.x = doodadDef->position.x + doodadDef->bbox.b.x;
            doodadDef->bbox.b.y = doodadDef->bbox.b.y + doodadDef->position.y;
            doodadDef->bbox.b.z = doodadDef->position.z + doodadDef->bbox.b.z;
            doodadDef->bbox.t.x = doodadDef->position.x + doodadDef->bbox.t.x;
            doodadDef->bbox.t.y = doodadDef->bbox.t.y + doodadDef->position.y;
            doodadDef->bbox.t.z = doodadDef->position.z + doodadDef->bbox.t.z;
            doodadDef->sphere.c = doodadDef->position;
            float dz = doodadDef->bbox.t.z - doodadDef->bbox.b.z;
            float dy = doodadDef->bbox.t.y - doodadDef->bbox.b.y;
            float dx = doodadDef->bbox.t.x - doodadDef->bbox.b.x;
            doodadDef->sphere.r = CMath::sqrt_(dx * dx + (dy * dy + dz * dz));
        }

        CM2Model* current = doodadDef->model;
        current->SetWorldTransform(doodadDef->mat);
    }

    doodadDef->staticFlags &= ~MAP_STATIC_FLAGS::MAP_STATIC_FLAG_INSIDE;
    doodadDef->flags = static_cast<MapObjFlag>((doodadDef->flags & ~(MAPOBJ_FLAG_UNPLACED | MAPOBJ_FLAG_INTERIOR | MAPOBJ_FLAG_EXTERIOR)) | MAPOBJ_FLAG_UNPLACED);
    CMap::LinkStaticEntity(doodadDef);
    doodadDef->ExtendChunkBounds();
    // 12213: "doodadDef->flagExternal"
    STORM_ASSERT(doodadDef->staticFlags & MAP_STATIC_FLAGS::MAP_STATIC_FLAG_EXTERNAL);
    CMap::doodadDefList.LinkToTail(doodadDef);
}

// VERIFY: 05946402 manual
// OFFSET: 0x007B5870
void CMap::UpdateDoodadDefTransform(CMapDoodadDef* doodadDef, const C44Matrix& matrix) {
    STORM_ASSERT(doodadDef);

    doodadDef->position.x = matrix.d0;
    doodadDef->position.y = matrix.d1;
    doodadDef->position.z = matrix.d2;
    doodadDef->scale = CMath::sqrt_(matrix.a2 * matrix.a2 + matrix.a1 * matrix.a1 + matrix.a0 * matrix.a0);
    doodadDef->mat = matrix;
    CMap::UpdateDoodadDefBounds(doodadDef);
}

// VERIFY: 153db93c manual
// OFFSET: 0x007B58C0
void CMap::UpdateDoodadDef(CMapDoodadDef* doodadDef, const C3Vector* position, float facing) {
    STORM_ASSERT(doodadDef);

    doodadDef->position = *position;
    doodadDef->scale = 1.0f;
    doodadDef->mat = C44Matrix();
    doodadDef->mat.d0 = position->x;
    doodadDef->mat.d1 = position->y;
    doodadDef->mat.d2 = position->z;
    doodadDef->mat.RotateAroundZ(facing);
    CMap::UpdateDoodadDefBounds(doodadDef);
}

// VERIFY: d6c4755a manual
// OFFSET: 0x007B5950
void CMap::PreUpdateAreas(bool addToScene) {
    int32_t maxY = CWorld::gbChunkRect.maxY >> MAP_CHUNK_TO_AREA_SHIFT;
    int32_t minX = CWorld::gbChunkRect.minX >> MAP_CHUNK_TO_AREA_SHIFT;
    int32_t minY = CWorld::gbChunkRect.minY >> MAP_CHUNK_TO_AREA_SHIFT;
    int32_t maxX = CWorld::gbChunkRect.maxX >> MAP_CHUNK_TO_AREA_SHIFT;
    int32_t sortCount = 0;
    constexpr int32_t maxCount = 1024;
    CMapAreaEntry* entries = static_cast<CMapAreaEntry*>(alloca(maxCount * sizeof(CMapAreaEntry)));

    CMap::ClearChunkSortList();
    CMap::ProcessChunkLiquidUpdateList();
    CMap::ProcessRenderChunkUpdateList();
    CMap::ProcessDetailDoodadUpdateList();

    int32_t waitForLoad = !(CMap::s_isStreamingMode || CMap::bPreload);
#ifdef WOWDECOMP_TOOL_FEATURES
    if (const WorldEditView* view = WorldEditGetView(); view && view->m_allowPendingMapAssets) {
        waitForLoad = 0;
    }
#endif
    CMapBaseObjLink* link = CMap::areaLinkList.Head();

    while (link) {
        CMapArea* area = static_cast<CMapArea*>(link->owner);
        STORM_ASSERT(area);
        CMapBaseObjLink* next = CMap::areaLinkList.Next(link);

        if (area->index.x >= minX && area->index.x <= maxX && area->index.y >= minY && area->index.y <= maxY) {
            AddAreaToSortList(entries, sortCount, maxCount, area);
        } else if (!area->asyncObject || !area->asyncObject->isCurrent) {
            CMap::FreeBaseObjLink(link);
            CMap::PurgeArea(area);
        }

        link = next;
    }

    for (int32_t y = minY; y <= maxY; y++) {
        for (int32_t x = minX; x <= maxX; x++) {
            int32_t index = CMap::GetAreaIndex(x, y);

            if ((CMap::m_areaInfo[index].flags & SMAreaInfo::FLAG_EXISTS) && !CMap::m_areaTable[index]) {
                CMapArea* area = CMap::PrepareArea(x, y);
                AddAreaToSortList(entries, sortCount, maxCount, area);
            }
        }
    }

    if (sortCount) {
        qsort(entries, sortCount, sizeof(CMapAreaEntry), CompareAreaEntries);
    }

    int32_t lastPending = -1;
    CiRect rect;
    memset(&rect, 0, sizeof(rect));

    for (int32_t i = 0; i < sortCount; i++) {
        CMapArea* area = entries[i].m_area;
        STORM_ASSERT(area);

        if (!area->rawAreaData) {
            CMap::LoadArea(area);
        }

        if (area->index.x < minX || area->index.x > maxX || area->index.y < minY || area->index.y > maxY) {
            continue;
        }

        rect.minX = MAP_CHUNKS_PER_AREA_AXIS * area->index.x;
        rect.minY = MAP_CHUNKS_PER_AREA_AXIS * area->index.y;
        rect.maxX = MAP_CHUNKS_PER_AREA_AXIS * area->index.x + MAP_CHUNKS_PER_AREA_AXIS - 1;
        rect.maxY = MAP_CHUNKS_PER_AREA_AXIS * area->index.y + MAP_CHUNKS_PER_AREA_AXIS - 1;

        if (rect.minX <= CWorld::chunkRect.maxX && rect.minY <= CWorld::chunkRect.maxY && rect.maxX >= CWorld::chunkRect.minX && rect.maxY >= CWorld::chunkRect.minY && waitForLoad && area->asyncObject) {
            AsyncFileReadWait(area->asyncObject);
        }

        if (area->asyncObject) {
            if (CMap::s_isStreamingMode && entries[i].m_dist < 71111.109f) {
                lastPending = i;
            }
        } else {
            rect.minX = area->tileChunkIndex.x;
            rect.minY = area->tileChunkIndex.y;
            rect.maxX = area->tileChunkIndex.x + MAP_CHUNKS_PER_AREA_AXIS - 1;
            rect.maxY = area->tileChunkIndex.y + MAP_CHUNKS_PER_AREA_AXIS - 1;
            CMap::UpdateArea(addToScene, area, &rect, 0);
        }
    }

    if (CMap::s_isStreamingMode) {
        AsyncFile::EnterQueueLock();

        for (int32_t i = lastPending; i >= 0; i--) {
            CMapArea* area = entries[i].m_area;

            if (area->asyncObject && (entries[i].m_dist < 1111.1111f || (entries[i].m_dist < 71111.109f && !CWorldScene::FrustumCull(&area->bounds)))) {
                AsyncFileReadLinkObject(area->asyncObject, 1);
            }
        }

        AsyncFile::LeaveQueueLock();
    }

    if (addToScene) {
        CMap::UpdateBarriers();
    }
}

// VERIFY: 11c34df4 manual
// OFFSET: 0x007B5D00
void CMap::PrepareMapObjDef(CMapObjDef* mapObjDef, CMapObj* mapObj) {
    STORM_ASSERT(mapObjDef);
    STORM_ASSERT(mapObj);

    CAaBox aaBox;
    mapObjDef->flags = static_cast<MapObjFlag>(mapObjDef->flags | MAPOBJ_FLAG_PREPARED);
    mapObj->GetBounds(mapObjDef->sphere);
    mapObjDef->sphere.c *= mapObjDef->mat;
    mapObj->GetBounds(&aaBox);
    CWorldMath::TransformAABox(mapObjDef->mat, aaBox, mapObjDef->bbox);
    mapObjDef->argbColor = *reinterpret_cast<uint32_t*>(&mapObj->argbColor);
    mapObjDef->lightsArray.SetCount(mapObj->ligtsCount);

    for (uint32_t i = 0; i < mapObjDef->lightsArray.Count(); i++) {
        mapObjDef->lightsArray[i] = nullptr;
    }

    CMap::CreateMapObjDefGroups(mapObj, mapObjDef);
}

// VERIFY: 1db2d5f4 manual
// OFFSET: 0x007B5E80
uint32_t CMap::ComputeDoodadLoadProgress(CMapChunk* chunk, float* progress, uint32_t total) {
    *progress = 0.0f;
    float scale = 0.0f;

    if (total) {
        scale = 1.0f / static_cast<float>(total);
    }

    CAaBox box;
    TSList<CMapBaseObjLink, TSGetExplicitLink<CMapBaseObjLink> >* list;

    if (CMap::bDungeon) {
        box.b.x = World::s_currentWorldPos.x - 16.666666f;
        box.b.y = World::s_currentWorldPos.y - 16.666666f;
        box.b.z = World::s_currentWorldPos.z - 16.666666f;
        box.t.x = World::s_currentWorldPos.x + 16.666666f;
        box.t.y = World::s_currentWorldPos.y + 16.666666f;
        box.t.z = World::s_currentWorldPos.z + 16.666666f;
        list = &CMap::doodadDefLinkList;
    } else {
        if (!chunk) {
            return 0;
        }

        box = chunk->bbox;
        box.b.z = World::s_currentWorldPos.z - 16.666666f;
        box.t.z = World::s_currentWorldPos.z + 16.666666f;
        list = &chunk->doodadDefLinkList;
    }

    uint32_t remaining = 0;

    for (CMapBaseObjLink* link = list->Head(); link; link = list->Next(link)) {
        CMapDoodadDef* doodadDef = static_cast<CMapDoodadDef*>(link->owner);

        if ((doodadDef->model && (doodadDef->flags & MAPOBJ_FLAG_PREPARED)) || (doodadDef->staticFlags & MAP_STATIC_FLAGS::MAP_STATIC_FLAG_STREAMING_LOAD_PENDING)) {
            continue;
        }

        if (total) {
            int64_t loaded = 0;
            int64_t size = 0;
            doodadDef->model->ComputeLoadProgress(loaded, size);
            *progress += static_cast<float>(loaded) / static_cast<float>(size) * scale;
        }

        doodadDef->staticFlags |= MAP_STATIC_FLAGS::MAP_STATIC_FLAG_STREAMING_LOAD_PENDING;
        remaining++;
    }

    for (CMapObjDef* mapObjDef = CMap::mapObjDefHash.m_fulllist.Head(); mapObjDef; mapObjDef = CMap::mapObjDefHash.m_fulllist.Next(mapObjDef)) {
        if (mapObjDef->flags & MAPOBJ_FLAG_PREPARED) {
            continue;
        }

        CMapObj* mapObj = mapObjDef->mapObj;

        if (!mapObj->asyncObject) {
            continue;
        }

        if (box.Intersects(mapObjDef->bbox)) {
            remaining++;

            if (mapObj->distToCamera > 0.0f) {
                mapObj->distToCamera = 0.0f;
            }
        }
    }

    *progress += static_cast<float>(total - remaining) * scale;
    return remaining;
}

// VERIFY: 61aca6d6 manual
// OFFSET: 0x007B6110
void CMap::PrepareMapObjDefs(bool addToScene) {
    int32_t waitLoad = 1;

    if (CMap::s_isStreamingMode || CMap::bPreload) {
        waitLoad = 0;
    }

#ifdef WOWDECOMP_TOOL_FEATURES
    if (const WorldEditView* view = WorldEditGetView(); view && view->m_allowPendingMapAssets) {
        waitLoad = 0;
    }
#endif

    CMapObjDef* mapObjDef = CMap::mapObjDefHash.m_fulllist.Head();

    while (mapObjDef) {
        CMapObj* mapObj = mapObjDef->mapObj;
        STORM_ASSERT(mapObj);
        CAaBox& defBox = mapObjDef->bbox;

        if (CWorld::s_objectAreaOfInterest.b.x <= defBox.t.x && CWorld::s_objectAreaOfInterest.b.y <= defBox.t.y && CWorld::s_objectAreaOfInterest.b.z <= defBox.t.z && CWorld::s_objectAreaOfInterest.t.x >= defBox.b.x && CWorld::s_objectAreaOfInterest.t.y >= defBox.b.y && CWorld::s_objectAreaOfInterest.t.z >= defBox.b.z) {
            if (waitLoad && !mapObj->isGroupLoaded) {
                mapObj->WaitLoad();
            }

            if (!(mapObjDef->flags & MAPOBJ_FLAG_PREPARED) && mapObj->isGroupLoaded) {
                CMap::PrepareMapObjDef(mapObjDef, mapObj);
            }
        }

        float dist = NTempest::DistanceSquared(defBox, World::s_currentWorldPos);

        if (dist < mapObj->distToCamera) {
            mapObj->distToCamera = dist;
        }

        for (CMapBaseObjLink* link = mapObjDef->groupLinkList.Head(); link; link = mapObjDef->groupLinkList.Next(link)) {
            CMapObjDefGroup* mapObjDefGroup = static_cast<CMapObjDefGroup*>(link->owner);
            STORM_ASSERT(mapObjDefGroup);
            CMapObjGroup* group = mapObj->GetGroup(mapObjDefGroup->groupNum, 1);
            CAaBox& box = mapObjDefGroup->aaBox;

            if (CWorld::s_objectAreaOfInterest.b.x <= box.t.x && CWorld::s_objectAreaOfInterest.b.y <= box.t.y && CWorld::s_objectAreaOfInterest.b.z <= box.t.z && CWorld::s_objectAreaOfInterest.t.x >= box.b.x && CWorld::s_objectAreaOfInterest.t.y >= box.b.y && CWorld::s_objectAreaOfInterest.t.z >= box.b.z) {
                if (!(group->IsLoaded())) {
                    if (!group->asyncObject) {
                        mapObj->ReadGroup(mapObjDefGroup->groupNum);
                    }

                    if (waitLoad && CWorld::s_groupAreaOfInterest.b.x <= box.t.x && CWorld::s_groupAreaOfInterest.b.y <= box.t.y && CWorld::s_groupAreaOfInterest.b.z <= box.t.z && CWorld::s_groupAreaOfInterest.t.x >= box.b.x && CWorld::s_groupAreaOfInterest.t.y >= box.b.y && CWorld::s_groupAreaOfInterest.t.z >= box.b.z) {
                        mapObj->WaitLoadGroup(mapObjDefGroup->groupNum);
                    }
                }

                group->unused_0190 = 0.0f;

                if (group->IsLoaded()) {
                    if (!(mapObjDefGroup->flags & MAPOBJ_FLAG_GROUP_INIT)) {
                        CMapObj::InitDefGroup(mapObj, group, mapObjDef, mapObjDefGroup);
                    }

                    if (!(mapObjDefGroup->flags & MAPOBJ_FLAG_REFS_CREATED)) {
                        CMapObj::CreateRefs(mapObj, group, mapObjDef, mapObjDefGroup);
                        CMap::FreeBaseObjLinksInBounds(&box);
                    }
                }
            }

            float groupDist = NTempest::DistanceSquared(box, World::s_currentWorldPos);

            if (groupDist < group->distToCamera) {
                group->distToCamera = groupDist;
            }

            if (!addToScene || !(mapObjDef->flags & MAPOBJ_FLAG_PREPARED)) {
                continue;
            }

            if (!(group->IsLoaded())) {
                CWorldScene::s_barrier.AddBarrierMapObjDefGroup(mapObjDefGroup, 50.0f);
                continue;
            }

            if (mapObjDef->flags & MAPOBJ_FLAG_DISABLED) {
                continue;
            }

            if (CWorldScene::boundingBox.Intersects(box)) {
                CWorldScene::AddMapObjDefGroup(mapObjDef, mapObjDefGroup);
            }

            for (CMapObjOccluder* occluder = group->m_occluderList.Head(); occluder; occluder = group->m_occluderList.Next(occluder)) {
                C3Vector a = occluder->m_start * mapObjDef->mat;
                C3Vector b = occluder->m_end * mapObjDef->mat;
                CWorldView::AddOccluder(a, b);
            }
        }

        if (!(mapObjDef->flags & MAPOBJ_FLAG_PREPARED)) {
            CWorldScene::s_barrier.AddBarrier(defBox, 50.0f);
        }

        mapObjDef = CMap::mapObjDefHash.Next(mapObjDef);
    }
}

// VERIFY: c20df2dc manual
// OFFSET: 0x007B64F0
void CMapObjDef::UpdateMoved(CMapObjDef* mapObjDef) {
    STORM_ASSERT(mapObjDef);

    mapObjDef->flags = static_cast<MapObjFlag>(mapObjDef->flags | MAPOBJ_FLAG_NO_DEPTH_SORT);
    CMapObj* mapObj = mapObjDef->mapObj;
    STORM_ASSERT(mapObj);

    if (!mapObj->isGroupLoaded) {
        mapObjDef->sphere.r = 0.0f;
        mapObjDef->sphere.c = mapObjDef->position;
        mapObjDef->bbox.t = mapObjDef->position;
        mapObjDef->bbox.b = mapObjDef->position;
        return;
    }

    CAaBox box;
    box.b = C3Vector(0.0f, 0.0f, 0.0f);
    box.t = C3Vector(0.0f, 0.0f, 0.0f);
    mapObj->GetBounds(mapObjDef->sphere);
    mapObjDef->sphere.c *= mapObjDef->mat;
    mapObj->GetBounds(&box);
    CWorldMath::TransformAABox(mapObjDef->mat, box, mapObjDef->bbox);

    for (CMapBaseObjLink* link = mapObjDef->groupLinkList.Head(); link; link = mapObjDef->groupLinkList.Next(link)) {
        CMapObjDefGroup* mapObjDefGroup = static_cast<CMapObjDefGroup*>(link->owner);
        STORM_ASSERT(mapObjDefGroup);
        CMapObjGroup* group = mapObj->GetGroup(mapObjDefGroup->groupNum, 0);

        if (group) {
            for (int32_t i = 0; i < group->lightRefListCount; i++) {
                uint16_t lightIndex = group->lightRefList[i];
                CMapLight* light = mapObjDef->lightsArray.m_data[lightIndex];

                if (light) {
                    light->light.SetPosition(mapObj->lightList[lightIndex].position * mapObjDef->mat);

                    if (!(mapObjDefGroup->flags & MAPOBJ_FLAG_INTERIOR)) {
                        CMap::UpdateLight(light);
                    }
                }
            }
        }

        CAaBox groupBox;
        groupBox.b = C3Vector(0.0f, 0.0f, 0.0f);
        groupBox.t = C3Vector(0.0f, 0.0f, 0.0f);
        mapObj->GetGroupBounds(&mapObjDefGroup->sphere, mapObjDefGroup->groupNum);
        mapObjDefGroup->sphere.c *= mapObjDef->mat;
        mapObj->GetGroupBounds(&groupBox, mapObjDefGroup->groupNum);
        CWorldMath::TransformAABox(mapObjDef->mat, groupBox, mapObjDefGroup->aaBox);
        mapObjDefGroup->Update(mapObjDef->mat);
    }
}

// VERIFY: 14be0e9a manual
// OFFSET: 0x007B66E0
void CMapObjDef::UpdatePos(CMapObjDef* mapObjDef, const C3Vector* position, float facing, float pitch, float roll) {
    STORM_ASSERT(mapObjDef);

    mapObjDef->position = *position;
    mapObjDef->mat = C44Matrix();
    mapObjDef->mat.d0 = position->x;
    mapObjDef->mat.d1 = position->y;
    mapObjDef->mat.d2 = position->z;
    mapObjDef->mat.RotateAroundZ(facing);
    mapObjDef->mat.RotateAroundY(pitch);
    mapObjDef->mat.RotateAroundX(roll);
    mapObjDef->invMat = mapObjDef->mat.AffineInverse();
    CMapObjDef::UpdateMoved(mapObjDef);
}

// VERIFY: a5601f23 manual
// OFFSET: 0x007B67B0
void CMapObjDef::UpdateMatrix(CMapObjDef* mapObjDef, const C44Matrix& matrix) {
    STORM_ASSERT(mapObjDef);

    mapObjDef->position.x = matrix.d0;
    mapObjDef->position.y = matrix.d1;
    mapObjDef->position.z = matrix.d2;
    mapObjDef->mat = matrix;
    mapObjDef->invMat = matrix.AffineInverse();
    CMapObjDef::UpdateMoved(mapObjDef);
}

// VERIFY: cfdd9f32 manual
// OFFSET: 0x007B6800
void CMapObjDef::LinkDoodadDef(CMapDoodadDef* doodadDef, CMapObjDef* mapObjDef, int32_t testBounds) {
    CMapObj* mapObj = mapObjDef->mapObj;
    STORM_ASSERT(mapObj);
    STORM_ASSERT(doodadDef->wmoSpecialDoodadSet != 0);

    for (CMapBaseObjLink* link = mapObjDef->groupLinkList.Head(); link; link = mapObjDef->groupLinkList.Next(link)) {
        CMapObjDefGroup* group = static_cast<CMapObjDefGroup*>(link->owner);

        if (mapObj->GetGroupFlags(group->groupNum) & (CMapObjGroup::MOGP_FLAGS::F_ALWAYS_DRAW | CMapObjGroup::MOGP_FLAGS::F_UNKNOWN_0x400000 | CMapObjGroup::MOGP_FLAGS::F_UNREACHABLE)) {
            continue;
        }

        if (testBounds && !doodadDef->bbox.Intersects(group->aaBox)) {
            continue;
        }

        CMapBaseObjLink* doodadLink = CMap::AllocBaseObjLink(doodadDef);
        doodadLink->ref = group;
        group->doodadDefLinkList.LinkToHead(doodadLink);
        CMapDoodadDef::ExtendBounds(doodadDef, group);
    }
}

// VERIFY: 4eadefc9 manual
// OFFSET: 0x007B68A0
int32_t CMapObjDef::MoveDoodadDefs(CMapObjDef* fromMapObjDef, uint16_t doodadSet, CMapObjDef* toMapObjDef, uint16_t targetDoodadSet) {
    STORM_ASSERT(fromMapObjDef != toMapObjDef);

    if (!(toMapObjDef->flags & MAPOBJ_FLAG_PREPARED) || !toMapObjDef->groupLinkList.Head()) {
        return 0;
    }

    for (CMapBaseObjLink* link = fromMapObjDef->groupLinkList.Head(); link; link = fromMapObjDef->groupLinkList.Next(link)) {
        CMapObjDefGroup* group = static_cast<CMapObjDefGroup*>(link->owner);
        CMapBaseObjLink* next;

        for (CMapBaseObjLink* doodadLink = group->doodadDefLinkList.Head(); doodadLink; doodadLink = next) {
            CMapDoodadDef* doodadDef = static_cast<CMapDoodadDef*>(doodadLink->owner);
            next = group->doodadDefLinkList.Next(doodadLink);

            if (!doodadDef->wmoSpecialDoodadSet) {
                break;
            }

            if (doodadDef->wmoSpecialDoodadSet != doodadSet) {
                continue;
            }

            CMapBaseObjLink* parentNext;

            for (CMapBaseObjLink* parentLink = doodadDef->m_parentLinkList.Head(); parentLink; parentLink = parentNext) {
                parentNext = doodadDef->m_parentLinkList.Next(parentLink);
                CMap::FreeBaseObjLink(parentLink);
            }

            CMapObjDef::LinkDoodadDef(doodadDef, toMapObjDef, 0);
            STORM_ASSERT(doodadDef->GetRefCount() > 0);
            doodadDef->wmoSpecialDoodadSet = targetDoodadSet;
        }
    }

    return 0;
}

// VERIFY: 8aef7968 manual
// OFFSET: 0x007B69C0
void CMapObjDef::SetDoodadEmittersIgnoresDistance(CMapObjDef* mapObjDef, BOOL ignore, uint16_t doodadSet) {
    for (CMapBaseObjLink* link = mapObjDef->groupLinkList.Head(); link; link = mapObjDef->groupLinkList.Next(link)) {
        CMapObjDefGroup* group = static_cast<CMapObjDefGroup*>(link->owner);

        for (CMapBaseObjLink* doodadLink = group->doodadDefLinkList.Head(); doodadLink; doodadLink = group->doodadDefLinkList.Next(doodadLink)) {
            CMapDoodadDef* doodadDef = static_cast<CMapDoodadDef*>(doodadLink->owner);

            if (!doodadDef->wmoSpecialDoodadSet) {
                break;
            }

            if (doodadDef->wmoSpecialDoodadSet != doodadSet || !doodadDef->model) {
                continue;
            }

            for (uint32_t i = 0;; i++) {
                CM2Model* model = doodadDef->model;

                model->EnsureInitialized();

                if (i >= model->m_shared->m_data->particles.count) {
                    break;
                }

                CParticleEmitter2* emitter = doodadDef->model->GetParticleEmitter(i);

                if (ignore) {
                    emitter->m_flags |= CParticleEmitter2::RUNTIME_FLAGS::IGNORE_DISTANCE;
                } else {
                    emitter->m_flags &= ~CParticleEmitter2::RUNTIME_FLAGS::IGNORE_DISTANCE;
                }
            }
        }
    }
}

// VERIFY: 6908aa4f manual
// OFFSET: 0x007B6B00
void CMap::PrepareUpdate(bool addToScene) {
    if (CWorld::status.m_chunksChanged) {
        CMap::PurgeMaps();
    }

    CMap::bspRecurseCount = 0;
    CMap::mapGetFacetsCount = 0;
    CMap::oldSelectLightParm = 0;
    CMapChunkLiquidBuf::Update(FrameTime::s_tickTimeSec);
    CMapObj::PrepareUpdate();
    CMapRenderChunk::PurgeChunkBufBlocks();
    CMap::PreUpdateAreas(addToScene);
    CMap::PrepareMapObjDefs(addToScene);
    CMap::PrepareMapDoodadDefs();
    CMap::PrepareEntitys(addToScene);

    if (!CMap::bPreload) {
        return;
    }

    if (!CMap::s_isStreamingMode) {
        AsyncFileReadWaitAll();

        if (World::s_loadProgressCallback) {
            World::s_loadProgressCallback(0.25f, World::s_loadProgressParam);
        }

        CMap::PreUpdateAreas(addToScene);
        CMap::PrepareMapObjDefs(addToScene);
        CMapObj::PrepareUpdate();
        CMap::PrepareMapDoodadDefs();
        AsyncFileReadWaitAll();

        if (World::s_loadProgressCallback) {
            World::s_loadProgressCallback(0.5f, World::s_loadProgressParam);
        }

        CMap::PreUpdateAreas(addToScene);
        CMap::PrepareMapObjDefs(addToScene);
        CMapObj::PrepareUpdate();
        CMap::PrepareMapDoodadDefs();
        AsyncFileReadWaitAll();

        if (World::s_loadProgressCallback) {
            World::s_loadProgressCallback(0.66f, World::s_loadProgressParam);
        }

        CMap::PreUpdateAreas(addToScene);
        CMap::PrepareMapObjDefs(addToScene);
        CMapObj::PrepareUpdate();
        CMap::PrepareMapDoodadDefs();
        AsyncFileReadWaitAll();

        if (World::s_loadProgressCallback) {
            World::s_loadProgressCallback(0.75f, World::s_loadProgressParam);
        }

        return;
    }

    CMapArea* area = CMap::GetAreaAtPosition(reinterpret_cast<const C2Vector*>(&World::s_currentWorldPos));

    if (area && area->asyncObject) {
        char fileName[260];
        SFile::GetActualFileName(area->asyncObject->file, fileName, sizeof(fileName));
        AsyncFile::EnterQueueLock();
        AsyncFileReadLinkObject(area->asyncObject, 1);
        AsyncFile::LeaveQueueLock();

        while (area->asyncObject) {
            int64_t local = 0;
            int64_t total = 0;
            SFile::FileGetIsLocalAmount(fileName, local, total);
            AsyncFileReadPollHandler(nullptr, nullptr);

            if (World::s_loadProgressCallback) {
                World::s_loadProgressCallback(static_cast<float>(local) / static_cast<float>(total) * 0.2f, World::s_loadProgressParam);
            }

            OsSleep(10);
        }
    }

    if (World::s_loadProgressCallback) {
        World::s_loadProgressCallback(0.2f, World::s_loadProgressParam);
    }

    CMap::PreUpdateAreas(addToScene);
    CMap::PrepareMapObjDefs(addToScene);
    CMapObj::PrepareUpdate();
    CMap::PrepareMapDoodadDefs();
    AsyncFileReadPollHandler(nullptr, nullptr);

    CMapChunk* chunk = CMap::GetChunkAtPosition(reinterpret_cast<const C2Vector*>(&World::s_currentWorldPos));
    float progress = 0.0f;
    uint32_t doodadTotal = CMap::ComputeDoodadLoadProgress(chunk, &progress, 0);

    if (doodadTotal) {
        uint32_t remaining;

        do {
            OsSleep(10);
            AsyncFileReadPollHandler(nullptr, nullptr);
            CMap::PreUpdateAreas(addToScene);
            CMap::PrepareMapObjDefs(addToScene);
            CMapObj::PrepareUpdate();
            CMap::PrepareMapDoodadDefs();
            remaining = CMap::ComputeDoodadLoadProgress(chunk, &progress, doodadTotal);

            if (World::s_loadProgressCallback) {
                World::s_loadProgressCallback(progress * 0.25f + 0.2f, World::s_loadProgressParam);
            }
        } while (remaining);
    }

    CMap::PreUpdateAreas(addToScene);
    CMap::PrepareMapObjDefs(addToScene);
    CMapObj::PrepareUpdate();
    CMap::PrepareMapDoodadDefs();
    AsyncFileReadPollHandler(nullptr, nullptr);

    uint32_t mapObjTotal = CMap::ComputeMapObjLoadProgress(chunk, &progress, 0);
    CMapObj::PrepareUpdate();

    if (mapObjTotal) {
        uint32_t remaining;

        do {
            OsSleep(10);
            AsyncFileReadPollHandler(nullptr, nullptr);
            CMap::PreUpdateAreas(addToScene);
            CMap::PrepareMapObjDefs(addToScene);
            CMapObj::PrepareUpdate();
            CMap::PrepareMapDoodadDefs();
            remaining = CMap::ComputeMapObjLoadProgress(chunk, &progress, mapObjTotal);

            if (World::s_loadProgressCallback) {
                World::s_loadProgressCallback(static_cast<float>(mapObjTotal - remaining) * 0.3f / static_cast<float>(mapObjTotal) + 0.45f, World::s_loadProgressParam);
            }
        } while (remaining);
    }

    CMap::PreUpdateAreas(addToScene);
    CMap::PrepareMapObjDefs(addToScene);
    CMapObj::PrepareUpdate();
    CMap::PrepareMapDoodadDefs();
    AsyncFileReadPollHandler(nullptr, nullptr);
}

// VERIFY: 7dcf5e0d auto
// OFFSET: 0x007B6ED0
void CMap::LinkDoodadDefToMapObjDefs(CMapDoodadDef* doodadDef, CMapObjDef* skip) {
    for (CMapObjDef* mapObjDef = CMap::mapObjDefHash.m_fulllist.Head(); mapObjDef; mapObjDef = CMap::mapObjDefHash.m_fulllist.Next(mapObjDef)) {
        if (mapObjDef == skip) {
            continue;
        }

        if (!(mapObjDef->flags & MAPOBJ_FLAG_MAPOBJDEF) && (mapObjDef->flags & MAPOBJ_FLAG_PREPARED) && mapObjDef->groupLinkList.Head() && doodadDef->bbox.Intersects(mapObjDef->bbox)) {
            CMapObjDef::LinkDoodadDef(doodadDef, mapObjDef, 1);
        }
    }
}

// VERIFY: 973b4b33 manual
// OFFSET: 0x007B6F60
void CMapObjDef::SetDoodadsEnabled(CMapObjDef* mapObjDef, BOOL enable, uint16_t doodadSet) {
    for (CMapBaseObjLink* link = mapObjDef->groupLinkList.Head(); link; link = mapObjDef->groupLinkList.Next(link)) {
        CMapObjDefGroup* group = static_cast<CMapObjDefGroup*>(link->owner);
        CMapBaseObjLink* next;

        for (CMapBaseObjLink* doodadLink = group->doodadDefLinkList.Head(); doodadLink; doodadLink = next) {
            CMapDoodadDef* doodadDef = static_cast<CMapDoodadDef*>(doodadLink->owner);
            next = group->doodadDefLinkList.Next(doodadLink);

            if (!doodadDef->wmoSpecialDoodadSet) {
                break;
            }

            if (doodadDef->wmoSpecialDoodadSet != doodadSet || !doodadDef->model) {
                continue;
            }

            if (enable) {
                doodadDef->flags = static_cast<MapObjFlag>(doodadDef->flags & ~(MAPOBJ_FLAG_DISABLED | MAPOBJ_FLAG_NO_HITTEST));
                doodadDef->staticFlags &= ~MAP_STATIC_FLAGS::MAP_STATIC_FLAG_LIQUID_CACHE_MASK;
                CMap::LinkDoodadDefToMapObjDefs(doodadDef, mapObjDef);
                continue;
            }

            doodadDef->flags = static_cast<MapObjFlag>(doodadDef->flags | MAPOBJ_FLAG_DISABLED | MAPOBJ_FLAG_NO_HITTEST);
            CMapBaseObjLink* parentNext;

            for (CMapBaseObjLink* parentLink = doodadDef->m_parentLinkList.Head(); parentLink; parentLink = parentNext) {
                parentNext = doodadDef->m_parentLinkList.Next(parentLink);
                CMapBaseObj* baseObj = parentLink->ref;
                STORM_ASSERT(baseObj->GetType() != CMapBaseObj::Type_Chunk);

                if (baseObj->GetType() & CMapBaseObj::Type_MapObjDefGroup) {
#if defined(WOWDECOMP_ASSERTIONS)
                    const CMapObjDefGroup* mapObjDefGroup = static_cast<CMapObjDefGroup*>(baseObj);
                    STORM_ASSERT(mapObjDefGroup->m_parentLinkList.Head()->ref->GetType() & CMapBaseObj::Type_MapObjDef);
#endif
                    if (baseObj->m_parentLinkList.Head()->ref == mapObjDef) {
                        continue;
                    }
                }

                CMap::FreeBaseObjLink(parentLink);
            }
        }
    }
}
