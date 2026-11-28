#include "MapObj.h"
#include "Engine/Source/Tempest/Color.h"
#include "WoW/Source/WorldClient/WorldConstants.h"
#include <cfloat>
#include <cstdlib>
#include <malloc.h>
#include <new>
#include "Engine/Source/Gx/CGxVertexPC.h"
#include "WoW/Source/WorldClient/PolyClipper.h"
#include <cstring>
#include <cmath>
#include "Engine/Source/Base/CDataAllocator.h"
#include "Engine/Source/Base/Handle.h"
#include "Engine/Source/Base/ObjectAlloc.h"
#include "Engine/Source/BlizzardCore/Source/Packages/Mopaq/SFile.h"
#include "Engine/Source/Gx/CGxBuf.h"
#include "Engine/Source/Gx/CGxDevice/CGxDevice.h"
#include "Engine/Source/Gx/CGxLight.h"
#include "Engine/Source/Gx/CGxTex.h"
#include "Engine/Source/Gx/Gx.h"
#include "Engine/Source/Gx/Types.h"
#include "Engine/Source/Gxu/GxuLight.h"
#include "Engine/Source/Model2/M2Light.h"
#include "Engine/Source/Services/AsyncFile.h"
#include "Engine/Source/Services/Texture.h"
#include "Engine/Source/ShaderEffect/ShaderEffect.h"
#include "Engine/Source/ShaderEffect/ShaderEffectManager.h"
#include "Engine/Source/ShaderEffect/ShadowCache.h"
#include "Engine/Source/Storm/H/storm.h"
#include "Engine/Source/Storm/H/stpl.h"
#include "Engine/Source/Tempest/C2Vector.h"
#include "Engine/Source/Tempest/C3Ray.h"
#include "Engine/Source/Tempest/C3Segment.h"
#include "Engine/Source/Tempest/C3Vector.h"
#include "Engine/Source/Tempest/C44Matrix.h"
#include "Engine/Source/Tempest/C4Plane.h"
#include "Engine/Source/Tempest/C4Vector.h"
#include "Engine/Source/Tempest/CAaBox.h"
#include "Engine/Source/Tempest/CAaSphere.h"
#include "Engine/Source/Tempest/CFrustum.h"
#include "Engine/Source/Tempest/CImVector.h"
#include "Engine/Source/Tempest/CMath.h"
#include "Engine/Source/Tempest/CWFrustum.h"
#include "Engine/Source/Tempest/NTempest.h"
#include "WoW/Source/DB/Rec/WMOAreaTableRec.h"
#include "WoW/Source/WorldClient/CMapBaseObjLink.h"
#include "WoW/Source/WorldClient/CPortalView.h"
#include "WoW/Source/WorldClient/CWorldMath.h"
#include "WoW/Source/WorldClient/CWorldOcclusion.h"
#include "WoW/Source/WorldClient/DayNight.h"
#include "WoW/Source/WorldClient/DayNight__DNInfo.h"
#include "WoW/Source/WorldClient/FrameTime.h"
#include "WoW/Source/WorldClient/Map.h"
#include "WoW/Source/WorldClient/MapChunk.h"
#include "WoW/Source/WorldClient/MapDoodadDef.h"
#include "WoW/Source/WorldClient/MapLight.h"
#include "WoW/Source/WorldClient/MapObjDef.h"
#include "WoW/Source/WorldClient/MapObjGroup.h"
#include "WoW/Source/WorldClient/MapRenderChunk.h"
#include "WoW/Source/WorldClient/Types.h"
#include "WoW/Source/WorldClient/World.h"
#include "WoW/Source/Ui/MinimapFrame.h"
#include "WoW/Source/Ui/GameUI.h"
#include <new>
#include "Engine/Source/ConsoleBase/ConsoleVar.h"
#include "Engine/Source/Gx/CGxMatrixStack.h"

// STATIC: 0x00AEE008
uint32_t CMapObj::s_maxLiquidQueryDepth = 2;

// STATIC: 0x00ADFF50
static int32_t s_portalExtCount = 2048;

// STATIC: 0x00D1BEE8
TSGrowableArray<C3Vector> s_portalVerts;

// STATIC: 0x00D1C3D4
CShaderEffect* CMapObj::s_unifiedShaders[CMapObj::SHADER_TYPE::SHADER_COUNT];

// STATIC: 0x00D1C3F0
CShaderEffect* CMapObj::s_classicShaders[CMapObj::SHADER_TYPE::SHADER_COUNT];

// STATIC: 0x00D1C40C
uint32_t* CMapObj::occluderHeap;

// STATIC: 0x00D1C454
TSHashTable<CMapObj, HASHKEY_NONE> CMapObj::mapObjHash;

// STATIC: 0x00D1C410
int32_t CMapObj::bPoolsDirty;

// STATIC: 0x00D1C41C
CMapObjDef* s_stampedMapObjDef;

// STATIC: 0x00D1C424
uint32_t s_portalStamp;

// STATIC: 0x00D1C428
static HASHKEY_NONE s_mapObjHashKey;

// STATIC: 0x00D1BED8
RENDER_CALLBACK CMapObj::gRenderCallback;

// STATIC: 0x00D1BEDC
void* CMapObj::gRenderUserParam;

// STATIC: 0x00ADFE44
CMapObj::RENDER_MODE CMapObj::s_renderMode = CMapObj::RENDER_MODE::DEFAULT_RENDER;

// STATIC: 0x00CFBEC4
void (CMapObj::*CMapObj::s_renderGroupExterior)(CMapObjGroup* group, uint32_t index);

// STATIC: 0x00CFBECC
void (CMapObj::*CMapObj::s_renderGroupInterior)(CMapObjGroup* group, uint32_t index);

// STATIC: 0x00CFBEB4
int32_t CWorldScene::s_fogPermute;

// STATIC: 0x00CFBEAC
CMapObj::LIGHTING_MODE CMapObj::s_lightingMode;

// VERIFY: 7a37847b auto
// OFFSET: 0x007A6140
World::TriData::Batch* World::TriData::AllocBatch() {
    if (World::TriData::nBatches + 1 >= WORLD_TRI_POOL_LIMITS::TRI_QUERY_BATCH_CAPACITY) {
        World::TriData::statusFlags |= WORLD_TRI_QUERY_STATUS::TRI_QUERY_STATUS_OVERFLOW;
        return nullptr;
    }

    Batch* batch = &World::TriData::batches[World::TriData::nBatches++];
    batch->matrix = nullptr;
    batch->vertices = nullptr;
    batch->normalList = nullptr;
    batch->heights = nullptr;
    batch->vertexIndices = nullptr;
    batch->faceIndices = nullptr;
    batch->indexCount = 0;
    batch->faceCount = 0;
    batch->minVertexIndex = 0;
    batch->maxVertexIndex = 0;
    batch->def = nullptr;
    batch->minVertexIndex = 0xFFFF;

    return batch;
}

// VERIFY: dd78a681 manual
// OFFSET: 0x007A6190
uint16_t* __stdcall World::TriData::AllocIndices(uint32_t count) {
    uint32_t cursor = World::TriData::indexCursor;

    if (cursor + count >= WORLD_TRI_POOL_LIMITS::TRI_QUERY_INDEX_CAPACITY) {
        World::TriData::statusFlags |= WORLD_TRI_QUERY_STATUS::TRI_QUERY_STATUS_OVERFLOW;
        return nullptr;
    }

    World::TriData::indexCursor += count;
    return &World::TriData::indexPool[cursor];
}

// VERIFY: b6bac718 auto
// OFFSET: 0x007A6B40
void CMapObj::SetGroupRenderCallback(RENDER_CALLBACK callback, void* param) {
    CMapObj::gRenderCallback = callback;
    CMapObj::gRenderUserParam = param;
}

// VERIFY: ade70db6 auto
// OFFSET: 0x007A6B60
void CMapObj::InvokeRenderCallback(uint32_t groupNum) {
    if (this->GetGroup(groupNum, 0) && CMapObj::gRenderCallback) {
        CMapObj::gRenderCallback(groupNum, CMapObj::gRenderUserParam);
    }
}

