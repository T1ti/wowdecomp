#include "CMap.h"
#include "WoW/Source/Object/ObjectClient/Types.h"
#include "WoW/Source/WorldClient/WorldLightingConstants.h"
#include "WoW/Source/WorldClient/WorldConstants.h"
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
#include "Engine/Source/Tempest/CMath.h"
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
#include "WoW/Source/WorldClient/CWorldMath.h"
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
#include "Engine/Source/ConsoleBase/ConsoleVar.h"
#include "WoW/Source/Game/GameClient/ProjectTex.h"
#include "WoW/Source/DB/Rec/TerrainTypeRec.h"

// VERIFY: 2f11b480 manual
// OFFSET: 0x007A2070
static int32_t CompareIntersectCandidates(const void* a, const void* b) {
    const MapObjIntersectCandidate* ca = static_cast<const MapObjIntersectCandidate*>(a);
    const MapObjIntersectCandidate* cb = static_cast<const MapObjIntersectCandidate*>(b);

    if (cb->t > ca->t)
        return -1;

    if (cb->t < ca->t)
        return 1;

    return 0;
}

// VERIFY: 24e6cf3e auto
// OFFSET: 0x007A20B0
static const char* PathFileName(const char* path) {
    const char* name = path;

    for (const char* separator = SStrStrI(path, "\\"); separator; separator = SStrStrI(separator + 1, "\\")) {
        name = separator + 1;
    }

    return name;
}

// VERIFY: 85e5829e manual
// OFFSET: 0x007A20E0
void CMap::VectorIntersectSX(CiRect& rect) {
    int32_t x = rect.minX;

    if (x <= rect.maxX) {
        do {
            CMap::AddCollideCell(x, rect.minY);
            x++;
        } while (x <= rect.maxX);
    } else {
        do {
            CMap::AddCollideCell(x, rect.minY);
            x--;
        } while (x >= rect.maxX);
    }
}

// VERIFY: 8a929a73 manual
// OFFSET: 0x007A2180
void CMap::VectorIntersectSY(CiRect& rect) {
    int32_t y = rect.minY;

    if (y <= rect.maxY) {
        do {
            CMap::AddCollideCell(rect.minX, y);
            y++;
        } while (y <= rect.maxY);
    } else {
        do {
            CMap::AddCollideCell(rect.minX, y);
            y--;
        } while (y >= rect.maxY);
    }
}

// VERIFY: 6d1fef26 manual
// OFFSET: 0x007A2230
void CMap::VectorIntersectDX(C3Vector& start, C3Vector& end, CiRect& sRect) {
    int32_t y = sRect.minY;
    float slope = (end.y - start.y) / (end.x - start.x);
    int32_t x = sRect.minX;
    float intercept = start.y - start.x * slope;

    int32_t next;
    int32_t step;

    if (sRect.maxX <= x) {
        next = sRect.minX;
        step = -1;
    } else {
        next = x + 1;
        step = 1;
    }

    float edge = next * SMOLTILE_SIZE;

    CMap::AddCollideCell(x, y);

    while (x != sRect.maxX + step) {
        if (CMap::cCount >= CMap::COLLIDE_LIST_SIZE - 4) {
            return;
        }

        int32_t edgeY = CMath::fint_((slope * edge + intercept) * OO_COORD_TO_SUBCHUNK - 0.5f);

        if (edgeY != y) {
            CMap::AddCollideCell(x, edgeY);
        }

        x += step;
        edge = step * SMOLTILE_SIZE + edge;

        CMap::AddCollideCell(x, edgeY);

        y = edgeY;
    }

    if (y != sRect.maxY) {
        CMap::AddCollideCell(sRect.maxX, sRect.maxY);
    }
}

// VERIFY: 6264b08b manual
// OFFSET: 0x007A23E0
void CMap::VectorIntersectDY(C3Vector& start, C3Vector& end, CiRect& sRect) {
    float slope = (end.y - start.y) / (end.x - start.x);
    int32_t x = sRect.minX;
    int32_t y = sRect.minY;
    float intercept = start.y - start.x * slope;
    float invSlope = 1.0f / slope;

    int32_t next;
    int32_t step;

    if (sRect.maxY <= sRect.minY) {
        next = sRect.minY;
        step = -1;
    } else {
        next = y + 1;
        step = 1;
    }

    float edge = next * SMOLTILE_SIZE;

    CMap::AddCollideCell(sRect.minX, sRect.minY);

    while (y != sRect.maxY + step) {
        if (CMap::cCount >= CMap::COLLIDE_LIST_SIZE - 4) {
            return;
        }

        int32_t edgeX = CMath::fint_((edge - intercept) * invSlope * OO_COORD_TO_SUBCHUNK - 0.5f);

        if (edgeX != x) {
            CMap::AddCollideCell(edgeX, y);
        }

        edge = step * SMOLTILE_SIZE + edge;
        y += step;

        CMap::AddCollideCell(edgeX, y);

        x = edgeX;
    }

    if (x != sRect.maxX) {
        CMap::AddCollideCell(sRect.maxX, sRect.maxY);
    }
}

