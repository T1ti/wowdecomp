#include "MapLoad.h"
#include "Engine/Source/Tempest/CMath.h"
#include "Engine/Source/Tempest/NTempest.h"
#include "Engine/Source/Model2/M2Model.h"
#include "WoW/Source/WorldClient/DayNight__DNInfo.h"
#include "WoW/Source/WorldClient/MapDoodadDef.h"
#include "WoW/Source/SoundInterface/SoundInterface2.h"
#include "WoW/Source/Object/Types.h"
#include "WoW/Source/Object/ObjectClient/ObjectEffect.h"
#include "WoW/Source/Object/ObjectClient/Object_C.h"
#include "WoW/Source/ObjectMgrClient/ObjectMgrClient.h"
#include "Map.h"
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
#include "Engine/Source/Model2/M2Scene.h"
#include "Engine/Source/Os/Processor.h"
#include "Engine/Source/Os/System.h"
#include "Engine/Source/Os/TimeManager.h"
#include "Engine/Source/Services/AsyncFile.h"
#include "Engine/Source/Services/SysMessage.h"
#include "Engine/Source/Services/Texture.h"
#include "Engine/Source/ShaderEffect/ShaderEffect.h"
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
#include "Engine/Source/Tempest/CiRect.h"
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
#include "WoW/Source/WorldClient/DetailDoodad.h"
#include "WoW/Source/WorldClient/FVBBList.h"
#include "WoW/Source/WorldClient/FrameTime.h"
#include "WoW/Source/WorldClient/MapArea.h"
#include "WoW/Source/WorldClient/MapBaseObj.h"
#include "WoW/Source/WorldClient/MapChunk.h"
#include "WoW/Source/WorldClient/MapChunkLiquid.h"
#include "WoW/Source/WorldClient/MapEntity.h"
#include "WoW/Source/WorldClient/MapLight.h"
#include "WoW/Source/WorldClient/MapLoad.h"
#include "WoW/Source/WorldClient/MapLowDetail.h"
#include "WoW/Source/WorldClient/MapObj.h"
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
#ifdef WOWDECOMP_TOOL_FEATURES
#include "WoW/Source/WorldClient/WorldGameServices.h"
#endif

// VERIFY: 1ce54c55 manual
// OFFSET: 0x00780CD0
void CMapStaticEntity::ModelLightingCallback(CM2Model* model, CM2Lighting* lighting, void* userArg) {
    CMapStaticEntity* entity = reinterpret_cast<CMapStaticEntity*>(userArg);

    lighting->m_flags |= CM2Lighting::SHADOW_MAP_ALLOWED;
    auto dayNight = DayNight::GetInfo();
    if (entity) {
        lighting->SetFog(C3Vector(dayNight->fog.color), dayNight->fog.start, dayNight->fog.end, dayNight->fog.density);
        entity->SelectLights(lighting);
        entity->SelectUnderwater(lighting);
        if ((entity->flags & MAPOBJ_FLAG_INTERIOR) != 0) {
            lighting->m_flags |= CM2Lighting::INTERIOR;
            return;
        }
    } else {
        lighting->AddAmbient(C3Vector(dayNight->light1.ambient));
        lighting->AddDiffuse(C3Vector(dayNight->light1.diffuse), dayNight->light1.dir);
    }
    lighting->m_flags &= ~CM2Lighting::INTERIOR;
}

// VERIFY: 1601e867 manual
// OFFSET: 0x007A0C10
CMapStaticEntity::~CMapStaticEntity() {
    if (this->model) {
        this->model->m_lightingCallback = nullptr;
        this->model->m_lightingArg = nullptr;
        this->model->Release();
    }
}

