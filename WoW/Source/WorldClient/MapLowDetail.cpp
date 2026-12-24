#include "MapLowDetail.h"
#include "Engine/Source/Tempest/Color.h"
#include "WoW/Common/MapDefs.h"
#include <cmath>
#include <cstring>
#include "Engine/Source/BlizzardCore/SFile2-Core.h"
#include "Engine/Source/Storm/H/storm.h"
#include "Engine/Source/Tempest/cmath.h"
#include "WoW/Source/WorldClient/CWorldOcclusion.h"
#include "WoW/Source/WorldClient/FVBBList.h"
#include "WoW/Source/WorldClient/CMap.h"
#include "WoW/Source/WorldClient/CMapArea.h"
#include "WoW/Source/WorldClient/CMapObj.h"
#include "WoW/Source/WorldClient/MapObjDef.h"
#include "WoW/Source/WorldClient/World.h"
#include "Engine/Source/Gx/CGxDevice/CGxDevice.h"
#include "Engine/Source/Gx/Gx.h"
#include "WoW/Source/WorldClient/DayNight__DNInfo.h"
#include "Engine/Source/Gx/CGxVertexPC.h"

// VERIFY: 3763adce auto
// OFFSET: 0x007C06E0
CMapAreaLow::CMapAreaLow() {
    this->sphere.r = 0.0f;
    this->index.x = 0;
    this->index.y = 0;
    this->horizonLink.m_prevLink = nullptr;
    this->horizonLink.m_next = nullptr;
    this->indexCount = 0;
    this->block = nullptr;
    this->flags = CMapAreaLow::FLAGS::NONE;
    this->heights = nullptr;
    this->holes = nullptr;
}

// VERIFY: 0b659a65 auto
// OFFSET: 0x007CC2C0
CMapLowDetail::CMapLowDetail() {
    this->m_data = nullptr;
    this->m_mapObjNames = nullptr;
    this->m_mapObjNameOffsets = nullptr;
    this->m_mapObjDefs = nullptr;
    this->m_mapObjDefCount = 0;
    this->m_areaOffsets = nullptr;
    memset(this->m_areaTable, 0, sizeof(this->m_areaTable));
}

#if defined(WOWDECOMP_ASSERTIONS)
CMapLowDetail::~CMapLowDetail() {
    STORM_ASSERT(m_data == nullptr); // 12213: "m_data == __null"

    for (uint32_t i = 0; i < MAP_AREA_COUNT; i++) {
        STORM_ASSERT(m_areaTable[i] == nullptr); // 12213: "m_areaTable[i] == __null"
    }

    STORM_ASSERT(m_mapObjDefList.Count() == 0);
}
#endif

// OFFSET: 0x007CBFE0
void CMapLowDetail::Purge() {
    for (uint32_t i = 0; i < 4096; i++) {
        CMapAreaLow* areaLow = this->m_areaTable[i];

        if (areaLow) {
            if (areaLow->block) {
                CMap::s_vbbList.Release(areaLow->block);
            }

            this->m_areaTable[i]->block = nullptr;
        }
    }
}