// VERIFY: 136b6340 manual
// OFFSET: 0x007A25A0
World::ObjectCollisionData::ObjectCollisionData() {
}

// VERIFY: 09bec685 manual
// OFFSET: 0x007A25F0
static void AddHitDebugModel(World::HitTestDebug* hitInfo, int32_t depth, CM2Model* model) {
    for (; model; model = model->m_attachNext) {
        if (hitInfo->m_numModels == 16) {
            break;
        }

        World::HitTestDebug::Model* entry = &hitInfo->m_models[hitInfo->m_numModels++];
        entry->m_name = PathFileName(model->m_shared->m_fileName);
        entry->m_depth = depth;
        entry->m_bbox = model->GetCurrentBoundingBox();
        entry->m_sphere = model->GetCurrentBoundingSphere();
        entry->m_numGeometryBatches = model->GetNumGeometryBatches();
        entry->m_numPrimitives = model->GetNumPrimitives();
        entry->m_numOtherBatches = model->GetNumBatches() - entry->m_numGeometryBatches;
        entry->m_numBones = (model->m_runtimeFlags & M2_FLAGS::M2_INITIALIZED) ? model->m_shared->m_data->bones.count : 0;

        model->EnsureInitialized();

        entry->m_numLights = model->m_shared->m_data->lights.count;
        entry->m_numCurrentLights = model->GetCurrentLightCount();
        entry->m_attachmentId = model->m_attachmentId;
        entry->m_attachmentScale = 1.0f;

        if (model->m_attachmentId != MODEL_ATTACHMENT_ID::ATTACH_NONE && model->m_attachParent) {
            entry->m_attachmentScale = model->m_attachParent->GetAttachmentWorldScale(model->m_attachmentId);
        }

        entry->m_model = model;
        entry->m_numCombinableBatches = model->GetNumCombinableDoodadBatches();
        entry->m_instanceCountMax = model->GetInstanceCountMax();
        entry->m_groupName = nullptr;
        entry->m_groupNum = 0;
        entry->m_groupFlags = 0;
        AddHitDebugModel(hitInfo, depth + 1, model->m_attachList);
    }
}

// VERIFY: 0869a654 manual
// OFFSET: 0x007A2760
void CMap::VectorIntersectDoodadDefs(TSList<CMapBaseObjLink, TSGetExplicitLink<CMapBaseObjLink> >* list, uint32_t flags) {
    for (CMapBaseObjLink* link = list->Head(); link; link = list->Next(link)) {
        CMapDoodadDef* doodadDef = static_cast<CMapDoodadDef*>(link->owner);

        if ((flags & WORLD_QUERY_VISIBLE_OPAQUE) && doodadDef->culled != CMapStaticEntity::CULL_VISIBLE) {
            continue;
        }

        if ((doodadDef->flags & MAPOBJ_FLAG_NO_HITTEST) || !(doodadDef->flags & MAPOBJ_FLAG_PREPARED) || doodadDef->queryTag == CMap::s_queryTag) {
            continue;
        }

        CM2Model* model = doodadDef->model;

        if (!model) {
            continue;
        }

        int32_t mode = -1;

        if (doodadDef->collisionGuid) {
            if (flags & WORLD_QUERY_OBJECT_COLLISION) {
                mode = CM2Model::HIT_TEST_COLLISION;
            } else if (flags & (WORLD_QUERY_OBJECT_RENDER | WORLD_QUERY_OBJECT_UNKNOWN_0x400000)) {
                mode = CM2Model::HIT_TEST_RENDER;
            }
        } else if (flags & WORLD_QUERY_M2_COLLISION) {
            mode = CM2Model::HIT_TEST_COLLISION;
        } else if (flags & (WORLD_QUERY_M2_RENDER | WORLD_QUERY_M2_UNKNOWN_0x4 | WORLD_QUERY_M2_NON_OPAQUE)) {
            if (flags & WORLD_QUERY_M2_NON_OPAQUE) {
                mode = CM2Model::HIT_TEST_NON_OPAQUE;
            } else {
                mode = (flags & WORLD_QUERY_VISIBLE_OPAQUE) ? CM2Model::HIT_TEST_OPAQUE : CM2Model::HIT_TEST_RENDER;
            }
        }

        STORM_ASSERT(model->m_scene->IsHitTesting()); // 12213: "m_scene->IsHitTesting()"

        if (mode >= 0 && (model->m_runtimeFlags & M2_FLAGS::M2_INITIALIZED)) {
            if (!model->m_hitTestPrev) {
                model->m_hitTestPrev = &model->m_scene->m_hitList;
                model->m_hitTestNext = model->m_scene->m_hitList;
                model->m_scene->m_hitList = model;

                if (model->m_hitTestNext) {
                    model->m_hitTestNext->m_hitTestPrev = &model->m_hitTestNext;
                }
            }

            model->m_hitTestMode = mode;
            model->m_hitTestOwner = doodadDef;
            model->m_hitTestGroup = 0;
        }

        doodadDef->queryTag = CMap::s_queryTag;
    }
}

