#include "MapObjDef.h"
#include "Engine/Source/Storm/H/storm.h"
#include "WoW/Source/LiquidSystem/Liquid.h"
#include "WoW/Source/WorldClient/CMap.h"
#include "WoW/Source/WorldClient/MapLight.h"
#include "WoW/Source/WorldClient/World.h"
#include "WoW/Source/WorldCommon/WorldMath.h"
#include "WoW/Source/WorldClient/DayNight__DNInfo.h"
#include "WoW/Source/WorldClient/CMapObj.h"
#include "WoW/Source/WorldClient/MapObjGroup.h"
#include "WoW/Source/WorldClient/Types.h"
#include "WoW/Source/WorldClient/MapDoodadDef.h"
#include "Engine/Source/BlizzardCore/SFile2-Core.h"
#include "Engine/Source/Model2/M2Model.h"
#include "WoW/Source/WorldClient/MapLoad.h"
#include "Engine/Source/Services/ParticleSystem2.h"
#include "WorldScene.h"
#include <new>
#include "Engine/Source/Base/Handle.h"
#include "Engine/Source/Gxu/GxuScene.h"
#include "Engine/Source/Services/Texture.h"
#include "Engine/Source/Tempest/CImVector.h"
#include "Engine/Source/Tempest/CiRect.h"
#include "WoW/Source/DB/DBClient/DBClient.h"
#include "WoW/Source/WorldClient/Barrier.h"
#include "WoW/Source/WorldClient/CWorldOcclusion.h"
#include "WoW/Source/WorldClient/LiquidWaveManager.h"
#include "WoW/Source/WorldClient/LiquidGeomFactories.h"
#include "WoW/Source/WorldClient/LiquidEnvironment.h"
#include "WoW/Source/WorldClient/WorldView.h"
#include "WoW/Source/WorldClient/MapObjDef.h"
#include "World.h"
#include "WoW/Common/MapDefs.h"
#include <cfloat>
#include <cstdlib>
#include <algorithm>
#include <cmath>
#include "Engine/Source/BlizzardCore/Source/Packages/Streaming/Streaming.h"
#include "Engine/Source/Base/RCString.h"
#include "WoW/Source/Console/ConsoleCommand.h"
#include "WoW/Source/Console/ConsoleVar.h"
#include "Engine/Source/Gx/CGxDevice/CGxDevice.h"
#include "Engine/Source/Gx/CGxMatrixStack.h"
#include "Engine/Source/Gx/CGxVertexPC.h"
#include "Engine/Source/Tempest/CWFrustum.h"
#include "Engine/Source/Gx/Gx.h"
#include "Engine/Source/Gx/Types.h"
#include "Engine/Source/Gxu/Gxu.h"
#include "Engine/Source/Gxu/GxuLight.h"
#include "Engine/Source/Model2/M2Cache.h"
#include "Engine/Source/Model2/M2Light.h"
#include "Engine/Source/Model2/M2Scene.h"
#include "Engine/Source/Model2/M2Shared.h"
#include "Engine/Source/Os/System.h"
#include "Engine/Source/Os/TimeManager.h"
#include "Engine/Source/Services/AsyncFile.h"
#include "Engine/Source/Services/SysMessage.h"
#include "Engine/Source/ShaderEffect/CShaderEffect.h"
#include "Engine/Source/ShaderEffect/ShaderEffectManager.h"
#include "Engine/Source/ShaderEffect/ShadowCache.h"
#include "Engine/Source/Storm/H/stpl.h"
#include "Engine/Source/Tempest/C2Vector.h"
#include "Engine/Source/Tempest/C3Vector.h"
#include "Engine/Source/Tempest/C44Matrix.h"
#include "Engine/Source/Tempest/C4Plane.h"
#include "Engine/Source/Tempest/c4vector.h"
#include "Engine/Source/Tempest/CAaBox.h"
#include "Engine/Source/Tempest/CAaSphere.h"
#include "Engine/Source/Tempest/CBoundingBox.h"
#include "Engine/Source/Tempest/CFacet.h"
#include "Engine/Source/Tempest/CFrustum.h"
#include "Engine/Source/Tempest/cmath.h"
#include "Engine/Source/Tempest/CRect.h"
#include "WoW/Common/AaBsp.h"
#include "WoW/Source/Client.h"
#include "WoW/Source/DB/Rec/AreaTableRec.h"
#include "WoW/Source/DB/Rec/LiquidMaterialRec.h"
#include "WoW/Source/DB/Rec/LiquidTypeRec.h"
#include "WoW/Source/DB/Rec/MapRec.h"
#include "WoW/Source/DB/Rec/WMOAreaTableRec.h"
#include "WoW/Source/LoadingScreen.h"
#include "WoW/Source/Object/ObjectClient/Movement_C.h"
#include "WoW/Source/Object/ObjectClient/Player_C.h"
#include "WoW/Source/Object/ObjectClient/Unit_C.h"
#include "WoW/Source/Object/WGUID.h"
#include "WoW/Source/ObjectMgrClient/ObjectMgrClient.h"
#include "WoW/Source/UIUtil/Camera.h"
#include "WoW/Source/Ui/WorldFrame.h"
#include "WoW/Source/WorldClient/CChunkLiquid.h"
#include "WoW/Source/WorldClient/CMapBaseObjLink.h"
#include "WoW/Source/WorldClient/CPortalView.h"
#include "WoW/Source/WorldClient/ClipInfo.h"
#include "WoW/Source/WorldClient/DetailDoodad.h"
#include "WoW/Source/WorldClient/FrameTime.h"
#include "WoW/Source/WorldClient/CMapChunk.h"
#include "WoW/Source/WorldClient/MapEntity.h"
#include "WoW/Source/WorldClient/MapLowDetail.h"
#include "WoW/Source/WorldClient/MapRenderChunk.h"
#include "WoW/Source/WorldClient/MapWeather.h"
#include "WoW/Source/WorldClient/Particulate.h"
#include "WoW/Source/WorldClient/ShadowQuery.h"
#include "WoW/Source/WorldClient/SortTable.h"
#include "WoW/Source/WorldClient/WorldParam.h"
#include "WoW/Source/WorldClient/Zones.h"
#include "WoW/Source/Ui/MinimapFrame.h"
#include <malloc.h>
#include <cstdio>
#include "WoW/Source/Console/IConsole.h"
#ifdef WOWDECOMP_DEBUG_FEATURES
#include "WoW/Source/DebugFeatures.h"
#endif
#include <cstring>
#include "WoW/Source/Object/ObjectClient/Object_C.h"
#include "WoW/Source/Game/GameClient/ProjectTex.h"
#include "CMapObj.h"
#include "Engine/Source/Tempest/Color.h"
#include "WoW/Source/WorldClient/PolyClipper.h"
#include "Engine/Source/Base/CDataAllocator.h"
#include "Engine/Source/Base/ObjectAlloc.h"
#include "Engine/Source/BlizzardCore/Source/Packages/Mopaq/SFile.h"
#include "Engine/Source/Gx/CGxBuf.h"
#include "Engine/Source/Gx/CGxLight.h"
#include "Engine/Source/Gx/CGxTex.h"
#include "Engine/Source/Tempest/C3Ray.h"
#include "Engine/Source/Tempest/C3Segment.h"
#include "Engine/Source/Tempest/NTempest.h"
#include "WoW/Source/WorldClient/DayNight.h"
#include "WoW/Source/Ui/GameUI.h"
#include "CMap.h"
#include "WoW/Source/Object/ObjectClient/Types.h"
#include "WoW/Source/WorldClient/WorldLightingConstants.h"
#if defined(_MSC_VER)
#else
#include <alloca.h>
#endif
#include "Engine/Source/Base/Status.h"
#include "Engine/Source/Gx/CGxPool.h"
#include "Engine/Source/Gx/CGxTexFlags.h"
#include "Engine/Source/Os/Processor.h"
#include "Engine/Source/Tempest/C33Matrix.h"
#include "Engine/Source/Tempest/C34Matrix.h"
#include "WoW/Source/WorldClient/FVBBList.h"
#include "WoW/Source/WorldClient/CMapArea.h"
#include "WoW/Source/WorldClient/MapBaseObj.h"
#include "WoW/Source/WorldClient/MapChunkLiquid.h"
#include "WoW/Source/WorldClient/WaterRipple.h"
#include "WoW/Source/DB/Rec/GroundEffectTextureRec.h"
#include "WoW/Source/DB/Rec/TerrainTypeRec.h"

