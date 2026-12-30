#include "PathArea.h"
#include <cstddef>
#include "WoW/Source/LiquidSystem/Types.h"
#include "WoW/Source/WorldClient/CMapChunk.h"
#include "WoW/Source/WorldClient/MapRenderChunk.h"

// The files' layouts, whatever the build
static_assert(sizeof(SMDoodadDef) == 0x24, "MDDF");
static_assert(sizeof(SMMapObjDef) == 0x40, "MODF");
static_assert(sizeof(SMAreaInfo) == 8, "MAIN");
static_assert(sizeof(SMMapHeader) == 0x20, "MPHD");
static_assert(sizeof(SMChunk) == 0x80, "MCNK");
static_assert(sizeof(SMLiquidChunk) == 804, "MCLQ");
static_assert(sizeof(SMLiquidChunkDesc) == 12 && sizeof(SMLiquidInstance) == 24, "MH2O");

// Later than 3.3.5: the chunk's holes are an 8 x 8 mask in place of its height and normal offsets.
static const uint32_t MCNK_HIGH_RESOLUTION_HOLES = 0x10000;
static const int32_t HOLES_PER_CHUNK_AXIS = 4;
static const int32_t CELLS_PER_HOLE = TERRAIN_TILES_PER_CHUNK_AXIS / HOLES_PER_CHUNK_AXIS;
// The legacy liquids of a chunk: water, ocean, magma, slime (SMChunk::LIQUID_WATER and the three bits after it)
static const uint32_t MCLQ_LIQUID_TYPES = 4;

// ---- Names

static bool ReadName(const PATHCHUNK& names, uint32_t offset, char* name) {
    if (offset >= names.size) {
        return false;
    }

    const char* source = reinterpret_cast<const char*>(names.data) + offset;
    uint32_t left = names.size - offset;
    uint32_t length = 0;

    for (; length < left && length < PATHDATA_MAX_NAME && source[length]; length++) {
        name[length] = source[length] == '/' ? '\\' : source[length];
    }

    if (!length || length == left || length == PATHDATA_MAX_NAME) {
        return false;
    }

    name[length] = 0;

    // Placements name the models' sources.
    char* extension = SStrChrR(name, '.');

    if (!extension) {
        return false;
    }

    if (!SStrCmpI(extension, ".mdx", STORM_MAX_STR) || !SStrCmpI(extension, ".mdl", STORM_MAX_STR)) {
        SStrCopy(extension, ".m2", STORM_MAX_STR);
    }

    return true;
}

template <class T>
bool CPathDefs<T>::GetName(uint32_t row, char* name) const {
    const uint32_t* offset = this->Get(row).nameId < this->m_nameOffsets.size / sizeof(uint32_t) ? this->m_nameOffsets.Get<uint32_t>(this->Get(row).nameId * sizeof(uint32_t)) : nullptr;
    return offset && ReadName(this->m_names, *offset, name);
}

template class CPathDefs<SMMapObjDef>;
template class CPathDefs<SMDoodadDef>;

// ---- Liquids

// A chunk's liquids, all in one grid: of several, the last one's heights stay.
struct PATHCHUNKLIQUIDS {
    float heights[LIQUID_VERTICES_PER_CHUNK_AXIS][LIQUID_VERTICES_PER_CHUNK_AXIS] = {};
    bool wet[LIQUID_TILES_PER_CHUNK_AXIS][LIQUID_TILES_PER_CHUNK_AXIS] = {};

    // tileHeights: the tile's first vertex, in rows of stride
    void AddTile(int32_t row, int32_t column, const float* tileHeights, int32_t stride);
    bool ReadLegacy(const PATHCHUNK& mcnk, const SMChunk& header);
    bool Read(const PATHCHUNK& mh2o, int32_t chunkX, int32_t chunkY);
    void SetTerrain(int32_t chunkX, int32_t chunkY, PATHTERRAIN& terrain) const;
};

