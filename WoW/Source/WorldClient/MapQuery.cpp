#include "WoW/Source/WorldClient/CMap.h"
#include "WoW/Common/MapDefs.h"
#include "Engine/Source/ShaderEffect/ShadowCache.h"
#include "Engine/Source/BlizzardCore/SFile2-Core.h"
#include "Engine/Source/Gxu/GxuLight.h"
#include "Engine/Source/Storm/H/stpl.h"
#include "Engine/Source/Tempest/C2Vector.h"
#include "Engine/Source/Tempest/C3Vector.h"
#include "Engine/Source/Tempest/CAaBox.h"
#include "Engine/Source/Tempest/cmath.h"
#include "WoW/Source/DB/DBClient/DBClient.h"
#include "WoW/Source/LiquidSystem/Liquid.h"
#include "WoW/Source/WorldClient/CChunkLiquid.h"
#include "WoW/Source/WorldClient/CMapArea.h"
#include "WoW/Source/WorldClient/CMapChunk.h"
#include "WoW/Source/WorldClient/MapLoad.h"
#include "WoW/Source/WorldClient/CMapObj.h"
#include "WoW/Source/WorldClient/MapObjDef.h"
#include "WoW/Source/WorldClient/MapObjGroup.h"
#include "WoW/Source/WorldClient/Types.h"
#include "WoW/Source/WorldClient/World.h"
#include "WoW/Source/DB/Rec/GroundEffectTextureRec.h"

// VERIFY: 7a1bc3ec manual
// OFFSET: 0x007A0490
int32_t CMap::QueryAreaIdTerrain(const C3Vector* pos) {
    float mx = -(pos->y - HALF_WORLD_SIZE);
    float my = -(pos->x - HALF_WORLD_SIZE);
    STORM_ASSERT(mx >= 0.0f && my >= 0.0f);
    // 12213: "mx < ((64*16)*((150.0f/36.0f)*8)) && my < ((64*16)*((150.0f/36.0f)*8))"
    STORM_ASSERT(mx < 2.0f * HALF_WORLD_SIZE && my < 2.0f * HALF_WORLD_SIZE);

    int32_t cellX = CMath::fint_(mx * OO_COORD_TO_CHUNK - 0.5f);
    int32_t cellY = CMath::fint_(my * OO_COORD_TO_CHUNK - 0.5f);
    CMapArea* area = CMap::GetAreaForChunk(cellX, cellY);

    if (!area || area->asyncObject) {
        return 0;
    }

    CMapChunk* chunk = area->GetChunk(cellX, cellY);

    if (!chunk) {
        return 0;
    }

    return chunk->areaId;
}

// VERIFY: 680c26b6 manual
// OFFSET: 0x007A0530
bool CMap::QueryGroundTypeTerrain(C3Vector* pos, uint32_t* groundType) {
    float y = -(pos->y - HALF_WORLD_SIZE);
    float x = -(pos->x - HALF_WORLD_SIZE);

    if (y < 0.0f || x < 0.0f || y >= WORLD_SIZE || x >= WORLD_SIZE) {
        return false;
    }

    float cellYf = x * OO_COORD_TO_SUBCHUNK;
    float cellXf = y * OO_COORD_TO_SUBCHUNK;
    int32_t cellY = CMath::fint_(cellYf - 0.5f);
    int32_t cellX = CMath::fint_(cellXf - 0.5f);

    CMapArea* area = CMap::GetLoadedArea((cellX >> MAP_CELL_TO_AREA_SHIFT) & MAP_AREA_INDEX_MASK, (cellY >> MAP_CELL_TO_AREA_SHIFT) & MAP_AREA_INDEX_MASK);

    if (!area) {
        return false;
    }

    CMapChunk* chunk = area->GetChunkForCell(cellX, cellY);

    if (!chunk) {
        return false;
    }

    int32_t col = cellX & MAP_CELL_INDEX_MASK;
    int32_t row = cellY & MAP_CELL_INDEX_MASK;

    if (chunk->IsHole(col, row)) {
        return false;
    }

    uint32_t layer = (CMap::s_2bitSplatMask[col] & chunk->predTex[row]) >> CMap::s_2bitSplatShft[col];
    GroundEffectTextureRec* rec = g_groundEffectTextureDB.GetRecord(chunk->layers[layer].effectId);

    if (!rec) {
        return false;
    }

    *groundType = rec->m_sound;
    return true;
}

