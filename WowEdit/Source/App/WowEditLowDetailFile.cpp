#include "WowEdit/Source/App/WowEditLowDetailFile.h"

#ifdef WOWDECOMP_TOOL_FEATURES

#include <cstdio>
#include <cstring>
#include "Engine/Source/BlizzardCore/SFile2-Core.h"
#include "Engine/Source/ConsoleBase/IConsole.h"
#include "Engine/Source/Services/AsyncFile.h"
#include "WoW/Source/WorldClient/CMapChunk.h"
#include "WoW/Source/WorldClient/MapLowDetail.h"
#include "WoW/Source/WorldClient/Types.h"
#include "WowEdit/Source/App/WowEditAdtFile.h"

// See WowEditLowDetailFile.h.

static const uint32_t WDL_VERSION = 18;
static const uint32_t IFF_HEADER_SIZE = 8;
static const uint32_t MARE_SIZE = LOW_DETAIL_VERTEX_COUNT * sizeof(int16_t);
static const uint32_t MAHO_SIZE = LOW_DETAIL_CELLS_PER_AXIS * sizeof(uint16_t);
static const uint32_t MAOF_SIZE = MAP_AREA_COUNT * sizeof(uint32_t);
static const uint16_t ALL_HOLES = 0xFFFF;

// MCVT: rows of 9 outer and 8 inner heights in turn.

CWowEditLowDetail::CWowEditLowDetail() {
    this->m_areas.SetCount(MAP_AREA_COUNT);
    this->Clear();
}

void CWowEditLowDetail::Clear() {
    memset(this->m_hasArea, 0, sizeof(this->m_hasArea));
    this->m_names.SetCount(0);
    this->m_mapObjDefs.SetCount(0);
}

// ---- Reading

bool CWowEditLowDetail::Load() {
    this->Clear();
    this->m_changed = false;

    char path[260];
    WowEditLowDetailPath(path);
    void* file = nullptr;
    uint32_t size = 0;

    if (!SFileLoadFileEx(nullptr, path, &file, &size, 0, 0, nullptr)) {
        return false;
    }

    auto* data = static_cast<uint8_t*>(file);
    uint32_t length;
    uint32_t version = 0;
    const uint8_t* chunk = WowEditIffChunkAt(data, size, 0, SIffChunk::TOKEN_MVER, sizeof(version), &length);

    if (chunk) {
        memcpy(&version, chunk, sizeof(version));
    }

    bool valid = version == WDL_VERSION;
    uint64_t offset = valid ? chunk - data + length : 0;

    // The WMOs; older files (3.0) have none of the three chunks.
    uint32_t namesSize;
    const uint8_t* names = valid ? WowEditIffChunkAt(data, size, offset, SIffChunk::TOKEN_MWMO, 0, &namesSize) : nullptr;

    if (names) {
        uint32_t idsSize = 0;
        uint32_t defsSize = 0;
        const uint8_t* ids = WowEditIffChunkAt(data, size, names - data + namesSize, SIffChunk::TOKEN_MWID, 0, &idsSize);
        const uint8_t* defs = ids ? WowEditIffChunkAt(data, size, ids - data + idsSize, SIffChunk::TOKEN_MODF, 0, &defsSize) : nullptr;
        valid = defs != nullptr;

        for (uint32_t i = 0; valid && i < idsSize / sizeof(uint32_t); i++) {
            uint32_t start;
            memcpy(&start, ids + i * sizeof(start), sizeof(start));
            Name* name = this->m_names.New();
            valid = start < namesSize && memchr(names + start, 0, namesSize - start)
                && snprintf(name->name, sizeof(name->name), "%s", reinterpret_cast<const char*>(names + start)) < static_cast<int>(sizeof(name->name));
        }

        if (valid) {
            this->m_mapObjDefs.SetCount(defsSize / sizeof(SMMapObjDef));

            for (uint32_t i = 0; valid && i < this->m_mapObjDefs.Count(); i++) {
                memcpy(&this->m_mapObjDefs[i], defs + i * sizeof(SMMapObjDef), sizeof(SMMapObjDef));
                valid = this->m_mapObjDefs[i].nameId < this->m_names.Count();
            }

            offset = defs - data + defsSize;
        }
    }

    const uint8_t* areas = valid ? WowEditIffChunkAt(data, size, offset, SIffChunk::TOKEN_MAOF, MAOF_SIZE, &length) : nullptr;
    valid = areas != nullptr;

    for (uint32_t i = 0; valid && i < MAP_AREA_COUNT; i++) {
        uint32_t start;
        memcpy(&start, areas + i * sizeof(start), sizeof(start));

        if (!start) {
            continue;
        }

        const uint8_t* heights = WowEditIffChunkAt(data, size, start, SIffChunk::TOKEN_MARE, MARE_SIZE, &length);
        valid = heights != nullptr;

        if (valid) {
            Area& area = this->m_areas[i];
            memcpy(area.heights, heights, MARE_SIZE);
            const uint8_t* holes = WowEditIffChunkAt(data, size, heights - data + length, SIffChunk::TOKEN_MAHO, MAHO_SIZE, &length);

            if (holes) {
                memcpy(area.holes, holes, MAHO_SIZE);
            } else {
                memset(area.holes, 0, MAHO_SIZE);
            }

            this->m_hasArea[i] = true;
        }
    }

    SFileUnloadFile(file);

    if (!valid) {
        ConsolePrintf("WowEdit: %s is not a map's low detail file", path);
        this->Clear();
    }

    return valid;
}