void PATHCHUNKLIQUIDS::AddTile(int32_t row, int32_t column, const float* tileHeights, int32_t stride) {
    this->wet[row][column] = true;

    for (int32_t i = 0; i < 2; i++) {
        for (int32_t j = 0; j < 2; j++) {
            this->heights[row + i][column + j] = tileHeights[i * stride + j];
        }
    }
}

// CMapChunk::CreateLiquids: a chunk has an SMLiquidChunk for each of its flags, back to back. Oceans have their
// heights in the vertices like the others.
bool PATHCHUNKLIQUIDS::ReadLegacy(const PATHCHUNK& mcnk, const SMChunk& header) {
    // Without liquid some files have an empty MCLQ, some none.
    if (header.sizeLiquid <= offsetof(SIffChunk, data)) {
        return true;
    }

    // From the MCNK's own token to the MCLQ's
    uint32_t offset = header.ofsLiquid;

    for (uint32_t type = 0; type < MCLQ_LIQUID_TYPES; type++) {
        if (!(header.flags & (SMChunk::LIQUID_WATER << type))) {
            continue;
        }

        const SMLiquidChunk* liquid = mcnk.Get<SMLiquidChunk>(offset);

        if (!liquid) {
            return false;
        }

        float vertexHeights[LIQUID_VERTEX_COUNT_PER_CHUNK];
        offset += sizeof(SMLiquidChunk);

        for (int32_t i = 0; i < LIQUID_VERTEX_COUNT_PER_CHUNK; i++) {
            vertexHeights[i] = liquid->m_verts[i].m_waterVert.height;
        }

        for (int32_t row = 0; row < LIQUID_TILES_PER_CHUNK_AXIS; row++) {
            for (int32_t column = 0; column < LIQUID_TILES_PER_CHUNK_AXIS; column++) {
                // CChunkLiquid::GetTileInfo
                uint32_t tileType = liquid->m_tiles.m_tiles[row][column] & 0xF;

                if (tileType != 0xF && !((tileType ^ type) & 3)) {
                    this->AddTile(row, column, &vertexHeights[row * LIQUID_VERTICES_PER_CHUNK_AXIS + column], LIQUID_VERTICES_PER_CHUNK_AXIS);
                }
            }
        }
    }

    return true;
}

bool PATHCHUNKLIQUIDS::Read(const PATHCHUNK& mh2o, int32_t chunkX, int32_t chunkY) {
    if (!mh2o.data) {
        return true;
    }

    const SMLiquidChunkDesc* desc = mh2o.Get<SMLiquidChunkDesc>((chunkY * MAP_CHUNKS_PER_AREA_AXIS + chunkX) * sizeof(SMLiquidChunkDesc));

    if (!desc) {
        return false;
    }

    const SMLiquidInstance* instances = mh2o.Get<SMLiquidInstance>(desc->m_offsetInstances, desc->m_layerCount);

    if (!instances) {
        return desc->m_layerCount == 0;
    }

    for (uint32_t layer = 0; layer < desc->m_layerCount; layer++) {
        const SMLiquidInstance& instance = instances[layer];
        uint32_t vertexColumns = instance.width + 1;
        uint32_t tileCount = instance.width * instance.height;
        uint32_t vertexCount = vertexColumns * (instance.height + 1);

        if (instance.xOffset + instance.width > LIQUID_TILES_PER_CHUNK_AXIS || instance.yOffset + instance.height > LIQUID_TILES_PER_CHUNK_AXIS) {
            return false;
        }

        // Without a table every tile is there.
        const uint8_t* exists = instance.offsetExistsBitmap ? mh2o.Get<uint8_t>(instance.offsetExistsBitmap, (tileCount + 7) / 8) : nullptr;

        if (instance.offsetExistsBitmap && !exists) {
            return false;
        }

        // A layer without heights lies flat at the top of its range. Later clients have a format 3, with heights too.
        float flat[LIQUID_VERTEX_COUNT_PER_CHUNK];
        const float* vertexHeights = flat;

        for (uint32_t i = 0; i < ARRSIZE(flat); i++) {
            flat[i] = instance.heightRange.h;
        }

        if (instance.vtxOffset && instance.vertexFormat != LIQUID_VERTEX_DEPTH_ONLY) {
            vertexHeights = mh2o.Get<float>(instance.vtxOffset, vertexCount);

            if (!vertexHeights) {
                return false;
            }
        }

        for (uint32_t i = 0; i < tileCount; i++) {
            if (!exists || (exists[i / 8] >> (i % 8) & 1)) {
                uint32_t row = i / instance.width;
                uint32_t column = i % instance.width;
                this->AddTile(instance.yOffset + row, instance.xOffset + column, &vertexHeights[row * vertexColumns + column], vertexColumns);
            }
        }
    }

    return true;
}

