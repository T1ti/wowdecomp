#include "WoW/Source/WorldClient/MapDoodadDef.h"
#include "Engine/Source/Model2/M2Data.h"
#include "Engine/Source/Model2/M2Light.h"
#include "Engine/Source/Model2/M2Model.h"
#include "Engine/Source/Model2/M2Shared.h"
#include "WoW/Source/WorldClient/CMapBaseObjLink.h"
#include "WoW/Source/WorldClient/DayNight__DNInfo.h"
#include "WoW/Source/WorldClient/CMap.h"
#include "WoW/Source/WorldClient/CMapChunk.h"
#include "WoW/Source/WorldClient/CMapObj.h"
#include "WoW/Source/WorldClient/MapObjDef.h"
#include "WoW/Source/WorldClient/Types.h"
#include "WoW/Source/WorldClient/World.h"
#include "Engine/Source/Model2/M2Scene.h"
#include "WoW/Source/WorldClient/WorldConstants.h"
#include "Engine/Source/ShaderEffect/ShadowCache.h"
#include "Engine/Source/Base/Handle.h"
#include "Engine/Source/Gx/CGxDevice/CGxDevice.h"
#include "Engine/Source/Gxu/GxuLight.h"
#include "Engine/Source/Services/AsyncFile.h"
#include "Engine/Source/Storm/H/stpl.h"
#include "WoW/Source/LiquidSystem/Liquid.h"
#include "WoW/Source/WorldClient/CChunkLiquid.h"
#include "WoW/Source/WorldClient/DetailDoodad.h"
#include "WoW/Source/WorldClient/FVBBList.h"
#include "WoW/Source/WorldClient/CMapArea.h"
#include "WoW/Source/WorldClient/MapLoad.h"
#include "WoW/Source/WorldClient/MapLowDetail.h"
#include "WoW/Source/WorldClient/MapRenderChunk.h"
#include "WoW/Source/WorldClient/WorldEditHooks.h"
#include "Engine/Source/ConsoleBase/ConsoleVar.h"
#include "Engine/Source/Base/CDataAllocator.h"
#include "WoW/Source/SoundInterface/SoundInterface2.h"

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

// VERIFY: 04f6c26e manual
// OFFSET: 0x007C3150
void CMap::PurgeMapObjDefGroup(CMapObjDefGroup* mapObjDefGroup) {
    for (CMapBaseObjLink* link = mapObjDefGroup->doodadDefLinkList.Head(); link;) {
        CMapBaseObjLink* next = mapObjDefGroup->doodadDefLinkList.Next(link);
        CMapDoodadDef* doodadDef = static_cast<CMapDoodadDef*>(link->owner);
        CMap::FreeBaseObjLink(link);

        if (!(doodadDef->flags & MAPOBJ_FLAG_IN_MAPOBJ)) {
            CMapDoodadDef::Purge(doodadDef);
        }

        link = next;
    }

    for (CMapBaseObjLink* link = mapObjDefGroup->entityLinkList.Head(); link;) {
        CMapBaseObjLink* next = mapObjDefGroup->entityLinkList.Next(link);
        CMap::FreeBaseObjLink(link);
        link = next;
    }

    for (CMapBaseObjLink* link = mapObjDefGroup->lightLinkList.Head(); link;) {
        CMapBaseObjLink* next = mapObjDefGroup->lightLinkList.Next(link);
        CMap::FreeBaseObjLink(link);
        link = next;
    }

    for (CMapBaseObjLink* link = mapObjDefGroup->unkLinkList.Head(); link;) {
        CMapBaseObjLink* next = mapObjDefGroup->unkLinkList.Next(link);
        CMap::FreeBaseObjLink(link);
        link = next;
    }

    CMap::FreeMapObjDefGroup(mapObjDefGroup);
}

// VERIFY: e0cd9ea4 manual
// OFFSET: 0x007C3250
void CMap::PurgeMapObjDef(CMapObjDef* mapObjDef) {
    if (mapObjDef->m_refCount) {
        return;
    }

    for (CMapBaseObjLink* link = mapObjDef->groupLinkList.Head(); link;) {
        CMapBaseObjLink* next = mapObjDef->groupLinkList.Next(link);
        CMapObjDefGroup* mapObjDefGroup = static_cast<CMapObjDefGroup*>(link->owner);
        CMap::FreeBaseObjLink(link);
        CMap::PurgeMapObjDefGroup(mapObjDefGroup);
        link = next;
    }

    if (mapObjDef->defGroups.m_count == 0xFFFFFFFF) {
        mapObjDef->defGroups.m_dynamic.m_count = 0;
    } else {
        mapObjDef->defGroups.m_count = 0;
    }

    for (uint32_t i = 0; i < mapObjDef->lightsArray.m_count; i++) {
        if (mapObjDef->lightsArray.m_data[i]) {
            CMap::DestroyLight(mapObjDef->lightsArray.m_data[i]);
        }
    }

    mapObjDef->lightsArray.m_count = 0;
    CMapObj::Delete(mapObjDef->mapObj);
    mapObjDef->mapObj = nullptr;
    CMap::FreeMapObjDef(mapObjDef);

    DayNight::DNInfo* info = DayNight::GetInfo();

    if (info->interiorMapObjDef == mapObjDef) {
        info->interiorMapObjDef = nullptr;
        info->interiorFogBlend = 0.0f;
        info->interiorGroups.m_count = 0;
    }
}

