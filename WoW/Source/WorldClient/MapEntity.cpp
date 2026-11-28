#include "MapEntity.h"
#include "WoW/Source/WorldClient/WorldLightingConstants.h"
#include "Engine/Source/Tempest/C3Segment.h"
#include "WoW/Source/DB/DBClient/DBClient.h"
#include "WoW/Source/DB/Rec/AreaTableRec.h"
#include "WoW/Source/DB/Rec/WMOAreaTableRec.h"
#include "WoW/Source/WorldClient/MapLight.h"
#include "WoW/Source/WorldClient/Map.h"
#include "WoW/Source/WorldClient/World.h"
#include "WoW/Source/WorldClient/DayNight__DNInfo.h"
#include "WoW/Source/WorldClient/FrameTime.h"
#include <cmath>
#include <cstring>
#include <typeinfo>
#include "WoW/Source/WorldClient/MapObj.h"
#include "WoW/Source/WorldClient/MapObjDef.h"
#include "WoW/Source/WorldClient/MapObjGroup.h"
#include "WoW/Source/Ui/MinimapFrame.h"
#include "WoW/Source/WorldClient/CWorldMath.h"

static const float dirLightScaleRate = 3.3333333f;

// STATIC: 0x00ADEEBC
float CMapStaticEntity::s_characterAmbient = 1.0f;

// STATIC: 0x00AEEDF0
C3Vector CMapStaticEntity::s_interiorSunDir = C3Vector(-0.30822f, -0.30822f, -0.9f);

// VERIFY: 4c01a51b manual
// OFFSET: 0x007A0B50
CMapStaticEntity::CMapStaticEntity() {
    this->sphere.c = C3Vector(0.0f, 0.0f, 0.0f);
    this->sphere.r = 0.0f;
    this->scale = 0.0f;
    this->staticFlags &= ~MAP_STATIC_FLAGS::MAP_STATIC_FLAG_CONSTRUCTOR_CLEAR_MASK;
    this->distanceToCamera = 0.0f;
    this->liquidHeight = 0.0f;
    this->model = nullptr;
    this->diffuseLightScale = 0.0f;
    this->queryTag = 0;
    this->shadowStamps[0] = 0;
    this->shadowStamps[1] = 0;
    this->shadowStamps[2] = 0;
    this->unused_002B = 0;
    this->fadeLevel = 0;
    this->visCenter = C3Vector(0.0f, 0.0f, 0.0f);
    this->culled = CULL_UNTESTED;
}

// VERIFY: 67998dc9 manual
// OFFSET: 0x007A0CD0
void SMOFog::Fogs::Blend(const Fogs& fogs, float t) {
    for (int32_t i = 0; i < NUM_FOGS; i++) {
        this->fog[i].end = (fogs.fog[i].end - this->fog[i].end) * t + this->fog[i].end;
        this->fog[i].startScalar = t * (fogs.fog[i].startScalar - this->fog[i].startScalar) + this->fog[i].startScalar;
        this->fog[i].color = DayNight::InterpColor(this->fog[i].color, fogs.fog[i].color, t);
    }
}

// VERIFY: a41b0f80 manual
// OFFSET: 0x007A0ED0
FogQueue::FogQueue(const uint32_t* params) : CPriorityQ<FogQ>(params) {
}

// VERIFY: 307e1c8c manual
// OFFSET: 0x007A0F50
void FogQueue::Push(float distance, uint32_t fogIndex) {
    this->Grow();
    uint32_t index = this->Used() - 1;

    if (this->Used() != 1 && index != 1) {
        uint32_t parent;

        do {
            parent = index >> 1;

            if (distance < (*this)[parent].distance) {
                break;
            }

            (*this)[index] = (*this)[parent];
            index >>= 1;
        } while (parent > 1);
    }
    (*this)[index].distance = distance;
    (*this)[index].fogIndex = fogIndex;
}

