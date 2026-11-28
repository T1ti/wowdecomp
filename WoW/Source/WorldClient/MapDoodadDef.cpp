#include "MapDoodadDef.h"
#include "Engine/Source/Storm/H/storm.h"
#include "WoW/Source/Object/ObjectClient/Types.h"
#include "WoW/Source/WorldClient/WorldLightingConstants.h"
#include "Engine/Source/Model2/M2Data.h"
#include "Engine/Source/Model2/M2Light.h"
#include "Engine/Source/Model2/M2Model.h"
#include "Engine/Source/Model2/M2Shared.h"
#include "Engine/Source/Tempest/C3Vector.h"
#include "Engine/Source/Tempest/CAaSphere.h"
#include "WoW/Source/WorldClient/CMapBaseObjLink.h"
#include "WoW/Source/WorldClient/CWorldMath.h"
#include "WoW/Source/WorldClient/DayNight__DNInfo.h"
#include "WoW/Source/WorldClient/Map.h"
#include "WoW/Source/WorldClient/MapChunk.h"
#include "WoW/Source/WorldClient/MapLight.h"
#include "WoW/Source/WorldClient/MapObj.h"
#include "WoW/Source/WorldClient/MapObjDef.h"
#include "WoW/Source/WorldClient/MapObjGroup.h"
#include "WoW/Source/WorldClient/Types.h"
#include "WoW/Source/WorldClient/World.h"
#include "WoW/Source/WorldClient/WorldView.h"
#include "Engine/Source/Model2/M2Scene.h"
#include "WoW/Source/WorldClient/DayNight.h"
#include "Engine/Source/Tempest/C3Segment.h"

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

// VERIFY: 8dd6d44c manual
// OFFSET: 0x007B55E0
void CMapDoodadDef::ExtendChunkBounds() {
    for (CMapBaseObjLink* link = this->m_parentLinkList.Head(); link; link = this->m_parentLinkList.Next(link)) {
        CMapDoodadDef::ExtendBounds(this, link->ref);
    }
}

// VERIFY: 2d4db79f manual
// OFFSET: 0x007BDB10
void CMapDoodadDef::UpdateBounds() {
    CAaBox box;
    CAaSphere sphere;
    sphere.r = 0.0f;
    CAaBox collisionBox;

    if (this->model) {
        box = this->model->GetBoundingBox();
        sphere = this->model->GetBoundingSphere();

        CM2Model* model = this->model;

        if (!(model->m_shared->m_flags & CM2Shared::SHARED_FLAGS::FLAG_MODEL_LOADED)) {
            model->WaitForLoad(nullptr);
        }

        collisionBox = model->m_shared->m_data->collisionBounds.m_extent;
    }

    this->sphere.c = sphere.c * this->mat;
    this->sphere.r = this->scale * sphere.r;

    if (box.b.x <= box.t.x || box.b.y <= box.t.y || box.b.z <= box.t.z) {
        CWorldMath::TransformAABox(this->mat, box, this->bbox);
    } else {
        this->bbox.b = this->position;
        this->bbox.t = this->position;
    }

    CWorldMath::TransformAABox(this->mat, collisionBox, this->collideExt);

    C3Vector center;
    center.x = (collisionBox.t.x + collisionBox.b.x) * 0.5f;
    center.y = (collisionBox.t.y + collisionBox.b.y) * 0.5f;
    center.z = 0.5f * (collisionBox.t.z + collisionBox.b.z);
    this->visCenter = center * this->mat;

    float size = this->bbox.t.x - this->bbox.b.x;

    if (this->bbox.t.y - this->bbox.b.y >= size) {
        size = this->bbox.t.y - this->bbox.b.y;
    }

    if (this->bbox.t.z - this->bbox.b.z >= size) {
        size = this->bbox.t.z - this->bbox.b.z;
    }

    uint8_t fadeLevel;

    for (fadeLevel = 0; fadeLevel < 4; fadeLevel++) {
        if (size <= CWorldView::s_fadeSize[fadeLevel]) {
            break;
        }
    }

    this->fadeLevel = fadeLevel;

    if (!(CWorld::enables & Enables::Enable_ObjectFadeZFill) && fadeLevel < 3) {
        this->model->m_runtimeFlags &= ~M2_FLAGS::M2_DEPTH_SORT_ALLOWED;
    }
}