// VERIFY: 690f8e3c manual
// OFFSET: 0x007A2960
void CMap::VectorIntersectEntitys(TSList<CMapBaseObjLink, TSGetExplicitLink<CMapBaseObjLink> >* list, uint32_t flags) {
    if (!World::s_objectCollisionCallback) {
        return;
    }

    for (CMapBaseObjLink* link = list->Head(); link; link = list->Next(link)) {
        CMapEntity* entity = static_cast<CMapEntity*>(link->owner);

        if ((flags & WORLD_QUERY_VISIBLE_OPAQUE) && entity->culled != CMapStaticEntity::CULL_VISIBLE) {
            continue;
        }

        if (!(entity->staticFlags & MAP_STATIC_FLAGS::MAP_STATIC_FLAG_COLLIDABLE)) {
            return;
        }

        if (entity->queryTag == CMap::s_queryTag || (entity->staticFlags & MAP_STATIC_FLAGS::MAP_STATIC_FLAG_HIDDEN)) {
            continue;
        }

        World::ObjectCollisionData data;
        WOWGUID guid = { entity->funcParam64 };

        if (!World::s_objectCollisionCallback(&guid, entity->funcParam32, &data, flags)) {
            continue;
        }

        CM2Model* model = data.m_model;

        if (!model) {
            continue;
        }

        STORM_ASSERT(model->m_scene->IsHitTesting()); // 12213: "m_scene->IsHitTesting()"

        if (model->m_runtimeFlags & M2_FLAGS::M2_INITIALIZED) {
            if (!model->m_hitTestPrev) {
                model->m_hitTestPrev = &model->m_scene->m_hitList;
                model->m_hitTestNext = model->m_scene->m_hitList;
                model->m_scene->m_hitList = model;

                if (model->m_hitTestNext) {
                    model->m_hitTestNext->m_hitTestPrev = &model->m_hitTestNext;
                }
            }

            model->m_hitTestMode = (flags & WORLD_QUERY_OBJECT_COLLISION) ? CM2Model::HIT_TEST_COLLISION : CM2Model::HIT_TEST_RENDER;
            model->m_hitTestGroup = 0;
            model->m_hitTestOwner = entity;
        }

        entity->queryTag = CMap::s_queryTag;
    }
}

// VERIFY: 0e38b513 manual
// OFFSET: 0x007A2AA0
uint32_t CMap::QueryIntersectingModels(CM2Model** doodads, uint32_t maxDoodadsToReturn, const CAaBox& box, uint32_t flags) {
    if (!maxDoodadsToReturn) {
        return 0;
    }

    uint32_t numFound = 0;

    for (CMapObjDef* mapObjDef = CMap::mapObjDefHash.m_fulllist.Head(); mapObjDef; mapObjDef = CMap::mapObjDefHash.Next(mapObjDef)) {
        if ((mapObjDef->flags & MAPOBJ_FLAG_NO_HITTEST) || !mapObjDef->bbox.Intersects(box)) {
            continue;
        }

        CMapObj* mapObj = mapObjDef->mapObj;

        for (CMapBaseObjLink* link = mapObjDef->groupLinkList.Head(); link; link = mapObjDef->groupLinkList.Next(link)) {
            CMapObjDefGroup* defGroup = static_cast<CMapObjDefGroup*>(link->owner);

            if (!mapObj->IsGroupLoaded(defGroup->groupNum) || !defGroup->aaBox.Intersects(box)) {
                continue;
            }

            for (CMapBaseObjLink* doodadLink = defGroup->doodadDefLinkList.Head(); doodadLink; doodadLink = defGroup->doodadDefLinkList.Next(doodadLink)) {
                CMapStaticEntity* doodadDef = static_cast<CMapStaticEntity*>(doodadLink->owner);
                CM2Model* model = doodadDef->model;

                if (!model) {
                    continue;
                }

                uint32_t doodadFlags = doodadDef->flags;

                if (!(doodadFlags & MAPOBJ_FLAG_PREPARED) || !doodadDef->bbox.Intersects(box)) {
                    continue;
                }

                uint32_t match = (flags & WORLD_QUERY_RENDER_MASK) != 0;

                if (flags & WORLD_QUERY_PROJ_TEX_DOODADS) {
                    match |= doodadFlags & MAPOBJ_FLAG_PROJ_TEX;
                }

                if (flags & WORLD_QUERY_COLLISION_MASK) {
                    match |= (doodadFlags & MAPOBJ_FLAG_NO_HITTEST) == 0;
                }

                if (match) {
                    STORM_ASSERT(numFound < maxDoodadsToReturn);
                    doodads[numFound++] = model;

                    if (numFound == maxDoodadsToReturn) {
                        return numFound;
                    }
                }
            }
        }
    }

    return numFound;
}