// VERIFY: eeb1ad46 manual
// OFFSET: 0x007A0FE0
CMapEntity::CMapEntity() {
    this->unused_00A8 = C3Vector(0.0f, 0.0f, 0.0f);
    this->m_func = nullptr;
    this->funcParam = nullptr;
    this->funcParam64 = 0;
    this->funcParam32 = 0;
    this->unused_00B4 = 0;
    this->groundType = 0;
    this->liquidType = 0;
    this->unused_00BE = 0;
    this->splitBodyBone = 0xFFFFFFFF;
    this->targetAmbientColor.b = 0xFF;
    this->targetAmbientColor.g = 0x00;
    this->targetAmbientColor.r = 0x00;
    this->targetAmbientColor.a = 0x00;
    this->targetDiffuseLightScale = 0.0f;
    this->AddType(CMapBaseObj::Type_Entity);
}

// VERIFY: 515c7062 manual
// OFFSET: 0x007A1150
int32_t CMapEntity::QueryCameraFog(SMOFog* fog, CMapObjDef** mapObjDef, uint8_t* found, TSGrowableArray<uint32_t>** groups, float* distance) {
    if (!CWorldScene::s_viewerMapObjDef) {
        return 0;
    }

    CMapObj* owner = CWorldScene::s_viewerMapObjDef->mapObj;

    if (!owner || owner->fogCount == 1) {
        return 0;
    }

    C3Vector localPos = CWorldScene::s_activeWorldView * CWorldScene::s_viewerMapObjDef->invMat;
    *found = 0;

    for (uint32_t i = 0; i < CWorldScene::s_viewerMapObjGroups.m_count; i++) {
        CMapObjGroup* group = owner->GetGroup(CWorldScene::s_viewerMapObjGroups.m_data[i], 0);

        if (group && !(group->flags & CMapObjGroup::MOGP_FLAGS::F_EXTERIOR_CLASSIFICATION_MASK)) {
            *found = 1;
            float portalDistance = owner->DistFromClosestExtPortal(group, localPos, 1);

            if (portalDistance < *distance) {
                *distance = portalDistance;
            }
        }
    }

    if (*found) {
        *mapObjDef = CWorldScene::s_viewerMapObjDef;
        *groups = &CWorldScene::s_viewerMapObjGroups;
    } else {
        *distance = 0.0f;
    }

    *fog = owner->GetFog(0);

    uint32_t params[2] = { 32, 32 };
    static FogQueue s_fogQueue(params);

    CMapObjGroup* group = owner->GetGroup(CWorldScene::s_viewerMapObjGroups.m_data[0], 0);

    if (group) {
        for (uint32_t i = 0; i < 4; i++) {
            uint8_t fogIndex = group->fogs[i];

            if (!fogIndex) {
                continue;
            }

            const SMOFog& groupFog = owner->GetFog(fogIndex);
            float dx = groupFog.position.x - localPos.x;
            float dy = groupFog.position.y - localPos.y;
            float dz = groupFog.position.z - localPos.z;
            float fogDistance = sqrt(dx * dx + dy * dy + dz * dz);

            if (fogDistance < groupFog.largerRadius && !(groupFog.flags & SMOFog::F_IEBLEND)) {
                s_fogQueue.Push(fogDistance, fogIndex);
            }
        }
    }

    while (!s_fogQueue.Empty()) {
        FogQ entry = s_fogQueue.Pop();
        const SMOFog& groupFog = owner->GetFog(entry.fogIndex);
        float clamped = entry.distance;

        if (clamped < 0.0f) {
            clamped = 0.0f;
        } else if (groupFog.largerRadius <= clamped) {
            clamped = groupFog.largerRadius;
        }

        float weight;

        if (clamped >= groupFog.smallerRadius) {
            weight = 1.0f - (clamped - groupFog.smallerRadius) / (groupFog.largerRadius - groupFog.smallerRadius);
        } else {
            weight = 1.0f;
        }

        fog->fogs.Blend(groupFog.fogs, weight);

        if (s_fogQueue.Used() == 1) {
            fog->flags = groupFog.flags;
        }
    }

    return 1;
}