// VERIFY: f560b093 manual
// OFFSET: 0x007C1150
void CMapDoodadDef::SelectLights(CM2Lighting* lighting) {
    if (this->flags & MAPOBJ_FLAG_INTERIOR) {
        lighting->AddAmbient(C3Vector(this->m2AmbientColor));
        lighting->AddDiffuse(C3Vector(this->m2DiffuseColor), CMapStaticEntity::s_interiorSunDir);
    } else {
        CM2Light* light = &CMap::s_mapLight->light;
        lighting->AddAmbient(light->m_ambColor);

        float scale = this->diffuseLightScale;
        C3Vector dir = light->m_dir;
        lighting->AddDiffuse(C3Vector(light->m_dirColor.x * scale, light->m_dirColor.y * scale, scale * light->m_dirColor.z), dir);
    }

    DayNight::DNInfo* dayNight = DayNight::GetInfo();

    if (this->flags & MAPOBJ_FLAG_INT_FOG) {
        lighting->SetFog(C3Vector(dayNight->fogInterior.color), dayNight->fogInterior.start, dayNight->fogInterior.end, dayNight->fogInterior.density);
    } else {
        lighting->SetFog(C3Vector(dayNight->fog.color), dayNight->fog.start, dayNight->fog.end, dayNight->fog.density);
    }

    if (this->flags & MAPOBJ_FLAG_INTERIOR) {
        lighting->m_flags |= CM2Lighting::INTERIOR;
    } else {
        lighting->m_flags &= ~CM2Lighting::INTERIOR;
    }
}

// VERIFY: fc0f43f4 manual
// OFFSET: 0x007C21E0
CMapDoodadDef::CMapDoodadDef() {
    this->AddType(CMapBaseObj::Type_DoodadDef);
    this->model = nullptr;
    this->collisionGuid = WOWGUID();
    this->wmoSpecialDoodadSet = 0;
}