// VERIFY: acf45154 manual
// OFFSET: 0x007BD5A0
void CMapStaticEntity::ModelEventCallback(CM2Model* model, uint32_t boneId, uint32_t eventId, uint32_t data, const C3Vector* position, uint32_t time, uint64_t param) {
    CMapDoodadDef* doodadDef = reinterpret_cast<CMapDoodadDef*>(static_cast<uintptr_t>(param));

    switch (eventId) {
        case M2_EVENT_ID::PlayLoopingSoundKit_DSL: {
#ifdef WOWDECOMP_TOOL_FEATURES
            if (WorldGame::IsPlaying(&doodadDef->soundKitObject) || WorldGame::IsTooCloseToExistingSoundKit(data, position)) {
#else
            if (SI2::IsPlaying(&doodadDef->soundKitObject) || SI2::IsTooCloseToExistingSoundKit(data, position)) {
#endif
                break;
            }

            SE2SoundKitProperties properties;
            properties.ResetToDefaults();
            properties.m_fadeInTime = 3.0f;
            properties.m_loopMode = SE2_LOOP_MODE_LOOPING;
            properties.m_streaming = true;
            properties.m_software = 1;
            properties.m_maxAudibleBehavior = SE2_MAX_AUDIBLE_MUTE;

#ifdef WOWDECOMP_TOOL_FEATURES
            WorldGame::PlaySoundKit(data, position, &doodadDef->soundKitObject, &properties, 0, nullptr, 1, 0);
#else
            SI2::PlaySoundKit(data, position, &doodadDef->soundKitObject, &properties, 0, nullptr, 1, 0);
#endif
            break;
        }

        case M2_EVENT_ID::PlayOneShotSoundKit_DSO:
#ifdef WOWDECOMP_TOOL_FEATURES
            WorldGame::PlaySoundKit(data, position, nullptr, nullptr, 0, nullptr, 1, 0);
#else
            SI2::PlaySoundKit(data, position, nullptr, nullptr, 0, nullptr, 1, 0);
#endif
            break;

        case M2_EVENT_ID::StopSoundKit_DSE:
#ifdef WOWDECOMP_TOOL_FEATURES
            WorldGame::StopSound(&doodadDef->soundKitObject, 0, -1.0f, 1);
#else
            SI2::StopSound(&doodadDef->soundKitObject, 0, -1.0f, 1);
#endif
            break;

        case M2_EVENT_ID::ObjectPackageEnterState2_EWT: {
#ifdef WOWDECOMP_TOOL_FEATURES
            CGObject_C* object = WorldGame::ObjectPtr(doodadDef->collisionGuid, TYPE_GAMEOBJECT, __FILE__, __LINE__);
#else
            CGObject_C* object = ClntObjMgrObjectPtr(doodadDef->collisionGuid, TYPE_GAMEOBJECT, __FILE__, __LINE__);
#endif

            if (object && object->IsTransport() && object->m_effectManager) {
#ifdef WOWDECOMP_TOOL_FEATURES
                WorldGame::EffectEnterState(object->m_effectManager, OBJECT_EFFECT_STATE_TRANSPORT_STOPPED, 1, 0);
                WorldGame::EffectExitState(object->m_effectManager, OBJECT_EFFECT_STATE_TRANSPORT_ACCELERATING, 1);
                WorldGame::EffectExitState(object->m_effectManager, OBJECT_EFFECT_STATE_TRANSPORT_MOVING, 1);
                WorldGame::EffectExitState(object->m_effectManager, OBJECT_EFFECT_STATE_TRANSPORT_DECELERATING, 1);
#else
                object->m_effectManager->EnterState(OBJECT_EFFECT_STATE_TRANSPORT_STOPPED, 1, 0);
                object->m_effectManager->ExitState(OBJECT_EFFECT_STATE_TRANSPORT_ACCELERATING, 1);
                object->m_effectManager->ExitState(OBJECT_EFFECT_STATE_TRANSPORT_MOVING, 1);
                object->m_effectManager->ExitState(OBJECT_EFFECT_STATE_TRANSPORT_DECELERATING, 1);
#endif
            }

            break;
        }

        case M2_EVENT_ID::ObjectPackageEnterState3_EAC: {
#ifdef WOWDECOMP_TOOL_FEATURES
            CGObject_C* object = WorldGame::ObjectPtr(doodadDef->collisionGuid, TYPE_GAMEOBJECT, __FILE__, __LINE__);
#else
            CGObject_C* object = ClntObjMgrObjectPtr(doodadDef->collisionGuid, TYPE_GAMEOBJECT, __FILE__, __LINE__);
#endif

            if (object && object->IsTransport() && object->m_effectManager) {
#ifdef WOWDECOMP_TOOL_FEATURES
                WorldGame::EffectEnterState(object->m_effectManager, OBJECT_EFFECT_STATE_TRANSPORT_ACCELERATING, 1, 0);
                WorldGame::EffectExitState(object->m_effectManager, OBJECT_EFFECT_STATE_TRANSPORT_STOPPED, 1);
                WorldGame::EffectExitState(object->m_effectManager, OBJECT_EFFECT_STATE_TRANSPORT_MOVING, 1);
                WorldGame::EffectExitState(object->m_effectManager, OBJECT_EFFECT_STATE_TRANSPORT_DECELERATING, 1);
#else
                object->m_effectManager->EnterState(OBJECT_EFFECT_STATE_TRANSPORT_ACCELERATING, 1, 0);
                object->m_effectManager->ExitState(OBJECT_EFFECT_STATE_TRANSPORT_STOPPED, 1);
                object->m_effectManager->ExitState(OBJECT_EFFECT_STATE_TRANSPORT_MOVING, 1);
                object->m_effectManager->ExitState(OBJECT_EFFECT_STATE_TRANSPORT_DECELERATING, 1);
#endif
            }

            break;
        }

        case M2_EVENT_ID::ObjectPackageEnterState4_EMV: {
#ifdef WOWDECOMP_TOOL_FEATURES
            CGObject_C* object = WorldGame::ObjectPtr(doodadDef->collisionGuid, TYPE_GAMEOBJECT, __FILE__, __LINE__);
#else
            CGObject_C* object = ClntObjMgrObjectPtr(doodadDef->collisionGuid, TYPE_GAMEOBJECT, __FILE__, __LINE__);
#endif

            if (object && object->IsTransport() && object->m_effectManager) {
#ifdef WOWDECOMP_TOOL_FEATURES
                WorldGame::EffectEnterState(object->m_effectManager, OBJECT_EFFECT_STATE_TRANSPORT_MOVING, 1, 0);
                WorldGame::EffectExitState(object->m_effectManager, OBJECT_EFFECT_STATE_TRANSPORT_ACCELERATING, 1);
                WorldGame::EffectExitState(object->m_effectManager, OBJECT_EFFECT_STATE_TRANSPORT_STOPPED, 1);
                WorldGame::EffectExitState(object->m_effectManager, OBJECT_EFFECT_STATE_TRANSPORT_DECELERATING, 1);
#else
                object->m_effectManager->EnterState(OBJECT_EFFECT_STATE_TRANSPORT_MOVING, 1, 0);
                object->m_effectManager->ExitState(OBJECT_EFFECT_STATE_TRANSPORT_ACCELERATING, 1);
                object->m_effectManager->ExitState(OBJECT_EFFECT_STATE_TRANSPORT_STOPPED, 1);
                object->m_effectManager->ExitState(OBJECT_EFFECT_STATE_TRANSPORT_DECELERATING, 1);
#endif
            }

            break;
        }

        case M2_EVENT_ID::ObjectPackageEnterState5_EDC: {
#ifdef WOWDECOMP_TOOL_FEATURES
            CGObject_C* object = WorldGame::ObjectPtr(doodadDef->collisionGuid, TYPE_GAMEOBJECT, __FILE__, __LINE__);
#else
            CGObject_C* object = ClntObjMgrObjectPtr(doodadDef->collisionGuid, TYPE_GAMEOBJECT, __FILE__, __LINE__);
#endif

            if (object && object->IsTransport() && object->m_effectManager) {
#ifdef WOWDECOMP_TOOL_FEATURES
                WorldGame::EffectEnterState(object->m_effectManager, OBJECT_EFFECT_STATE_TRANSPORT_DECELERATING, 1, 0);
                WorldGame::EffectExitState(object->m_effectManager, OBJECT_EFFECT_STATE_TRANSPORT_ACCELERATING, 1);
                WorldGame::EffectExitState(object->m_effectManager, OBJECT_EFFECT_STATE_TRANSPORT_MOVING, 1);
                WorldGame::EffectExitState(object->m_effectManager, OBJECT_EFFECT_STATE_TRANSPORT_STOPPED, 1);
#else
                object->m_effectManager->EnterState(OBJECT_EFFECT_STATE_TRANSPORT_DECELERATING, 1, 0);
                object->m_effectManager->ExitState(OBJECT_EFFECT_STATE_TRANSPORT_ACCELERATING, 1);
                object->m_effectManager->ExitState(OBJECT_EFFECT_STATE_TRANSPORT_MOVING, 1);
                object->m_effectManager->ExitState(OBJECT_EFFECT_STATE_TRANSPORT_STOPPED, 1);
#endif
            }

            break;
        }

        default:
            break;
    }
}

// VERIFY: 84c1a3e9 manual
// OFFSET: 0x007BEB40
CMapDoodadDef* CMap::CreateDoodadDef(const char* fileName, const C3Vector* position, float facing, BOOL waitForLoad) {
    STORM_ASSERT(fileName);
    STORM_ASSERT(bActive);

    int32_t id = CMap::uniqueId--;
    HASHKEY_DWORD key = { 0 };
    CMapDoodadDef* doodadDef = CMap::doodadDefHash.Ptr(id, key);
    STORM_ASSERT(doodadDef == nullptr); // 12213: "doodadDef == __null"
    doodadDef = CMap::AllocDoodadDef();
    STORM_ASSERT(doodadDef);
    HASHKEY_DWORD insertKey = { 0 };
    CMap::doodadDefHash.Insert(doodadDef, id, insertKey);
    doodadDef->position = *position;
    doodadDef->scale = 1.0f;
    doodadDef->sphere.r = 0.0f;
    doodadDef->sphere.c = doodadDef->position;
    doodadDef->bbox.b = doodadDef->position;
    doodadDef->bbox.t = doodadDef->position;
    doodadDef->mat = C44Matrix();
    doodadDef->mat.d0 = position->x;
    doodadDef->mat.d1 = position->y;
    doodadDef->mat.d2 = position->z;
    doodadDef->mat.RotateAroundZ(facing);
    doodadDef->lMat = C44Matrix();
    doodadDef->flags = MAPOBJ_FLAG_UNPLACED;
    doodadDef->model = nullptr;
    CMapDoodadDef::CreateModel(fileName, doodadDef, waitForLoad, 0);

    return doodadDef;
}

// VERIFY: a7bf14e1 manual
// OFFSET: 0x007BECD0
CMapDoodadDef* CMap::CreateDoodadDef(const char* fileName, SMDoodadDef* def, C3Vector* center) {
    STORM_ASSERT(bActive);

    HASHKEY_DWORD key = { 0 };
    CMapDoodadDef* doodadDef = CMap::doodadDefHash.Ptr(def->uniqueId, key);

    if (doodadDef) {
        return doodadDef;
    }

    doodadDef = CMap::AllocDoodadDef();
    STORM_ASSERT(doodadDef);
    HASHKEY_DWORD insertKey = { 0 };
    CMap::doodadDefHash.Insert(doodadDef, def->uniqueId, insertKey);
    CMap::doodadDefList.LinkToTail(doodadDef);

    doodadDef->position.x = -def->pos.z;
    doodadDef->position.y = -def->pos.x;
    doodadDef->position.z = def->pos.y;
    doodadDef->position.x = doodadDef->position.x + center->x;
    doodadDef->position.y = center->y + doodadDef->position.y;
    doodadDef->position.z = center->z + doodadDef->position.z;

    doodadDef->sphere.c = doodadDef->position;
    doodadDef->bbox.b = doodadDef->position;
    doodadDef->bbox.t = doodadDef->position;
    doodadDef->scale = def->scale * 0.0009765625f;
    doodadDef->sphere.r = 0.0f;
    doodadDef->flags = MAPOBJ_FLAG_UNPLACED;

    if (def->flags & SMDoodadDef::F_BIODOME) {
        doodadDef->flags = static_cast<MapObjFlag>(MAPOBJ_FLAG_BIODOME | MAPOBJ_FLAG_UNPLACED);
    }

    doodadDef->model = nullptr;

    float rotX = def->rot.z * DEG_TO_RAD;
    float rotY = def->rot.x * DEG_TO_RAD;
    float rotZ = DEG_TO_RAD * def->rot.y;

    doodadDef->mat = C44Matrix();
    doodadDef->mat.d0 = doodadDef->position.x;
    doodadDef->mat.d1 = doodadDef->position.y;
    doodadDef->mat.d2 = doodadDef->position.z;
    doodadDef->mat.RotateAroundZ(rotZ + PI);
    doodadDef->mat.RotateAroundY(rotY);
    doodadDef->mat.RotateAroundX(rotX);
    doodadDef->mat.Scale(doodadDef->scale);
    doodadDef->lMat = C44Matrix();

    CM2Model* model = World::s_m2Scene->CreateModel(fileName, CM2Model::INSTANCE_INITIALIZE_ON_DEMAND);
    doodadDef->model = model;

    if (model) {
        model->SetWorldTransform(doodadDef->mat);
        doodadDef->model->SetEventCallback(CMapStaticEntity::ModelEventCallback, reinterpret_cast<uintptr_t>(doodadDef));
        doodadDef->model->m_lightingCallback = CMapStaticEntity::ModelLightingCallback;
        doodadDef->model->m_lightingArg = doodadDef;
        doodadDef->model->SetBoneSequence(M2_KEY_BONE_NONE, ANIM_STAND, M2_RANDOM_VARIATION, 0, 1.0f, 1, 1);
    }

    return doodadDef;
}

// VERIFY: ea13d7f6 manual
// OFFSET: 0x007BEF40
CMapDoodadDef* CMap::CreateDoodadDef(uint32_t doodadRef, SMODoodadDef* def, char* name, uint32_t key, C44Matrix* mat, uint16_t doodadSet) {
    STORM_ASSERT(bActive);

    HASHKEY_DWORD hashKey = { key };
    CMapDoodadDef* doodadDef = CMap::doodadDefHash.Ptr(doodadRef, hashKey);

    if (doodadDef) {
        return doodadDef;
    }

    doodadDef = CMap::AllocDoodadDef();
    STORM_ASSERT(doodadDef);
    CMap::doodadDefHash.Insert(doodadDef, doodadRef, hashKey);
    CMap::doodadDefList.LinkToTail(doodadDef);

    doodadDef->position = def->pos;
    doodadDef->position *= *mat;
    doodadDef->scale = def->scale;
    doodadDef->sphere.c = doodadDef->position;
    doodadDef->sphere.r = 0.0f;
    doodadDef->bbox.b = doodadDef->position;
    doodadDef->bbox.t = doodadDef->position;
    doodadDef->wmoSpecialDoodadSet = doodadSet;
    doodadDef->flags = MAPOBJ_FLAG_UNPLACED;

    if (def->flags & SMODoodadDef::F_ACCEPT_PROJ_TEX) {
        doodadDef->flags = static_cast<MapObjFlag>(MAPOBJ_FLAG_PROJ_TEX | MAPOBJ_FLAG_UNPLACED);
    }

    doodadDef->model = nullptr;
    doodadDef->mat = C44Matrix();
    doodadDef->mat.Translate(def->pos);
    doodadDef->mat.Rotate(def->rot);
    doodadDef->mat.Scale(doodadDef->scale);
    doodadDef->lMat = doodadDef->mat;
    doodadDef->mat *= *mat;

    CImVector limit;
    *reinterpret_cast<uint32_t*>(&limit) = MIN_DOODAD_DIRCOLOR;
    doodadDef->AdjustLightmap(&def->color, &doodadDef->m2DiffuseColor, limit, &doodadDef->m2AmbientColor, MAX_AMBIENT);

    CM2Model* model = World::s_m2Scene->CreateModel(name, CM2Model::INSTANCE_INITIALIZE_ON_DEMAND);
    doodadDef->model = model;

    if (model) {
        model->SetWorldTransform(doodadDef->mat);
        doodadDef->model->SetEventCallback(CMapStaticEntity::ModelEventCallback, reinterpret_cast<uintptr_t>(doodadDef));
        doodadDef->model->m_lightingCallback = CMapStaticEntity::ModelLightingCallback;
        doodadDef->model->m_lightingArg = doodadDef;
        doodadDef->model->SetBoneSequence(M2_KEY_BONE_NONE, ANIM_STAND, M2_RANDOM_VARIATION, 0, 1.0f, 1, 1);
    }

    return doodadDef;
}

// VERIFY: 5ac717a0 manual
// OFFSET: 0x007BF120
CMapObjDef* CMap::CreateMapObjDef(const char* fileName, const C3Vector* position, float facing, BOOL waitLoad, uint32_t doodadSetCount, const int16_t* doodadSets, float* radius, uint32_t id) {
    STORM_ASSERT(fileName);

    uint32_t uniqueId = id;

    if (!id) {
        uniqueId = CMap::uniqueId--;
    }

    CMapObjDef* mapObjDef = CMap::mapObjDefHash.Ptr(uniqueId, CMap::s_mapObjDefHashKey);
    STORM_ASSERT(mapObjDef == nullptr); // 12213: "mapObjDef == __null"
    mapObjDef = CMap::AllocMapObjDef();
    STORM_ASSERT(mapObjDef);
    CMap::mapObjDefHash.Insert(mapObjDef, uniqueId, CMap::s_mapObjDefHashKey);
    CMapObj* mapObj = CMapObj::Create(const_cast<char*>(fileName));
    STORM_ASSERT(mapObj);
    mapObjDef->mapObj = mapObj;

    if (waitLoad && !mapObj->isGroupLoaded) {
        mapObj->WaitLoad();
    }

    mapObjDef->flags = MAPOBJ_FLAG_NONE;

    if (doodadSetCount) {
        mapObjDef->flags = MAPOBJ_FLAG_MAPOBJDEF;
    }

    mapObjDef->nameId = 0;
    mapObjDef->doodadSet = 0;
    mapObjDef->nameSet = 0;
    mapObjDef->position = *position;
    mapObjDef->objectGuid = WOWGUID();

    for (int32_t i = 0; i < 3; i++) {
        mapObjDef->doodadSetOverrides[i] = i < static_cast<int32_t>(doodadSetCount) ? doodadSets[i] : 0;
    }

    mapObjDef->mat = C44Matrix();
    mapObjDef->mat.d0 = position->x;
    mapObjDef->mat.d1 = position->y;
    mapObjDef->mat.d2 = position->z;
    mapObjDef->mat.RotateAroundZ(facing);
    mapObjDef->invMat = mapObjDef->mat.AffineInverse();

    if (mapObj->isGroupLoaded) {
        CAaBox bounds(C3Vector(0.0f, 0.0f, 0.0f), C3Vector(0.0f, 0.0f, 0.0f));
        mapObj->GetBounds(mapObjDef->sphere);
        mapObjDef->sphere.c *= mapObjDef->mat;
        mapObj->GetBounds(&bounds);
        CWorldMath::TransformAABox(mapObjDef->mat, bounds, mapObjDef->bbox);
        mapObjDef->lightsArray.m_count = 0;
        return mapObjDef;
    }

    float sphereRadius;

    if (radius) {
        CAaBox extents;
        extents.b.x = *radius * -1.0f;
        extents.b.y = extents.b.x;
        extents.b.z = extents.b.x;
        extents.t.x = *radius;
        extents.t.y = *radius;
        extents.t.z = *radius;
        CWorldMath::TransformAABox(mapObjDef->mat, extents, mapObjDef->bbox);
        sphereRadius = *radius;
    } else {
        sphereRadius = 0.0f;
        mapObjDef->bbox.b = *position;
        mapObjDef->bbox.t = *position;
    }

    mapObjDef->sphere.c = *position;
    mapObjDef->sphere.r = sphereRadius;
    mapObjDef->lightsArray.m_count = 0;

    return mapObjDef;
}

// VERIFY: 140b192a manual
// OFFSET: 0x007BF460
CMapObjDef* CMap::CreateMapObjDef(char* fileName, SMMapObjDef* mapObjectDef, C3Vector* center, bool cached) {
    CMapObjDef* mapObjDef;

    if (cached && (mapObjDef = CMap::mapObjDefHash.Ptr(mapObjectDef->uniqueId, CMap::s_mapObjDefHashKey)) != nullptr) {
        return mapObjDef;
    }

    mapObjDef = CMap::AllocMapObjDef();

    STORM_ASSERT(mapObjDef);

    if (cached) {
        CMap::mapObjDefHash.Insert(mapObjDef, mapObjectDef->uniqueId, CMap::s_mapObjDefHashKey);
    }

    mapObjDef->position.x = -mapObjectDef->pos.z;
    mapObjDef->position.y = -mapObjectDef->pos.x;
    mapObjDef->position.z = mapObjectDef->pos.y;
    mapObjDef->position.x = center->x + mapObjDef->position.x;
    mapObjDef->position.y = mapObjDef->position.y + center->y;
    mapObjDef->position.z = center->z + mapObjDef->position.z;

    float rotX = mapObjectDef->rot.z * DEG_TO_RAD;
    float rotY = mapObjectDef->rot.x * DEG_TO_RAD;
    float rotZ = DEG_TO_RAD * mapObjectDef->rot.y;

    mapObjDef->flags = MAPOBJ_FLAG_NONE;
    mapObjDef->nameId = mapObjectDef->nameId;
    mapObjDef->doodadSet = mapObjectDef->doodadSet;
    mapObjDef->nameSet = mapObjectDef->nameSet;
    mapObjDef->objectGuid = WOWGUID();
    mapObjDef->doodadSetOverrides[0] = 0;
    mapObjDef->doodadSetOverrides[1] = 0;
    mapObjDef->doodadSetOverrides[2] = 0;

    mapObjDef->mat.Identity();
    mapObjDef->mat.d0 = mapObjDef->position.x;
    mapObjDef->mat.d1 = mapObjDef->position.y;
    mapObjDef->mat.d2 = mapObjDef->position.z;
    mapObjDef->mat.RotateAroundZ(rotZ + PI);
    mapObjDef->mat.RotateAroundY(rotY);
    mapObjDef->mat.RotateAroundX(rotX);
    mapObjDef->invMat = mapObjDef->mat.AffineInverse();

    mapObjDef->bbox.b.x = -mapObjectDef->extents.t.z;
    mapObjDef->bbox.b.y = -mapObjectDef->extents.t.x;
    mapObjDef->bbox.b.z = mapObjectDef->extents.b.y;
    mapObjDef->bbox.b.x = center->x + mapObjDef->bbox.b.x;
    mapObjDef->bbox.b.y = mapObjDef->bbox.b.y + center->y;
    mapObjDef->bbox.b.z = center->z + mapObjDef->bbox.b.z;
    mapObjDef->bbox.t.x = -mapObjectDef->extents.b.z;
    mapObjDef->bbox.t.y = -mapObjectDef->extents.b.x;
    mapObjDef->bbox.t.z = mapObjectDef->extents.t.y;
    mapObjDef->bbox.t.x = center->x + mapObjDef->bbox.t.x;
    mapObjDef->bbox.t.y = mapObjDef->bbox.t.y + center->y;
    mapObjDef->bbox.t.z = mapObjDef->bbox.t.z + center->z;

    mapObjDef->sphere.c.x = (mapObjDef->bbox.b.x + mapObjDef->bbox.t.x) * 0.5f;
    mapObjDef->sphere.c.y = (mapObjDef->bbox.t.y + mapObjDef->bbox.b.y) * 0.5f;
    mapObjDef->sphere.c.z = 0.5f * (mapObjDef->bbox.t.z + mapObjDef->bbox.b.z);
    float dz = mapObjDef->bbox.t.z - mapObjDef->sphere.c.z;
    float dy = mapObjDef->bbox.t.y - mapObjDef->sphere.c.y;
    float dx = mapObjDef->bbox.t.x - mapObjDef->sphere.c.x;
    mapObjDef->sphere.r = CMath::sqrt_(dx * dx + dy * dy + dz * dz);

    mapObjDef->lightsArray.m_count = 0;
    mapObjDef->mapObj = CMapObj::Create(fileName);

    return mapObjDef;
}

// VERIFY: aade514a manual
// OFFSET: 0x007BF8B0
void CMap::LoadWdt() {
    SFileImpl* file = nullptr;
    SFileOpenFile(CMap::wdtFilename, &file);

    if (!file) {
        SErrDisplayAppFatal("CMap::LoadWdt() failed %s\n", CMap::wdtFilename);
    }

    SIffChunk iffChunk;
    iffChunk.token = 0;
    iffChunk.size = 0;

    SFileReadFile(file, &iffChunk, offsetof(SIffChunk, data), nullptr, nullptr, 0);
    STORM_ASSERT(iffChunk.token == SIffChunk::TOKEN_MVER); // 12213: "iffChunk.token=='MVER'"
    SFileReadFile(file, &CMap::version, sizeof(CMap::version), nullptr, nullptr, 0);
    SFileReadFile(file, &iffChunk, offsetof(SIffChunk, data), nullptr, nullptr, 0);
    STORM_ASSERT(iffChunk.token == SIffChunk::TOKEN_MPHD); // 12213: "iffChunk.token=='MPHD'"
    SFileReadFile(file, &CMap::header, sizeof(CMap::header), nullptr, nullptr, 0);
    SFileReadFile(file, &iffChunk, offsetof(SIffChunk, data), nullptr, nullptr, 0);
    STORM_ASSERT(iffChunk.token == SIffChunk::TOKEN_MAIN); // 12213: "iffChunk.token=='MAIN'"
    SFileReadFile(file, CMap::m_areaInfo, sizeof(CMap::m_areaInfo), nullptr, nullptr, 0);

    if (CMap::header.flags & SMMapHeader::MAP_FLAGS::HAS_GLOBAL_WMO) {
        char fileName[256];
        SFileReadFile(file, &iffChunk, offsetof(SIffChunk, data), nullptr, nullptr, 0);
        STORM_ASSERT(iffChunk.token == SIffChunk::TOKEN_MWMO); // 12213: "iffChunk.token == 'MWMO'"
        SFileReadFile(file, fileName, iffChunk.size, nullptr, nullptr, 0);
        SFileReadFile(file, &iffChunk, offsetof(SIffChunk, data), nullptr, nullptr, 0);

        STORM_ASSERT(iffChunk.token == SIffChunk::TOKEN_MODF); // 12213: "iffChunk.token == 'MODF'"

        SMMapObjDef smMapObjDef;
        SFileReadFile(file, &smMapObjDef, sizeof(smMapObjDef), nullptr, nullptr, 0);
        smMapObjDef.uniqueId = CMap::uniqueId--;

        CMapObjDef* mapObjDef = CMap::mapObjDefHash.Ptr(smMapObjDef.uniqueId, CMap::s_mapObjDefHashKey);

        if (!mapObjDef) {
            mapObjDef = CMap::AllocMapObjDef();
            CMap::mapObjDefHash.Insert(mapObjDef, smMapObjDef.uniqueId, CMap::s_mapObjDefHashKey);

            mapObjDef->position.x = -smMapObjDef.pos.z;
            mapObjDef->position.y = -smMapObjDef.pos.x;
            mapObjDef->position.z = smMapObjDef.pos.y;

            float rotX = smMapObjDef.rot.z * DEG_TO_RAD;
            float rotY = smMapObjDef.rot.x * DEG_TO_RAD;
            float rotZ = DEG_TO_RAD * smMapObjDef.rot.y;

            mapObjDef->flags = MAPOBJ_FLAG_NONE;
            mapObjDef->nameId = smMapObjDef.nameId;
            mapObjDef->doodadSet = smMapObjDef.doodadSet;
            mapObjDef->nameSet = smMapObjDef.nameSet;
            mapObjDef->objectGuid = WOWGUID();
            mapObjDef->doodadSetOverrides[0] = 0;
            mapObjDef->doodadSetOverrides[1] = 0;
            mapObjDef->doodadSetOverrides[2] = 0;

            mapObjDef->mat.Identity();
            mapObjDef->mat.d0 = mapObjDef->position.x;
            mapObjDef->mat.d1 = mapObjDef->position.y;
            mapObjDef->mat.d2 = mapObjDef->position.z;
            mapObjDef->mat.RotateAroundZ(rotZ + PI);
            mapObjDef->mat.RotateAroundY(rotY);
            mapObjDef->mat.RotateAroundX(rotX);
            mapObjDef->invMat = mapObjDef->mat.AffineInverse();

            mapObjDef->bbox.b.x = -smMapObjDef.extents.t.z;
            mapObjDef->bbox.b.y = -smMapObjDef.extents.t.x;
            mapObjDef->bbox.b.z = smMapObjDef.extents.b.y;
            mapObjDef->bbox.t.x = -smMapObjDef.extents.b.z;
            mapObjDef->bbox.t.y = -smMapObjDef.extents.b.x;
            mapObjDef->bbox.t.z = smMapObjDef.extents.t.y;

            mapObjDef->sphere.c.x = (mapObjDef->bbox.b.x + mapObjDef->bbox.t.x) * 0.5f;
            mapObjDef->sphere.c.y = (mapObjDef->bbox.t.y + mapObjDef->bbox.b.y) * 0.5f;
            mapObjDef->sphere.c.z = 0.5f * (mapObjDef->bbox.t.z + mapObjDef->bbox.b.z);
            float dz = mapObjDef->bbox.t.z - mapObjDef->sphere.c.z;
            float dy = mapObjDef->bbox.t.y - mapObjDef->sphere.c.y;
            float dx = mapObjDef->bbox.t.x - mapObjDef->sphere.c.x;
            mapObjDef->sphere.r = CMath::sqrt_(dx * dx + dy * dy + dz * dz);

            mapObjDef->lightsArray.m_count = 0;
            mapObjDef->mapObj = CMapObj::Create(fileName);
        }

        CMapBaseObjLink* link = CMap::AllocBaseObjLink(mapObjDef);
        link->ref = nullptr;
        CMap::mapObjDefLinkList.LinkToTail(link);
        CMap::bDungeon = 1;
    }

    if (CMap::header.flags & SMMapHeader::MAP_FLAGS::VERTEX_COLORS) {
        CMapRenderChunk::SetVertexFormat(GxVBF_PNC);
    } else {
        CMapRenderChunk::SetVertexFormat(GxVBF_PN);
    }

    CMap::ValidateShaders();
    SFileCloseFile(file);
}

// VERIFY: f8dfe4b0 manual
// OFFSET: 0x007C10C0
void CMapStaticEntity::SelectUnderwater(CM2Lighting* lighting) {
    if (!(this->staticFlags & MAP_STATIC_FLAGS::MAP_STATIC_FLAG_IN_LIQUID)) {
        lighting->m_flags = (lighting->m_flags & ~CM2Lighting::LIQUID_SIDES_MASK) | CM2Lighting::ABOVE_LIQUID;
    } else if (!(this->staticFlags & MAP_STATIC_FLAGS::MAP_STATIC_FLAG_LIQUID_SURFACE_CLIP)) {
        lighting->m_flags = (lighting->m_flags & ~CM2Lighting::LIQUID_SIDES_MASK) | CM2Lighting::BELOW_LIQUID;
    } else {
        float d = -this->liquidHeight;
        lighting->m_flags |= CM2Lighting::LIQUID_SIDES_MASK;
        lighting->m_liquidPlane.n.x = 0.0f;
        lighting->m_liquidPlane.n.y = 0.0f;
        lighting->m_liquidPlane.n.z = 1.0f;
        lighting->m_liquidPlane.d = d;
    }
}

// VERIFY: 7043a8be manual
// OFFSET: 0x007C1AD0
void CMapStaticEntity::AdjustLightmap(const CImVector* color, CImVector* diffuse, CImVector limit, CImVector* ambient, uint8_t maxBrightness) {
    uint8_t brightest;

    if ((color->r > color->g ? color->r : color->g) > color->b) {
        brightest = color->r > color->g ? color->r : color->g;
    } else {
        brightest = color->b;
    }

    if (brightest < 1) {
        brightest = 1;
    }

    *diffuse = *color;

    if (brightest < limit.b) {
        C3Vector rgb(diffuse->r * ONE_OVER_255, diffuse->g * ONE_OVER_255, color->b * ONE_OVER_255);
        C3Vector hsv(0.0f, 0.0f, 0.0f);
        RGBtoHSV(rgb, hsv);
        hsv.z = static_cast<float>(limit.b) / static_cast<float>(brightest) * hsv.z;
        HSVtoRGB(hsv, rgb);
        limit = rgb;
        *diffuse = limit;
    }

    *ambient = *color;

    if (brightest > maxBrightness) {
        int32_t scale = CMath::fint_(static_cast<float>(maxBrightness) * 255.0f / static_cast<float>(brightest) - 0.5f);
        uint8_t r = static_cast<uint8_t>((ambient->r * scale + 255) >> 8);
        uint8_t g = static_cast<uint8_t>((ambient->g * scale + 255) >> 8);
        uint8_t b = static_cast<uint8_t>((ambient->b * scale + 255) >> 8);
        ambient->r = r;
        ambient->g = g;
        ambient->b = b;
    }
}