// VERIFY: 3d0d7fa9 manual
// OFFSET: 0x007C1730
void CMapStaticEntity::SelectLights(CM2Lighting* lighting) {
    if (CWorld::farFog > this->distanceToCamera) {
        if (this->flags & MAPOBJ_FLAG_UNPLACED) {
            this->flags = static_cast<MapObjFlag>(this->flags & ~MAPOBJ_FLAG_UNPLACED);
        }

        C3Vector diffuse = { 0.0f, 0.0f, 0.0f };
        C3Vector dir = { 0.0f, 0.0f, 0.0f };
        C3Vector ambient = { 0.0f, 0.0f, 0.0f };

        if (this->flags & MAPOBJ_FLAG_EXTERIOR) {
            CM2Light* light = &CMap::s_mapLight->light;

            diffuse.x = light->m_dirColor.x * this->diffuseLightScale;
            diffuse.y = light->m_dirColor.y * this->diffuseLightScale;
            diffuse.z = light->m_dirColor.z * this->diffuseLightScale;

            dir = light->m_dir;

            ambient = C3Vector(this->m2AmbientColor);
        } else {
            diffuse = C3Vector(this->m2DiffuseColor);
            diffuse.x *= this->diffuseLightScale;
            diffuse.y *= this->diffuseLightScale;
            diffuse.z *= this->diffuseLightScale;

            ambient = C3Vector(this->m2AmbientColor);

            dir = CMapStaticEntity::s_interiorSunDir;

            if ((this->staticFlags & MAP_STATIC_FLAGS::MAP_STATIC_FLAG_BLEND_OUTDOOR_LIGHT) != 0) {
                DayNight::DNInfo* dayNight = DayNight::GetInfo();
                float blend = this->m2DiffuseColor.a / 255.0f;

                dir.x += (dayNight->light1.dir.x - dir.x) * blend;
                dir.y += (dayNight->light1.dir.y - dir.y) * blend;
                dir.z += (dayNight->light1.dir.z - dir.z) * blend;

                dir.Normalize();
            }
        }

        if ((this->staticFlags & MAP_STATIC_FLAGS::MAP_STATIC_FLAG_USE_CHARACTER_AMBIENT) != 0) {
            ambient.x *= CMapStaticEntity::s_characterAmbient;
            ambient.y *= CMapStaticEntity::s_characterAmbient;
            ambient.z *= CMapStaticEntity::s_characterAmbient;

            if (ambient.x >= 1.0f) {
                ambient.x = 1.0f;
            }

            if (ambient.y >= 1.0f) {
                ambient.y = 1.0f;
            }

            if (ambient.z >= 1.0f) {
                ambient.z = 1.0f;
            }
        }

        lighting->AddAmbient(ambient);
        lighting->AddDiffuse(diffuse, dir);
    }

    DayNight::DNInfo* dayNight = DayNight::GetInfo();

    if ((this->flags & MAPOBJ_FLAG_INT_FOG) != 0) {
        lighting->SetFog(C3Vector(dayNight->fogInterior.color), dayNight->fogInterior.start, dayNight->fogInterior.end, dayNight->fogInterior.density);
    } else {
        lighting->SetFog(C3Vector(dayNight->fog.color), dayNight->fog.start, dayNight->fog.end, dayNight->fog.density);
    }
}

// VERIFY: feea4d8f manual
// OFFSET: 0x0097E080
FogQ FogQueue::Pop() {
    FogQ top = (*this)[1];
    FogQ last = (*this)[this->Used() - 1];

    if (this->Used()) {
        this->Erase(this->Used() - 1, 1);
    }

    if (this->Used() < 2) {
        return top;
    }

    uint32_t limit = this->Used() - 1;
    uint32_t half = limit >> 1;
    uint32_t index = 1;

    if (half) {
        while (1) {
            uint32_t child = 2 * index;

            if (child < limit && (*this)[child].distance <= (*this)[child + 1].distance) {
                child++;
            }

            if (last.distance >= (*this)[child].distance) {
                break;
            }

            (*this)[index] = (*this)[child];
            index = child;

            if (child > half) {
                break;
            }
        }
    }

    (*this)[index] = last;

    return top;
}