// VERIFY: cf40d12f manual
// OFFSET: 0x007C23F0
void CMapDoodadDef::SelectUnderwater(CM2Lighting* lighting) {
    if (!(this->staticFlags & MAP_STATIC_FLAGS::MAP_STATIC_FLAG_LIQUID_QUERY_CACHED)) {
        this->staticFlags = (this->staticFlags & ~MAP_STATIC_FLAGS::MAP_STATIC_FLAG_LIQUID_CACHE_MASK) | MAP_STATIC_FLAGS::MAP_STATIC_FLAG_LIQUID_QUERY_CACHED;

        for (CMapBaseObjLink* link = this->m_parentLinkList.Head(); link; link = this->m_parentLinkList.Next(link)) {
            CMapBaseObj* parent = link->ref;

            if (!(parent->GetType() & CMapBaseObj::Type_MapObjDefGroup)) {
                this->staticFlags |= MAP_STATIC_FLAGS::MAP_STATIC_FLAG_LIQUID_QUERY_CACHED;
                C3Vector pos(this->position.x, this->position.y, this->bbox.b.z);
                int32_t liquidType;

                if (CMap::QueryLiquidTerrain(&pos, &liquidType, &this->liquidHeight, 0)) {
                    this->diffuseLightScale = 1.0f;
                    this->staticFlags = (this->staticFlags & ~(MAP_STATIC_FLAGS::MAP_STATIC_FLAG_SHADOWED | MAP_STATIC_FLAGS::MAP_STATIC_FLAG_IN_LIQUID)) | MAP_STATIC_FLAGS::MAP_STATIC_FLAG_IN_LIQUID;

                    if (this->liquidHeight <= this->bbox.t.z) {
                        this->staticFlags |= MAP_STATIC_FLAGS::MAP_STATIC_FLAG_LIQUID_SURFACE_CLIP;
                    } else {
                        this->staticFlags &= ~MAP_STATIC_FLAGS::MAP_STATIC_FLAG_LIQUID_SURFACE_CLIP;
                    }
                }

                break;
            }

            CMapObjDefGroup* defGroup = static_cast<CMapObjDefGroup*>(parent);
            CMapObjDef* mapObjDef = static_cast<CMapObjDef*>(defGroup->m_parentLinkList.Head()->ref);
            CMapObjGroup* group = mapObjDef->mapObj->GetGroup(defGroup->groupNum, 0);

            if (!group) {
                this->staticFlags &= ~MAP_STATIC_FLAGS::MAP_STATIC_FLAG_LIQUID_QUERY_CACHED;
                continue;
            }

            C3Vector localPos = C3Vector(this->position.x, this->position.y, this->bbox.b.z) * mapObjDef->invMat;
            int32_t liquidType;
            float level;

            if (group->QueryLiquid(localPos, &liquidType, &level)) {
                this->staticFlags |= MAP_STATIC_FLAGS::MAP_STATIC_FLAG_IN_LIQUID;
                C3Vector surface = C3Vector(localPos.x, localPos.y, level) * mapObjDef->mat;
                this->liquidHeight = surface.z;

                if (this->liquidHeight <= this->bbox.t.z) {
                    this->staticFlags |= MAP_STATIC_FLAGS::MAP_STATIC_FLAG_LIQUID_SURFACE_CLIP;
                } else {
                    this->staticFlags &= ~MAP_STATIC_FLAGS::MAP_STATIC_FLAG_LIQUID_SURFACE_CLIP;
                }

                this->staticFlags |= MAP_STATIC_FLAGS::MAP_STATIC_FLAG_LIQUID_QUERY_CACHED;
                break;
            }
        }
    }

    this->CMapStaticEntity::SelectUnderwater(lighting);
}

// VERIFY: 5d30506f manual
// OFFSET: 0x007C3020
void CMapDoodadDef::Purge(CMapDoodadDef* doodadDef) {
    if (doodadDef->m_refCount) {
        return;
    }

    if (doodadDef->model) {
        doodadDef->model->SetSequenceCallback(nullptr, 0);
        doodadDef->model->SetEventCallback(nullptr, 0);
        doodadDef->model->m_lightingCallback = nullptr;
        doodadDef->model->m_lightingArg = nullptr;
        doodadDef->model->Release();
        doodadDef->model = nullptr;
    }

    doodadDef->doodadDefLink.Unlink();
    CMap::FreeDoodadDef(doodadDef);
}

// VERIFY: 9bd1ba20 manual
// OFFSET: 0x007BDA70
void CMapDoodadDef::CreateModel(const char* fileName, CMapDoodadDef* doodadDef, BOOL waitForLoad, BOOL initializeOnDemand) {
    CM2Model* model = World::s_m2Scene->CreateModel(fileName, initializeOnDemand ? CM2Model::INSTANCE_INITIALIZE_ON_DEMAND : 0);
    doodadDef->model = model;

    if (!model) {
        return;
    }

    model->SetWorldTransform(doodadDef->mat);
    doodadDef->model->SetEventCallback(CMapStaticEntity::ModelEventCallback, reinterpret_cast<uintptr_t>(doodadDef));
    doodadDef->model->m_lightingCallback = CMapStaticEntity::ModelLightingCallback;
    doodadDef->model->m_lightingArg = doodadDef;
    doodadDef->model->SetBoneSequence(M2_KEY_BONE_NONE, ANIM_STAND, M2_RANDOM_VARIATION, 0, 1.0f, 1, 1);

    if (waitForLoad) {
        doodadDef->model->IsLoaded(1, 0);
    }
}

