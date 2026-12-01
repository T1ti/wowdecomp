#include "CMap.h"
#include "WoW/Source/Object/ObjectClient/Types.h"
#include "WoW/Source/WorldClient/WorldLightingConstants.h"
#include "WoW/Source/WorldClient/WorldConstants.h"
#include "Engine/Source/ShaderEffect/ShadowCache.h"
#include "CMapObj.h"
#include "Engine/Source/Tempest/Color.h"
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
#include "Engine/Source/ShaderEffect/CShaderEffect.h"
#include "Engine/Source/ShaderEffect/ShaderEffectManager.h"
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
#include "WoW/Source/WorldClient/CMap.h"
#include "WoW/Source/WorldClient/CMapChunk.h"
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

// STATIC: 0x00A405E8
static const int32_t s_subVertexTriangles[12] = { 17, 9, 0, 9, 1, 0, 9, 17, 18, 9, 18, 1 };

// STATIC: 0x00A40618
static const int32_t s_subVertexIndexFlat[5] = { 0, 9, 17, 1, 18 };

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

// VERIFY: 599297b5 manual
// OFFSET: 0x007A6260
bool CMap::GetTriSubchunk(CMapChunk* chunk, const CiRect* rect, const CAaBox* box) {
    STORM_ASSERT(s_subVertexIndexFlat[4] == 18); // 12213: "m_subVertexIndex[2][2] == 18"

    int32_t base = TERRAIN_CHUNK_VERTEX_ROW_STRIDE * rect->minY + rect->minX;
    C3Vector* vertices = &CMapChunk::vertexList[base];
    float* height = &chunk->height[base];
    int32_t rowSkip = TERRAIN_CHUNK_VERTEX_ROW_STRIDE - (rect->maxX - rect->minX + 1);
    World::TriData::Batch* batch = nullptr;
    uint16_t* indices = nullptr;
    bool found = false;

    for (int32_t y = rect->minY; y <= rect->maxY; y++, vertices += rowSkip, height += rowSkip) {
        for (int32_t x = rect->minX; x <= rect->maxX; x++, vertices++, height++) {
            if (chunk->header->holes & CMap::s_holeMask[4 * (y >> 1) + (x >> 1)]) {
                continue;
            }

            uint8_t outcodes[20];

            for (uint32_t i = 0; i < 5; i++) {
                int32_t index = s_subVertexIndexFlat[i];
                vertices[index].z = height[index];
                outcodes[index] = static_cast<uint8_t>(CWorldMath::ComputeAaBoxOutcode(const_cast<CAaBox*>(box), &vertices[index]));
            }

            uint16_t vertexIndex = static_cast<uint16_t>(vertices - CMapChunk::vertexList);

            for (uint32_t tri = 0; tri < 12; tri += 3) {
                const int32_t* triangle = &s_subVertexTriangles[tri];

                if (outcodes[triangle[0]] & outcodes[triangle[1]] & outcodes[triangle[2]]) {
                    continue;
                }

                if (!found) {
                    batch = World::TriData::AllocBatch();

                    if (batch) {
                        batch->def = reinterpret_cast<CMapObjDef*>(chunk);
                        C44Matrix* matrix;

                        if (World::TriData::matrixPoolCount + 1 < 32) {
                            matrix = &World::TriData::matrixPool[World::TriData::matrixPoolCount++];
                        } else {
                            World::TriData::statusFlags |= WORLD_TRI_QUERY_STATUS::TRI_QUERY_STATUS_OVERFLOW;
                            matrix = nullptr;
                        }

                        matrix->a0 = 1.0f;
                        matrix->a1 = 0.0f;
                        matrix->a2 = 0.0f;
                        matrix->a3 = 0.0f;
                        matrix->b0 = 0.0f;
                        matrix->b1 = 1.0f;
                        matrix->b2 = 0.0f;
                        matrix->b3 = 0.0f;
                        matrix->c0 = 0.0f;
                        matrix->c1 = 0.0f;
                        matrix->c2 = 1.0f;
                        matrix->c3 = 0.0f;
                        matrix->d0 = chunk->topLeftCoords.x;
                        matrix->d1 = chunk->topLeftCoords.y;
                        matrix->d2 = chunk->topLeftCoords.z;
                        matrix->d3 = 1.0f;
                        batch->matrix = matrix;
                        batch->vertices = CMapChunk::vertexList;
                        batch->heights = chunk->height;
                        batch->normalList = nullptr;
                        indices = World::TriData::AllocIndices(12 * (rect->maxX - rect->minX + 1) * (rect->maxY - rect->minY + 1));
                        batch->vertexIndices = indices;
                    }
                }

                found = true;

                if (!batch || !batch->vertexIndices || !batch->vertices) {
                    continue;
                }

                for (uint32_t i = 0; i < 3; i++) {
                    uint16_t index = vertexIndex + static_cast<uint16_t>(triangle[i]);
                    *indices++ = index;

                    if (batch->minVertexIndex >= index) {
                        batch->minVertexIndex = index;
                    }

                    if (batch->maxVertexIndex <= index) {
                        batch->maxVertexIndex = index;
                    }
                }

                batch->indexCount += 3;
                batch->faceCount++;
            }
        }
    }

    return found;
}