// VERIFY: 5f34315e manual
// OFFSET: 0x007A1B10
void CMapEntity::QueryLiquidSounds(TSGrowableArray<World::LiquidQueryResult>& results, uint32_t* distance) {
    if (!(this->staticFlags & MAP_STATIC_FLAGS::MAP_STATIC_FLAG_INSIDE)) {
        return;
    }

    for (CMapBaseObjLink* link = this->m_parentLinkList.Head(); link; link = this->m_parentLinkList.Next(link)) {
        CMapBaseObj* ref = link->ref;

        if (!(ref->GetType() & CMapBaseObj::Type_MapObjDefGroup)) {
            continue;
        }

        CMapObjDefGroup* mapObjDefGroup = static_cast<CMapObjDefGroup*>(ref);
        CMapObjDef* mapObjDef = static_cast<CMapObjDef*>(ref->m_parentLinkList.Head()->ref);
        STORM_ASSERT(mapObjDef->GetType() & Type_MapObjDef);
        CMapObj* mapObj = mapObjDef->mapObj;
        STORM_ASSERT(mapObj);
        C3Vector position = this->position * mapObjDef->invMat;
        mapObj->QueryLiquidSounds(mapObjDefGroup->groupNum, mapObjDefGroup->groupNum, 0, distance, position, results);
    }
}

// VERIFY: 254daf94 manual
// OFFSET: 0x007A1E90
void CMapEntity::Tick() {
    int32_t step = static_cast<int32_t>((FrameTime::s_tickTimeSec + FrameTime::s_tickTimeSec) * 255.0f);

    if (step < 1) {
        step = 1;
    }

    int32_t r = this->m2AmbientColor.r;
    int32_t g = this->m2AmbientColor.g;
    int32_t b = this->m2AmbientColor.b;
    int32_t targetR = this->targetAmbientColor.r;
    int32_t targetG = this->targetAmbientColor.g;
    int32_t targetB = this->targetAmbientColor.b;
    BOOL changed = 0;

    if (targetR - r) {
        changed = 1;

        if (targetR - r <= 0) {
            r -= step;

            if (r < targetR) {
                r = targetR;
            }
        } else {
            r += step;

            if (r > targetR) {
                r = targetR;
            }
        }
    }

    if (targetG - g) {
        changed = 1;

        if (targetG - g <= 0) {
            g -= step;

            if (g < targetG) {
                g = targetG;
            }
        } else {
            g += step;

            if (g > targetG) {
                g = targetG;
            }
        }
    }

    if (targetB - b) {
        changed = 1;

        if (targetB - b <= 0) {
            b -= step;

            if (b < targetB) {
                b = targetB;
            }
        } else {
            b += step;

            if (b > targetB) {
                b = targetB;
            }
        }
    }

    this->m2AmbientColor.r = static_cast<uint8_t>(r);
    this->m2AmbientColor.g = static_cast<uint8_t>(g);
    this->m2AmbientColor.b = static_cast<uint8_t>(b);

    if (!(this->staticFlags & MAP_STATIC_FLAGS::MAP_STATIC_FLAG_INSIDE) && !changed) {
        CImVector ambient = DayNight::GetInfo()->light1.ambient;
        this->m2AmbientColor = ambient;
        this->targetAmbientColor = ambient;
    }

    float rate = FrameTime::s_tickTimeSec * dirLightScaleRate;
    float delta = this->diffuseLightScale - this->targetDiffuseLightScale;

    if (0.0f != delta) {
        if (delta >= 0.0f) {
            this->diffuseLightScale = this->diffuseLightScale - rate;

            if (this->diffuseLightScale < this->targetDiffuseLightScale) {
                this->diffuseLightScale = this->targetDiffuseLightScale;
            }
        } else {
            this->diffuseLightScale = rate + this->diffuseLightScale;

            if (this->diffuseLightScale > this->targetDiffuseLightScale) {
                this->diffuseLightScale = this->targetDiffuseLightScale;
            }
        }
    }

    if (this->diffuseLightScale > 1.0f) {
        this->diffuseLightScale = 1.0f;
    }

    if (!this->m_parentLinkList.Head()) {
        CMap::UpdateEntity(this);
    }
}