// VERIFY: cf5959ca auto
// OFFSET: 0x007AE030
void CMapObj::Delete(CMapObj* mapObj) {
    if (--mapObj->refCount <= 0) {
        mapObj->flushTimer = 0.0f;
    }
}

// VERIFY: 38e3657c auto
// OFFSET: 0x007AE060
void CMapObj::UpdatePools() {
    CMapObj::bPoolsDirty = 0;
}

// VERIFY: 1dd1286b auto
// OFFSET: 0x007AE070
void CMapObj::InitPtrs() {
    this->header = nullptr;
    this->textureNameList = nullptr;
    this->groupNameList = nullptr;
    this->groupInfo = nullptr;
    this->portalVertexList = nullptr;
    this->portalList = nullptr;
    this->portalRefList = nullptr;
    this->lightList = nullptr;
    this->doodadSetList = nullptr;
    this->doodadNameList = nullptr;
    this->doodadDefList = nullptr;
    this->fogList = nullptr;
    this->convexVolumePlanes = nullptr;
    this->texturesSize = 0;
    this->groupNameSize = 0;
    this->groupInfoCount = 0;
    this->planeVertCount = 0;
    this->portalsCount = 0;
    this->portalRefCount = 0;
    this->ligtsCount = 0;
    this->doodadSetCount = 0;
    this->doodadNameSize = 0;
    this->doodadDefCount = 0;
    this->fogCount = 0;
    this->convexVolumePlaneCount = 0;
}

// VERIFY: 692709d1 manual
// OFFSET: 0x007AE110
void CMapObj::AsyncFailedCallback(CAsyncObject* object) {
    void* buffer = object->buffer;
    AsyncFileReadDestroyObject(object);
    SMemFree(buffer, __FILE__, __LINE__, 0);
}

// VERIFY: f7f5970e auto
// OFFSET: 0x007AE1A0
void CMapObj::ReadGroup(uint32_t index) {
#if defined(WOWDECOMP_ASSERTIONS)
    const CMapObjGroup* group = this->groupPtrList[index];
    STORM_ASSERT(group);
    // 12213: "group->rawData == __null"
    STORM_ASSERT(group->rawData == nullptr);
    // 12213: "group->asyncObject == __null"
    STORM_ASSERT(group->asyncObject == nullptr);
#endif

    this->ReadGroup(index, false);
}

// VERIFY: d92cbc0c auto
// OFFSET: 0x007AE1C0
void CMapObj::WaitLoad() {
    while (this->asyncObject) {
        AsyncFileReadWait(this->asyncObject);
    }
}

// VERIFY: edb456aa manual
// OFFSET: 0x007AE300
void CMapObj::Init() {
    this->flushTimer = 0.0f;
    this->refCount = 0;
    this->pWmoData = nullptr;
    this->bbox.b = C3Vector(0.0f, 0.0f, 0.0f);
    this->distToCamera = FLT_MAX;
    this->bbox.t = C3Vector(0.0f, 0.0f, 0.0f);
    this->wmoFileSize = 0;
    this->asyncObject = nullptr;
    this->isGroupLoaded = 0;
    this->interiorGroupCount = 0xFFFF;
    this->materialList = nullptr;
    this->materialCount = 0;
    this->mapObjGroupCount = 0;
    this->InitPtrs();
}

// VERIFY: b756cecb manual
// OFFSET: 0x007AE3B0
void CMapObj::Clear() {
    int32_t freeData = 1;

    if (this->asyncObject) {
        freeData = AsyncFile::Cancel(this->asyncObject, CMapObj::AsyncFailedCallback);
        this->asyncObject = nullptr;
    }

    for (uint32_t i = 0; i < static_cast<uint32_t>(this->materialCount); i++) {
        for (uint32_t j = 0; j < SMOMaterial::MAPID_COUNT; j++) {
            if (this->materialList[i].Textures()[j]) {
                HandleClose(reinterpret_cast<HOBJECT>(this->materialList[i].Textures()[j]));
                this->materialList[i].Textures()[j] = nullptr;
            }
        }
    }

    for (uint32_t i = 0; i < static_cast<uint32_t>(this->mapObjGroupCount); i++) {
        CMap::FreeMapObjGroup(this->groupPtrList[i]);
        this->groupPtrList[i] = nullptr;
    }

    this->mapObjGroupCount = 0;
    this->InitPtrs();

    if (this->pWmoData) {
        if (freeData) {
            SMemFree(this->pWmoData, __FILE__, __LINE__, 0);
        }

        this->pWmoData = nullptr;
    }

    this->wmoFileSize = 0;
}

// VERIFY: c6f5dc77 manual
// OFFSET: 0x007AE4C0
BOOL CMapObj::IsGroupLoaded(int32_t index) const {
    if (this->isGroupLoaded) {
        STORM_ASSERT(groupPtrList[index]);
        return this->groupPtrList[index]->IsLoaded();
    }

    return 0;
}

// VERIFY: 2a027261 manual
// OFFSET: 0x007AE4F0
BOOL CMapObj::IsGroupLoading(int32_t index) const {
    if (!this->isGroupLoaded) {
        return 0;
    }

    STORM_ASSERT(groupPtrList[index]);
    return this->groupPtrList[index]->asyncObject != nullptr;
}

// VERIFY: bd150d57 manual
// OFFSET: 0x007AE520
void CMapObj::GetBounds(CAaSphere& sphere) {
    if (this->isGroupLoaded) {
        float sumY = this->bbox.t.y + this->bbox.b.y;
        float sumZ = this->bbox.t.z + this->bbox.b.z;
        sphere.c.x = (this->bbox.t.x + this->bbox.b.x) * 0.5f;
        sphere.c.y = sumY * 0.5f;
        sphere.c.z = 0.5f * sumZ;

        float dz = this->bbox.t.z - sphere.c.z;
        float dy = this->bbox.t.y - sphere.c.y;
        float dx = this->bbox.t.x - sphere.c.x;
        sphere.r = sqrt(dx * dx + (dy * dy + dz * dz));
    } else {
        sphere.c.x = 0.0f;
        sphere.r = 0.0f;
        sphere.c.y = 0.0f;
        sphere.c.z = 0.0f;
    }
}

// VERIFY: ebd0cfad manual
// OFFSET: 0x007AE5E0
void CMapObj::GetBounds(CAaBox* box) {
    if (this->isGroupLoaded) {
        *box = this->bbox;
    } else {
        box->b = C3Vector(0.0f, 0.0f, 0.0f);
        box->t = C3Vector(0.0f, 0.0f, 0.0f);
    }
}

// VERIFY: 3ce41eea manual
// OFFSET: 0x007AE670
void CMapObj::GetGroupBounds(CAaSphere* sphere, int32_t index) {
    if (this->isGroupLoaded) {
        CAaBox& box = this->groupInfo[index].boundingBox;
        float sumY = box.t.y + box.b.y;
        float sumZ = box.t.z + box.b.z;
        sphere->c.x = (box.t.x + box.b.x) * 0.5f;
        sphere->c.y = sumY * 0.5f;
        sphere->c.z = 0.5f * sumZ;

        float dz = box.t.z - sphere->c.z;
        float dy = box.t.y - sphere->c.y;
        float dx = box.t.x - sphere->c.x;
        sphere->r = sqrt(dx * dx + (dy * dy + dz * dz));
    } else {
        sphere->c.x = 0.0f;
        sphere->r = 0.0f;
        sphere->c.y = 0.0f;
        sphere->c.z = 0.0f;
    }
}

// VERIFY: a237d260 manual
// OFFSET: 0x007AE720
void CMapObj::GetGroupBounds(CAaBox* box, int32_t index) {
    if (this->isGroupLoaded) {
        *box = this->groupInfo[index].boundingBox;
    } else {
        box->b.x = 0.0f;
        box->b.y = 0.0f;
        box->t.x = 0.0f;
        box->b.z = 0.0f;
        box->t.y = 0.0f;
        box->t.z = 0.0f;
    }
}

// VERIFY: edac55fb manual
// OFFSET: 0x007AE7B0
uint32_t CMapObj::GetGroupFlags(int32_t index) {
    if (this->isGroupLoaded) {
        return this->groupInfo[index].flags;
    }

    return 0;
}