// VERIFY: 3b80ddc7 manual
// OFFSET: 0x007CC0B0
void CMapLowDetail::CullHorizonAreas(const C3Vector* pos) {
    float y = -(pos->y - 17066.666f);
    float x = -(pos->x - 17066.666f) * OO_COORD_TO_CHUNK;
    int32_t row = CMath::fint_(x - 0.5f);
    y = y * OO_COORD_TO_CHUNK;
    int32_t col = CMath::fint_(y - 0.5f);
    int32_t radius = static_cast<int32_t>(static_cast<int64_t>(World::s_horizonFarClipScale * World::farClip * 0.030000001f));

    int32_t minCol = ((col - radius) >> 4) - 2;
    int32_t minRow = ((row - radius) >> 4) - 2;
    int32_t maxCol = ((col + radius) >> 4) + 2;
    int32_t maxRow = ((radius + row) >> 4) + 2;

    if (minRow < 0) {
        minRow = 0;
    }

    if (minCol < 0) {
        minCol = 0;
    }

    if (maxCol >= MAP_AREAS_PER_AXIS) {
        maxCol = MAP_AREAS_PER_AXIS - 1;
    }

    if (maxRow >= MAP_AREAS_PER_AXIS) {
        maxRow = MAP_AREAS_PER_AXIS - 1;
    }

    for (int32_t r = minRow; r <= maxRow; r++) {
        for (int32_t c = minCol; c <= maxCol; c++) {
            CMapAreaLow* area = this->m_areaTable[CMap::GetAreaIndex(c, r)];

            if (!area || CWorldScene::FrustumCull(&area->bbox) || CWorldOcclusion::QueryVolumes(&area->sphere)) {
                continue;
            }

            if (World::farClip > 300.0f && CWorldOcclusion::QueryBuffer(&area->bbox, CWorldOcclusion::QUERY_FLAG_UNKNOWN_20 | CWorldOcclusion::QUERY_FLAG_TEST_NEAR)) {
                continue;
            }

            CWorldScene::AddHorizonChunk(area);
        }
    }

    for (uint32_t i = 0; i < this->m_mapObjDefList.Count(); i++) {
        CMapObjDef* def = this->m_mapObjDefList.m_data[i];

        if (def->mapObj->isGroupLoaded && !CWorldScene::FrustumCull(&def->bbox) && !CWorldOcclusion::QueryVolumes(&def->sphere)) {
            CWorldScene::AddHorizonMapObjDef(def);
        }
    }
}