// VERIFY: 6acda3f1 manual
// OFFSET: 0x007A13E0
bool CMapStaticEntity::GetMapObjAndGroup(CMapObjDef*& mapObjDef, CMapObj*& mapObj, CMapObjDefGroup*& mapObjDefGroup, CMapObjGroup*& mapObjGroup, int32_t skipHidden) {
    for (CMapBaseObjLink* link = this->m_parentLinkList.Head(); link; link = this->m_parentLinkList.Next(link)) {
        CMapBaseObj* ref = link->ref;

        if (!(ref->GetType() & CMapBaseObj::Type_MapObjDefGroup)) {
            continue;
        }

        mapObjDefGroup = static_cast<CMapObjDefGroup*>(ref);
        mapObjDef = static_cast<CMapObjDef*>(ref->m_parentLinkList.Head()->ref);
        STORM_ASSERT(mapObjDef->GetType() & Type_MapObjDef);

        if (skipHidden && (mapObjDef->flags & MAPOBJ_FLAG_NO_DEPTH_SORT)) {
            continue;
        }

        mapObj = mapObjDef->mapObj;
        STORM_ASSERT(mapObj);
        mapObjGroup = mapObj->GetGroup(mapObjDefGroup->groupNum, 0);

        if (mapObjGroup) {
            return true;
        }
    }

    return false;
}

// VERIFY: d211d73c auto
// OFFSET: 0x007A1A30
bool CMapEntity::UpdateMapObjLiquid() {
    this->staticFlags &= ~MAP_STATIC_FLAGS::MAP_STATIC_FLAG_LIQUID_STATE_MASK;
    CMapObjDef* mapObjDef;
    CMapObj* mapObj;
    CMapObjDefGroup* mapObjDefGroup;
    CMapObjGroup* mapObjGroup;

    if (!this->GetMapObjAndGroup(mapObjDef, mapObj, mapObjDefGroup, mapObjGroup, 0)) {
        return false;
    }

    C3Vector local = C3Vector(this->position.x, this->position.y, this->bbox.b.z) * mapObjDef->invMat;
    int32_t lqWhich;
    float level;

    if (!mapObjGroup->QueryLiquid(local, &lqWhich, &level)) {
        return false;
    }

    this->staticFlags |= MAP_STATIC_FLAGS::MAP_STATIC_FLAG_IN_LIQUID;
    C3Vector world = C3Vector(local.x, local.y, level) * mapObjDef->mat;
    this->liquidHeight = world.z;

    if (world.z <= this->bbox.t.z) {
        this->staticFlags |= MAP_STATIC_FLAGS::MAP_STATIC_FLAG_LIQUID_SURFACE_CLIP;
    } else {
        this->staticFlags &= ~MAP_STATIC_FLAGS::MAP_STATIC_FLAG_LIQUID_SURFACE_CLIP;
    }

    STORM_ASSERT(static_cast<uint32_t>(lqWhich) < 65536); // 12213: "lqWhich < 65536"
    this->liquidType = static_cast<uint16_t>(lqWhich);
    return true;
}

// VERIFY: fb6c1e22 manual
// OFFSET: 0x007A0D60
bool CMapEntity::QueryInteriorLighting(CMapObjDef* mapObjDef, int32_t groupNum, uint16_t* faceIndex, C3Vector* pos) {
    CImVector color;
    *reinterpret_cast<uint32_t*>(&color) = 0;
    uint8_t flag;
    bool result;

    if (faceIndex) {
        C3Vector local = *pos * mapObjDef->invMat;
        result = mapObjDef->mapObj->QueryLighting(groupNum, local, *faceIndex, &color, &flag);
    } else {
        C3Vector local = this->position * mapObjDef->invMat;
        C3Segment seg;
        seg.start = C3Vector(local.x, local.y, local.z + 1.0f);
        seg.end = C3Vector(local.x, local.y, local.z - 12.0f);
        result = mapObjDef->mapObj->QueryLighting(groupNum, seg, &color, &flag);
    }

    if (!result) {
        return result;
    }

    CImVector limit;
    *reinterpret_cast<uint32_t*>(&limit) = MIN_INTERIOR_DIRCOLOR;
    this->AdjustLightmap(&color, &this->m2DiffuseColor, limit, &this->targetAmbientColor, MAX_AMBIENT);

    if (!flag) {
        this->staticFlags &= ~MAP_STATIC_FLAGS::MAP_STATIC_FLAG_BLEND_OUTDOOR_LIGHT;
        return result;
    }

    DayNight::DNInfo* info = DayNight::GetInfo();
    uint8_t alpha = color.a;

    if (alpha) {
        this->m2DiffuseColor.InterpColor(alpha, &info->light1.diffuse);
        this->targetAmbientColor.InterpColor(alpha, &info->light1.ambient);
    }

    this->staticFlags |= MAP_STATIC_FLAGS::MAP_STATIC_FLAG_BLEND_OUTDOOR_LIGHT;
    this->m2DiffuseColor.a = color.a;
    return result;
}