// VERIFY: 8c25cdca manual
// OFFSET: 0x007AE7E0
bool CMapObj::TestBounds(CAaBox& box) {
    return this->isGroupLoaded && this->bbox.Intersects(box);
}

// VERIFY: 1571ed48 manual
// OFFSET: 0x007AE810
bool CMapObj::ContainsPointInBounds(C3Vector& point) {
    return this->isGroupLoaded && this->bbox.ContainsPoint(point);
}

// VERIFY: 8e7e27fe manual
// OFFSET: 0x007AE840
bool CMapObj::TestBounds(C3Vector& start, C3Vector& end) {
    return this->isGroupLoaded && CWorldMath::VectorIntersectAABox2(this->bbox, start, end);
}

// VERIFY: 735b2379 auto
// OFFSET: 0x007AE880
bool CMapObj::TestGroupBounds(C3Vector& start, C3Vector& end, uint32_t groupNum) {
    return this->isGroupLoaded && (this->groupPtrList[groupNum]->IsLoaded()) && CWorldMath::VectorIntersectAABox2(this->groupInfo[groupNum].boundingBox, start, end);
}

// VERIFY: 6fd4dc44 auto
// OFFSET: 0x007AE970
bool CMapObj::GroupBoundingBoxIntersectsSphere(C3Vector& pos, uint32_t groupNum, float radius) {
    if (!this->isGroupLoaded || !(this->groupPtrList[groupNum]->IsLoaded())) {
        return false;
    }

    CAaBox& box = this->groupInfo[groupNum].boundingBox;

    if (pos.x + radius < box.b.x || pos.x - radius > box.t.x || pos.y + radius < box.b.y || pos.y - radius > box.t.y || radius + pos.z < box.b.z || pos.z - radius > box.t.z) {
        return false;
    }

    return true;
}

// VERIFY: fa51d8fa manual
// OFFSET: 0x007AEA80
CMapObjGroup* CMapObj::GetGroup(int32_t index, BOOL allowUnloaded) {
    if (!this->isGroupLoaded) {
        return nullptr;
    }

    CMapObjGroup* group = this->groupPtrList[index];

    if (!(group->IsLoaded()) && !allowUnloaded) {
        return nullptr;
    }

    return group;
}

// VERIFY: 0d13eb33 auto
// OFFSET: 0x007AEAB0
void CMapObj::WaitLoadGroup(uint32_t index) {
    CMapObjGroup* group = this->groupPtrList[index];

    STORM_ASSERT(group);

    while (group->asyncObject) {
        STORM_ASSERT(group->asyncObject);
        AsyncFileReadWait(group->asyncObject);
    }
}

// VERIFY: ca64417c auto
// OFFSET: 0x007AEAE0
char* CMapObj::GetGroupName(int32_t index) {
    if (this->isGroupLoaded) {
        CMapObjGroup* group = this->groupPtrList[index];

        if (group->IsLoaded()) {
            return group->groupName;
        }
    }

    return nullptr;
}

// VERIFY: 5d16452e manual
// OFFSET: 0x007AEB10
SMOGroupInfo* CMapObj::GetGroupInfo(int32_t index) {
    if (this->isGroupLoaded) {
        return &this->groupInfo[index];
    }

    return nullptr;
}

// VERIFY: 3afaacbc manual
// OFFSET: 0x007AEC30
int32_t CMapObj::GetDoodadSet(uint32_t index) {
    if (!this->isGroupLoaded || index >= this->doodadDefCount) {
        return -1;
    }

    for (uint32_t i = 0; i < this->doodadSetCount; i++) {
        SMODoodadSet& set = this->doodadSetList[i];

        if (set.count && index >= set.startIndex && index <= set.count + set.startIndex - 1) {
            return i;
        }
    }

    return -1;
}

// VERIFY: 9a315686 auto
// OFFSET: 0x007AF280
bool CMapObj::VectorIntersectPortal(const C3Segment& seg, float* t, uint32_t* groups, BOOL useSphere) {
    C3Ray ray;
    ray.origin = seg.start;
    float dx = seg.end.x - seg.start.x;
    float dy = seg.end.y - seg.start.y;
    float dz = seg.end.z - seg.start.z;
    float length = sqrtf(dz * dz + dy * dy + dx * dx);
    float inv = 1.0f / length;
    ray.dir = C3Vector(dx * inv, dy * inv, inv * dz);

    float maxT = length * *t;
    bool found = false;

    for (int32_t g = 0; g < this->groupInfoCount; g++) {
        bool hit;

        if (useSphere) {
            hit = this->GroupBoundingBoxIntersectsSphere(const_cast<C3Vector&>(seg.start), g, 0.01f);
        } else {
            if (!this->isGroupLoaded || !(this->groupPtrList[g]->IsLoaded())) {
                continue;
            }

            hit = CWorldMath::VectorIntersectAABox2(this->groupInfo[g].boundingBox, const_cast<C3Vector&>(seg.start), const_cast<C3Vector&>(seg.end));
        }

        if (!hit || !this->isGroupLoaded) {
            continue;
        }

        CMapObjGroup* group = this->groupPtrList[g];

        if (!(group->IsLoaded())) {
            continue;
        }

        SMOPortalRef* ref = &this->portalRefList[group->portalStart];

        for (int32_t i = 0; i < group->portalCount; i++, ref++) {
            SMOPortal& portal = this->portalList[ref->portalIndex];
            C3Vector point(0.0f, 0.0f, 0.0f);
            float portalT;

            if (!NTempest::Intersect(ray, portal.plane, &portalT, &point, 0.1f) || portalT < 0.0f || portalT > maxT) {
                continue;
            }

            C3Vector::EAxis axis = portal.plane.n.MajorAxis();

            if (!NTempest::Intersect(point, &this->portalVertexList[portal.startVertex], portal.count, axis)) {
                continue;
            }

            maxT = portalT;
            found = true;

            float side = portal.plane.n.y * seg.start.y + portal.plane.n.z * seg.start.z + portal.plane.n.x * seg.start.x + portal.plane.d;

            if ((side >= 0.0f && ref->side <= 0) || (side < 0.0f && ref->side > 0)) {
                groups[0] = ref->groupIndex;
                groups[1] = g;
            } else {
                groups[0] = g;
                groups[1] = ref->groupIndex;
            }
        }
    }

    if (found) {
        *t = maxT * inv;
    }

    return found;
}

// VERIFY: 69522e9c manual
// OFFSET: 0x007AFEE0
void CMapObj::Initialize() {
    s_portalStamp = 0;
    CWorldScene::s_curMapObjDef = nullptr;
    s_stampedMapObjDef = nullptr;
    s_portalExtCount = 2048;
    s_portalVerts.Reserve(1024, 0);
    s_portalVerts.m_chunk = 1024;

    CMapObj::s_classicShaders[CMapObj::SHADER_TYPE::DIFFUSE] = CShaderEffectManager::GetEffect("MapObjDiffuse");
    CMapObj::s_classicShaders[CMapObj::SHADER_TYPE::SPECULAR] = CShaderEffectManager::GetEffect("MapObjSpecular");
    CMapObj::s_classicShaders[CMapObj::SHADER_TYPE::METAL] = CShaderEffectManager::GetEffect("MapObjMetal");
    CMapObj::s_classicShaders[CMapObj::SHADER_TYPE::ENVIRONMENT] = CShaderEffectManager::GetEffect("MapObjEnv");
    CMapObj::s_classicShaders[CMapObj::SHADER_TYPE::OPAQUE_EFFECT] = CShaderEffectManager::GetEffect("MapObjOpaque");
    CMapObj::s_classicShaders[CMapObj::SHADER_TYPE::ENVIRONMENT_METAL] = CShaderEffectManager::GetEffect("MapObjEnvMetal");
    CMapObj::s_classicShaders[CMapObj::SHADER_TYPE::COMPOSITE] = nullptr;

    CMapObj::s_unifiedShaders[CMapObj::SHADER_TYPE::DIFFUSE] = CShaderEffectManager::GetEffect("MapObjUDiffuse");
    CMapObj::s_unifiedShaders[CMapObj::SHADER_TYPE::SPECULAR] = CShaderEffectManager::GetEffect("MapObjUSpecular");
    CMapObj::s_unifiedShaders[CMapObj::SHADER_TYPE::METAL] = CShaderEffectManager::GetEffect("MapObjUMetal");
    CMapObj::s_unifiedShaders[CMapObj::SHADER_TYPE::ENVIRONMENT] = CShaderEffectManager::GetEffect("MapObjUEnv");
    CMapObj::s_unifiedShaders[CMapObj::SHADER_TYPE::OPAQUE_EFFECT] = CShaderEffectManager::GetEffect("MapObjUOpaque");
    CMapObj::s_unifiedShaders[CMapObj::SHADER_TYPE::ENVIRONMENT_METAL] = CShaderEffectManager::GetEffect("MapObjUEnvMetal");
    CMapObj::s_unifiedShaders[CMapObj::SHADER_TYPE::COMPOSITE] = CShaderEffectManager::GetEffect("MapObjUComposite");

    CMapObj::bPoolsDirty = 1;
    // 12213: "occluderHeap == __null"
    STORM_ASSERT(occluderHeap == nullptr);
    CMapObj::occluderHeap = new (__FILE__, __LINE__) uint32_t(ObjectAllocAddHeap(sizeof(CMapObjOccluder), 128, "MAPOBJOCC", true));
}

