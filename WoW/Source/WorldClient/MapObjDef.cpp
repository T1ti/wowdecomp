#include "MapObjDef.h"
#include "Engine/Source/Storm/H/storm.h"
#include "WoW/Source/LiquidSystem/Liquid.h"
#include "WoW/Source/WorldClient/Map.h"
#include "WoW/Source/WorldClient/MapLight.h"
#include "WoW/Source/WorldClient/World.h"
#include "WoW/Source/WorldClient/CWorldMath.h"
#include "WoW/Source/WorldClient/DayNight__DNInfo.h"
#include "WoW/Source/WorldClient/MapObj.h"
#include "WoW/Source/WorldClient/MapObjGroup.h"
#include "WoW/Source/WorldClient/Types.h"
#include "WoW/Source/WorldClient/MapDoodadDef.h"
#include "Engine/Source/BlizzardCore/SFile2-Core.h"
#include "Engine/Source/Model2/M2Model.h"
#include "WoW/Source/WorldClient/MapLoad.h"
#include "Engine/Source/Services/ParticleSystem2.h"

// VERIFY: 18be6c93 auto
// OFFSET: 0x007B3990
bool CMapObjDef::TestAABox(C3Vector& start, C3Vector& end) {
    return CWorldMath::VectorIntersectAABox2(this->bbox, start, end);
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

// VERIFY: 14be0e9a manual
// OFFSET: 0x007B66E0
void CMapObjDef::UpdatePos(CMapObjDef* mapObjDef, const C3Vector* position, float facing, float pitch, float roll) {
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
        static_cast<CMapObjDefGroup*>(link->owner)->SetSequenceFinishedCallback(callback, param, doodadSet);
    }
}

// VERIFY: a5601f23 manual
// OFFSET: 0x007B67B0
void CMapObjDef::UpdateMatrix(CMapObjDef* mapObjDef, const C44Matrix& matrix) {
    mapObjDef->position.x = matrix.d0;
    mapObjDef->position.y = matrix.d1;
    mapObjDef->position.z = matrix.d2;
    mapObjDef->mat = matrix;
    mapObjDef->invMat = matrix.AffineInverse();
    CMapObjDef::UpdateMoved(mapObjDef);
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
        static_cast<CMapObjDefGroup*>(link->owner)->SetEventCallback(callback, param, doodadSet);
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
            if (!static_cast<CMapObjDefGroup*>(link->owner)->IsAllLoaded()) {
                return false;
            }
        }

        this->flags = static_cast<MapObjFlag>(this->flags | MAPOBJ_FLAG_ALL_LOADED);
    }

    return true;
}

// VERIFY: 18569df0 manual
// OFFSET: 0x007B40F0
void CMapObjDefGroup::Update(const C44Matrix& matrix) {
    this->flags = static_cast<MapObjFlag>(this->flags | MAPOBJ_FLAG_UNPLACED);

    for (CMapBaseObjLink* link = this->doodadDefLinkList.Head(); link; link = this->doodadDefLinkList.Next(link)) {
        static_cast<CMapDoodadDef*>(link->owner)->Update(matrix);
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
        static_cast<CMapObjDefGroup*>(link->owner)->SetSequence(sequence, unknown3, doodadSet);
    }
}

// VERIFY: c20df2dc manual
// OFFSET: 0x007B64F0
void CMapObjDef::UpdateMoved(CMapObjDef* mapObjDef) {
    mapObjDef->flags = static_cast<MapObjFlag>(mapObjDef->flags | MAPOBJ_FLAG_NO_DEPTH_SORT);
    CMapObj* owner = mapObjDef->mapObj;

    if (!owner->isGroupLoaded) {
        mapObjDef->sphere.r = 0.0f;
        mapObjDef->sphere.c = mapObjDef->position;
        mapObjDef->bbox.t = mapObjDef->position;
        mapObjDef->bbox.b = mapObjDef->position;
        return;
    }

    CAaBox box;
    box.b = C3Vector(0.0f, 0.0f, 0.0f);
    box.t = C3Vector(0.0f, 0.0f, 0.0f);
    owner->GetBounds(mapObjDef->sphere);
    mapObjDef->sphere.c *= mapObjDef->mat;
    owner->GetBounds(&box);
    CWorldMath::TransformAABox(mapObjDef->mat, box, mapObjDef->bbox);

    for (CMapBaseObjLink* link = mapObjDef->groupLinkList.Head(); link; link = mapObjDef->groupLinkList.Next(link)) {
        CMapObjDefGroup* defGroup = static_cast<CMapObjDefGroup*>(link->owner);
        CMapObjGroup* group = owner->GetGroup(defGroup->groupNum, 0);

        if (group) {
            for (int32_t i = 0; i < group->lightRefListCount; i++) {
                uint16_t lightIndex = group->lightRefList[i];
                CMapLight* light = mapObjDef->lightsArray.m_data[lightIndex];

                if (light) {
                    light->light.SetPosition(owner->lightList[lightIndex].position * mapObjDef->mat);

                    if (!(defGroup->flags & MAPOBJ_FLAG_INTERIOR)) {
                        CMap::UpdateLight(light);
                    }
                }
            }
        }

        CAaBox groupBox;
        groupBox.b = C3Vector(0.0f, 0.0f, 0.0f);
        groupBox.t = C3Vector(0.0f, 0.0f, 0.0f);
        owner->GetGroupBounds(&defGroup->sphere, defGroup->groupNum);
        defGroup->sphere.c *= mapObjDef->mat;
        owner->GetGroupBounds(&groupBox, defGroup->groupNum);
        CWorldMath::TransformAABox(mapObjDef->mat, groupBox, defGroup->aaBox);
        defGroup->Update(mapObjDef->mat);
    }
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

// VERIFY: 3c60fcab manual
// OFFSET: [0x007B3BE0, 0x007B3F00]
CMapObjDefGroup::~CMapObjDefGroup() {
    STORM_ASSERT(entityLinkList.Head() == nullptr); // 12213: "entityLinkList.Head() == __null"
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
    if (!this->mapObj->IsAllDrawable()) {
        return false;
    }

    for (CMapBaseObjLink* link = this->groupLinkList.Head(); link; link = this->groupLinkList.Next(link)) {
        if (!static_cast<CMapObjDefGroup*>(link->owner)->IsAllLoaded()) {
            return false;
        }
    }

    return true;
}