// VERIFY: 8dca5fb5 auto
// OFFSET: 0x007A1500
int32_t CMapEntity::QueryMapObjZoneName(const char** zoneName) {
    CMapObjDef* mapObjDef;
    CMapObj* mapObj;
    CMapObjDefGroup* mapObjDefGroup;
    CMapObjGroup* mapObjGroup;

    if (!this->GetMapObjAndGroup(mapObjDef, mapObj, mapObjDefGroup, mapObjGroup, 1)) {
        return 0;
    }

    *zoneName = "";
    WMOAreaTableRec* rec = GetWMOAreaRec(mapObjDef->mapObj->header->wmoID, mapObjDef->nameSet, -1);

    if (rec) {
        const char* name = rec->m_areaName;

        if (!*name) {
            int32_t areaId = rec->m_areaTableID;

            if (!areaId) {
                areaId = CMap::QueryAreaIdTerrain(&this->position);

                if (!areaId) {
                    return 1;
                }
            }

            AreaTableRec* area = g_areaTableDB.GetRecord(areaId);

            if (!area) {
                return 1;
            }

            name = area->m_areaName;
        }

        *zoneName = name;
    }

    return 1;
}

// VERIFY: 384f6f8b auto
// OFFSET: 0x007A15B0
int32_t CMapEntity::QueryMapObjSubzoneName(const char** subzoneName, int32_t* areaId) {
    CMapObjDef* mapObjDef;
    CMapObj* mapObj;
    CMapObjDefGroup* mapObjDefGroup;
    CMapObjGroup* mapObjGroup;

    if (!this->GetMapObjAndGroup(mapObjDef, mapObj, mapObjDefGroup, mapObjGroup, 1)) {
        return 0;
    }

    if (!mapObjDefGroup->subzoneName) {
        WMOAreaTableRec* rec = GetWMOAreaRec(mapObj->header->wmoID, mapObjDef->nameSet, mapObjGroup->wmoGroupId);
        mapObjDefGroup->subzoneName = rec ? rec->m_areaName : "";
    }

    *subzoneName = mapObjDefGroup->subzoneName;

    if (mapObjDefGroup->groupNum) {
        *areaId = mapObjDefGroup->groupNum;
    }

    return 1;
}

// VERIFY: feac96db manual
// OFFSET: 0x007A1640
bool CMapEntity::QueryMapObjAreaTable(WMOAreaTableRec** groupRec, WMOAreaTableRec** rootRec, int32_t* wmoGroupId) {
    for (CMapBaseObjLink* link = this->m_parentLinkList.Head(); link; link = this->m_parentLinkList.Next(link)) {
        CMapBaseObj* ref = link->ref;

        if (ref->GetType() & CMapBaseObj::Type_Chunk) {
            break;
        }

        CMapObjDefGroup* mapObjDefGroup = static_cast<CMapObjDefGroup*>(ref);
        CMapObjDef* mapObjDef = static_cast<CMapObjDef*>(ref->m_parentLinkList.Head()->ref);
        STORM_ASSERT(mapObjDef->GetType() & Type_MapObjDef);
        CMapObj* mapObj = mapObjDef->mapObj;
        STORM_ASSERT(mapObj);
        CMapObjGroup* group = mapObj->GetGroup(mapObjDefGroup->groupNum, 0);

        if (group && (!(group->flags & CMapObjGroup::MOGP_FLAGS::F_EXTERIOR) || !(mapObjDef->flags & MAPOBJ_FLAG_NO_DEPTH_SORT))) {
            *wmoGroupId = group->wmoGroupId;
            *groupRec = GetWMOAreaRec(mapObj->header->wmoID, mapObjDef->nameSet, group->wmoGroupId);
            WMOAreaTableRec* rec = GetWMOAreaRec(mapObj->header->wmoID, mapObjDef->nameSet, -1);
            *rootRec = rec;
            return *groupRec && rec;
        }
    }

    return false;
}