// VERIFY: ff23c0be manual
// OFFSET: 0x007B0160
CMapObjOccluder* CMapObj::AllocOccluderNode(uint32_t* heap) {
    uint32_t memHandle;
    void* mem = nullptr;

    if (!ObjectAlloc(*heap, &memHandle, &mem, false)) {
        return nullptr;
    }

    CMapObjOccluder* occluder = static_cast<CMapObjOccluder*>(mem);

    if (occluder) {
        occluder->m_start = C3Vector(0.0f, 0.0f, 0.0f);
        occluder->m_link.m_prevLink = nullptr;
        occluder->m_link.m_next = nullptr;
        occluder->m_end = C3Vector(0.0f, 0.0f, 0.0f);
    }

    occluder->m_memHandle = memHandle;
    return occluder;
}

// VERIFY: 81a97e96 auto
// OFFSET: 0x007B01C0
void CMapObj::Destroy() {
    CMapObj::ClearCache(1);
    CMapObjGroup::Destroy();

    for (uint32_t i = 0; i < sizeof(CMapObj::s_classicShaders) / sizeof(CMapObj::s_classicShaders[0]); i++) {
        CMapObj::s_classicShaders[i] = nullptr;
    }

    for (uint32_t i = 0; i < sizeof(CMapObj::s_unifiedShaders) / sizeof(CMapObj::s_unifiedShaders[0]); i++) {
        CMapObj::s_unifiedShaders[i] = nullptr;
    }

    CShaderEffectManager::DestroyAllEffects();

    if (CMapObj::occluderHeap) {
        SMemFree(CMapObj::occluderHeap, "delete", SLOG_FUNCTION, 0);
        CMapObj::occluderHeap = nullptr;
    }
}

// VERIFY: e6f8b5e3 manual
// OFFSET: 0x007B0040
void CMapObj::ClearCache(int32_t unused1) {
    CMapObj* mapObj = CMapObj::mapObjHash.m_fulllist.Head();

    while (mapObj) {
        CMapObj* next = CMapObj::mapObjHash.Next(mapObj);

        if (!mapObj->refCount) {
            CMapObj::mapObjHash.Unlink(mapObj);
            CMap::FreeMapObj(mapObj);
        }

        mapObj = next;
    }
}












// VERIFY: 51ea4524 manual
// OFFSET: 0x007AE140
uint32_t CMapObj::CreateWmoIgnoreFlags(uint32_t flags) {
    if (flags & WORLD_QUERY_WMO_NON_OPAQUE) {
        return SMOPoly::F_NOCAMCOLLIDE | SMOPoly::F_COLLISION | SMOPoly::UNKNOWN_0x40 | SMOPoly::F_COLLIDE_HIT | SMOPoly::IGNORE_OPAQUE;
    }

    uint32_t result = SMOPoly::F_NOCAMCOLLIDE | SMOPoly::F_DETAIL | SMOPoly::F_COLLISION | SMOPoly::F_RENDER | SMOPoly::UNKNOWN_0x40 | SMOPoly::F_COLLIDE_HIT;

    if (flags & WORLD_QUERY_WMO_COLLISION) {
        result &= ~(SMOPoly::F_COLLISION | SMOPoly::F_RENDER);
    }

    if (flags & WORLD_QUERY_WMO_RENDER) {
        result &= ~(SMOPoly::F_DETAIL | SMOPoly::F_RENDER);
    }

    if (!(flags & WORLD_QUERY_WMO_CAMERA)) {
        result &= ~SMOPoly::F_NOCAMCOLLIDE;
    }

    if (!(flags & WORLD_QUERY_WALKABLE_ONLY)) {
        result &= ~SMOPoly::UNKNOWN_0x40;
    }

    if (flags & WORLD_QUERY_VISIBLE_OPAQUE) {
        if (flags & WORLD_QUERY_ALL_OBJS_ALL_GEO) {
            return ~static_cast<uint32_t>(SMOPoly::F_DETAIL | SMOPoly::F_RENDER | SMOPoly::IGNORE_BLENDED | SMOPoly::IGNORE_OPAQUE);
        }

        return result | SMOPoly::IGNORE_BLENDED;
    }

    return result;
}



























// VERIFY: 688ff659 manual
// OFFSET: 0x0079BBF0
void CMapObj::QueryLiquidSounds(uint32_t groupIndex, uint32_t fromGroup, uint32_t depth, uint32_t* minDepth, const C3Vector& pos, TSGrowableArray<World::LiquidQueryResult>& results) {
    if (depth > CMapObj::s_maxLiquidQueryDepth) {
        return;
    }

    if (!this->GetGroupInfo(groupIndex)->boundingBox.ContainsPoint(pos)) {
        return;
    }

    CMapObjGroup* group = this->GetGroup(groupIndex, 0);

    if (!group) {
        return;
    }

    if ((group->flags & CMapObjGroup::MOGP_FLAGS::F_EXTERIOR) && depth < *minDepth) {
        *minDepth = depth;
    }

    group->QueryLiquidSounds(pos, results);

    for (uint32_t i = 0; i < static_cast<uint32_t>(group->portalCount); i++) {
        uint32_t neighbor = this->portalRefList[group->portalStart + i].groupIndex;

        if (neighbor != 0xFFFF && neighbor != fromGroup) {
            this->QueryLiquidSounds(neighbor, groupIndex, depth + 1, minDepth, pos, results);
        }
    }
}

// VERIFY: 64db3118 auto
// OFFSET: 0x007AEB90
bool CMapObj::QueryLiquidStatus(uint32_t ignoreFlags, const C3Vector& pos, int32_t* liquidType, float* level) {
    for (uint32_t i = 0; i < static_cast<uint32_t>(this->groupInfoCount); i++) {
        if (!this->isGroupLoaded) {
            continue;
        }

        SMOGroupInfo* info = &this->groupInfo[i];

        if (!info || (ignoreFlags & info->flags) || !info->boundingBox.ContainsPoint(pos)) {
            continue;
        }

        CMapObjGroup* group = this->groupPtrList[i];

        if ((group->IsLoaded()) && group->QueryLiquid(pos, liquidType, level)) {
            return true;
        }
    }

    return false;
}

// VERIFY: 44a2f715 manual
// OFFSET: 0x007B0250
CMapObjOccluder* CMapObj::AllocOccluder() {
    return CMapObj::AllocOccluderNode(CMapObj::occluderHeap);
}

// VERIFY: 13be7ec2 manual
// OFFSET: 0x007B0260
CMapObj::~CMapObj() {
    this->Clear();
}

// VERIFY: 39e97d07 manual
// OFFSET: 0x007B0310
void CMapObj::FreeOccluderEntry(uint32_t* heap, CMapObjOccluder* occluder) {
    occluder->m_link.Unlink();
    ObjectFree(*heap, occluder->m_memHandle);
}