// VERIFY: 18be6c93 auto
// OFFSET: 0x007B3990
bool CMapObjDef::TestAABox(C3Vector& start, C3Vector& end) {
    return CWorldMath::VectorIntersectAABox2(this->bbox, start, end);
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
#if defined(WOWDECOMP_DEBUG_FEATURES) || defined(WOWDECOMP_TOOL_FEATURES)
        // Debug and tool features: with portal culling off (CWorld::NoPortalCulling) each group draws on its own, not
        // through its portals, an interior one with the interior fog as RenderThruPortals gives it.
        if (CWorld::NoPortalCulling()) {
            const int32_t wasInterior = s_curGroupIsInterior;
            s_curGroupIsInterior = !(groupFlags & CMapObjGroup::MOGP_FLAGS::F_EXTERIOR_CLASSIFICATION_MASK);
            this->mapObj->InvokeRenderCallback(mapObjDefGroup->groupNum);
            s_curGroupIsInterior = wasInterior;
            CWorldScene::FrustumPop();
            return;
        }
#endif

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

// VERIFY: 6c8ec1cb auto
// OFFSET: 0x007B3B20
void CMapObjDef::RenderWithCallback(const TSGrowableArray<uint32_t>& inGroups) {
    STORM_ASSERT(inGroups.Count() != 0);

    CMapObj::SetGroupRenderCallback(reinterpret_cast<RENDER_CALLBACK>(CWorldScene::AddMapObjDefGroupToSortTable), this);
    CWorldScene::s_curMapObjDef = this;
    this->mapObj->RenderInterior(this->mat, this->invMat, CWorldScene::s_activeWorldView, CWorldScene::camTarget, inGroups);
}

// VERIFY: 62f4837e auto
// OFFSET: 0x007B3DE0
CMapObjDefGroup::CMapObjDefGroup() {
    this->sphere.r = 0.0f;
    this->ambientColor = 0;
    this->doodadDefLinkList.SetLinkOffset(offsetof(CMapBaseObjLink, refLink));
    this->entityLinkList.SetLinkOffset(offsetof(CMapBaseObjLink, refLink));
    this->lightLinkList.SetLinkOffset(offsetof(CMapBaseObjLink, refLink));
    this->unkLinkList.SetLinkOffset(offsetof(CMapBaseObjLink, refLink));
    this->AddType(CMapBaseObj::Type_MapObjDefGroup);
    this->flags = static_cast<MapObjFlag>(this->flags | MAPOBJ_FLAG_UNPLACED);
    this->groupNum = -1;
    this->unkFlags = -1;
    this->unused_0058 = 0;
    this->unused_0064 = 0;
    this->subzoneName = nullptr;
    this->liquidInstance = nullptr;
}

// VERIFY: 7ed1c1b6 manual
// OFFSET: 0x007B3F30
void CMapObjDefGroup::SelectLights(CM2Lighting* lighting) {
    lighting->AddLight(&CMap::s_mapLight->light);

    if (CWorld::farFog > this->distanceToCamera) {
        if (this->flags & MAPOBJ_FLAG_UNPLACED) {
            this->flags = static_cast<MapObjFlag>(this->flags & ~MAPOBJ_FLAG_UNPLACED);
        }

        for (CMapBaseObjLink* link = this->lightLinkList.Head(); link; link = this->lightLinkList.Next(link)) {
            CMapLight* light = static_cast<CMapLight*>(link->owner);

            if (light->light.m_visible && !light->excludeFromMapObjLighting) {
                lighting->AddLight(&light->light);
            }
        }
    }

    DayNight::DNInfo* dayNight = DayNight::GetInfo();

    if (this->flags & MAPOBJ_FLAG_INT_FOG) {
        lighting->SetFog(C3Vector(dayNight->fogInterior.color), dayNight->fogInterior.start, dayNight->fogInterior.end, dayNight->fogInterior.density);
    } else {
        lighting->SetFog(C3Vector(dayNight->fog.color), dayNight->fog.start, dayNight->fog.end, dayNight->fog.density);
    }
}

// VERIFY: 468f4c9b manual
// OFFSET: 0x007B4090
void CMapObjDefGroup::UpdateLights() {
    for (CMapBaseObjLink* link = this->doodadDefLinkList.Head(); link; link = this->doodadDefLinkList.Next(link)) {
        link->owner->flags = static_cast<MapObjFlag>(link->owner->flags | MAPOBJ_FLAG_UNPLACED);
    }

    for (CMapBaseObjLink* link = this->entityLinkList.Head(); link; link = this->entityLinkList.Next(link)) {
        link->owner->flags = static_cast<MapObjFlag>(link->owner->flags | MAPOBJ_FLAG_UNPLACED);
    }
}

// VERIFY: 05a4df33 manual
// OFFSET: 0x007B4350
CMapObjDef::CMapObjDef() {
    this->sphere.c = C3Vector();
    this->sphere.r = 0.0f;
    this->argbColor = 0;
    this->nameId = 0;
    this->mapObj = nullptr;
    this->unused_00F8 = 0;
    this->AddType(CMapBaseObj::Type_MapObjDef);
    this->doodadSet = 0;
    this->nameSet = 0;
    this->unused_0108 = 0;
    this->objectGuid = WOWGUID();
    this->unkFlags = 0xFFFF;
}

// VERIFY: 3855c196 manual
// OFFSET: [0x007B4500, 0x007B47C0]
CMapObjDef::~CMapObjDef() {
    STORM_ASSERT(m_refCount == 0);
    STORM_ASSERT(m_visLink.IsLinked() == 0);
}

// VERIFY: 3113f3c8 manual
// OFFSET: 0x007B39B0
int32_t CMapObjDef::GetGroundType(uint32_t groupNum, uint16_t faceIndex) {
    CMapObjGroup* group = this->mapObj->GetGroup(groupNum, 0);

    if (group && faceIndex < group->polyListSize) {
        SMOPoly* poly = &group->polyList[faceIndex];

        if (poly) {
            return this->mapObj->GetMaterial(poly->materialId)->groundType;
        }
    }

    return -1;
}

// VERIFY: 70a9844c manual
// OFFSET: 0x007B41F0
void CMapObjDefGroup::SetSequenceFinishedCallback(M2SequenceCallback callback, uint64_t param, uint16_t doodadSet) {
    for (CMapBaseObjLink* link = this->doodadDefLinkList.Head(); link; link = this->doodadDefLinkList.Next(link)) {
        CMapDoodadDef* doodadDef = static_cast<CMapDoodadDef*>(link->owner);

        if (doodadSet && !doodadDef->wmoSpecialDoodadSet) {
            break;
        }

        if (doodadDef->model && doodadDef->wmoSpecialDoodadSet == doodadSet) {
            doodadDef->model->SetSequenceCallback(callback, param);
        }
    }
}

// VERIFY: 5ecf6841 manual
// OFFSET: 0x007B4640
void CMapObjDef::SetSequenceFinishedCallback(M2SequenceCallback callback, uint64_t param, uint16_t doodadSet) {
    for (CMapBaseObjLink* link = this->groupLinkList.Head(); link; link = this->groupLinkList.Next(link)) {
        CMapObjDefGroup* mapObjDefGroup = static_cast<CMapObjDefGroup*>(link->owner);
        STORM_ASSERT(mapObjDefGroup);
        mapObjDefGroup->SetSequenceFinishedCallback(callback, param, doodadSet);
    }
}

// VERIFY: 8b83ad81 manual
// OFFSET: 0x007B4270
void CMapObjDefGroup::SetEventCallback(M2EventCallback callback, uint64_t param, uint16_t doodadSet) {
    for (CMapBaseObjLink* link = this->doodadDefLinkList.Head(); link; link = this->doodadDefLinkList.Next(link)) {
        CMapDoodadDef* doodadDef = static_cast<CMapDoodadDef*>(link->owner);

        if (doodadSet && !doodadDef->wmoSpecialDoodadSet) {
            break;
        }

        if (doodadDef->model && doodadDef->wmoSpecialDoodadSet == doodadSet) {
            doodadDef->model->SetEventCallback(callback, param);
        }
    }
}

// VERIFY: 04ab0ef9 manual
// OFFSET: 0x007B42F0
bool CMapObjDefGroup::IsAllLoaded() {
    if (!(this->flags & MAPOBJ_FLAG_REFS_CREATED)) {
        return false;
    }

    for (CMapBaseObjLink* link = this->doodadDefLinkList.Head(); link; link = this->doodadDefLinkList.Next(link)) {
        CMapStaticEntity* doodadDef = static_cast<CMapStaticEntity*>(link->owner);

        if (doodadDef->model && !(doodadDef->flags & MAPOBJ_FLAG_PREPARED)) {
            if (SFile::IsStreamingMode()) {
                doodadDef->model->LinkToAsyncHead(1);
            }

            return false;
        }
    }

    return true;
}

// VERIFY: 918f4e3d manual
// OFFSET: 0x007B46A0
void CMapObjDef::SetEventCallback(M2EventCallback callback, uint64_t param, uint16_t doodadSet) {
    for (CMapBaseObjLink* link = this->groupLinkList.Head(); link; link = this->groupLinkList.Next(link)) {
        CMapObjDefGroup* mapObjDefGroup = static_cast<CMapObjDefGroup*>(link->owner);
        STORM_ASSERT(mapObjDefGroup);
        mapObjDefGroup->SetEventCallback(callback, param, doodadSet);
    }
}

// VERIFY: c4f26801 manual
// OFFSET: 0x007B4760
bool CMapObjDef::IsAllLoaded() {
    if (!(this->flags & MAPOBJ_FLAG_PREPARED)) {
        return false;
    }

    if (!(this->flags & MAPOBJ_FLAG_ALL_LOADED)) {
        for (CMapBaseObjLink* link = this->groupLinkList.Head(); link; link = this->groupLinkList.Next(link)) {
            CMapObjDefGroup* mapObjDefGroup = static_cast<CMapObjDefGroup*>(link->owner);
            STORM_ASSERT(mapObjDefGroup);

            if (!mapObjDefGroup->IsAllLoaded()) {
                return false;
            }
        }

        this->flags = static_cast<MapObjFlag>(this->flags | MAPOBJ_FLAG_ALL_LOADED);
    }

    return true;
}

// VERIFY: 18569df0 manual
// OFFSET: 0x007B40F0
void CMapObjDefGroup::Update(const C44Matrix& newMat) {
    this->flags = static_cast<MapObjFlag>(this->flags | MAPOBJ_FLAG_UNPLACED);

    for (CMapBaseObjLink* link = this->doodadDefLinkList.Head(); link; link = this->doodadDefLinkList.Next(link)) {
        static_cast<CMapDoodadDef*>(link->owner)->Update(newMat);
    }

    for (CMapBaseObjLink* link = this->entityLinkList.Head(); link; link = this->entityLinkList.Next(link)) {
        link->owner->flags = static_cast<MapObjFlag>(link->owner->flags | MAPOBJ_FLAG_UNPLACED);
    }
}

// VERIFY: 5e0dde28 manual
// OFFSET: 0x007B4170
void CMapObjDefGroup::SetSequence(uint32_t sequence, int32_t unknown3, uint16_t doodadSet) {
    for (CMapBaseObjLink* link = this->doodadDefLinkList.Head(); link; link = this->doodadDefLinkList.Next(link)) {
        CMapDoodadDef* doodadDef = static_cast<CMapDoodadDef*>(link->owner);

        if (doodadSet && !doodadDef->wmoSpecialDoodadSet) {
            break;
        }

        if (doodadDef->model && doodadDef->wmoSpecialDoodadSet == doodadSet) {
            doodadDef->model->SetBoneSequence(M2_KEY_BONE_NONE, sequence, M2_RANDOM_VARIATION, 0, 1.0f, 1, 1);
        }
    }
}

// VERIFY: b408ed84 manual
// OFFSET: 0x007B45F0
void CMapObjDef::SetSequence(uint32_t sequence, int32_t unknown3, uint16_t doodadSet) {
    for (CMapBaseObjLink* link = this->groupLinkList.Head(); link; link = this->groupLinkList.Next(link)) {
        CMapObjDefGroup* mapObjDefGroup = static_cast<CMapObjDefGroup*>(link->owner);
        STORM_ASSERT(mapObjDefGroup);
        mapObjDefGroup->SetSequence(sequence, unknown3, doodadSet);
    }
}

// VERIFY: 3c60fcab manual
// OFFSET: [0x007B3BE0, 0x007B3F00]
CMapObjDefGroup::~CMapObjDefGroup() {
    STORM_ASSERT(entityLinkList.IsEmpty()); // 12213: "entityLinkList.Head() == __null"
    STORM_ASSERT(tableLink.IsLinked() == 0);
    STORM_ASSERT(visLink.IsLinked() == 0);

    if (this->liquidInstance) {
        this->liquidInstance->Release();
        this->liquidInstance = nullptr;
    }
}

// VERIFY: d684d55b manual
// OFFSET: 0x007B4700
bool CMapObjDef::IsAllDrawable() {
    STORM_ASSERT(mapObj);

    if (!this->mapObj->IsAllDrawable()) {
        return false;
    }

    for (CMapBaseObjLink* link = this->groupLinkList.Head(); link; link = this->groupLinkList.Next(link)) {
        CMapObjDefGroup* mapObjDefGroup = static_cast<CMapObjDefGroup*>(link->owner);
        STORM_ASSERT(mapObjDefGroup);

        if (!mapObjDefGroup->IsAllLoaded()) {
            return false;
        }
    }

    return true;
}