bool CWowEditLowDetail::GetHeight(const C3Vector& position, float& height) const {
    // In tiles: the Y index runs along world X and the X index along world Y (CMap::PrepareArea).
    const float x = (HALF_WORLD_SIZE - position.y) * (MAP_AREAS_PER_AXIS / 2) / HALF_WORLD_SIZE;
    const float y = (HALF_WORLD_SIZE - position.x) * (MAP_AREAS_PER_AXIS / 2) / HALF_WORLD_SIZE;

    if (x < 0.0f || y < 0.0f || x >= MAP_AREAS_PER_AXIS || y >= MAP_AREAS_PER_AXIS) {
        return false;
    }

    const int32_t column = static_cast<int32_t>(x);
    const int32_t row = static_cast<int32_t>(y);
    const uint32_t tile = row * MAP_AREAS_PER_AXIS + column;

    if (!this->m_hasArea[tile]) {
        return false;
    }

    const int32_t cornerX = static_cast<int32_t>((x - column) * MAP_CHUNKS_PER_AREA_AXIS + 0.5f);
    const int32_t cornerY = static_cast<int32_t>((y - row) * MAP_CHUNKS_PER_AREA_AXIS + 0.5f);
    height = this->m_areas.m_data[tile].heights[cornerY * (MAP_CHUNKS_PER_AREA_AXIS + 1) + cornerX];
    return true;
}

// ---- Making

static int16_t LowHeight(float height) {
    if (height >= 32767.0f) {
        return 32767;
    }

    if (height <= -32768.0f) {
        return -32768;
    }

    return static_cast<int16_t>(height);
}