// VERIFY: 4b94dd93 manual
// OFFSET: 0x007A2C60
void CMap::SetHitTestDebug(World::HitTestDebug* hitInfo, CMapBaseObj* hitObject) {
    hitInfo->m_bbox.b.x = 0.0f;
    hitInfo->m_bbox.b.y = 0.0f;
    hitInfo->m_bbox.b.z = 0.0f;
    hitInfo->m_bbox.t.x = 0.0f;
    hitInfo->m_bbox.t.y = 0.0f;
    hitInfo->m_bbox.t.z = 0.0f;
    hitInfo->m_sphere.c.x = 0.0f;
    hitInfo->m_sphere.c.y = 0.0f;
    hitInfo->m_sphere.c.z = 0.0f;
    hitInfo->m_sphere.r = 0.0f;
    hitInfo->m_labelPos.x = 0.0f;
    hitInfo->m_labelPos.y = 0.0f;
    hitInfo->m_type = World::HitTestDebug::TYPE_NONE;
    hitInfo->m_numModels = 0;
    hitInfo->m_numParents = 0;
    hitInfo->m_labelPos.z = 0.0f;

    if (!hitObject) {
        return;
    }

    CM2Model* model = nullptr;

    if (hitObject->GetType() & CMapBaseObj::Type_DoodadDef) {
        CMapStaticEntity* entity = static_cast<CMapStaticEntity*>(hitObject);
        hitInfo->m_type = World::HitTestDebug::TYPE_DOODAD;
        hitInfo->m_bbox = entity->bbox;
        hitInfo->m_sphere = entity->sphere;
        hitInfo->m_labelPos = entity->visCenter;
        hitInfo->m_labelPos.z += 0.1f;
        model = entity->model;
    } else if (hitObject->GetType() & CMapBaseObj::Type_Entity) {
        CMapStaticEntity* entity = static_cast<CMapStaticEntity*>(hitObject);
        hitInfo->m_type = World::HitTestDebug::TYPE_ENTITY;
        hitInfo->m_bbox = entity->bbox;
        hitInfo->m_sphere = entity->sphere;
        hitInfo->m_labelPos = entity->visCenter;

        if (entity->staticFlags & MAP_STATIC_FLAGS::MAP_STATIC_FLAG_LINK_MULTIPLE_WMO_GROUPS) {
            float raised = hitInfo->m_labelPos.z + 4.0f;
            float top = entity->bbox.t.z + 0.1f;
            hitInfo->m_labelPos.z = top > raised ? raised : top;
        }

        model = entity->model;
    } else if (hitObject->GetType() & CMapBaseObj::Type_MapObjDefGroup) {
        CMapObjDefGroup* defGroup = static_cast<CMapObjDefGroup*>(hitObject);
        CMapObjDef* mapObjDef = static_cast<CMapObjDef*>(defGroup->m_parentLinkList.Head()->ref);
        STORM_ASSERT(mapObjDef->GetType() & CMapBaseObj::Type_MapObjDef);
        CMapObj* mapObj = mapObjDef->mapObj;
        STORM_ASSERT(mapObj);
        CMapObjGroup* group = mapObj->GetGroup(defGroup->groupNum, 0);
        World::HitTestDebug::Model* entry = &hitInfo->m_models[hitInfo->m_numModels++];
        hitInfo->m_type = World::HitTestDebug::TYPE_MAP_OBJ_GROUP;
        entry->m_name = PathFileName(mapObj->wmoName);
        entry->m_depth = 0;
        entry->m_bbox = defGroup->aaBox;
        entry->m_sphere = defGroup->sphere;
        entry->m_numGeometryBatches = group->batchListCount;
        entry->m_numPrimitives = group->polyListSize;
        entry->m_model = nullptr;
        entry->m_attachmentScale = 1.0f;
        entry->m_numOtherBatches = 0;
        entry->m_numBones = 0;
        entry->m_numLights = 0;
        entry->m_numCurrentLights = 0;
        entry->m_attachmentId = MODEL_ATTACHMENT_ID::ATTACH_SHIELD;
        entry->m_numCombinableBatches = 0;
        entry->m_instanceCountMax = 0;
        entry->m_groupName = group->groupName;
        entry->m_groupNum = defGroup->groupNum;
        entry->m_groupFlags = group->flags & CMapObjGroup::MOGP_FLAGS::F_EXTERIOR;
        entry->m_doodadSet = mapObjDef->doodadSet;
    }

    CMapBaseObj* object = hitObject;

    if (object->GetType() & CMapBaseObj::Type_MapObjDefGroup) {
        object = object->m_parentLinkList.Head()->ref;
    }

    for (CMapBaseObjLink* link = object->m_parentLinkList.Head(); link; link = object->m_parentLinkList.Next(link)) {
        CMapBaseObj* parent = link->ref;

        if (!parent) {
            continue;
        }

        if (parent->GetType() & CMapBaseObj::Type_Chunk) {
            if (hitInfo->m_numParents < 8) {
                World::HitTestDebug::Parent* entry = &hitInfo->m_parents[hitInfo->m_numParents++];
                entry->m_name = "Terrain";
                entry->m_groupName = nullptr;
                entry->m_chunkOffset = static_cast<CMapChunk*>(parent)->cOffset;
            }
        } else if (parent->GetType() & CMapBaseObj::Type_MapObjDefGroup) {
            CMapObjDefGroup* defGroup = static_cast<CMapObjDefGroup*>(parent);
            const CMapObjDef* mapObjDef = static_cast<CMapObjDef*>(defGroup->m_parentLinkList.Head()->ref);
            STORM_ASSERT(mapObjDef->GetType() & CMapBaseObj::Type_MapObjDef);
            CMapObj* mapObj = mapObjDef->mapObj;
            STORM_ASSERT(mapObj);
            CMapObjGroup* group = mapObj->GetGroup(defGroup->groupNum, 0);

            if (hitInfo->m_numParents < 8) {
                World::HitTestDebug::Parent* entry = &hitInfo->m_parents[hitInfo->m_numParents++];
                entry->m_name = PathFileName(mapObj->wmoName);
                entry->m_groupName = group->groupName;
                entry->m_chunkOffset.x = 0;
                entry->m_chunkOffset.y = 0;
            }
        }
    }

    if (model) {
        while (model->m_attachParent) {
            model = model->m_attachParent;
        }

        AddHitDebugModel(hitInfo, 0, model);
    }
}