void PATHCHUNKLIQUIDS::SetTerrain(int32_t chunkX, int32_t chunkY, PATHTERRAIN& terrain) const {
    const int32_t axis = LIQUID_TILES_PER_CHUNK_AXIS;

    for (int32_t row = 0; row < axis; row++) {
        for (int32_t column = 0; column < axis; column++) {
            if (!this->wet[row][column]) {
                continue;
            }

            double sum = 0.0;
            int32_t count = 0;

            for (int32_t i = 0; i < 4; i++) {
                int32_t vertexRow = row + i / 2;
                int32_t vertexColumn = column + i % 2;

                if (vertexRow == axis || vertexColumn == axis || this->wet[vertexRow][vertexColumn]) {
                    sum += this->heights[vertexRow][vertexColumn];
                    count++;
                }
            }

            terrain.wet[chunkY * axis + row][chunkX * axis + column] = true;
            terrain.liquidHeight[chunkY * axis + row][chunkX * axis + column] = sum / count;
        }
    }
}

// ---- Terrain

// Null when it is sound
static const char* ReadTerrainChunk(const PATHCHUNK& mcnk, int32_t chunkX, int32_t chunkY, const PATHCHUNK& mh2o, bool isSplit, PATHTERRAIN& terrain) {
    const SMChunk* header = mcnk.Get<SMChunk>(0);

    if (!header) {
        return "is cut off";
    }

    // MCVT is the first of its chunks; the sizes of some after it are wrong.
    CPathChunkReader reader(mcnk.data + sizeof(SMChunk), mcnk.size - sizeof(SMChunk));
    PATHCHUNK mcvt;

    while (reader.Next(mcvt) && mcvt.token != SIffChunk::TOKEN_MCVT) {
    }

    const float* heights = mcvt.token == SIffChunk::TOKEN_MCVT ? mcvt.Get<float>(0, TERRAIN_CHUNK_VERTEX_COUNT) : nullptr;

    if (!heights) {
        return "has no heights";
    }

    int32_t firstRow = chunkY * TERRAIN_TILES_PER_CHUNK_AXIS;
    int32_t firstColumn = chunkX * TERRAIN_TILES_PER_CHUNK_AXIS;

    for (int32_t i = 0; i < TERRAIN_CHUNK_VERTEX_COUNT; i++) {
        float height = heights[i] + header->position.z;
        int32_t row = firstRow + i / TERRAIN_CHUNK_VERTEX_ROW_STRIDE;
        int32_t column = i % TERRAIN_CHUNK_VERTEX_ROW_STRIDE;

        if (column < TERRAIN_VERTICES_PER_CHUNK_AXIS) {
            terrain.outer[row][firstColumn + column] = height;
        } else {
            terrain.inner[row][firstColumn + column - TERRAIN_VERTICES_PER_CHUNK_AXIS] = height;
        }
    }

    terrain.chunkFlags[chunkY][chunkX] = header->flags;

    if (!isSplit || !(header->flags & MCNK_HIGH_RESOLUTION_HOLES)) {
        for (int32_t row = 0; row < TERRAIN_TILES_PER_CHUNK_AXIS; row++) {
            for (int32_t column = 0; column < TERRAIN_TILES_PER_CHUNK_AXIS; column++) {
                int32_t hole = row / CELLS_PER_HOLE * HOLES_PER_CHUNK_AXIS + column / CELLS_PER_HOLE;
                terrain.holes[firstRow + row][firstColumn + column] = (header->holes >> hole & 1) != 0;
            }
        }
    }

    PATHCHUNKLIQUIDS liquids;

    if (!liquids.ReadLegacy(mcnk, *header) || !liquids.Read(mh2o, chunkX, chunkY)) {
        return "has broken liquid";
    }

    liquids.SetTerrain(chunkX, chunkY, terrain);
    return nullptr;
}