// VERIFY: 0b2f6b2e manual
// OFFSET: 0x007A18D0
bool CMapEntity::QueryMapObjIDs(int32_t* wmoId, int32_t* wmoHash, int32_t* groupNum) {
    for (CMapBaseObjLink* link = this->m_parentLinkList.Head(); link; link = this->m_parentLinkList.Next(link)) {
        CMapBaseObj* ref = link->ref;

        if (ref->GetType() & CMapBaseObj::Type_Chunk) {
            break;
        }

        CMapObjDefGroup* mapObjDefGroup = static_cast<CMapObjDefGroup*>(ref);
        CMapObjDef* mapObjDef = static_cast<CMapObjDef*>(ref->m_parentLinkList.Head()->ref);
        STORM_ASSERT(mapObjDef->GetType() & Type_MapObjDef);
        CMapObj* mapObj = mapObjDef->mapObj;
        STORM_ASSERT(mapObj);
        uint8_t groupFlags = static_cast<uint8_t>(mapObj->GetGroupFlags(mapObjDefGroup->groupNum));

        if (!(mapObjDef->flags & MAPOBJ_FLAG_NO_DEPTH_SORT) || !(groupFlags & CMapObjGroup::MOGP_FLAGS::F_EXTERIOR)) {
            *wmoId = mapObj->header->wmoID;
            *wmoHash = mapObjDef->mapObj->m_hashval;
            *groupNum = mapObjDefGroup->groupNum;
            return true;
        }
    }

    return false;
}

// VERIFY: 2b02ba04 manual
// OFFSET: 0x007A1480
int32_t CMapEntity::QueryInterior() {
    for (CMapBaseObjLink* link = this->m_parentLinkList.Head(); link; link = this->m_parentLinkList.Next(link)) {
        CMapBaseObj* ref = link->ref;

        if (ref->GetType() & CMapBaseObj::Type_Chunk) {
            break;
        }

        CMapObjDefGroup* mapObjDefGroup = static_cast<CMapObjDefGroup*>(ref);
        CMapObjDef* mapObjDef = static_cast<CMapObjDef*>(ref->m_parentLinkList.Head()->ref);
        STORM_ASSERT(mapObjDef->GetType() & Type_MapObjDef);
        CMapObj* mapObj = mapObjDef->mapObj;
        STORM_ASSERT(mapObj);
        CMapObjGroup* group = mapObj->GetGroup(mapObjDefGroup->groupNum, 0);

        if (group) {
            if (!(group->flags & CMapObjGroup::MOGP_FLAGS::F_EXTERIOR)) {
                return 1;
            }

            if (!(mapObjDef->flags & MAPOBJ_FLAG_NO_DEPTH_SORT)) {
                break;
            }
        }
    }

    return 0;
}

// VERIFY: 4d2de931 manual
// OFFSET: 0x007A1730
int32_t CMapEntity::QueryMapObjFileName(const char** fileName) {
    for (CMapBaseObjLink* link = this->m_parentLinkList.Head(); link; link = this->m_parentLinkList.Next(link)) {
        CMapBaseObj* ref = link->ref;

        if (ref->GetType() & CMapBaseObj::Type_Chunk) {
            *fileName = nullptr;
            return 0;
        }

        CMapObjDefGroup* mapObjDefGroup = static_cast<CMapObjDefGroup*>(ref);
        CMapObjDef* mapObjDef = static_cast<CMapObjDef*>(ref->m_parentLinkList.Head()->ref);
        STORM_ASSERT(mapObjDef->GetType() & Type_MapObjDef);
        CMapObj* mapObj = mapObjDef->mapObj;
        STORM_ASSERT(mapObj);
        CMapObjGroup* group = mapObj->GetGroup(mapObjDefGroup->groupNum, 0);

        if (group && (!(group->flags & CMapObjGroup::MOGP_FLAGS::F_EXTERIOR) || !(mapObjDef->flags & MAPOBJ_FLAG_NO_DEPTH_SORT))) {
            *fileName = mapObj->wmoName;
            return 1;
        }
    }

    return 0;
}