// VERIFY: ba76c774 manual
// OFFSET: 0x007CC310
void CMapLowDetail::Load(const char* mapPath, const char* mapName) {
    char fileName[256];
    SFileImpl* file;

    SStrPrintf(fileName, sizeof(fileName), "%s\\%s.wdl", mapPath, mapName);
    SFileOpenFile(fileName, &file);

    if (!file) {
        return;
    }

    uint32_t size = SFileGetFileSize(file, nullptr);
    this->m_data = static_cast<char*>(SMemAlloc(size, __FILE__, __LINE__, 0));
    STORM_ASSERT(m_data);
    SFileReadFile(file, this->m_data, size, nullptr, nullptr, 0);
    SFileCloseFile(file);

    auto* iffChunk = reinterpret_cast<const SIffChunk*>(this->m_data);
    STORM_ASSERT(iffChunk->token == SIffChunk::TOKEN_MVER); // 12213: "iffChunk->token == 'MVER'"
#if defined(WOWDECOMP_ASSERTIONS)
    const auto* adtVersion = reinterpret_cast<const uint32_t*>(this->m_data + 8);
#endif
    STORM_ASSERT(*adtVersion == 0x0012);

    char* data = this->m_data + iffChunk->size + 8;
    iffChunk = reinterpret_cast<const SIffChunk*>(data);
    data += 8;

    if (iffChunk->token == SIffChunk::TOKEN_MWMO) {
        this->m_mapObjNames = data;
        data += iffChunk->size;
        iffChunk = reinterpret_cast<const SIffChunk*>(data);
        STORM_ASSERT(iffChunk->token == SIffChunk::TOKEN_MWID); // 12213: "iffChunk->token == 'MWID'"
        data += 8;
        this->m_mapObjNameOffsets = reinterpret_cast<const uint32_t*>(data);

        data += iffChunk->size;
        iffChunk = reinterpret_cast<const SIffChunk*>(data);
        STORM_ASSERT(iffChunk->token == SIffChunk::TOKEN_MODF); // 12213: "iffChunk->token == 'MODF'"
        data += 8;
        this->m_mapObjDefs = reinterpret_cast<SMMapObjDef*>(data);
        this->m_mapObjDefCount = iffChunk->size >> 6;
        data += iffChunk->size;
        iffChunk = reinterpret_cast<const SIffChunk*>(data);
        data += 8;
    }

    STORM_ASSERT(iffChunk->token == SIffChunk::TOKEN_MAOF); // 12213: "iffChunk->token == 'MAOF'"
    this->m_areaOffsets = reinterpret_cast<const uint32_t*>(data);

    uint32_t index = 0;

    for (uint32_t y = 0; y < MAP_CHUNKS_PER_MAP_AXIS; y += MAP_CHUNKS_PER_AREA_AXIS) {
        for (uint32_t x = 0; x < MAP_CHUNKS_PER_MAP_AXIS; x += MAP_CHUNKS_PER_AREA_AXIS) {
            if (this->m_areaOffsets[index]) {
                const char* mare = this->m_data + this->m_areaOffsets[index];
                iffChunk = reinterpret_cast<const SIffChunk*>(mare);
                STORM_ASSERT(iffChunk->token == SIffChunk::TOKEN_MARE); // 12213: "iffChunk->token == 'MARE'"
                CMapAreaLow* mapAreaLow = CMap::AllocAreaLow();
                STORM_ASSERT(mapAreaLow);
                this->m_areaTable[index] = mapAreaLow;
                mapAreaLow->heights = reinterpret_cast<const int16_t*>(mare + 8);
                const auto* next = reinterpret_cast<const SIffChunk*>(mare + iffChunk->size + 8);

                int32_t minHeight = 100000;
                int32_t maxHeight = -100000;

                for (uint32_t i = 0; i < LOW_DETAIL_VERTEX_COUNT; i++) {
                    int32_t height = mapAreaLow->heights[i];

                    if (height > maxHeight) {
                        maxHeight = height;
                    }

                    if (height < minHeight) {
                        minHeight = height;
                    }
                }

                mapAreaLow->index.x = x >> 4;
                mapAreaLow->index.y = y >> 4;

                float top = 17066.666f - static_cast<float>(y) * 33.333332f;
                mapAreaLow->topLeft.x = top;
                mapAreaLow->bbox.t.x = top;

                float left = static_cast<float>(x) * -33.333332f + 17066.666f;
                mapAreaLow->topLeft.y = left;
                mapAreaLow->bbox.t.y = left;
                mapAreaLow->bbox.t.z = static_cast<float>(maxHeight);
                mapAreaLow->bbox.b.x = top - 533.33331f;
                mapAreaLow->bbox.b.y = left - 533.33331f;
                mapAreaLow->bbox.b.z = static_cast<float>(minHeight);

                mapAreaLow->sphere.c.x = (mapAreaLow->bbox.t.x + mapAreaLow->bbox.b.x) * 0.5f;
                mapAreaLow->sphere.c.y = (mapAreaLow->bbox.b.y + mapAreaLow->bbox.t.y) * 0.5f;
                mapAreaLow->sphere.c.z = 0.5f * (mapAreaLow->bbox.b.z + mapAreaLow->bbox.t.z);
                float dz = mapAreaLow->bbox.t.z - mapAreaLow->sphere.c.z;
                float dy = mapAreaLow->bbox.t.y - mapAreaLow->sphere.c.y;
                float dx = mapAreaLow->bbox.t.x - mapAreaLow->sphere.c.x;
                mapAreaLow->sphere.r = CMath::sqrt_(dx * dx + dy * dy + dz * dz);

                if (next->token == SIffChunk::TOKEN_MAHO) {
                    const auto* holes = reinterpret_cast<const uint16_t*>(reinterpret_cast<const char*>(next) + 8);
                    mapAreaLow->holes = holes;
                    mapAreaLow->indexCount = 0;

                    for (uint32_t row = 0; row < LOW_DETAIL_CELLS_PER_AXIS; row++) {
                        for (uint32_t bit = 0; bit < LOW_DETAIL_CELLS_PER_AXIS; bit++) {
                            if (!((1 << bit) & holes[row])) {
                                mapAreaLow->indexCount += LOW_DETAIL_INDICES_PER_CELL;
                            }
                        }
                    }
                } else {
                    mapAreaLow->holes = nullptr;
                    mapAreaLow->indexCount = LOW_DETAIL_INDEX_COUNT;
                }
            }

            index++;
        }
    }

    C3Vector center(17066.666f, 17066.666f, 0.0f);
    this->m_mapObjDefList.SetCount(this->m_mapObjDefCount);

    for (uint32_t i = 0; i < this->m_mapObjDefCount; i++) {
        SMMapObjDef* def = &this->m_mapObjDefs[i];
        CMapObjDef* mapObjDef = CMap::CreateMapObjDef(this->m_mapObjNames + this->m_mapObjNameOffsets[def->nameId], def, &center, false);

        if (!CMap::s_isStreamingMode) {
            CMapObj* mapObj = mapObjDef->mapObj;

            if (!mapObj->isGroupLoaded) {
                mapObj->WaitLoad();
            }

            uint32_t groupCount = mapObj->groupInfoCount;

            for (uint32_t j = 0; j < groupCount; j++) {
                if (!mapObj->IsGroupLoaded(j)) {
                    STORM_ASSERT(mapObj->IsGroupLoading(j) == 0);
                    mapObj->ReadGroup(j);
                    mapObj->WaitLoadGroup(j);
                }
            }
        }

        mapObjDef->AddRef();
        this->m_mapObjDefList.m_data[i] = mapObjDef;
    }
}