// VERIFY: c11b2d43 manual
// OFFSET: 0x007A6630
bool CMap::GetTrisChunk(int32_t chunkX, int32_t chunkY, const CiRect& cellRect, const CAaBox& box, World::TriData* triData, uint32_t flags) {
    CMapArea* area = CMap::GetAreaForChunk(chunkX, chunkY);

    if (!area || area->asyncObject) {
        return false;
    }

    CMapChunk* chunk = area->GetChunk(chunkX, chunkY);

    if (!chunk) {
        return false;
    }

    CAaBox localBox = box;
    localBox.b.x = localBox.b.x - chunk->topLeftCoords.x;
    localBox.b.y = localBox.b.y - chunk->topLeftCoords.y;
    localBox.b.z = localBox.b.z - chunk->topLeftCoords.z;
    localBox.t.x = localBox.t.x - chunk->topLeftCoords.x;
    localBox.t.y = localBox.t.y - chunk->topLeftCoords.y;
    localBox.t.z = localBox.t.z - chunk->topLeftCoords.z;
    bool result = false;
    static CiRect s_chunkRect(0, 0, 7, 7);
    CiRect rect;
    rect.minY = cellRect.minY - 8 * chunkY;
    rect.minX = cellRect.minX - 8 * chunkX;
    rect.maxY = cellRect.maxY - 8 * chunkY;
    rect.maxX = cellRect.maxX - 8 * chunkX;
    rect &= s_chunkRect;

    if (flags & WORLD_QUERY_TERRAIN) {
        result = CMap::GetTriSubchunk(chunk, &rect, &localBox);
    }

    if (flags & WORLD_QUERY_LIQUID_MASK) {
        bool walkableOnly = (flags & WORLD_QUERY_WATER_WALK_LIQUID) && !(flags & WORLD_QUERY_LIQUID);

        for (CChunkLiquid* liquid = chunk->liquidsList.Head(); liquid; liquid = chunk->liquidsList.Next(liquid)) {
            if (walkableOnly && !(g_liquidTypeDB.GetRecord(liquid->type)->m_flags & LIQUID_TYPE_FLAG_WATER_WALKING)) {
                continue;
            }

            result |= liquid->GetTris(triData, localBox, rect);
        }
    }

    return result;
}

// VERIFY: bd067831 manual
// OFFSET: 0x007A6830
bool CMap::GetTrisTerrain(const CAaBox& box, World::TriData* triData, uint32_t flags) {
    // 12213: "tLocation.minx >= 0.0f && tLocation.miny >= 0.0f"
    STORM_ASSERT(-(box.t.y - HALF_WORLD_SIZE) >= 0.0f && -(box.t.x - HALF_WORLD_SIZE) >= 0.0f);
    // 12213: "tLocation.maxy < ((64*16)*((150.0f/36.0f)*8)) && tLocation.maxy < ((64*16)*((150.0f/36.0f)*8))" (maxy twice in 12213)
    STORM_ASSERT(-(box.b.x - HALF_WORLD_SIZE) < 2.0f * HALF_WORLD_SIZE);

    bool result = false;
    CiRect cellRect;
    cellRect.minY = CMath::fint_(-(box.t.x - HALF_WORLD_SIZE) * OO_COORD_TO_SUBCHUNK - 0.5f);
    cellRect.minX = CMath::fint_(-(box.t.y - HALF_WORLD_SIZE) * OO_COORD_TO_SUBCHUNK - 0.5f);
    cellRect.maxY = CMath::fint_(-(box.b.x - HALF_WORLD_SIZE) * OO_COORD_TO_SUBCHUNK - 0.5f);
    cellRect.maxX = CMath::fint_(-(box.b.y - HALF_WORLD_SIZE) * OO_COORD_TO_SUBCHUNK - 0.5f);

    for (int32_t chunkY = cellRect.minY >> 3; chunkY <= cellRect.maxY >> 3; chunkY++) {
        for (int32_t chunkX = cellRect.minX >> 3; chunkX <= cellRect.maxX >> 3; chunkX++) {
            result |= CMap::GetTrisChunk(chunkX, chunkY, cellRect, box, triData, flags);
        }
    }

    return result;
}

// VERIFY: 24d73f6d manual
// OFFSET: 0x007A6940
bool CMap::QueryTrisMapObjDefs(const CAaBox& box, World::TriData* triData, uint32_t flags) {
    CAaBox localBox;
    localBox.b = C3Vector(0.0f, 0.0f, 0.0f);
    localBox.t = C3Vector(0.0f, 0.0f, 0.0f);
    C3Vector center((box.b.x + box.t.x) * 0.5f, (box.t.y + box.b.y) * 0.5f, 0.5f * (box.t.z + box.b.z));
    CAaBox extents;
    extents.b = box.b - center;
    extents.t = box.t - center;
    bool result = false;

    for (CMapObjDef* mapObjDef = CMap::mapObjDefHash.m_fulllist.Head(); mapObjDef; mapObjDef = CMap::mapObjDefHash.Next(mapObjDef)) {
        if (mapObjDef->flags & MAPOBJ_FLAG_DISABLED) {
            continue;
        }

        CMapObj* mapObj = mapObjDef->mapObj;

        if (!mapObj) {
            continue;
        }

        C3Vector localCenter = center * mapObjDef->invMat;
        C33Matrix rotation(mapObjDef->invMat);
        CWorldMath::TransformAABox(rotation, extents, localBox);
        localBox.b += localCenter;
        localBox.t += localCenter;

        if (mapObj->TestBounds(localBox)) {
            result |= mapObj->GetTris(localBox, flags, triData, mapObjDef);
        }
    }

    return result;
}

// VERIFY: 87b59ea2 auto
// OFFSET: 0x007A6AF0
bool CMap::QueryTris(const CAaBox& box, World::TriData* triData, uint32_t flags) {
    bool result = false;

    if (flags & (WORLD_QUERY_WMO_MASK | WORLD_QUERY_LIQUID_MASK)) {
        result = CMap::QueryTrisMapObjDefs(box, triData, flags);
    }

    if (flags & (WORLD_QUERY_TERRAIN | WORLD_QUERY_LIQUID_MASK)) {
        return CMap::GetTrisTerrain(box, triData, flags) | result;
    }

    return result;
}