// VERIFY: cd8a34ce auto
// OFFSET: 0x007B0560
void CMapObj::FreeOccluder(CMapObjOccluder* occluder) {
    STORM_ASSERT(occluder);

    CMapObj::FreeOccluderEntry(CMapObj::occluderHeap, occluder);
}

// VERIFY: 8e1114de manual
// OFFSET: 0x007B0580
CMapObj::CMapObj() {
    this->mapObjGroupCount = 512;
    this->Init();
}

// VERIFY: 3da651a7 auto
// OFFSET: 0x007B0CC0
CMapObj* CMapObj::Create(char* fileName) {
    uint32_t hashval = SStrHash(fileName, 0, 0);
    CMapObj* mapObj = CMapObj::mapObjHash.Ptr(hashval, s_mapObjHashKey);

    if (mapObj) {
        mapObj->refCount++;
        return mapObj;
    }

    mapObj = CMap::AllocMapObj();

    if (!mapObj->Read(fileName)) {
        DebugLog("CMapObj::Create(): mapObj->Read(\"%s\") failed", fileName);
    }

    CMapObj::mapObjHash.Insert(mapObj, hashval, s_mapObjHashKey);
    mapObj->refCount = 1;

    return mapObj;
}

// VERIFY: 31d2020e auto
// OFFSET: 0x007B3A10
void CMapObjDef::CullMapObjDefGroupFromExterior(CMapObjDefGroup* mapObjDefGroup, CRect* rect, uint32_t skipOcclusion) {
    CMapObj::SetGroupRenderCallback(CWorldScene::AddMapObjDefGroupToSortTable, this);
    CWorldScene::s_curMapObjDef = this;
    CWorldScene::FrustumPush();
    CWorldScene::FrustumSet(CWorldScene::s_frustumCorners, *rect);

    uint32_t groupFlags = this->mapObj->GetGroupFlags(mapObjDefGroup->groupNum);

    if (!CWorldScene::FrustumCull(&mapObjDefGroup->aaBox) && (skipOcclusion || !CWorldOcclusion::QueryBuffer(&mapObjDefGroup->aaBox, CWorldOcclusion::QUERY_FLAG_UNKNOWN_1))) {
        if (groupFlags & CMapObjGroup::MOGP_FLAGS::F_ALWAYS_DRAW) {
            this->mapObj->InvokeRenderCallback(mapObjDefGroup->groupNum);
            CWorldScene::FrustumPop();
            return;
        }

        if (groupFlags & CMapObjGroup::MOGP_FLAGS::F_EXTERIOR) {
            CRect ndcRect;
            ndcRect.minY = rect->minY * 2.0f - 1.0f;
            ndcRect.minX = rect->minX * 2.0f - 1.0f;
            ndcRect.maxY = rect->maxY * 2.0f - 1.0f;
            ndcRect.maxX = 2.0f * rect->maxX - 1.0f;
            this->mapObj->RenderThruPortalsExterior(this->mat, this->invMat, CWorldScene::s_activeWorldView, CWorldScene::camTarget, ndcRect, mapObjDefGroup->groupNum);
        }
    }

    CWorldScene::FrustumPop();
}

// VERIFY: 7164266f manual
// OFFSET: 0x007BF740
void CMapObj::CreateRefs(CMapObj* mapObj, CMapObjGroup* mapObjGroup, CMapObjDef* mapObjDef, CMapObjDefGroup* mapObjDefGroup) {
    STORM_ASSERT(mapObj);
    STORM_ASSERT(mapObjGroup);
    STORM_ASSERT(mapObjDef);
    STORM_ASSERT(mapObjDefGroup);

    for (uint32_t i = 0; i < static_cast<uint32_t>(mapObjGroup->doodadRefListCount); i++) {
        uint16_t doodadRef = mapObjGroup->doodadRefList[i];
        int32_t doodadSet = mapObj->GetDoodadSet(doodadRef);
        int32_t overrideSet = 0;

        if (doodadSet && doodadSet != mapObjDef->doodadSet) {
            uint32_t j = 0;

            while (doodadSet != mapObjDef->doodadSetOverrides[j]) {
                if (++j >= 3) {
                    break;
                }
            }

            if (j >= 3) {
                continue;
            }

            overrideSet = doodadSet;

            if (!overrideSet) {
                continue;
            }
        }

        SMODoodadDef* def = &mapObj->doodadDefList[doodadRef];
        CMapDoodadDef* doodadDef = CMap::CreateDoodadDef(doodadRef, def, &mapObj->doodadNameList[def->flags & SMODoodadDef::NAME_INDEX_MASK], mapObjDef->m_hashval + 1, &mapObjDef->mat, static_cast<uint16_t>(overrideSet));
        STORM_ASSERT(doodadDef);
        CMapBaseObjLink* link = CMap::AllocBaseObjLink(doodadDef);
        link->ref = mapObjDefGroup;

        if (overrideSet) {
            mapObjDefGroup->doodadDefLinkList.LinkToHead(link);
        } else {
            mapObjDefGroup->doodadDefLinkList.LinkToTail(link);
        }

        if (!(mapObjDefGroup->flags & MAPOBJ_FLAG_INTERIOR) || (doodadDef->flags & MAPOBJ_FLAG_EXTERIOR)) {
            doodadDef->diffuseLightScale = 1.0f;
            doodadDef->flags = static_cast<MapObjFlag>((doodadDef->flags & ~MAPOBJ_FLAG_INTERIOR) | MAPOBJ_FLAG_EXTERIOR);
        } else {
            doodadDef->flags = static_cast<MapObjFlag>(doodadDef->flags | MAPOBJ_FLAG_INTERIOR);
        }
    }

    mapObjDefGroup->flags = static_cast<MapObjFlag>(mapObjDefGroup->flags | MAPOBJ_FLAG_REFS_CREATED);
}

// VERIFY: 3943554d auto
// OFFSET: 0x007D77C0
void CMapObj::DistFromClosestExtPortal(uint32_t depth, uint32_t flags, CMapObjGroup* group, CMapObjGroup* fromGroup, const C3Vector& pos, float* dist) {
    if (depth > 3) {
        return;
    }

    for (int32_t i = 0; i < group->portalCount; i++) {
        SMOPortalRef& ref = this->portalRefList[group->portalStart + i];
        CMapObjGroup* other = this->groupPtrList[ref.groupIndex];

        if (!other || other == fromGroup) {
            continue;
        }

        if (flags & this->groupInfo[ref.groupIndex].flags) {
            SMOPortal& portal = this->portalList[ref.portalIndex];
            float portalDist = NTempest::DistanceFromPolygon(pos, &this->portalVertexList[portal.startVertex], portal.count, portal.plane);

            if (portalDist < 25.0f && portalDist < *dist) {
                *dist = portalDist;
            }
        } else {
            this->DistFromClosestExtPortal(depth + 1, flags, other, group, pos, dist);
        }
    }
}

// VERIFY: 231987cf manual
// OFFSET: 0x007D8010
float CMapObj::DistFromClosestExtPortal(CMapObjGroup* group, const C3Vector& pos, int32_t exteriorLit) {
    uint32_t flags = exteriorLit ? CMapObjGroup::MOGP_FLAGS::F_EXTERIOR_CLASSIFICATION_MASK : CMapObjGroup::MOGP_FLAGS::F_EXTERIOR;
    float dist = FLT_MAX;
    this->DistFromClosestExtPortal(0, flags, group, nullptr, pos, &dist);

    return dist;
}