// ---- Files

CPathArea::~CPathArea() {
    delete this->m_terrain;
}

PATHTERRAIN* CPathArea::TakeTerrain() {
    PATHTERRAIN* terrain = this->m_terrain;
    this->m_terrain = nullptr;
    return terrain;
}

// mcnks: room for an area's, null when they do not matter
bool CPathArea::ReadChunks(const CPathData& file, PATHCHUNK* mcnks, uint32_t& mcnkCount, PATHCHUNK& mh2o) {
    CPathChunkReader reader(file.m_data, file.m_size);
    PATHCHUNK chunk;
    mcnkCount = 0;

    while (reader.Next(chunk)) {
        switch (chunk.token) {
            case SIffChunk::TOKEN_MCNK:
                if (mcnks && mcnkCount < MAP_CHUNKS_PER_AREA) {
                    mcnks[mcnkCount] = chunk;
                }

                mcnkCount++;
                break;

            case SIffChunk::TOKEN_MH2O:
                mh2o = chunk;
                break;

            case SIffChunk::TOKEN_MWMO:
                this->m_mapObjDefs.m_names = chunk;
                break;

            case SIffChunk::TOKEN_MWID:
                this->m_mapObjDefs.m_nameOffsets = chunk;
                break;

            case SIffChunk::TOKEN_MODF:
                this->m_mapObjDefs.m_defs = chunk;
                break;

            case SIffChunk::TOKEN_MMDX:
                this->m_doodadDefs.m_names = chunk;
                break;

            case SIffChunk::TOKEN_MMID:
                this->m_doodadDefs.m_nameOffsets = chunk;
                break;

            case SIffChunk::TOKEN_MDDF:
                this->m_doodadDefs.m_defs = chunk;
                break;
        }
    }

    return reader.IsWhole();
}