// VERIFY: a85f0fdc manual
// OFFSET: 0x007A30D0
bool CMap::VectorIntersect(C3Vector* start, C3Vector* end, uint32_t flags, uint32_t defIgnoreFlags, float* distance, uint16_t* hitIndex, CMapObj** outMapObj, CMapObjDef** outMapObjDef, CMapObjDefGroup** outMapObjDefGroup) {
    uint32_t modelFlags = flags & WORLD_QUERY_MODEL_MASK;

    if (modelFlags) {
        World::s_m2Scene->BeginHitTest();
    }

    C3Vector delta = *end - *start;
    float length = CMath::sqrt_(delta.x * delta.x + (delta.y * delta.y + delta.z * delta.z));
    CAaBox box;
    box.b = C3Vector(0.0f, 0.0f, 0.0f);
    box.t = C3Vector(0.0f, 0.0f, 0.0f);
    MapObjIntersectCandidate* candidates = static_cast<MapObjIntersectCandidate*>(alloca(sizeof(MapObjIntersectCandidate) * 500));
    uint32_t testListCount = 0;

    for (CMapObjDef* def = CMap::mapObjDefHash.m_fulllist.Head(); def; def = CMap::mapObjDefHash.m_fulllist.Next(def)) {
        if (defIgnoreFlags & def->flags) {
            continue;
        }

        CMapObj* owner = def->mapObj;

        if (!owner || !owner->isGroupLoaded || !CWorldMath::VectorIntersectAABox2(def->bbox, *start, *end)) {
            continue;
        }

        uint32_t groupCount = def->defGroups.m_count == 0xFFFFFFFF ? def->defGroups.m_dynamic.m_count : def->defGroups.m_count;

        for (uint32_t i = 0; i < groupCount; i++) {
            CMapObjDefGroup* group = def->defGroups[i];

            if (!owner->IsGroupLoaded(i) || !CWorldMath::VectorIntersectAABox2(group->aaBox, *start, *end)) {
                continue;
            }

            MapObjIntersectCandidate& candidate = candidates[testListCount++];
            candidate.def = def;
            candidate.group = group;
            STORM_ASSERT(testListCount < 500);
            C3Vector localStart = *start * def->invMat;

            if (owner->TestGroupBounds(localStart, i)) {
                candidate.t = 0.0f;
                continue;
            }

            owner->GetGroupBounds(&box, i);
            float x = localStart.x >= box.b.x ? (box.t.x >= localStart.x ? localStart.x : box.t.x) : box.b.x;
            float y = localStart.y >= box.b.y ? (box.t.y >= localStart.y ? localStart.y : box.t.y) : box.b.y;
            float z = localStart.z >= box.b.z ? (box.t.z >= localStart.z ? localStart.z : box.t.z) : box.b.z;
            candidate.t = CMath::sqrt_((localStart.x - x) * (localStart.x - x) + (localStart.z - z) * (localStart.z - z) + (localStart.y - y) * (localStart.y - y)) / length;
        }
    }

    qsort(candidates, testListCount, sizeof(MapObjIntersectCandidate), CompareIntersectCandidates);
    uint32_t ignoreFlags = CMapObj::CreateWmoIgnoreFlags(flags);
    float bestT = *distance;
    bool hit = false;
    int32_t bestFace = -1;

    for (uint32_t i = 0; i < testListCount; i++) {
        CMapObjDef* def = candidates[i].def;
        CMapObjDefGroup* group = candidates[i].group;
        CMapObj* mapObj = def->mapObj;
        C3Vector localStart = *start * def->invMat;
        C3Vector localEnd = *end * def->invMat;

        if (candidates[i].t <= bestT && mapObj->TestGroupBounds(localStart, localEnd, group->groupNum) && mapObj->Intersect(localStart, localEnd, &bestT, flags, ignoreFlags, group->groupNum, &bestFace)) {
            hit = true;

            if (outMapObj) {
                *outMapObj = mapObj;
            }

            if (outMapObjDef) {
                *outMapObjDef = def;
            }

            if (outMapObjDefGroup) {
                *outMapObjDefGroup = group;
            }
        }

        if (modelFlags) {
            CMap::VectorIntersectDoodadDefs(&group->doodadDefLinkList, flags);
        }

        if (flags & WORLD_QUERY_ENTITY_MASK) {
            CMap::VectorIntersectEntitys(&group->entityLinkList, flags);
        }
    }

    if (hit) {
        *distance = bestT;

        if (hitIndex) {
            *hitIndex = static_cast<uint16_t>(bestFace);
        }
    }

    if (modelFlags) {
        C3Vector localStart = *start * CWorldScene::camTransportView;
        C3Vector localEnd = *end * CWorldScene::camTransportView;
        float t = *distance;
        CMapBaseObj* owner = static_cast<CMapBaseObj*>(World::s_m2Scene->EndHitTest(localStart, localEnd, t, 0));

        if (t < *distance) {
            if ((owner->GetType() & CMapBaseObj::Type_DoodadDef) && static_cast<CMapDoodadDef*>(owner)->collisionGuid.m_guid) {
                s_lastCollisionGUID = static_cast<CMapDoodadDef*>(owner)->collisionGuid;
            }

            *distance = t;

            if (hitIndex) {
                *hitIndex = 0xFFFF;
            }

            return true;
        }
    }

    if (!hit && hitIndex) {
        *hitIndex = 0xFFFF;
    }

    return hit;
}