// VERIFY: 484c8c47 manual
// OFFSET: 0x007AEF00
bool CMapObj::GetTris(const CAaBox& box, uint32_t flags, World::TriData* triData, CMapObjDef* mapObjDef) {
    bool result = false;
    uint16_t ignoreFlags = static_cast<uint16_t>(CMapObj::CreateWmoIgnoreFlags(flags));

    for (int32_t i = 0; i < this->groupInfoCount; i++) {
        const CAaBox& bounds = this->groupInfo[i].boundingBox;

        if (box.t.x < bounds.b.x || box.t.y < bounds.b.y || box.t.z < bounds.b.z || box.b.x > bounds.t.x || box.b.y > bounds.t.y || box.b.z > bounds.t.z) {
            continue;
        }

        if (!this->isGroupLoaded) {
            continue;
        }

        CMapObjGroup* group = this->groupPtrList[i];

        if ((group->IsLoaded()) && !(group->flags & CMapObjGroup::MOGP_FLAGS::F_UNREACHABLE)) {
            result |= group->GetTris(box, flags, ignoreFlags, triData, mapObjDef);
        }
    }

    return result;
}

// VERIFY: d1ce1d3d manual
// OFFSET: 0x007AF000
bool CMapObj::GetLiquidFacets(const CAaBox& box, uint32_t flags, World::FacetData* facets, CMapObjDef* mapObjDef) {
    bool result = false;

    for (int32_t i = 0; i < this->groupInfoCount; i++) {
        const CAaBox& bounds = this->groupInfo[i].boundingBox;

        if (box.t.x < bounds.b.x || box.t.y < bounds.b.y || box.t.z < bounds.b.z || box.b.x > bounds.t.x || box.b.y > bounds.t.y || box.b.z > bounds.t.z) {
            continue;
        }

        if (!this->isGroupLoaded) {
            continue;
        }

        CMapObjGroup* group = this->groupPtrList[i];

        if ((group->IsLoaded()) && !(group->flags & (CMapObjGroup::MOGP_FLAGS::F_UNKNOWN_0x400000 | CMapObjGroup::MOGP_FLAGS::F_UNREACHABLE))) {
            result |= group->GetLiquidFacets(box, flags, facets, mapObjDef);
        }
    }

    return result;
}

// VERIFY: d6cd6b2c auto
// OFFSET: 0x007AE920
bool CMapObj::TestGroupBounds(const C3Vector& point, uint32_t groupNum) {
    return this->isGroupLoaded && (this->groupPtrList[groupNum]->IsLoaded()) && this->groupInfo[groupNum].boundingBox.ContainsPoint(point);
}

// VERIFY: 15693e65 auto
// OFFSET: 0x007AF200
bool CMapObj::Intersect(C3Vector& start, C3Vector& end, float* distance, uint32_t flags, uint32_t ignoreFlags, uint32_t groupNum, int32_t* hitIndex) {
    if (!this->isGroupLoaded) {
        return false;
    }

    CMapObjGroup* group = this->groupPtrList[groupNum];

    if (!(group->IsLoaded())) {
        return false;
    }

    C3Segment seg;
    seg.start = start;
    seg.end = end;
    return group->Intersect(seg, distance, flags, static_cast<uint16_t>(ignoreFlags), hitIndex);
}

// VERIFY: d090e248 manual
// OFFSET: 0x007AE8D0
bool CMapObj::TestGroupBounds(CAaBox& box, uint32_t groupNum, BOOL requireLoaded) {
    return (!requireLoaded || (this->isGroupLoaded && (this->groupPtrList[groupNum]->IsLoaded()))) && this->groupInfo[groupNum].boundingBox.Intersects(box);
}

// VERIFY: aacb9f67 manual
// OFFSET: 0x007AEB40
bool CMapObj::QueryLighting(uint32_t groupNum, const C3Vector& point, uint16_t face, CImVector* color, uint8_t* flag) {
    if (!this->isGroupLoaded) {
        return false;
    }

    CMapObjGroup* group = this->groupPtrList[groupNum];

    if (!(group->IsLoaded()) || (group->flags & CMapObjGroup::MOGP_FLAGS::F_EXTERIOR_CLASSIFICATION_MASK)) {
        return false;
    }

    return group->QueryLighting(point, face, color, flag);
}

// VERIFY: 155a20aa manual
// OFFSET: 0x007AF780
bool CMapObj::QueryLighting(uint32_t groupNum, const C3Segment& seg, CImVector* color, uint8_t* flag) {
    float dist = 1.0f;

    if (!this->isGroupLoaded) {
        return false;
    }

    CMapObjGroup* group = this->groupPtrList[groupNum];

    if (!(group->IsLoaded()) || (group->flags & CMapObjGroup::MOGP_FLAGS::F_EXTERIOR_CLASSIFICATION_MASK)) {
        return false;
    }

    World::TriData triData;
    World::TriData::ResetPools();

    if (!group->GetTris(seg, &dist, 0, 8, &triData, nullptr)) {
        return false;
    }

    C3Vector point = C3Vector((seg.end.x - seg.start.x) * dist + seg.start.x, (seg.end.y - seg.start.y) * dist + seg.start.y, (seg.end.z - seg.start.z) * dist + seg.start.z);
    return group->QueryLighting(point, World::TriData::batches[0].faceIndices[0], color, flag);
}

// VERIFY: dd3ad3a2 manual
// OFFSET: 0x007AF0F0
bool CMapObj::GetTris(const CWFrustum& frustum, uint32_t flags, World::TriData* triData, CMapObjDef* mapObjDef) {
    bool result = false;
    uint16_t ignoreFlags = static_cast<uint16_t>(CMapObj::CreateWmoIgnoreFlags(flags));
    CAaBox box = CAaBox::Bounding(frustum.corners, 8);

    for (uint32_t i = 0; i < static_cast<uint32_t>(this->groupInfoCount); i++) {
        const CAaBox& bounds = this->groupInfo[i].boundingBox;

        if (box.t.x < bounds.b.x || box.t.y < bounds.b.y || box.t.z < bounds.b.z || box.b.x > bounds.t.x || box.b.y > bounds.t.y || box.b.z > bounds.t.z) {
            continue;
        }

        if (!this->isGroupLoaded) {
            continue;
        }

        CMapObjGroup* group = this->groupPtrList[i];

        if ((group->IsLoaded()) && !(group->flags & CMapObjGroup::MOGP_FLAGS::F_UNREACHABLE)) {
            result |= group->GetTris(frustum, flags, ignoreFlags, triData, mapObjDef);
        }
    }

    return result;
}

// STATIC: 0x00D1C418
uint32_t CMapObj::sMinimapTag;

// STATIC: 0x00AEE00C
static float s_minimapTexelSize = 0.5f;

// STATIC: 0x00D1C47C
static float s_minimapQuadSize = s_minimapTexelSize * 256.0f;

// VERIFY: 75e1421c manual
// OFFSET: 0x007AE1F0
static uint32_t ComputeAaBoxOutcodeExact(const C3Vector* point, const CAaBox* box) {
    float delta[6];
    delta[0] = point->x - box->b.x;
    delta[1] = point->y - box->b.y;
    delta[2] = point->z - box->b.z;
    delta[3] = box->t.x - point->x;
    delta[4] = box->t.y - point->y;
    delta[5] = box->t.z - point->z;
    uint32_t bits[6];
    memcpy(bits, delta, sizeof(bits));
    return (bits[0] >> 31) | ((bits[1] >> 30) & 2) | ((bits[2] >> 29) & 4) | ((bits[3] >> 28) & 8) | ((bits[4] >> 27) & 0x10) | ((bits[5] >> 26) & 0x20);
}