bool CWowEditLowDetail::SetTile(uint32_t tile, const CWowEditAdtView& adt) {
    Area area;
    memset(&area, 0, sizeof(area));

    for (int32_t y = 0; y < LOW_DETAIL_CELLS_PER_AXIS; y++) {
        for (int32_t x = 0; x < LOW_DETAIL_CELLS_PER_AXIS; x++) {
            WowEditAdtChunk chunk;

            if (!adt.GetChunk(x, y, chunk)) {
                return false;
            }

            const float base = chunk.header->position.z;
            const bool lastX = x == LOW_DETAIL_CELLS_PER_AXIS - 1;
            const bool lastY = y == LOW_DETAIL_CELLS_PER_AXIS - 1;
            int16_t* corner = &area.heights[y * LOW_DETAIL_OUTER_VERTICES_PER_AXIS + x];
            corner[0] = LowHeight(chunk.height[0] + base);

            if (lastX) {
                corner[1] = LowHeight(chunk.height[TERRAIN_TILES_PER_CHUNK_AXIS] + base);
            }

            if (lastY) {
                corner[LOW_DETAIL_OUTER_VERTICES_PER_AXIS] = LowHeight(chunk.height[TERRAIN_TILES_PER_CHUNK_AXIS * TERRAIN_CHUNK_VERTEX_ROW_STRIDE] + base);
            }

            if (lastX && lastY) {
                corner[LOW_DETAIL_OUTER_VERTICES_PER_AXIS + 1] = LowHeight(chunk.height[TERRAIN_TILES_PER_CHUNK_AXIS * TERRAIN_CHUNK_VERTEX_ROW_STRIDE + TERRAIN_TILES_PER_CHUNK_AXIS] + base);
            }

            float sum = 0.0f;

            for (int32_t row = 0; row < TERRAIN_TILES_PER_CHUNK_AXIS; row++) {
                for (int32_t column = 0; column < TERRAIN_TILES_PER_CHUNK_AXIS; column++) {
                    sum += chunk.height[row * TERRAIN_CHUNK_VERTEX_ROW_STRIDE + column] + base;
                }
            }

            area.heights[LOW_DETAIL_OUTER_VERTEX_COUNT + y * LOW_DETAIL_CELLS_PER_AXIS + x] = LowHeight(sum / static_cast<float>(TERRAIN_TILES_PER_CHUNK_AXIS * TERRAIN_TILES_PER_CHUNK_AXIS));

            if (chunk.header->holes == ALL_HOLES) {
                area.holes[y] |= static_cast<uint16_t>(1 << x);
            }
        }
    }

    if (!this->m_hasArea[tile] || memcmp(&this->m_areas[tile], &area, sizeof(area))) {
        this->m_areas[tile] = area;
        this->m_hasArea[tile] = true;
        this->m_changed = true;
    }

    const uint32_t count = adt.GetMapObjCount();

    for (uint32_t i = 0; i < count; i++) {
        char name[260];
        SMMapObjDef def;

        if (!adt.GetMapObj(i, name, def)) {
            continue;
        }

        char* extension = strrchr(name, '.');

        if (!extension || strlen(name) + strlen("_low") >= sizeof(name)) {
            continue;
        }

        const bool upper = extension[1] == 'W';
        strcpy(extension, upper ? "_LOW.WMO" : "_low.wmo");

        if (SFile::FileExists(name)) {
            this->SetMapObj(name, def);
        }
    }

    return true;
}

void CWowEditLowDetail::SetMapObj(const char* name, const SMMapObjDef& def) {
    SMMapObjDef added = def;
    added.nameId = 0;

    while (added.nameId < this->m_names.Count() && SStrCmpI(this->m_names[added.nameId].name, name, STORM_MAX_STR)) {
        added.nameId++;
    }

    if (added.nameId == this->m_names.Count()) {
        SStrCopy(this->m_names.New()->name, name, sizeof(Name));
    }

    for (uint32_t i = 0; i < this->m_mapObjDefs.Count(); i++) {
        if (this->m_mapObjDefs[i].uniqueId == added.uniqueId) {
            if (memcmp(&this->m_mapObjDefs[i], &added, sizeof(added))) {
                this->m_mapObjDefs[i] = added;
                this->m_changed = true;
            }

            return;
        }
    }

    *this->m_mapObjDefs.New() = added;
    this->m_changed = true;
}

uint32_t CWowEditLowDetail::Build() {
    this->m_names.SetCount(0);
    this->m_mapObjDefs.SetCount(0);
    this->m_changed = true;
    uint32_t failed = 0;

    for (uint32_t tile = 0; tile < MAP_AREA_COUNT; tile++) {
        if (!(CMap::m_areaInfo[tile].flags & SMAreaInfo::FLAG_EXISTS)) {
            this->m_hasArea[tile] = false;
            continue;
        }

        char path[260];
        WowEditTilePath(tile, path);
        void* data = nullptr;
        uint32_t size = 0;
        bool made = false;

        if (SFileLoadFileEx(nullptr, path, &data, &size, 0, 0, nullptr)) {
            CWowEditAdtView adt;
            made = adt.Open(data, size) && this->SetTile(tile, adt);
            SFileUnloadFile(data);
        }

        if (!made) {
            ConsolePrintf("WowEdit: could not read the terrain of %s", path);
            failed++;
        }
    }

    return failed;
}