// VERIFY: 5cc39abd manual
// OFFSET: 0x007C1380
void CMapDoodadDef::Update(const C44Matrix& matrix) {
    if (!this->model) {
        return;
    }

    this->flags = static_cast<MapObjFlag>(this->flags | MAPOBJ_FLAG_UNPLACED);
    this->position.x = this->lMat.d0;
    this->position.y = this->lMat.d1;
    this->position.z = this->lMat.d2;
    this->position *= matrix;
    this->mat = this->lMat * matrix;
    CAaBox box;
    box.b = C3Vector(0.0f, 0.0f, 0.0f);
    box.t = C3Vector(0.0f, 0.0f, 0.0f);
    CAaBox collisionBox;
    collisionBox.b = C3Vector(0.0f, 0.0f, 0.0f);
    collisionBox.t = C3Vector(0.0f, 0.0f, 0.0f);
    CAaSphere sphere;
    sphere.c = C3Vector(0.0f, 0.0f, 0.0f);
    sphere.r = 0.0f;

    if (this->model->IsLoaded(0, 0)) {
        box = this->model->GetBoundingBox();
        CM2Model* model = this->model;

        if (!(model->m_shared->m_flags & CM2Shared::SHARED_FLAGS::FLAG_MODEL_LOADED)) {
            model->WaitForLoad(nullptr);
        }

        collisionBox = model->m_shared->m_data->collisionBounds.m_extent;
        sphere = this->model->GetBoundingSphere();
    } else {
        collisionBox = this->model->m_shared->m_boundingBox;
    }

    this->sphere.c = sphere.c * this->mat;
    this->sphere.r = this->scale * sphere.r;
    CWorldMath::TransformAABox(this->mat, box, this->bbox);
    CWorldMath::TransformAABox(this->mat, collisionBox, this->collideExt);
    CM2Model* model = this->model;
    model->SetWorldTransform(this->mat);
    SI2::Set3DPosition(&this->soundKitObject, &this->position);
}

// VERIFY: 33a4955f manual
// OFFSET: 0x007C1C40
bool CMapDoodadDef::QueryInteriorLighting(CMapObjDef* mapObjDef, int32_t groupNum, uint16_t* faceIndex, C3Vector* pos) {
    CImVector color;
    *reinterpret_cast<uint32_t*>(&color) = 0;
    uint8_t flag;
    bool result;

    if (faceIndex) {
        C3Vector local = *pos * mapObjDef->invMat;
        result = mapObjDef->mapObj->QueryLighting(groupNum, local, *faceIndex, &color, &flag);
    } else {
        C3Vector top(this->position.x, this->position.y, this->position.z + 1.5f);
        C3Vector start = top * mapObjDef->invMat;
        C3Vector bottom(this->position.x, this->position.y, this->position.z - 1760.0f);
        C3Vector end = bottom * mapObjDef->invMat;
        C3Segment seg;
        seg.start = start;
        seg.end = end;
        result = mapObjDef->mapObj->QueryLighting(groupNum, seg, &color, &flag);
    }

    if (!result) {
        return result;
    }

    CImVector limit;
    *reinterpret_cast<uint32_t*>(&limit) = MIN_INTERIOR_DIRCOLOR;
    this->AdjustLightmap(&color, &this->m2DiffuseColor, limit, &this->m2AmbientColor, MAX_AMBIENT);

    if (!flag) {
        this->staticFlags &= ~MAP_STATIC_FLAGS::MAP_STATIC_FLAG_BLEND_OUTDOOR_LIGHT;
        return result;
    }

    DayNight::DNInfo* info = DayNight::GetInfo();
    uint8_t alpha = color.a;

    if (alpha) {
        this->m2DiffuseColor.InterpColor(alpha, &info->light1.diffuse);
        this->m2AmbientColor.InterpColor(alpha, &info->light1.ambient);
    }

    this->staticFlags |= MAP_STATIC_FLAGS::MAP_STATIC_FLAG_BLEND_OUTDOOR_LIGHT;
    this->m2DiffuseColor.a = color.a;
    return result;
}

// VERIFY: aa96dd41 manual
// OFFSET: [0x007C2350, 0x007C2E40]
CMapDoodadDef::~CMapDoodadDef() {
}