// VERIFY: c28f57e3 manual
// OFFSET: 0x007AF8D0
static void GetMinimapQuads(const CAaBox* bounds, const CAaBox* box, int32_t groupId, TSStackArray<MINIMAPQUADINFO>* quads, uint32_t maxQuads) {
    float centerZ = (bounds->t.z + bounds->b.z) * 0.5f;
    float inv = 1.0f / s_minimapQuadSize;
    float sizeX = (bounds->t.x - bounds->b.x) * inv;
    float sizeY = inv * (bounds->t.y - bounds->b.y);
    float invLog2 = 1.0f / std::log10(2.0f);

    float exponentY = invLog2 * std::log10(sizeY * 256.0f);
    uint32_t texelsY;

    if ((1u << static_cast<int32_t>(std::ceil(exponentY))) < 256 && (1u << static_cast<int32_t>(std::ceil(exponentY))) < 32) {
        texelsY = 32;
    } else if ((1u << static_cast<int32_t>(std::ceil(exponentY))) < 256) {
        texelsY = 1u << static_cast<int32_t>(std::ceil(exponentY));
    } else {
        texelsY = 256;
    }

    float exponentX = std::log10(sizeX * 256.0f) * invLog2;
    uint32_t texelsX;

    if ((1u << static_cast<int32_t>(std::ceil(exponentX))) < 256 && (1u << static_cast<int32_t>(std::ceil(exponentX))) < 32) {
        texelsX = 32;
    } else if ((1u << static_cast<int32_t>(std::ceil(exponentX))) < 256) {
        texelsX = 1u << static_cast<int32_t>(std::ceil(exponentX));
    } else {
        texelsX = 256;
    }

    int32_t countY = static_cast<int32_t>(std::ceil(sizeY));
    int32_t countX = static_cast<int32_t>(std::ceil(sizeX));
    float stepX = texelsX * s_minimapTexelSize;
    float stepY = texelsY * s_minimapTexelSize;

    for (int32_t y = 0; y < countY; y++) {
        for (int32_t x = 0; x < countX; x++) {
            float minX = x * stepX + bounds->b.x;
            float minY = y * stepY + bounds->b.y;
            float maxX = minX + stepX;
            float maxY = minY + stepY;

            static float s_border = s_minimapTexelSize + s_minimapTexelSize;

            if (!x) {
                minX = minX - s_border;
            }

            if (!y) {
                minY = minY - s_border;
            }

            if (x == countX - 1) {
                maxX = maxX + s_border;
            }

            if (y == countY - 1) {
                maxY = maxY + s_border;
            }

            if (maxX >= box->b.x && maxY >= box->b.y && minX <= box->t.x && minY <= box->t.y && quads->m_count < maxQuads) {
                MINIMAPQUADINFO* quad = new (&quads->m_data[quads->m_count++]) MINIMAPQUADINFO();
                quad->m_groupId = groupId;
                quad->m_quad.y = y;
                quad->m_bounds.b = C3Vector(minX, minY, centerZ);
                quad->m_bounds.t = C3Vector(maxX, maxY, centerZ);
                quad->m_quad.x = x;
            }
        }
    }
}

// VERIFY: eae22eb6 auto
// OFFSET: 0x007AFE70
void CMapObj::GetMinimapQuads(CAaBox* box, TSStackArray<MINIMAPQUADINFO>* quads, uint32_t maxQuads) {
    CAaBox bounds = this->bbox;
    ::GetMinimapQuads(&bounds, box, this->groupInfoCount, quads, maxQuads);
}

// VERIFY: 905ed32b manual
// OFFSET: 0x007AFC70
void CMapObj::QueryMapObjMinimapGroup(int32_t groupNum, int32_t fromGroup, CAaBox* box, TSStackArray<MINIMAPQUADINFO>* quads, uint32_t maxQuads, int32_t inside, uint32_t flagsMask, uint32_t depth) {
    if (!this->isGroupLoaded) {
        return;
    }

    CMapObjGroup* group = this->groupPtrList[groupNum];

    if (!(group->IsLoaded())) {
        return;
    }

    if ((inside ? (group->flags & CMapObjGroup::MOGP_FLAGS::F_EXTERIOR_CLASSIFICATION_MASK) : (group->flags & CMapObjGroup::MOGP_FLAGS::F_EXTERIOR)) != flagsMask || group->minimapTag == static_cast<int32_t>(CMapObj::sMinimapTag)) {
        return;
    }

    group->minimapTag = CMapObj::sMinimapTag;

    if (!group->bbox.IntersectsXY(*box)) {
        return;
    }

    ::GetMinimapQuads(&group->bbox, box, groupNum, quads, maxQuads);
    int32_t wmoGroupId = group->wmoGroupId;

    if (wmoGroupId == WMO_GROUP_ID_RAVENS_WATCH || wmoGroupId == WMO_GROUP_ID_EAGLES_EYE || !group->portalCount || !g_minimapPortalMaxCVar || depth >= static_cast<uint32_t>(g_minimapPortalMaxCVar->m_intValue)) {
        return;
    }

    for (int32_t i = 0; i < group->portalCount; i++) {
        SMOPortalRef* portalRef = &this->portalRefList[group->portalStart + i];
        uint32_t target = portalRef->groupIndex;

        if (target == 0xFFFF || target == static_cast<uint32_t>(fromGroup) || (this->GetGroupFlags(target) & CMapObjGroup::MOGP_FLAGS::F_UNREACHABLE)) {
            continue;
        }

        SMOPortal* portal = &this->portalList[portalRef->portalIndex];

        if (!portal->count) {
            continue;
        }

        uint32_t outcode = 0xFFFFFFFF;
        C3Vector* vertex = &this->portalVertexList[portal->startVertex];

        for (uint32_t j = 0; j < portal->count; j++) {
            outcode &= ComputeAaBoxOutcodeExact(vertex, box);
            vertex++;
        }

        if (outcode) {
            continue;
        }

        CMapObjGroup* targetGroup;

        if (!this->isGroupLoaded || !(targetGroup = this->groupPtrList[target])->IsLoaded() || (targetGroup->wmoGroupId != WMO_GROUP_ID_RAVENS_WATCH && targetGroup->wmoGroupId != WMO_GROUP_ID_EAGLES_EYE)) {
            this->QueryMapObjMinimapGroup(target, groupNum, box, quads, maxQuads, inside, flagsMask, ++depth);
        }
    }
}

// VERIFY: ddad8ead auto
// OFFSET: 0x007B00A0
bool CMapObj::QueryMapObjMinimap(int32_t groupNum, CAaBox* box, TSStackArray<MINIMAPQUADINFO>* quads, uint32_t maxQuads, int32_t inside, uint8_t indoorArea) {
    CMapObj::sMinimapTag++;

    if (!this->isGroupLoaded) {
        return false;
    }

    CAaBox query = *box;
    CMapObjGroup* group = this->groupPtrList[groupNum];

    if (!(group->IsLoaded())) {
        return false;
    }

    query.t.z = group->bbox.t.z;

    if (indoorArea) {
        this->GetMinimapQuads(&query, quads, maxQuads);
        return true;
    }

    uint32_t flagsMask = inside ? (this->groupInfo[groupNum].flags & CMapObjGroup::MOGP_FLAGS::F_EXTERIOR_LIT) : CMapObjGroup::MOGP_FLAGS::F_EXTERIOR;
    this->QueryMapObjMinimapGroup(groupNum, groupNum, &query, quads, maxQuads, inside, flagsMask, 0);
    return true;
}

// VERIFY: 6b25295a manual
// OFFSET: 0x007AF520
bool CMapObj::VectorIntersectPortals(uint32_t groupNum, C3Segment& seg, float* t, int32_t* outGroups) {
    if (!this->isGroupLoaded) {
        return false;
    }

    CMapObjGroup* group = this->groupPtrList[groupNum];

    if (!(group->IsLoaded())) {
        return false;
    }

    C3Ray ray;
    ray.origin = seg.start;
    float dx = seg.end.x - seg.start.x;
    float dy = seg.end.y - seg.start.y;
    float dz = seg.end.z - seg.start.z;
    float length = sqrtf(dz * dz + dx * dx + dy * dy);
    float inv = 1.0f / length;
    ray.dir = C3Vector(dx * inv, dy * inv, inv * dz);

    float maxT = length * *t;
    bool found = false;
    SMOPortalRef* ref = &this->portalRefList[group->portalStart];

    for (int32_t i = 0; i < group->portalCount; i++, ref++) {
        SMOPortal& portal = this->portalList[ref->portalIndex];

        if (!this->isGroupLoaded || !(this->groupPtrList[ref->groupIndex]->IsLoaded())) {
            continue;
        }

        C3Vector point(0.0f, 0.0f, 0.0f);
        float portalT;

        if (!NTempest::Intersect(ray, portal.plane, &portalT, &point, 0.1f) || portalT < 0.0f || portalT > maxT) {
            continue;
        }

        C3Vector::EAxis axis = portal.plane.n.MajorAxis();

        if (!NTempest::Intersect(point, &this->portalVertexList[portal.startVertex], portal.count, axis)) {
            continue;
        }

        found = true;
        maxT = portalT;

        float side = portal.plane.n.z * seg.start.z + portal.plane.n.y * seg.start.y + seg.start.x * portal.plane.n.x + portal.plane.d;

        if ((side >= 0.0f && ref->side > 0) || (side < 0.0f && ref->side <= 0)) {
            outGroups[0] = groupNum;
            outGroups[1] = ref->groupIndex;
        } else {
            outGroups[0] = ref->groupIndex;
            outGroups[1] = groupNum;
        }
    }

    if (found) {
        *t = maxT * inv;
    }

    return found;
}