uint32_t CWowEditLowDetail::GetTileCount() const {
    uint32_t count = 0;

    for (uint32_t i = 0; i < MAP_AREA_COUNT; i++) {
        count += this->m_hasArea[i];
    }

    return count;
}

// ---- Writing

static uint8_t* PutHeader(uint8_t* cursor, uint32_t token, uint32_t size) {
    const uint32_t header[2] = { token, size };
    memcpy(cursor, header, sizeof(header));
    return cursor + sizeof(header);
}

void CWowEditLowDetail::Write(TSGrowableArray<uint8_t>& data) {
    uint32_t namesSize = 0;

    for (uint32_t i = 0; i < this->m_names.Count(); i++) {
        namesSize += static_cast<uint32_t>(strlen(this->m_names[i].name)) + 1;
    }

    const uint32_t idsSize = this->m_names.Count() * sizeof(uint32_t);
    const uint32_t defsSize = this->m_mapObjDefs.Count() * sizeof(SMMapObjDef);
    const uint32_t areaSize = IFF_HEADER_SIZE + MARE_SIZE + IFF_HEADER_SIZE + MAHO_SIZE;
    data.SetCount(5 * IFF_HEADER_SIZE + sizeof(WDL_VERSION) + namesSize + idsSize + defsSize + MAOF_SIZE + this->GetTileCount() * areaSize);

    uint8_t* start = &data[0];
    uint8_t* cursor = PutHeader(start, SIffChunk::TOKEN_MVER, sizeof(WDL_VERSION));
    memcpy(cursor, &WDL_VERSION, sizeof(WDL_VERSION));
    cursor = PutHeader(cursor + sizeof(WDL_VERSION), SIffChunk::TOKEN_MWMO, namesSize);
    uint8_t* ids = PutHeader(cursor + namesSize, SIffChunk::TOKEN_MWID, idsSize);
    uint32_t nameOffset = 0;

    for (uint32_t i = 0; i < this->m_names.Count(); i++) {
        const uint32_t length = static_cast<uint32_t>(strlen(this->m_names[i].name)) + 1;
        memcpy(cursor + nameOffset, this->m_names[i].name, length);
        memcpy(ids + i * sizeof(nameOffset), &nameOffset, sizeof(nameOffset));
        nameOffset += length;
    }

    cursor = PutHeader(ids + idsSize, SIffChunk::TOKEN_MODF, defsSize);

    for (uint32_t i = 0; i < this->m_mapObjDefs.Count(); i++) {
        memcpy(cursor, &this->m_mapObjDefs[i], sizeof(SMMapObjDef));
        cursor += sizeof(SMMapObjDef);
    }

    uint8_t* offsets = PutHeader(cursor, SIffChunk::TOKEN_MAOF, MAOF_SIZE);
    memset(offsets, 0, MAOF_SIZE);
    cursor = offsets + MAOF_SIZE;

    for (uint32_t i = 0; i < MAP_AREA_COUNT; i++) {
        if (!this->m_hasArea[i]) {
            continue;
        }

        const auto offset = static_cast<uint32_t>(cursor - start);
        memcpy(offsets + i * sizeof(offset), &offset, sizeof(offset));
        cursor = PutHeader(cursor, SIffChunk::TOKEN_MARE, MARE_SIZE);
        memcpy(cursor, this->m_areas[i].heights, MARE_SIZE);
        cursor = PutHeader(cursor + MARE_SIZE, SIffChunk::TOKEN_MAHO, MAHO_SIZE);
        memcpy(cursor, this->m_areas[i].holes, MAHO_SIZE);
        cursor += MAHO_SIZE;
    }
}

// ---- The open map

// As CMapLowDetail::Load names it.
void WowEditLowDetailPath(char (&path)[260]) {
    snprintf(path, sizeof(path), "%s\\%s.wdl", CMap::mapPath, CMap::mapName);
}

// As CMap::Unload and CMap::Load do for it.
void WowEditLowDetailReload() {
    AsyncFileReadWaitAll();
    CMap::s_lowDetail.Purge();
    CMap::s_lowDetail.Unload();
    CMap::s_lowDetail.Load(CMap::mapPath, CMap::mapName);
}

#endif