// VERIFY: 3fe9ef3a manual
// OFFSET: 0x007A3570
bool CMap::VectorIntersectSubChunkList(C3Vector* start, C3Vector* end, float* distance, uint32_t queryFlags, CMapChunk** hitChunk) {
    // 12213: "queryFlags & (CWorld::WQF_allLiquidFlags | CWorld::WQF_doodadMask | CWorld::WQF_gameObjMask | CWorld::WQF_terrain | CWorld::WQF_allObjsAllGeo)"
    STORM_ASSERT(queryFlags & (WORLD_QUERY_LIQUID_MASK | WORLD_QUERY_DOODAD_MASK | WORLD_QUERY_TERRAIN | WORLD_QUERY_ALL_OBJS_ALL_GEO));
    const uint32_t* scPtr = CMap::scCollideList.m_data;
    STORM_ASSERT(scPtr);
    // The binary seeds the current chunk from the first scPtr's out-of-range bit, with X and Y crossed.
    // In-range cells give 0 for both, so a walk starting in the world's corner chunk never loads a chunk.
    uint32_t lastChunkCellY = scPtr[0] & MAP_CELLS_PER_MAP_AXIS;
    uint32_t lastChunkCellX = scPtr[1] & MAP_CELLS_PER_MAP_AXIS;
    uint32_t remaining = CMap::cCount;
    CMapChunk* chunk = nullptr;
    CMapChunk* bestChunk = nullptr;
    uint32_t modelFlags = queryFlags & WORLD_QUERY_MODEL_MASK;

    if (modelFlags) {
        World::s_m2Scene->BeginHitTest();
    }

    float dx = end->x - start->x;
    float dy = end->y - start->y;
    float dz = end->z - start->z;
    C3Vector origin = *start;
    float invLength = 1.0f / CMath::sqrt_(dz * dz + dy * dy + dx * dx);
    C3Vector dir(dx * invLength, dy * invLength, invLength * dz);
    float bestDist = *distance;

    while (remaining) {
        uint32_t cellX = scPtr[0];
        uint32_t cellY = scPtr[1];
        remaining -= 2;
        scPtr += 2;

        if (cellX > MAP_CELLS_PER_MAP_AXIS || cellY > MAP_CELLS_PER_MAP_AXIS) {
            break;
        }

        uint32_t chunkCellX = cellX & MAP_CELL_CHUNK_MASK;
        uint32_t chunkCellY = cellY & MAP_CELL_CHUNK_MASK;

        if (chunkCellX != lastChunkCellX || chunkCellY != lastChunkCellY) {
            CMapArea* area = CMap::GetAreaForCell(cellX, cellY);

            if (!area || area->asyncObject) {
                break;
            }

            chunk = area->GetChunkForCell(cellX, cellY);

            if (!chunk) {
                break;
            }

            lastChunkCellX = chunkCellX;
            lastChunkCellY = chunkCellY;
            origin.x = start->x - chunk->topLeftCoords.x;
            origin.y = start->y - chunk->topLeftCoords.y;
            origin.z = start->z - chunk->topLeftCoords.z;

            if (modelFlags) {
                CMap::VectorIntersectDoodadDefs(&chunk->doodadDefLinkList, queryFlags);
            }

            if (queryFlags & WORLD_QUERY_ENTITY_MASK) {
                CMap::VectorIntersectEntitys(&chunk->entityLinkList, queryFlags);
            }
        }

        uint32_t subX = cellX & MAP_CELL_INDEX_MASK;
        uint32_t subY = cellY & MAP_CELL_INDEX_MASK;
        C3Ray ray;
        ray.origin = origin;
        ray.dir = dir;

        if (queryFlags & WORLD_QUERY_TERRAIN) {
            float t = FLT_MAX;

            if (chunk->Intersect(subX, subY, ray, &t)) {
                float dist = t * invLength;

                if (bestDist > dist && dist >= 0.0f) {
                    bestDist = dist;
                    bestChunk = chunk;
                }
            }
        }

        if (queryFlags & WORLD_QUERY_LIQUID_MASK) {
            int32_t checkType = (queryFlags & WORLD_QUERY_WATER_WALK_LIQUID) && !(queryFlags & WORLD_QUERY_LIQUID);

            for (CChunkLiquid* liquid = chunk->liquidsList.Head(); liquid; liquid = chunk->liquidsList.Next(liquid)) {
                if (checkType && !(g_liquidTypeDB.GetRecord(liquid->type)->m_flags & LIQUID_TYPE_FLAG_WATER_WALKING)) {
                    continue;
                }

                if (!liquid->TileExists(subX, subY)) {
                    continue;
                }

                uint32_t tilesY = liquid->tileEnd.y - liquid->tileBegin.y + 1;
                uint32_t vertsY = liquid->tileEnd.y - liquid->tileBegin.y + 2;
                uint32_t base = subX + tilesY * (subY - liquid->tileBegin.x) - liquid->tileBegin.y;
                uint32_t pattern[6] = { 0, vertsY, tilesY, 0, 1, vertsY };

                for (uint32_t i = 0; i < 2; i++) {
                    float t = 0.0f;
                    uint32_t tri[3] = { base + pattern[3 * i], base + pattern[3 * i + 1], base + pattern[3 * i + 2] };

                    if (NTempest::Intersect(ray, liquid->verts, tri, &t, nullptr, 0.01f)) {
                        float dist = t * invLength;

                        if (bestDist > dist && dist >= 0.0f) {
                            bestDist = dist;
                            bestChunk = chunk;
                        }
                    }
                }
            }
        }
    }

    if (modelFlags) {
        if (queryFlags & WORLD_QUERY_RENDER_HIT_TEST_MASK) {
            C3Vector localStart = *start * CWorldScene::camTransportView;
            C3Vector localEnd = *end * CWorldScene::camTransportView;
            World::s_m2Scene->EndHitTest(localStart, localEnd, bestDist, 0);
        } else {
            World::s_m2Scene->EndHitTestCollisionWorld(*start, *end, bestDist);
        }
    }

    if (bestDist >= *distance) {
        return false;
    }

    *distance = bestDist;

    if (hitChunk) {
        *hitChunk = bestChunk;
    }

    return true;
}