// VERIFY: 2d3fae74 auto
// OFFSET: 0x007AE050
void CMapObj::DestroyPools() {
    CMapObj::bPoolsDirty = 1;
}

// VERIFY: 44371f63 auto
// OFFSET: 0x007AECB0
bool CMapObj::VectorIntersect(C3Vector& start, C3Vector& end, uint32_t flags, uint32_t groupIgnoreFlags, float* t, uint16_t* hitFace, CMapObjDef* mapObjDef, float* normalDot, uint32_t* hitGroup) {
    if (!this->isGroupLoaded) {
        return false;
    }

    C3Vector normal(0.0f, 0.0f, 0.0f);
    C3Segment seg;
    seg.start = start;
    seg.end = end;
    uint16_t face = 0;
    bool hit = false;
    uint16_t ignoreFlags = static_cast<uint16_t>(CMapObj::CreateWmoIgnoreFlags(flags));

    for (int32_t i = 0; i < this->groupInfoCount; i++) {
        if (!this->isGroupLoaded) {
            continue;
        }

        CMapObjGroup* group = this->groupPtrList[i];

        if (!(group->IsLoaded()) || (groupIgnoreFlags & group->flags)) {
            continue;
        }

        if (!CWorldMath::VectorIntersectAABox2(this->groupInfo[i].boundingBox, start, end)) {
            continue;
        }

        World::TriData::ResetPools();
        World::TriData triData;

        if (!group->GetTris(seg, t, flags, ignoreFlags, &triData, mapObjDef)) {
            continue;
        }

        if (World::TriData::batches[0].faceIndices) {
            face = *World::TriData::batches[0].faceIndices;

            if (normalDot) {
                const auto& batch = World::TriData::GetBatch(0);
                const C3Vector& v0 = batch.GetVertex(batch.GetVertexIndex(0));
                const C3Vector& v1 = batch.GetVertex(batch.GetVertexIndex(1));
                const C3Vector& v2 = batch.GetVertex(batch.GetVertexIndex(2));
                normal = C3Vector::Cross(v1 - v0, v2 - v0);
                *normalDot = (seg.end.z - seg.start.z) * normal.z + (seg.end.y - seg.start.y) * normal.y + (seg.end.x - seg.start.x) * normal.x;
            }
        }

        if (hitGroup) {
            *hitGroup = i;
        }

        hit = true;
    }

    if (hit && hitFace) {
        *hitFace = face;
    }

    if (!normalDot) {
        return hit;
    }

    float length = sqrtf(normal.z * normal.z + normal.y * normal.y + normal.x * normal.x);

    if (fabs(length) < 0.00000023841858f) {
        return hit;
    }

    *normalDot = *normalDot / length;
    return hit;
}

// VERIFY: 107cc03e manual
// OFFSET: 0x007AEA10
bool CMapObj::TestConvexVolume(const C3Vector& point) {
    if (!this->isGroupLoaded) {
        return false;
    }

    int32_t count = this->convexVolumePlaneCount;

    if (!count) {
        return true;
    }

    C4Plane* plane = this->convexVolumePlanes;

    for (int32_t i = 0; i < count; i++, plane++) {
        if (plane->n.y * point.y + plane->n.z * point.z + plane->n.x * point.x + plane->d > 0.0f) {
            return false;
        }
    }

    return true;
}

// VERIFY: c777c00f manual
// OFFSET: 0x007AF740
BOOL CMapObj::IsAllLoaded() {
    if (!this->isGroupLoaded) {
        return 0;
    }

    for (int32_t i = 0; i < this->groupInfoCount; i++) {
        if (!(this->groupPtrList[i]->IsLoaded())) {
            return 0;
        }
    }

    return 1;
}

// VERIFY: 2b62f89e auto
// OFFSET: 0x007AF850
BOOL CMapObj::IsAllDrawable() {
    BOOL loaded = this->IsAllLoaded();

    if (!loaded) {
        return loaded;
    }

    for (int32_t i = 0; i < this->materialCount; i++) {
        CTexture* texture0 = this->materialList[i].Textures()[SMOMaterial::MAPID_DIFFUSE];

        if (texture0 && !TextureGetGxTex(texture0, 0, nullptr)) {
            return 0;
        }

        CTexture* texture1 = this->materialList[i].Textures()[SMOMaterial::MAPID_ENV];

        if (texture1 && !TextureGetGxTex(texture1, 0, nullptr)) {
            return 0;
        }
    }

    return 1;
}

// VERIFY: 55e33c2a auto
// OFFSET: 0x007D9780
static int32_t CompareGroupDistance(const void* a, const void* b) {
    float distA = (*static_cast<CMapObjGroup* const*>(a))->distToCamera;
    float distB = (*static_cast<CMapObjGroup* const*>(b))->distToCamera;

    if (distB < distA) {
        return -1;
    }

    return distB > distA;
}

// VERIFY: 18154d58 auto
// OFFSET: 0x007D97C0
static int32_t CompareMapObjDistance(const void* a, const void* b) {
    float distA = (*static_cast<CMapObj* const*>(a))->distToCamera;
    float distB = (*static_cast<CMapObj* const*>(b))->distToCamera;

    if (distB < distA) {
        return -1;
    }

    return distB > distA;
}

// VERIFY: 43651b8e manual
// OFFSET: 0x007D9810
void CMapObj::ProcessAsyncLoadQueue() {
    void** pending = static_cast<void**>(alloca(0x1000));
    uint32_t sortCount = 0;

    for (CMapObjGroup* group = CMapObj::s_loadedGroups.Head(); group; group = CMapObj::s_loadedGroups.Next(group)) {
        if (group->asyncObject) {
            pending[sortCount++] = group;
            STORM_ASSERT(sortCount < 1024);
        }
    }

    if (sortCount) {
        qsort(pending, sortCount, sizeof(void*), CompareGroupDistance);
        AsyncFile::EnterQueueLock();

        for (uint32_t i = 0; i < sortCount; i++) {
            CMapObjGroup* group = static_cast<CMapObjGroup*>(pending[i]);

            if (group->distToCamera < 40000.0f) {
                CAsyncObject* object = group->asyncObject;
                STORM_ASSERT(object); // 12213: "asyncObject"

                if (object->isCurrent || object->isRead || object->isProcessed) {
                    continue;
                }

                AsyncFileReadLinkObject(object, 1);
            }

            group->distToCamera = FLT_MAX;
        }

        AsyncFile::LeaveQueueLock();
    }

    sortCount = 0;

    for (CMapObj* mapObj = CMapObj::s_asyncLoadQueue.Head(); mapObj; mapObj = CMapObj::s_asyncLoadQueue.Next(mapObj)) {
        if (mapObj->asyncObject) {
            pending[sortCount++] = mapObj;
            STORM_ASSERT(sortCount < 1024);
        }
    }

    if (sortCount) {
        qsort(pending, sortCount, sizeof(void*), CompareMapObjDistance);
        AsyncFile::EnterQueueLock();

        for (uint32_t i = 0; i < sortCount; i++) {
            CMapObj* mapObj = static_cast<CMapObj*>(pending[i]);

            if (mapObj->distToCamera < 40000.0f) {
                CAsyncObject* object = mapObj->asyncObject;
                STORM_ASSERT(object); // 12213: "asyncObject"

                if (object->isCurrent || object->isRead || object->isProcessed) {
                    continue;
                }

                AsyncFileReadLinkObject(object, 1);
            }

            mapObj->distToCamera = FLT_MAX;
        }

        AsyncFile::LeaveQueueLock();
    }
}