// VERIFY: 70d4ac15 manual
// OFFSET: 0x007A06A0
bool CMap::QueryShadow(C3Vector* pos) {
    float y = -(pos->y - HALF_WORLD_SIZE);
    float x = -(pos->x - HALF_WORLD_SIZE);

    if (y < 0.0f || x < 0.0f || y >= WORLD_SIZE || x >= WORLD_SIZE) {
        return false;
    }

    int32_t cellX = CMath::fint_(y * OO_COORD_TO_CHUNK - 0.5f);
    int32_t cellY = CMath::fint_(x * OO_COORD_TO_CHUNK - 0.5f);
    CMapArea* area = CMap::GetLoadedArea((cellX >> MAP_CHUNK_TO_AREA_SHIFT) & MAP_AREA_INDEX_MASK, (cellY >> MAP_CHUNK_TO_AREA_SHIFT) & MAP_AREA_INDEX_MASK);

    if (!area) {
        return false;
    }

    CMapChunk* chunk = area->GetChunk(cellX, cellY);

    if (!chunk || !chunk->shadowMap) {
        return false;
    }

    int32_t shadowX = CMath::fint_(y * OO_COORD_TO_SHADOW - 0.5f) & 0x3F;
    int32_t shadowY = CMath::fint_(x * OO_COORD_TO_SHADOW - 0.5f) & 0x3F;
    uint8_t mamp = area->header->mampValue;
    int32_t bitX = shadowX >> mamp;

    return (chunk->shadowMap[(bitX >> 3) + (shadowY >> mamp) * (8 >> mamp)] & (1 << (bitX & 7))) != 0;
}

// VERIFY: cdb37c44 manual
// OFFSET: 0x007A0820
bool CMap::QueryLiquidTerrain(const C3Vector* pos, int32_t* liquidType, float* height, int32_t checkGround) {
    float mx = -(pos->y - HALF_WORLD_SIZE);
    float my = -(pos->x - HALF_WORLD_SIZE);
    STORM_ASSERT(mx >= 0.0f && my >= 0.0f);
    // 12213: "mx < ((64*16)*((150.0f/36.0f)*8)) && my < ((64*16)*((150.0f/36.0f)*8))"
    STORM_ASSERT(mx < 2.0f * HALF_WORLD_SIZE && my < 2.0f * HALF_WORLD_SIZE);

    float cellYf = mx * OO_COORD_TO_SUBCHUNK;
    float cellXf = OO_COORD_TO_SUBCHUNK * my;
    int32_t cellX = CMath::fint_(cellYf - 0.5f);
    int32_t cellY = CMath::fint_(cellXf - 0.5f);

    CMapArea* area = CMap::GetAreaForCell(cellX, cellY);

    if (!area || area->asyncObject) {
        return false;
    }

    CMapChunk* chunk = area->GetChunkForCell(cellX, cellY);

    if (!chunk) {
        return false;
    }

    C2iVector tile;
    tile.x = cellX & MAP_CELL_INDEX_MASK;
    tile.y = cellY & MAP_CELL_INDEX_MASK;

    C2Vector frac(cellYf - cellX, cellXf - cellY);

    for (CChunkLiquid* liquid = chunk->liquidsList.Head(); liquid; liquid = chunk->liquidsList.Next(liquid)) {
        if (liquid->TileExists(tile.x, tile.y) && liquid->GetHeight(frac, tile, *height) && *height + 0.01f > pos->z) {
            if (!checkGround) {
                *liquidType = liquid->type;
                return true;
            }

            float ground = -10000.0f;
            CMap::GetHeightTerrain(chunk, *const_cast<C3Vector*>(pos), cellX, cellY, &ground);

            if (pos->z + 0.01f > ground) {
                *liquidType = liquid->type;
                return true;
            }
        }
    }

    return false;
}

// VERIFY: c7588881 manual
// OFFSET: 0x007A09D0
bool CMap::QueryLiquidStatusMapObjsExt(C3Vector* pos, int32_t* liquidType, float* height) {
    for (CMapObjDef* mapObjDef = CMap::mapObjDefHash.m_fulllist.Head(); mapObjDef; mapObjDef = CMap::mapObjDefHash.m_fulllist.Next(mapObjDef)) {
        if (mapObjDef->flags & MAPOBJ_FLAG_NO_HITTEST) {
            continue;
        }

        const CAaBox& box = mapObjDef->bbox;

        if (box.b.x > pos->x || box.b.y > pos->y || box.b.z > pos->z || box.t.x < pos->x || box.t.y < pos->y || box.t.z < pos->z) {
            continue;
        }

        C3Vector local = *pos * mapObjDef->invMat;
        CMapObj* mapObj = mapObjDef->mapObj;
        STORM_ASSERT(mapObj);

        if (mapObj->ContainsPointInBounds(local) && mapObj->QueryLiquidStatus(CMapObjGroup::MOGP_FLAGS::F_UNKNOWN_0x2000, local, liquidType, height)) {
            C3Vector level(local.x, local.y, *height);
            level *= mapObjDef->mat;
            *height = level.z;
            return true;
        }
    }

    return false;
}

// VERIFY: 7c5ab3e1 auto
// OFFSET: 0x007A0B00
bool CMap::QueryLiquidStatus(C3Vector* pos, int32_t* liquidType, float* height, int32_t* unknown4, int32_t checkGround) {
    *unknown4 = 0;

    if (CMap::QueryLiquidStatusMapObjsExt(pos, liquidType, height)) {
        return true;
    }

    return CMap::QueryLiquidTerrain(pos, liquidType, height, checkGround);
}