// VERIFY: 2f69e7ee auto
// OFFSET: 0x007A39F0
bool CMap::VectorIntersectTerrain(C3Vector* start, C3Vector* end, float* t, uint32_t queryFlags, CMapChunk** chunk) {
    float startX = -(start->y - HALF_WORLD_SIZE);
    float startY = -(start->x - HALF_WORLD_SIZE);
    float endX = -(end->y - HALF_WORLD_SIZE);
    float endY = -(end->x - HALF_WORLD_SIZE);

    float dX = endX - startX;
    float dY = endY - startY;

    CiRect sRect;
    sRect.maxY = CMath::fint_(endY * OO_COORD_TO_SUBCHUNK - 0.5f);
    sRect.minX = CMath::fint_(startX * OO_COORD_TO_SUBCHUNK - 0.5f);
    sRect.minY = CMath::fint_(startY * OO_COORD_TO_SUBCHUNK - 0.5f);
    sRect.maxX = CMath::fint_(endX * OO_COORD_TO_SUBCHUNK - 0.5f);

    CMap::cCount = 0;

    if (fabsf(dX) < 0.00000023841858f || sRect.minX == sRect.maxX) {
        CMap::VectorIntersectSY(sRect);
    } else if (fabsf(dY) < 0.00000023841858f || sRect.minY == sRect.maxY) {
        CMap::VectorIntersectSX(sRect);
    } else {
        C3Vector e(endX, endY, 0.0f);
        C3Vector s(startX, startY, 0.0f);

        if (fabsf(dY) >= fabsf(dX)) {
            CMap::VectorIntersectDY(s, e, sRect);
        } else {
            CMap::VectorIntersectDX(s, e, sRect);
        }
    }

    return CMap::VectorIntersectSubChunkList(start, end, t, queryFlags, chunk);
}