PATHAREA_RESULT CPathArea::Load(const char* map, int32_t x, int32_t y) {
    char name[PATHDATA_MAX_NAME];
    PATHCHUNK mcnks[MAP_CHUNKS_PER_AREA];
    PATHCHUNK mh2o;
    PATHCHUNK unused;
    uint32_t mcnkCount = 0;
    uint32_t unusedCount;

    SStrPrintf(name, sizeof(name), "World\\Maps\\%s\\%s_%d_%d.adt", map, map, x, y);
    bool hasRoot = this->m_root.Load(name);

    if (hasRoot && !this->ReadChunks(this->m_root, mcnks, mcnkCount, mh2o)) {
        PathReport("%s: its last chunk is cut off", name);
        return PATHAREA_BROKEN;
    }

    // Split files have the placements in the second one, also when there are none.
    bool isSplit = !this->m_mapObjDefs.m_defs.data && !this->m_doodadDefs.m_defs.data;

    if (isSplit) {
        char objects[PATHDATA_MAX_NAME];
        SStrPrintf(objects, sizeof(objects), "World\\Maps\\%s\\%s_%d_%d_obj0.adt", map, map, x, y);

        if (this->m_objects.Load(objects) && !this->ReadChunks(this->m_objects, nullptr, unusedCount, unused)) {
            PathReport("%s: its last chunk is cut off", objects);
            return PATHAREA_BROKEN;
        }

        if (!hasRoot && !this->m_objects.m_size) {
            return PATHAREA_MISSING;
        }
    }

    if (hasRoot) {
        if (mcnkCount != MAP_CHUNKS_PER_AREA) {
            PathReport("%s: it has %u MCNKs", name, mcnkCount);
            return PATHAREA_BROKEN;
        }

        this->m_terrain = new PATHTERRAIN;
        memset(this->m_terrain, 0, sizeof(PATHTERRAIN));

        // Like the client, by their order: a few old tiles have a wrong place in the chunks' headers.
        for (int32_t i = 0; i < MAP_CHUNKS_PER_AREA; i++) {
            const char* error = ReadTerrainChunk(mcnks[i], i % MAP_CHUNKS_PER_AREA_AXIS, i / MAP_CHUNKS_PER_AREA_AXIS, mh2o, isSplit, *this->m_terrain);

            if (error) {
                PathReport("%s: MCNK (%d, %d) %s", name, i % MAP_CHUNKS_PER_AREA_AXIS, i / MAP_CHUNKS_PER_AREA_AXIS, error);
                return PATHAREA_BROKEN;
            }
        }
    }

    CPathCrc crc;
    crc.Add(this->m_root.m_data, this->m_root.m_size);
    crc.Add(this->m_objects.m_data, this->m_objects.m_size);
    this->m_crc = crc.Get();
    return PATHAREA_OK;
}

bool CPathMapHeader::Load(const char* map) {
    char name[PATHDATA_MAX_NAME];
    CPathData file;
    SStrPrintf(name, sizeof(name), "World\\Maps\\%s\\%s.wdt", map, map);

    if (!file.Load(name)) {
        PathReport("%s: no such file", name);
        return false;
    }

    CPathCrc crc;
    crc.Add(file.m_data, file.m_size);
    this->m_crc = crc.Get();
    CPathChunkReader reader(file.m_data, file.m_size);
    PATHCHUNK chunk;
    PATHCHUNK names;
    const SMMapHeader* header = nullptr;
    const SMAreaInfo* infos = nullptr;
    const SMMapObjDef* def = nullptr;

    while (reader.Next(chunk)) {
        if (chunk.token == SIffChunk::TOKEN_MPHD) {
            header = chunk.Get<SMMapHeader>(0);
        } else if (chunk.token == SIffChunk::TOKEN_MAIN) {
            infos = chunk.Get<SMAreaInfo>(0, MAP_AREA_COUNT);
        } else if (chunk.token == SIffChunk::TOKEN_MWMO) {
            names = chunk;
        } else if (chunk.token == SIffChunk::TOKEN_MODF) {
            def = chunk.Get<SMMapObjDef>(0);
        }
    }

    if (!header || !infos || !reader.IsWhole()) {
        PathReport("%s: not a whole WDT", name);
        return false;
    }

    for (int32_t i = 0; i < MAP_AREA_COUNT; i++) {
        this->m_tiles[i / MAP_AREAS_PER_AXIS][i % MAP_AREAS_PER_AXIS] = (infos[i].flags & SMAreaInfo::FLAG_EXISTS) != 0;
    }

    if (header->flags & SMMapHeader::HAS_GLOBAL_WMO) {
        if (!def || !ReadName(names, 0, this->m_mapObjName)) {
            PathReport("%s: its WMO is missing", name);
            return false;
        }

        this->m_hasMapObj = true;
        this->m_mapObjDef = *def;

        // A WDT's rows are from the middle of the map, an ADT's from its corner.
        C3Vector* const vectors[] = { &this->m_mapObjDef.pos, &this->m_mapObjDef.extents.b, &this->m_mapObjDef.extents.t };

        for (uint32_t i = 0; i < ARRSIZE(vectors); i++) {
            vectors[i]->x += HALF_WORLD_SIZE;
            vectors[i]->z += HALF_WORLD_SIZE;
        }
    }

    return true;
}