// VERIFY: d0968beb manual
// OFFSET: 0x007C3370
void CMapChunk::Purge() {
    if (this->m_renderChunk) {
        CMap::FreeRenderChunk(this->m_renderChunk);
        this->m_renderChunk = nullptr;
    }

    if (this->detailDoodadInst) {
        CDetailDoodad::FreeInst(this->detailDoodadInst);
        this->detailDoodadInst = nullptr;
    }

    CChunkLiquid* liquid = this->liquidsList.Head();

    while (liquid) {
        CChunkLiquid* next = this->liquidsList.Next(liquid);
        liquid->chunkLink.Unlink();
        liquid->Purge();
        CMap::FreeChunkLiquid(liquid);
        liquid = next;
    }

    this->sortListLink.Unlink();

    for (CMapBaseObjLink* link = this->doodadDefLinkList.Head(); link;) {
        CMapBaseObjLink* next = this->doodadDefLinkList.Next(link);
        CMapDoodadDef* doodadDef = static_cast<CMapDoodadDef*>(link->owner);
        CMap::FreeBaseObjLink(link);

        if (!(doodadDef->flags & MAPOBJ_FLAG_IN_MAPOBJ)) {
            CMapDoodadDef::Purge(doodadDef);
        }

        link = next;
    }

    for (CMapBaseObjLink* link = this->mapObjDefLinkList.Head(); link;) {
        CMapBaseObjLink* next = this->mapObjDefLinkList.Next(link);
        CMapObjDef* mapObjDef = static_cast<CMapObjDef*>(link->owner);
        CMap::FreeBaseObjLink(link);
        CMap::PurgeMapObjDef(mapObjDef);
        link = next;
    }

    for (CMapBaseObjLink* link = this->m_parentLinkList.Head(); link;) {
        CMapBaseObjLink* next = this->m_parentLinkList.Next(link);
        CMap::FreeBaseObjLink(link);
        link = next;
    }

    for (CMapBaseObjLink* link = this->entityLinkList.Head(); link;) {
        CMapBaseObjLink* next = this->entityLinkList.Next(link);
        CMap::FreeBaseObjLink(link);
        link = next;
    }

    for (CMapBaseObjLink* link = this->lightLinkList.Head(); link;) {
        CMapBaseObjLink* next = this->lightLinkList.Next(link);
        CMap::FreeBaseObjLink(link);
        link = next;
    }

    for (SI2SoundHandle* sound = this->soundHandleList.Head(); sound;) {
        SI2::StopAdvancedSound(sound->m_advancedId);
        sound = this->soundHandleList.DeleteNode(sound);
    }
}

// VERIFY: ed92c35f auto
// OFFSET: 0x007C35D0
void CMapArea::PurgeChunk(CMapChunk* chunk) {
    chunk->Purge();
    CMap::FreeChunk(chunk);
}

// VERIFY: 3489b6fa manual
// OFFSET: 0x007C35F0
void CMapArea::Purge() {
    if (this->asyncObject) {
        if (!AsyncFile::Cancel(this->asyncObject, CMapArea::FreeAsyncObject)) {
            this->rawAreaData = nullptr;
        }

        this->asyncObject = nullptr;
        this->adtFile = nullptr;
    }

    for (CMapBaseObjLink* link = this->chunkLinkList.Head(); link;) {
        CMapChunk* chunk = static_cast<CMapChunk*>(link->owner);
        CMapBaseObjLink* next = this->chunkLinkList.Next(link);
        this->chunkTable[MAP_CHUNKS_PER_AREA_AXIS * chunk->aIndex.y + chunk->aIndex.x] = nullptr;
        this->chunkInfo[MAP_CHUNKS_PER_AREA_AXIS * chunk->aIndex.y + chunk->aIndex.x].flags = 0;
        CMap::FreeBaseObjLink(link);
        chunk->Purge();
        CMap::FreeChunk(chunk);
        link = next;
    }

    for (uint32_t i = 0; i < this->m_textures.m_count; i++) {
        if (this->m_textures.m_data[i].m_texture) {
            HandleClose(reinterpret_cast<HOBJECT>(this->m_textures.m_data[i].m_texture));
        }
    }

    this->m_textures.m_count = 0;

    for (CMapBaseObjLink* link = this->m_parentLinkList.Head(); link;) {
        CMapBaseObjLink* next = this->m_parentLinkList.Next(link);
        CMap::FreeBaseObjLink(link);
        link = next;
    }
}

// VERIFY: ad81d8da auto
// OFFSET: 0x007C3700
void CMap::PurgeArea(CMapArea* area) {
    CMap::RemoveAreaFromTable(area);
    area->Purge();
    CMap::FreeArea(area);
}

// VERIFY: e2dae8ec manual
// OFFSET: 0x007C3730
void CMap::PurgeMaps() {
    CMapBaseObjLink* link = CMap::areaLinkList.Head();

    while (link) {
        CMapBaseObjLink* next = CMap::areaLinkList.Next(link);
        CMapArea* area = static_cast<CMapArea*>(link->owner);
        CMap::FreeBaseObjLink(link);
        CMap::RemoveAreaFromTable(area);
        area->Purge();
        CMap::FreeArea(area);
        link = next;
    }

    for (uint32_t i = 0; i < 4096; i++) {
        if (CMap::areaMedArray[i]) {
            CMap::FreeAreaMed(CMap::areaMedArray[i]);
            CMap::areaMedArray[i] = nullptr;
        }
    }

    CMap::s_lowDetail.Purge();
}