// VERIFY: c065df6f manual
// OFFSET: 0x007A17E0
bool CMapEntity::QueryMapObjMinimap(CAaBox* box, TSStackArray<MINIMAPQUADINFO>* quads, uint32_t maxQuads, int32_t inside, uint8_t indoorArea) {
    for (CMapBaseObjLink* link = this->m_parentLinkList.Head(); link; link = this->m_parentLinkList.Next(link)) {
        CMapBaseObj* ref = link->ref;

        if (ref->GetType() & CMapBaseObj::Type_Chunk) {
            return false;
        }

        CMapObjDefGroup* mapObjDefGroup = static_cast<CMapObjDefGroup*>(ref);
        CMapObjDef* mapObjDef = static_cast<CMapObjDef*>(ref->m_parentLinkList.Head()->ref);
        STORM_ASSERT(mapObjDef->GetType() & Type_MapObjDef);
        CMapObj* mapObj = mapObjDef->mapObj;
        STORM_ASSERT(mapObj);
        uint8_t groupFlags = static_cast<uint8_t>(mapObj->GetGroupFlags(mapObjDefGroup->groupNum));

        if (!(mapObjDef->flags & MAPOBJ_FLAG_NO_DEPTH_SORT) || !(groupFlags & CMapObjGroup::MOGP_FLAGS::F_EXTERIOR)) {
            if (!(groupFlags & CMapObjGroup::MOGP_FLAGS::F_EXTERIOR_CLASSIFICATION_MASK)) {
                indoorArea = 0;
            }

            CAaBox local;
            local.b = C3Vector(0.0f, 0.0f, 0.0f);
            local.t = C3Vector(0.0f, 0.0f, 0.0f);
            CWorldMath::TransformAABox(mapObjDef->invMat, *box, local);
            return mapObj->QueryMapObjMinimap(mapObjDefGroup->groupNum, &local, quads, maxQuads, inside, indoorArea);
        }
    }

    return false;
}

// VERIFY: b0f36f16 manual
// OFFSET: 0x007A1980
bool CMapEntity::QueryMapObjMatrix(C44Matrix* matrix, C44Matrix* invMatrix) {
    for (CMapBaseObjLink* link = this->m_parentLinkList.Head(); link; link = this->m_parentLinkList.Next(link)) {
        CMapBaseObj* ref = link->ref;

        if (ref->GetType() & CMapBaseObj::Type_Chunk) {
            return false;
        }

        CMapObjDefGroup* mapObjDefGroup = static_cast<CMapObjDefGroup*>(ref);
        CMapObjDef* mapObjDef = static_cast<CMapObjDef*>(ref->m_parentLinkList.Head()->ref);
        STORM_ASSERT(mapObjDef->GetType() & Type_MapObjDef);
        CMapObj* mapObj = mapObjDef->mapObj;
        STORM_ASSERT(mapObj);

        if (!(mapObjDef->flags & MAPOBJ_FLAG_NO_DEPTH_SORT)) {
            if (matrix) {
                *matrix = mapObjDef->mat;
            }

            if (invMatrix) {
                *invMatrix = mapObjDef->invMat;
            }

            return true;
        }

        CMapObjGroup* group = mapObj->GetGroup(mapObjDefGroup->groupNum, 0);

        if (group && !(group->flags & CMapObjGroup::MOGP_FLAGS::F_EXTERIOR)) {
            if (matrix) {
                *matrix = mapObjDef->mat;
            }

            if (invMatrix) {
                *invMatrix = mapObjDef->invMat;
            }

            return true;
        }
    }

    return false;
}

// VERIFY: 0284b305 manual
// OFFSET: [0x007A10A0, 0x007A1120]
CMapEntity::~CMapEntity() {
    STORM_ASSERT(refCount == 0);
}