// VERIFY: b625f45f manual
// OFFSET: 0x007A3B70
bool CMap::Intersect(C3Vector* start, C3Vector* end, C3Vector* hitPoint, float* dist, uint32_t flags, World::HitTestDebug* hitInfo) {
    STORM_ASSERT(dist);

    CMap::s_queryTag++;
    bool hit = false;
    CMapObjDef* mapObjDef = nullptr;
    CMapObjDefGroup* mapObjDefGroup = nullptr;

    if (flags & (WORLD_QUERY_MODEL_MASK | WORLD_QUERY_WMO_MASK | WORLD_QUERY_LIQUID_MASK)) {
        World::s_m2Scene->m_lastHit.m_model = nullptr;
        s_lastCollisionGUID = WOWGUID{ 0 };
        CMapObj* mapObj;

        if (CMap::VectorIntersect(start, end, flags, MAPOBJ_FLAG_NO_HITTEST, dist, nullptr, &mapObj, &mapObjDef, &mapObjDefGroup)) {
            if (mapObjDef && mapObjDef->objectGuid.m_guid) {
                s_lastCollisionGUID = mapObjDef->objectGuid;
            }

            if (hitInfo) {
                if (World::s_m2Scene->m_lastHit.m_model) {
                    CMap::SetHitTestDebug(hitInfo, static_cast<CMapBaseObj*>(World::s_m2Scene->m_lastHitOwner));
                } else {
                    CMap::SetHitTestDebug(hitInfo, mapObjDefGroup);
                }
            }

            hit = true;
        }
    }

    if (flags & (WORLD_QUERY_MODEL_MASK | WORLD_QUERY_TERRAIN | WORLD_QUERY_LIQUID_MASK)) {
        World::s_m2Scene->m_lastHit.m_model = nullptr;

        if (CMap::VectorIntersectTerrain(start, end, dist, flags, nullptr)) {
            s_lastCollisionGUID = WOWGUID{ 0 };

            if (hitInfo && World::s_m2Scene->m_lastHit.m_model) {
                CMap::SetHitTestDebug(hitInfo, static_cast<CMapBaseObj*>(World::s_m2Scene->m_lastHitOwner));
            }

            hit = true;
        }
    }

    if (!hit) {
        return false;
    }

    if (hitPoint) {
        float t = *dist;
        C3Vector point;
        point.x = (end->x - start->x) * t + start->x;
        point.y = (end->y - start->y) * t + start->y;
        point.z = (end->z - start->z) * t + start->z;
        *hitPoint = point;
    }

    return true;
}