// VERIFY: f803b515 manual
// OFFSET: 0x007CC770
void CMapLowDetail::Unload() {
    for (uint32_t i = 0; i < 4096; i++) {
        if (this->m_areaTable[i]) {
            CMap::FreeAreaLow(this->m_areaTable[i]);
            this->m_areaTable[i] = nullptr;
        }
    }

    for (uint32_t i = 0; i < this->m_mapObjDefList.m_count; i++) {
        this->m_mapObjDefList.m_data[i]->ReleaseRef();
        CMap::PurgeMapObjDef(this->m_mapObjDefList.m_data[i]);
    }

    this->m_mapObjDefList.m_count = 0;
    this->m_mapObjNames = nullptr;
    this->m_mapObjNameOffsets = nullptr;
    this->m_mapObjDefs = nullptr;
    this->m_mapObjDefCount = 0;
    this->m_areaOffsets = nullptr;

    if (this->m_data) {
        SMemFree(this->m_data, nullptr, 0, 0);
        this->m_data = nullptr;
    }
}

#ifdef WOWDECOMP_TOOL_FEATURES
bool CMapLowDetail::GetHeight(const C3Vector& position, float& height) const {
    // In tiles: the Y index runs along world X and the X index along world Y (CMap::PrepareArea).
    const float x = (HALF_WORLD_SIZE - position.y) * (MAP_AREAS_PER_AXIS / 2) / HALF_WORLD_SIZE;
    const float y = (HALF_WORLD_SIZE - position.x) * (MAP_AREAS_PER_AXIS / 2) / HALF_WORLD_SIZE;

    if (x < 0.0f || y < 0.0f || x >= MAP_AREAS_PER_AXIS || y >= MAP_AREAS_PER_AXIS) {
        return false;
    }

    const int32_t column = static_cast<int32_t>(x);
    const int32_t row = static_cast<int32_t>(y);
    const CMapAreaLow* area = this->m_areaTable[CMap::GetAreaIndex(column, row)];

    if (!area || !area->heights) {
        return false;
    }

    // The outer vertices, 17 to a side.
    height = area->heights[static_cast<int32_t>((y - row) * 16.0f + 0.5f) * 17 + static_cast<int32_t>((x - column) * 16.0f + 0.5f)];
    return true;
}
#endif
