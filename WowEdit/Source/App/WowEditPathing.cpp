#include "WowEdit/Source/App/WowEditPathing.h"

#ifdef WOWDECOMP_TOOL_FEATURES

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include "Engine/Source/BlizzardCore/SFile2-Core.h"
#include "Engine/Source/ConsoleBase/ConsoleCommand.h"
#include "Engine/Source/ConsoleBase/IConsole.h"
#include "Engine/Source/Gx/CGxBuf.h"
#include "Engine/Source/Gx/CGxDevice/CGxDevice.h"
#include "Engine/Source/Gx/CGxVertexPC.h"
#include "Engine/Source/Gx/Gx.h"
#include "Engine/Source/Gxu/GxuDebugDraw.h"
#include "Engine/Source/Storm/H/stpl.h"
#include "Engine/Source/Tempest/C44Matrix.h"
#include "Engine/Source/Tempest/CImVector.h"
#include "WoW/Common/MapDefs.h"
#include "WoW/Common/PathingDefs.h"
#include "WoW/Source/WorldClient/CMap.h"
#include "WoW/Source/WorldClient/CMapArea.h"
#include "WoW/Source/WorldClient/CMapChunk.h"
#include "WoW/Source/WorldClient/World.h"

// See WowEditPathing.h.

static bool s_pathing;
// Destructible buildings (MDOS/MDSF): the state whose surfaces are drawn, -1 for all (the states overlap in space).
static int32_t s_buildingState;
// The layers (WOWEDITPATHINGLAYER). All are built, so switching one needs no reload.
static struct {
    WOWEDITPATHINGGROUP group;
    uint8_t r, g, b;
    bool on;
} s_layers[] = {
    { WOWEDITPATHINGGROUP_M2, 0x3C, 0xC8, 0xFF, true },
    { WOWEDITPATHINGGROUP_M2, 0xFF, 0xFF, 0xFF, true },
    { WOWEDITPATHINGGROUP_WMO, 0xFF, 0xDC, 0x3C, true },
    { WOWEDITPATHINGGROUP_WMO, 0xFF, 0x8C, 0x28, true },
    { WOWEDITPATHINGGROUP_WMO, 0x50, 0xFF, 0x50, true },
    { WOWEDITPATHINGGROUP_WMO, 0xFF, 0x3C, 0xC8, true },
    { WOWEDITPATHINGGROUP_WMO, 0xA4, 0x5C, 0xFF, true }, // violets: unlike the other floors and the terrain cells
    { WOWEDITPATHINGGROUP_WMO, 0xC8, 0x64, 0xFF, true },
    { WOWEDITPATHINGGROUP_WMO, 0x90, 0x80, 0xFF, true },
    { WOWEDITPATHINGGROUP_WMO, 0xDC, 0xA0, 0xFF, true },
    { WOWEDITPATHINGGROUP_WMO, 0xFF, 0xFF, 0xFF, true },
    { WOWEDITPATHINGGROUP_LINKS, 0xC8, 0xFF, 0x00, false },
    { WOWEDITPATHINGGROUP_LINKS, 0xFF, 0x28, 0x28, true },
    { WOWEDITPATHINGGROUP_LINKS, 0xA0, 0xFF, 0xFF, true },
    { WOWEDITPATHINGGROUP_LINKS, 0x60, 0x78, 0xFF, true },
    { WOWEDITPATHINGGROUP_LINKS, 0x78, 0xB0, 0xFF, true },
    { WOWEDITPATHINGGROUP_LINKS, 0xFF, 0x90, 0xB0, true },
    { WOWEDITPATHINGGROUP_GRAPH, 0xFF, 0xC0, 0xFF, false },
    { WOWEDITPATHINGGROUP_GRAPH, 0xC0, 0xFF, 0xE0, false },
    { WOWEDITPATHINGGROUP_GRAPH, 0xE0, 0xE0, 0xFF, false },
    { WOWEDITPATHINGGROUP_TERRAIN, 0xB4, 0xFF, 0xB4, true },
    { WOWEDITPATHINGGROUP_TERRAIN, 0xFF, 0x30, 0x30, true },
    { WOWEDITPATHINGGROUP_TERRAIN, 0x40, 0x98, 0xFF, true },
    { WOWEDITPATHINGGROUP_TERRAIN, 0x70, 0x70, 0xFF, true },
    { WOWEDITPATHINGGROUP_TERRAIN, 0x20, 0xE0, 0xE0, true },
    { WOWEDITPATHINGGROUP_TERRAIN, 0xFF, 0xB4, 0x20, true },
    { WOWEDITPATHINGGROUP_CONTACTS, 0xFF, 0xFF, 0x40, true },
    { WOWEDITPATHINGGROUP_CONTACTS, 0xFF, 0x90, 0x20, true },
    { WOWEDITPATHINGGROUP_CONTACTS, 0xE0, 0xD0, 0x80, true },
};
static_assert(sizeof(s_layers) / sizeof(s_layers[0]) == NUM_WOWEDITPATHINGLAYERS, "a layer without its color");

static struct {
    bool fill;
    bool outlines;
} s_groups[NUM_WOWEDITPATHINGGROUPS] = { { true, true }, { true, true }, { false, true }, { false, true }, { true, true }, { false, true } };

static bool s_through; // no depth test
// The layer the parts being built belong to.
static int32_t s_buildLayer;
static WowEditPathingInfo s_info;
// Parts outside the view frustum are skipped (pathingCull 0 draws them all, to compare).
static bool s_cull = true;

// ---- Tiles

static const float TILE_SIZE = MD_AREA_POLY_SIZE;
static const float GRID_CELL_SIZE = TILE_SIZE / PATHCELLS_PER_AREA_AXIS;
// The vertices a part's 16-bit indices reach.
static const uint32_t PART_VERTICES = 0xFFFF;
// Files read per frame, and tiles' terrain layers built, against the hitch of many tiles coming into view at once.
static const uint32_t LOADS_PER_FRAME = 4; // a tile builds in about 2 ms
static const uint32_t TERRAIN_LEAVES_PER_FRAME = 8000;
// The terrain is draped a block of chunks at a time (once all of them are loaded): its parts then cover one block, few
// and compact, which the frustum test can skip as a whole.
static const int32_t BLOCK_CHUNKS = 4; // chunks a block side
static const int32_t BLOCKS_PER_AXIS = MAP_CHUNKS_PER_AREA_AXIS / BLOCK_CHUNKS;
// Over the ground, against fighting the terrain for depth.
static const float TERRAIN_LIFT = 0.08f;
// The tick standing on a terrain contact point.
static const float CONTACT_TICK = 0.6f;

static const uint8_t FILL_ALPHA = 0x48;
static const uint8_t OUTLINE_ALPHA = 0xC0;
static const uint8_t TERRAIN_FILL_ALPHA = 0x30;
static const uint8_t TERRAIN_OUTLINE_ALPHA = 0x70;
static const uint8_t PORTAL_FILL_ALPHA = 0x50;
static const uint8_t LINE_ALPHA = 0xE0;
static const uint8_t GRAPH_ALPHA = 0xA0;
// From a point of the path graph to the ends of the cross on it
static const float GRAPH_CROSS = 0.15f;

static CImVector LayerColor(int32_t layer, uint8_t alpha) {
    return CImVector(s_layers[layer].b, s_layers[layer].g, s_layers[layer].r, alpha);
}

static int32_t FloorLayer(uint8_t flags) {
    if (!(flags & PATHSURFACE_WMO)) {
        return WOWEDITPATHINGLAYER_M2;
    }

    return WOWEDITPATHINGLAYER_WMO + (flags & (PATHSURFACE_0x01 | PATHSURFACE_EXTERIOR | PATHSURFACE_UNDER_LIQUID));
}

static_assert(WOWEDITPATHINGLAYER_WMO + (PATHSURFACE_0x01 | PATHSURFACE_EXTERIOR | PATHSURFACE_UNDER_LIQUID) == WOWEDITPATHINGLAYER_WMO_LIQUID_EXTERIOR_0x01,
    "FloorLayer: the WMO layers are in the order of the flags");

static int32_t LinkLayer(uint8_t flags) {
    if (flags & PATHLINK_BUILDING) {
        return WOWEDITPATHINGLAYER_LINK_BUILDING;
    }

    if (flags & PATHLINK_SHARED_EDGE) {
        return WOWEDITPATHINGLAYER_LINK_SHARED_EDGE;
    }

    if (flags & PATHLINK_GAP) {
        return flags & PATHLINK_STEP ? WOWEDITPATHINGLAYER_LINK_GAP_STEP : WOWEDITPATHINGLAYER_LINK_GAP;
    }

    return flags & PATHLINK_STEP ? WOWEDITPATHINGLAYER_LINK_STEP : WOWEDITPATHINGLAYER_LINK_COLLINEAR;
}

static int32_t TerrainLayer(uint8_t type) {
    switch (type) {
        case PATHCELL_STEEP:
            return WOWEDITPATHINGLAYER_TERRAIN_STEEP;
        case PATHCELL_LIQUID:
            return WOWEDITPATHINGLAYER_TERRAIN_LIQUID;
        case PATHCELL_LIQUID_M2:
            return WOWEDITPATHINGLAYER_TERRAIN_LIQUID_M2;
        case PATHCELL_LIQUID_WMO:
            return WOWEDITPATHINGLAYER_TERRAIN_LIQUID_WMO;
        case PATHCELL_COVERED:
            return WOWEDITPATHINGLAYER_TERRAIN_COVERED;
        default:
            return WOWEDITPATHINGLAYER_TERRAIN_WALKABLE;
    }
}

// Up to PART_VERTICES vertices and their triangles, then lines, in static buffers (rebuilt from the copies kept here
// when the device loses them).
struct PathingPart {
    TSGrowableArray<CGxVertexPC> vertices;
    TSGrowableArray<uint16_t> indices; // triangleIndices triangle indices, then the line indices
    TSGrowableArray<uint16_t> lines; // while the part is built: the line indices, appended to indices at its end
    uint32_t triangleIndices = 0;
    int32_t layer = 0; // WOWEDITPATHINGLAYER
    bool finished = false;
    C3Vector boundsMin; // the vertices' box, relative to the tile's origin as they are (set when finished)
    C3Vector boundsMax;
    uint32_t vertexHandle = GxuBufferCache::INVALID_HANDLE;
    uint32_t indexHandle = GxuBufferCache::INVALID_HANDLE;
};

// A leaf of the terrain quadtree (MPRR), kept from the file until the tile's ground is loaded to drape it on.
struct TerrainLeaf {
    uint16_t x; // in grid cells, x along the file's x (world -y), y along world -x
    uint16_t y;
    uint16_t size;
    uint8_t type;
    int16_t liquid; // the liquid's height in quarter yards, for the types with bit 0x08
};

struct PathingTile {
    bool read = false; // the file was looked for
    bool found = false;
    bool terrainBuilt = false;
    uint32_t tileX = 0;
    uint32_t tileY = 0;
    C3Vector origin; // the tile's corner of largest x and y, which the vertices are relative to
    TSGrowableArray<PathingPart*> parts;
    TSGrowableArray<TerrainLeaf> leaves; // by chunk: chunk c's from chunkFirst[c] to chunkFirst[c + 1]
    uint32_t chunkFirst[MAP_CHUNKS_PER_AREA + 1] = {};
    uint8_t chunkBuilt[MAP_CHUNKS_PER_AREA] = {};
    uint32_t chunksPending = 0;
    uint32_t floors = 0;
    uint32_t portals = 0;
    uint32_t links = 0; // floor polygons linked to a neighboring tile
    uint32_t terrainLeaves = 0;
    uint32_t contacts = 0; // MPRL points
    uint32_t layerCounts[NUM_WOWEDITPATHINGLAYERS] = {};
    bool hasBounds = false; // the finished parts' box
    C3Vector boundsMin;
    C3Vector boundsMax;
    uint32_t header[3] = {}; // MSHD a, b, c

    ~PathingTile() {
        for (uint32_t i = 0; i < this->parts.m_count; i++) {
            delete this->parts.m_data[i];
        }
    }
};

static PathingTile* s_tiles[MAP_AREA_COUNT];
static char s_tilesMap[256]; // CMap::mapName the tiles are of
static GxuBufferCache s_buffers;

static void ReleaseTiles() {
    s_buffers.ReleaseCache();

    for (PathingTile*& tile : s_tiles) {
        delete tile;
        tile = nullptr;
    }

    s_tilesMap[0] = '\0';
}

// ---- PM4

// A chunk of the file as the array it holds.
template <class T>
struct Pm4Chunk {
    const T* entries = nullptr;
    uint32_t count = 0;

    void Set(const uint8_t* data, uint32_t size) {
        if (!this->entries) {
            this->entries = reinterpret_cast<const T*>(data);
            this->count = size / sizeof(T);
        }
    }

    const T& operator[](uint32_t index) const {
        return this->entries[index];
    }
};

// The first chunk of each token the view reads (the files hold one of each).
struct Pm4File {
    Pm4Chunk<C3Vector> msvt;
    Pm4Chunk<uint32_t> msvi;
    Pm4Chunk<SMPathSurface> msur;
    Pm4Chunk<C3Vector> mspv;
    Pm4Chunk<uint32_t> mspi;
    Pm4Chunk<SMPathLink> mslk;
    Pm4Chunk<C3Vector> mscn;
    Pm4Chunk<SMPathContact> mprl;
    Pm4Chunk<SMPathCell> mprr;
    Pm4Chunk<SMPathBuildingState> mdos;
    Pm4Chunk<SMPathBuildingSurface> mdsf;
    Pm4Chunk<SMPathHeader> mshd;
};

static bool ParsePm4(const uint8_t* data, uint32_t size, Pm4File& file) {
    uint32_t offset = 0;
    bool version = false;

    while (offset + 8 <= size) {
        uint32_t header[2];
        memcpy(header, data + offset, sizeof(header));
        offset += 8;

        if (header[1] > size - offset) {
            return false;
        }

        const uint8_t* chunk = data + offset;

        switch (header[0]) {
            case PATHINGTOKEN_MVER:
                version = true;
                break;

            case PATHINGTOKEN_MSVT:
                file.msvt.Set(chunk, header[1]);
                break;

            case PATHINGTOKEN_MSVI:
                file.msvi.Set(chunk, header[1]);
                break;

            case PATHINGTOKEN_MSUR:
                file.msur.Set(chunk, header[1]);
                break;

            case PATHINGTOKEN_MSPV:
                file.mspv.Set(chunk, header[1]);
                break;

            case PATHINGTOKEN_MSPI:
                file.mspi.Set(chunk, header[1]);
                break;

            case PATHINGTOKEN_MSLK:
                file.mslk.Set(chunk, header[1]);
                break;

            case PATHINGTOKEN_MSCN:
                file.mscn.Set(chunk, header[1]);
                break;

            case PATHINGTOKEN_MPRL:
                file.mprl.Set(chunk, header[1]);
                break;

            case PATHINGTOKEN_MPRR:
                file.mprr.Set(chunk, header[1]);
                break;

            case PATHINGTOKEN_MDOS:
                file.mdos.Set(chunk, header[1]);
                break;

            case PATHINGTOKEN_MDSF:
                file.mdsf.Set(chunk, header[1]);
                break;

            case PATHINGTOKEN_MSHD:
                file.mshd.Set(chunk, header[1]);
                break;
        }

        offset += header[1];
    }

    return version;
}

// A stored vertex (MSVT, MSPV, MSCN: 17066.67 - world x, 17066.67 - world y, z) relative to the tile's origin.
static C3Vector ReadVertex(const Pm4Chunk<C3Vector>& chunk, uint32_t index, const C3Vector& origin) {
    const C3Vector& v = chunk[index];
    return C3Vector(HALF_WORLD_SIZE - v.x - origin.x, HALF_WORLD_SIZE - v.y - origin.y, v.z);
}

// A new element at the array's end. TSGrowableArray::New grows by a fixed chunk (256 bytes' worth), which makes filling a
// part of tens of thousands of vertices quadratic (a tile took tens of milliseconds to build): this doubles instead.
template <class T>
static T* Grow(TSGrowableArray<T>& array) {
    if (array.m_count == array.m_alloc) {
        array.Reserve(array.m_alloc > 64 ? array.m_alloc : 64, 0);
    }

    return array.New();
}

// A part of the layer being built (s_buildLayer) with room for count more vertices.
static PathingPart* PartFor(PathingTile& tile, uint32_t count) {
    for (uint32_t i = tile.parts.m_count; i-- > 0;) {
        PathingPart* part = tile.parts.m_data[i];

        if (part->finished) {
            break;
        }

        if (part->layer == s_buildLayer && part->vertices.m_count + count <= PART_VERTICES) {
            return part;
        }
    }

    PathingPart* part = new PathingPart();
    part->layer = s_buildLayer;
    *tile.parts.New() = part;
    return part;
}

// Ends the parts being built: their lines go after their triangles, and nothing is added to them after (they may be
// uploaded).
static void FinishParts(PathingTile& tile) {
    for (uint32_t i = 0; i < tile.parts.m_count; i++) {
        PathingPart* part = tile.parts.m_data[i];

        if (part->finished) {
            continue;
        }

        part->triangleIndices = part->indices.m_count;

        if (part->lines.m_count) {
            part->indices.Add(part->lines.m_count, part->lines.m_data);
            part->lines.SetCount(0);
        }

        part->finished = true;

        if (!part->vertices.m_count) {
            continue;
        }

        C3Vector& lo = part->boundsMin;
        C3Vector& hi = part->boundsMax;
        lo = hi = part->vertices.m_data[0].p;

        for (uint32_t v = 1; v < part->vertices.m_count; v++) {
            const C3Vector& p = part->vertices.m_data[v].p;
            lo.x = p.x < lo.x ? p.x : lo.x, lo.y = p.y < lo.y ? p.y : lo.y, lo.z = p.z < lo.z ? p.z : lo.z;
            hi.x = p.x > hi.x ? p.x : hi.x, hi.y = p.y > hi.y ? p.y : hi.y, hi.z = p.z > hi.z ? p.z : hi.z;
        }

        if (!tile.hasBounds) {
            tile.boundsMin = lo;
            tile.boundsMax = hi;
            tile.hasBounds = true;
        } else {
            C3Vector& tlo = tile.boundsMin;
            C3Vector& thi = tile.boundsMax;
            tlo.x = lo.x < tlo.x ? lo.x : tlo.x, tlo.y = lo.y < tlo.y ? lo.y : tlo.y, tlo.z = lo.z < tlo.z ? lo.z : tlo.z;
            thi.x = hi.x > thi.x ? hi.x : thi.x, thi.y = hi.y > thi.y ? hi.y : thi.y, thi.z = hi.z > thi.z ? hi.z : thi.z;
        }
    }
}

static uint16_t AddVertex(PathingPart& part, const C3Vector& position, CImVector color) {
    GxFormatColor(color);
    CGxVertexPC* vertex = Grow(part.vertices);
    vertex->p = position;
    vertex->c = color;
    return static_cast<uint16_t>(part.vertices.m_count - 1);
}

// A polygon: fan triangles in fill, edges in outline.
static void AddPolygon(PathingTile& tile, const C3Vector* points, uint32_t count, CImVector fill, CImVector outline) {
    PathingPart* part = PartFor(tile, 2 * count);
    uint16_t first = 0;
    uint16_t edgeFirst = 0;

    for (uint32_t i = 0; i < count; i++) {
        const uint16_t index = AddVertex(*part, points[i], fill);
        first = i ? first : index;

        if (i >= 2) {
            *Grow(part->indices) = first;
            *Grow(part->indices) = static_cast<uint16_t>(index - 1);
            *Grow(part->indices) = index;
        }
    }

    for (uint32_t i = 0; i < count; i++) {
        const uint16_t index = AddVertex(*part, points[i], outline);
        edgeFirst = i ? edgeFirst : index;
        *Grow(part->lines) = index;
        *Grow(part->lines) = i + 1 < count ? static_cast<uint16_t>(index + 1) : edgeFirst;
    }
}

static void AddLine(PathingTile& tile, const C3Vector& a, const C3Vector& b, CImVector color) {
    PathingPart* part = PartFor(tile, 2);
    *Grow(part->lines) = AddVertex(*part, a, color);
    *Grow(part->lines) = AddVertex(*part, b, color);
}

static const uint32_t MAX_POLYGON = 64;

// A polygon by its indices (MSVI into MSVT, MSPI into MSPV). False when it is none
static bool ReadPolygon(const Pm4Chunk<C3Vector>& vertices, const Pm4Chunk<uint32_t>& indices, uint32_t first, uint32_t count, const C3Vector& origin, C3Vector (&points)[MAX_POLYGON]) {
    if (count < 3 || count > MAX_POLYGON || first > indices.count || count > indices.count - first) {
        return false;
    }

    for (uint32_t i = 0; i < count; i++) {
        const uint32_t index = indices[first + i];

        if (index >= vertices.count) {
            return false;
        }

        points[i] = ReadVertex(vertices, index, origin);
    }

    return true;
}

static void AddCross(PathingTile& tile, const C3Vector& p, CImVector color) {
    AddLine(tile, C3Vector(p.x - GRAPH_CROSS, p.y, p.z), C3Vector(p.x + GRAPH_CROSS, p.y, p.z), color);
    AddLine(tile, C3Vector(p.x, p.y - GRAPH_CROSS, p.z), C3Vector(p.x, p.y + GRAPH_CROSS, p.z), color);
    AddLine(tile, C3Vector(p.x, p.y, p.z - GRAPH_CROSS), C3Vector(p.x, p.y, p.z + GRAPH_CROSS), color);
}

// The terrain quadtree (SMPathCell): the first 256 nodes are the tile's ADT chunks (row by row), the others are reached
// from them.
// The tree is minimal by type: a leaf is the largest aligned square of one type (docs/PM4.md, "Terrain: MPRR").
// Only the leaves are kept here, by chunk: their rects hold where they are.
static void ReadTerrain(PathingTile& tile, const Pm4File& file) {
    TSGrowableArray<TerrainLeaf> leaves;

    for (uint32_t i = 0; i < file.mprr.count; i++) {
        const SMPathCell& node = file.mprr[i];

        if (!node.IsLeaf()) {
            continue;
        }

        const uint8_t type = node.leaf.type;
        const uint16_t x0 = node.leaf.firstX;
        const uint16_t y0 = node.leaf.firstY;
        const uint16_t x1 = node.leaf.lastX;
        const uint16_t y1 = node.leaf.lastY;
        const uint32_t size = static_cast<uint32_t>(x1) - x0 + 1;

        if (x1 < x0 || y1 < y0 || x1 >= PATHCELLS_PER_AREA_AXIS || y1 >= PATHCELLS_PER_AREA_AXIS || static_cast<uint32_t>(y1) - y0 + 1 != size || (size & (size - 1)) || size > PATHCELLS_PER_CHUNK_AXIS) {
            continue;
        }

        tile.layerCounts[TerrainLayer(type)]++;
        TerrainLeaf* leaf = Grow(leaves);
        leaf->x = x0;
        leaf->y = y0;
        leaf->size = static_cast<uint16_t>(size);
        leaf->type = type;
        leaf->liquid = node.leaf.liquidHeight;
    }

    auto chunkOf = [](const TerrainLeaf& leaf) {
        return static_cast<uint32_t>(leaf.y / PATHCELLS_PER_CHUNK_AXIS * MAP_CHUNKS_PER_AREA_AXIS + leaf.x / PATHCELLS_PER_CHUNK_AXIS);
    };

    for (uint32_t i = 0; i < leaves.m_count; i++) {
        tile.chunkFirst[chunkOf(leaves.m_data[i]) + 1]++;
    }

    for (uint32_t c = 0; c < MAP_CHUNKS_PER_AREA; c++) {
        tile.chunkFirst[c + 1] += tile.chunkFirst[c];
        tile.chunkBuilt[c] = tile.chunkFirst[c + 1] == tile.chunkFirst[c];
        tile.chunksPending += !tile.chunkBuilt[c];
    }

    uint32_t next[MAP_CHUNKS_PER_AREA];
    memcpy(next, tile.chunkFirst, sizeof(next));
    tile.leaves.SetCount(leaves.m_count);

    for (uint32_t i = 0; i < leaves.m_count; i++) {
        tile.leaves.m_data[next[chunkOf(leaves.m_data[i])]++] = leaves.m_data[i];
    }
}

// The terrain contacts (SMPathContact): points on the ground where it meets a floor polygon.
// Drawn as a tick on the point and a line to the polygon's center (its MSCN point).
static void AddContacts(PathingTile& tile, const Pm4File& file, const TSGrowableArray<uint8_t>& hidden) {
    for (uint32_t i = 0; i < file.mprl.count; i++) {
        const SMPathContact& contact = file.mprl[i];

        if (contact.surface < hidden.m_count && hidden.m_data[contact.surface]) {
            continue;
        }

        const C3Vector& p = contact.position;
        const C3Vector point(HALF_WORLD_SIZE - p.z - tile.origin.x, HALF_WORLD_SIZE - p.x - tile.origin.y, p.y);
        s_buildLayer = contact.edge < 0 ? WOWEDITPATHINGLAYER_CONTACT_INSIDE : WOWEDITPATHINGLAYER_CONTACT_EDGE;
        AddLine(tile, point, C3Vector(point.x, point.y, point.z + CONTACT_TICK), LayerColor(s_buildLayer, LINE_ALPHA));
        tile.layerCounts[s_buildLayer]++;

        if (contact.surface < file.msur.count && contact.surface < file.mscn.count) {
            s_buildLayer = WOWEDITPATHINGLAYER_CONTACT_LINES;
            AddLine(tile, point, ReadVertex(file.mscn, contact.surface, tile.origin), LayerColor(s_buildLayer, LINE_ALPHA));
            tile.layerCounts[s_buildLayer]++;
        }

        tile.contacts++;
    }
}

static void BuildTile(PathingTile& tile, const Pm4File& file, uint32_t tileX, uint32_t tileY) {
    const uint32_t surfaces = file.msur.count;
    const uint32_t links = file.mslk.count;

    // Destructible buildings (00_00): MDSF lists their surfaces, MDOS the building state each belongs to. The states
    // overlap: only s_buildingState's are drawn (all with -1).
    TSGrowableArray<uint8_t> hidden;
    hidden.SetCount(surfaces);

    if (surfaces) {
        memset(hidden.m_data, 0, surfaces);
    }

    for (uint32_t i = 0; s_buildingState >= 0 && i < file.mdsf.count; i++) {
        const SMPathBuildingSurface& entry = file.mdsf[i];

        if (entry.surface < surfaces && entry.state < file.mdos.count && file.mdos[entry.state].state != static_cast<uint32_t>(s_buildingState)) {
            hidden.m_data[entry.surface] = 1;
        }
    }

    // Each link's owner: the surfaces' windows of MSLK are contiguous.
    TSGrowableArray<uint32_t> owner;
    owner.SetCount(links);

    for (uint32_t i = 0; i < links; i++) {
        owner.m_data[i] = UINT32_MAX;
    }

    for (uint32_t i = 0; i < surfaces; i++) {
        const SMPathSurface& surface = file.msur[i];

        for (uint32_t k = surface.firstLink; k < surface.firstLink + surface.linkCount && k < links; k++) {
            owner.m_data[k] = i;
        }
    }

    // The surfaces with a link to another tile
    TSGrowableArray<uint8_t> linked;
    linked.SetCount(surfaces);

    if (surfaces) {
        memset(linked.m_data, 0, surfaces);
    }

    for (uint32_t i = 0; i < links; i++) {
        if ((file.mslk[i].tile & 0xFFFF) != PathTileId(tileX, tileY) && owner.m_data[i] < surfaces) {
            linked.m_data[owner.m_data[i]] = 1;
        }
    }

    C3Vector points[MAX_POLYGON];

    for (uint32_t i = 0; i < surfaces; i++) {
        const SMPathSurface& surface = file.msur[i];

        if (hidden.m_data[i] || !ReadPolygon(file.msvt, file.msvi, surface.firstIndex, surface.vertexCount, tile.origin, points)) {
            continue;
        }

        s_buildLayer = FloorLayer(surface.flags);
        AddPolygon(tile, points, surface.vertexCount, LayerColor(s_buildLayer, FILL_ALPHA), LayerColor(s_buildLayer, OUTLINE_ALPHA));
        tile.layerCounts[s_buildLayer]++;
        tile.floors++;
    }

    // The outlines of those linked to another tile, over their own
    for (uint32_t i = 0; i < surfaces; i++) {
        const SMPathSurface& surface = file.msur[i];

        if (!linked.m_data[i] || hidden.m_data[i] || !ReadPolygon(file.msvt, file.msvi, surface.firstIndex, surface.vertexCount, tile.origin, points)) {
            continue;
        }

        s_buildLayer = surface.flags & PATHSURFACE_WMO ? WOWEDITPATHINGLAYER_WMO_BORDER : WOWEDITPATHINGLAYER_M2_BORDER;

        for (uint32_t v = 0; v < surface.vertexCount; v++) {
            AddLine(tile, points[v], points[(v + 1) % surface.vertexCount], LayerColor(s_buildLayer, LINE_ALPHA));
        }

        tile.layerCounts[s_buildLayer]++;
        tile.links++;
    }

    // The links: a portal (the MSPI window) as its outline and a plane, or the edge that is shared whole. Both directions
    // of a step have a portal at the same place, the step up (PATHLINK_STEP) and the step down: the steps up are drawn
    // last, over the others.
    for (uint32_t pass = 0; pass < 2; pass++) {
        for (uint32_t i = 0; i < links; i++) {
            const SMPathLink& link = file.mslk[i];
            const uint32_t from = owner.m_data[i];

            if (((link.flags & PATHLINK_STEP) != 0) != (pass == 1) || from >= surfaces || hidden.m_data[from]) {
                continue;
            }

            s_buildLayer = LinkLayer(link.flags);

            if (link.firstPortalIndex != PATHLINK_NO_PORTAL) {
                if (!ReadPolygon(file.mspv, file.mspi, link.firstPortalIndex, link.portalVertexCount, tile.origin, points)) {
                    continue;
                }

                AddPolygon(tile, points, link.portalVertexCount, LayerColor(s_buildLayer, PORTAL_FILL_ALPHA), LayerColor(s_buildLayer, LINE_ALPHA));
                tile.portals++;
            } else {
                const SMPathSurface& surface = file.msur[from];

                if (link.edge >= surface.vertexCount || !ReadPolygon(file.msvt, file.msvi, surface.firstIndex, surface.vertexCount, tile.origin, points)) {
                    continue;
                }

                AddLine(tile, points[link.edge], points[(link.edge + 1) % surface.vertexCount], LayerColor(s_buildLayer, LINE_ALPHA));
            }

            tile.layerCounts[s_buildLayer]++;
        }
    }

    // The path graph: MSCN holds each polygon's point (its area centroid, mostly), then each connection's, on its portal
    // or shared edge (MSCN[surfaces + connection]).
    const uint32_t graphPoints = file.mscn.count;

    for (uint32_t i = 0; i < graphPoints; i++) {
        if (i < surfaces && hidden.m_data[i]) {
            continue;
        }

        s_buildLayer = i < surfaces ? WOWEDITPATHINGLAYER_GRAPH_FLOORS : WOWEDITPATHINGLAYER_GRAPH_CONNECTIONS;
        AddCross(tile, ReadVertex(file.mscn, i, tile.origin), LayerColor(s_buildLayer, LINE_ALPHA));
        tile.layerCounts[s_buildLayer]++;
    }

    s_buildLayer = WOWEDITPATHINGLAYER_GRAPH_LINES;

    for (uint32_t i = 0; i < links; i++) {
        const uint32_t from = owner.m_data[i];
        const uint32_t connection = surfaces + file.mslk[i].connection;

        if (from < surfaces && from < graphPoints && connection < graphPoints && !hidden.m_data[from]) {
            AddLine(tile, ReadVertex(file.mscn, from, tile.origin), ReadVertex(file.mscn, connection, tile.origin), LayerColor(s_buildLayer, GRAPH_ALPHA));
            tile.layerCounts[s_buildLayer]++;
        }
    }

    AddContacts(tile, file, hidden);
    FinishParts(tile);

    for (uint32_t i = 0; i < 3 && file.mshd.count; i++) {
        tile.header[i] = file.mshd[0].size[i];
    }

    ReadTerrain(tile, file);
    tile.terrainLeaves = tile.leaves.m_count;
    tile.terrainBuilt = tile.chunksPending == 0;
}

// ---- Terrain

// The ground's height at a grid point of a chunk (cells from the chunk's corner, 0 to 32), on the ADT's triangles:
// four to an ADT cell, each from an edge to the cell's inner vertex.
static float GroundHeight(const CMapChunk* chunk, int32_t cellX, int32_t cellY) {
    const int32_t last = TERRAIN_TILES_PER_CHUNK_AXIS - 1;
    const int32_t c = cellX / PATHCELLS_PER_ADT_CELL > last ? last : cellX / PATHCELLS_PER_ADT_CELL;
    const int32_t r = cellY / PATHCELLS_PER_ADT_CELL > last ? last : cellY / PATHCELLS_PER_ADT_CELL;
    const float fx = static_cast<float>(cellX - c * PATHCELLS_PER_ADT_CELL) / PATHCELLS_PER_ADT_CELL;
    const float fy = static_cast<float>(cellY - r * PATHCELLS_PER_ADT_CELL) / PATHCELLS_PER_ADT_CELL;
    const float* h = chunk->height;
    const float a = h[r * TERRAIN_CHUNK_VERTEX_ROW_STRIDE + c];
    const float b = h[r * TERRAIN_CHUNK_VERTEX_ROW_STRIDE + c + 1];
    const float d = h[(r + 1) * TERRAIN_CHUNK_VERTEX_ROW_STRIDE + c];
    const float e = h[(r + 1) * TERRAIN_CHUNK_VERTEX_ROW_STRIDE + c + 1];
    const float m = h[r * TERRAIN_CHUNK_VERTEX_ROW_STRIDE + TERRAIN_VERTICES_PER_CHUNK_AXIS + c];

    // The triangle: along the edge (s, 0 to 1) and towards the center (t, 0 to 1).
    float p0;
    float p1;
    float s;
    float t;

    if (fy <= fx && fy <= 1.0f - fx) {
        p0 = a, p1 = b, s = fx, t = 2.0f * fy;
    } else if (fy >= fx && fy >= 1.0f - fx) {
        p0 = d, p1 = e, s = fx, t = 2.0f * (1.0f - fy);
    } else if (fx <= fy && fx <= 1.0f - fy) {
        p0 = a, p1 = d, s = fy, t = 2.0f * fx;
    } else {
        p0 = b, p1 = e, s = fy, t = 2.0f * (1.0f - fx);
    }

    return chunk->topLeftCoords.z + p0 * (1.0f - s - 0.5f * t) + p1 * (s - 0.5f * t) + m * t;
}

// A leaf: on the ground in squares of up to 2 cells (an ADT cell's triangles have their corners on that grid), or flat
// on its liquid; an outline around it.
static void AddLeaf(PathingTile& tile, const CMapChunk* chunk, const TerrainLeaf& leaf) {
    const int32_t chunkX = leaf.x / PATHCELLS_PER_CHUNK_AXIS * PATHCELLS_PER_CHUNK_AXIS;
    const int32_t chunkY = leaf.y / PATHCELLS_PER_CHUNK_AXIS * PATHCELLS_PER_CHUNK_AXIS;
    const int32_t step = leaf.size > 2 ? 2 : leaf.size;
    const int32_t squares = leaf.size / step;
    const int32_t side = squares + 1;
    const bool liquid = (leaf.type & PATHCELL_FLAG_LIQUID) != 0;
    s_buildLayer = TerrainLayer(leaf.type);
    const CImVector fill = LayerColor(s_buildLayer, TERRAIN_FILL_ALPHA);
    const CImVector outline = LayerColor(s_buildLayer, TERRAIN_OUTLINE_ALPHA);
    PathingPart* part = PartFor(tile, static_cast<uint32_t>(side * side + 4 * squares));
    const uint16_t first = static_cast<uint16_t>(part->vertices.m_count);

    for (int32_t j = 0; j < side; j++) {
        for (int32_t i = 0; i < side; i++) {
            const int32_t cellX = leaf.x + i * step;
            const int32_t cellY = leaf.y + j * step;
            const float z = liquid ? leaf.liquid / 4.0f : GroundHeight(chunk, cellX - chunkX, cellY - chunkY);
            AddVertex(*part, C3Vector(-cellY * GRID_CELL_SIZE, -cellX * GRID_CELL_SIZE, z + TERRAIN_LIFT), fill);
        }
    }

    for (int32_t j = 0; j < squares; j++) {
        for (int32_t i = 0; i < squares; i++) {
            const uint16_t v00 = static_cast<uint16_t>(first + j * side + i);
            const uint16_t v10 = static_cast<uint16_t>(v00 + 1);
            const uint16_t v01 = static_cast<uint16_t>(v00 + side);
            const uint16_t v11 = static_cast<uint16_t>(v01 + 1);
            // The diagonal through the ADT cell's center, as its triangles run.
            const int32_t cellX = leaf.x + i * step;
            const int32_t cellY = leaf.y + j * step;
            const bool lowX = cellX % PATHCELLS_PER_ADT_CELL < PATHCELLS_PER_ADT_CELL / 2;
            const bool lowY = cellY % PATHCELLS_PER_ADT_CELL < PATHCELLS_PER_ADT_CELL / 2;
            const uint16_t mainDiagonal[6] = { v00, v10, v11, v00, v11, v01 };
            const uint16_t otherDiagonal[6] = { v00, v10, v01, v10, v11, v01 };
            const uint16_t* triangles = lowX == lowY ? mainDiagonal : otherDiagonal;

            for (int32_t k = 0; k < 6; k++) {
                *Grow(part->indices) = triangles[k];
            }
        }
    }

    // The outline: the border's grid points, around.
    const uint16_t ring = static_cast<uint16_t>(part->vertices.m_count);
    const int32_t perimeter = 4 * squares;

    for (int32_t k = 0; k < perimeter; k++) {
        const int32_t edge = k / squares;
        const int32_t along = k % squares;
        const int32_t i = edge == 0 ? along : edge == 1 ? squares : edge == 2 ? squares - along : 0;
        const int32_t j = edge == 0 ? 0 : edge == 1 ? along : edge == 2 ? squares : squares - along;
        CGxVertexPC vertex = part->vertices.m_data[first + j * side + i];
        AddVertex(*part, vertex.p, outline);
        *Grow(part->lines) = static_cast<uint16_t>(ring + k);
        *Grow(part->lines) = static_cast<uint16_t>(ring + (k + 1) % perimeter);
    }
}

// Drapes the tile's terrain leaves on its ground, a block of chunks at a time once the client has loaded all of the
// block's chunks (each leaf lies in one chunk: the quadtree's roots are the chunks). Returns the leaves built.
static uint32_t BuildTerrain(PathingTile& tile, uint32_t budget) {
    CMapArea* area = CMap::GetArea(static_cast<int32_t>(tile.tileX), static_cast<int32_t>(tile.tileY));

    if (!area) {
        return 0;
    }

    uint32_t built = 0;

    for (int32_t block = 0; block < BLOCKS_PER_AXIS * BLOCKS_PER_AXIS && built < budget; block++) {
        const int32_t x0 = block % BLOCKS_PER_AXIS * BLOCK_CHUNKS;
        const int32_t y0 = block / BLOCKS_PER_AXIS * BLOCK_CHUNKS;
        const CMapChunk* chunks[BLOCK_CHUNKS * BLOCK_CHUNKS] = {};
        bool pending = false;
        bool ready = true;

        for (int32_t k = 0; k < BLOCK_CHUNKS * BLOCK_CHUNKS && ready; k++) {
            const int32_t cx = x0 + k % BLOCK_CHUNKS;
            const int32_t cy = y0 + k / BLOCK_CHUNKS;

            if (tile.chunkBuilt[cx + cy * MAP_CHUNKS_PER_AREA_AXIS]) {
                continue;
            }

            pending = true;
            chunks[k] = area->GetChunk(cx, cy);
            ready = chunks[k] && chunks[k]->height;
        }

        if (!pending || !ready) {
            continue;
        }

        for (int32_t k = 0; k < BLOCK_CHUNKS * BLOCK_CHUNKS; k++) {
            if (!chunks[k]) {
                continue;
            }

            const uint32_t c = static_cast<uint32_t>(x0 + k % BLOCK_CHUNKS + (y0 + k / BLOCK_CHUNKS) * MAP_CHUNKS_PER_AREA_AXIS);

            for (uint32_t i = tile.chunkFirst[c]; i < tile.chunkFirst[c + 1]; i++) {
                AddLeaf(tile, chunks[k], tile.leaves.m_data[i]);
            }

            built += tile.chunkFirst[c + 1] - tile.chunkFirst[c];
            tile.chunkBuilt[c] = 1;
            tile.chunksPending--;
        }

        FinishParts(tile);
    }

    if (!tile.chunksPending) {
        tile.leaves.SetCount(0);
        tile.terrainBuilt = true;
    }

    return built;
}

// World\Maps\<map>\<map>_<xx>_<yy>.pm4: Blizzard's server data names the tiles with two digits (development_00_00.pm4),
// where the ADTs have none (development_0_0.adt); with adtNaming, the ADT's way (WowEditTilePath).
static void TilePath(uint32_t tileX, uint32_t tileY, char (&path)[260], bool adtNaming = false) {
    snprintf(path, sizeof(path), adtNaming ? "%s\\%s_%u_%u.pm4" : "%s\\%s_%02u_%02u.pm4", CMap::mapPath, CMap::mapName, tileX, tileY);
}

static void ReadTile(PathingTile& tile, uint32_t tileX, uint32_t tileY) {
    tile.read = true;
    tile.tileX = tileX;
    tile.tileY = tileY;
    // File x counts tiles along world y, file y along world x, both down from the map's corner.
    tile.origin = C3Vector(HALF_WORLD_SIZE - static_cast<float>(tileY) * TILE_SIZE, HALF_WORLD_SIZE - static_cast<float>(tileX) * TILE_SIZE, 0.0f);

    char path[260];
    TilePath(tileX, tileY, path);
    SFileImpl* file = nullptr;

    if (!SFileOpenFile(path, &file)) {
        TilePath(tileX, tileY, path, true);

        if (!SFileOpenFile(path, &file)) {
            return;
        }
    }

    const uint32_t size = SFileGetFileSize(file, nullptr);
    uint8_t* data = size ? new uint8_t[size] : nullptr;
    uint32_t read = 0;
    const bool complete = data && SFileReadFile(file, data, size, &read, nullptr, 0) && read == size;
    SFileCloseFile(file);

    Pm4File pm4;

    if (complete && ParsePm4(data, size, pm4)) {
        tile.found = true;
        BuildTile(tile, pm4, tileX, tileY);
    }

    delete[] data;
}

// ---- Drawing

static void UploadPart(PathingPart& part) {
    if (!s_buffers.Exists(part.vertexHandle)) {
        part.vertexHandle = s_buffers.CreateBuffer(part.vertexHandle, GxPoolTarget_Vertex, sizeof(CGxVertexPC), part.vertices.m_count);
        CGxBuf* buf = s_buffers.AcquireBuffer(part.vertexHandle);

        if (char* data = g_theGxDevicePtr->BufLock(buf)) {
            memcpy(data, part.vertices.m_data, part.vertices.m_count * sizeof(CGxVertexPC));
        }

        g_theGxDevicePtr->BufUnlock(buf, 0);
        buf->m_hasData = 1;
        s_buffers.ReleaseBuffer(part.vertexHandle);
    }

    if (!s_buffers.Exists(part.indexHandle)) {
        part.indexHandle = s_buffers.CreateBuffer(part.indexHandle, GxPoolTarget_Index, sizeof(uint16_t), part.indices.m_count);
        CGxBuf* buf = s_buffers.AcquireBuffer(part.indexHandle);

        if (char* data = g_theGxDevicePtr->BufLock(buf)) {
            memcpy(data, part.indices.m_data, part.indices.m_count * sizeof(uint16_t));
        }

        g_theGxDevicePtr->BufUnlock(buf, 0);
        buf->m_hasData = 1;
        s_buffers.ReleaseBuffer(part.indexHandle);
    }
}

// The view frustum's side and far planes, in the view-origin-relative space the tiles are drawn in: a point p is
// inside a plane when n.p + d >= 0. Taken from the view-projection matrix (row vectors: clip = p * M), whose clip
// space has -w <= x, y <= w and z <= w whatever the API's near plane convention (the near plane is left out: the
// side planes meet behind the camera).
struct PathingPlane {
    float x, y, z, d;
};

static PathingPlane s_planes[5];

static void SetFrustum() {
    C44Matrix m;
    GxXformViewProj(m);
    const float col[4][4] = {
        { m.a0, m.b0, m.c0, m.d0 },
        { m.a1, m.b1, m.c1, m.d1 },
        { m.a2, m.b2, m.c2, m.d2 },
        { m.a3, m.b3, m.c3, m.d3 },
    };
    const float sign[5] = { 1.0f, -1.0f, 1.0f, -1.0f, -1.0f };
    const int32_t axis[5] = { 0, 0, 1, 1, 2 };

    for (int32_t i = 0; i < 5; i++) {
        const float* w = col[3];
        const float* a = col[axis[i]];
        s_planes[i] = { w[0] + sign[i] * a[0], w[1] + sign[i] * a[1], w[2] + sign[i] * a[2], w[3] + sign[i] * a[3] };
    }
}

// Whether the box, moved by offset, is entirely outside a frustum plane.
static bool OutsideFrustum(const C3Vector& lo, const C3Vector& hi, const C3Vector& offset) {
    for (const PathingPlane& plane : s_planes) {
        // The box's corner farthest along the plane's normal.
        const float x = (plane.x >= 0.0f ? hi.x : lo.x) + offset.x;
        const float y = (plane.y >= 0.0f ? hi.y : lo.y) + offset.y;
        const float z = (plane.z >= 0.0f ? hi.z : lo.z) + offset.z;

        if (plane.x * x + plane.y * y + plane.z * z + plane.d < 0.0f) {
            return true;
        }
    }

    return false;
}

// This frame's drawing, for the status line and the Pathing tool window.
static uint32_t s_partsInView;
static uint32_t s_partsDrawn;
static uint32_t s_drawCalls;
static uint32_t s_trianglesDrawn;
static uint32_t s_linesDrawn;

static void DrawPart(PathingPart& part, const C3Vector& offset) {
    if (!part.finished || !part.vertices.m_count || !part.indices.m_count || !s_layers[part.layer].on) {
        return;
    }

    s_partsInView++;

    if (s_cull && OutsideFrustum(part.boundsMin, part.boundsMax, offset)) {
        return;
    }

    // What has only lines is shown with its layer.
    const auto& group = s_groups[s_layers[part.layer].group];
    const bool triangles = part.triangleIndices && group.fill;
    const bool lines = !part.triangleIndices || group.outlines;

    if (!triangles && !lines) {
        return;
    }

    UploadPart(part);
    s_partsDrawn++;

    if (!s_buffers.Exists(part.vertexHandle) || !s_buffers.Exists(part.indexHandle)) {
        return;
    }

    CGxBuf* vertexBuf = s_buffers.AcquireBuffer(part.vertexHandle);
    CGxBuf* indexBuf = s_buffers.AcquireBuffer(part.indexHandle);
    GxPrimVertexPtr(vertexBuf, GxVBF_PC);
    g_theGxDevicePtr->PrimIndexPtr(indexBuf);

    CGxBatch batch;
    batch.m_minIndex = 0;
    batch.m_maxIndex = part.vertices.m_count - 1;

    if (triangles) {
        batch.m_primType = GxPrim_Triangles;
        batch.m_start = 0;
        batch.m_count = part.triangleIndices;
        g_theGxDevicePtr->Draw(&batch, 1);
        s_drawCalls++;
        s_trianglesDrawn += part.triangleIndices / 3;
    }

    if (lines && part.indices.m_count > part.triangleIndices) {
        batch.m_primType = GxPrim_Lines;
        batch.m_start = part.triangleIndices;
        batch.m_count = part.indices.m_count - part.triangleIndices;
        g_theGxDevicePtr->Draw(&batch, 1);
        s_drawCalls++;
        s_linesDrawn += batch.m_count / 2;
    }

    s_buffers.ReleaseBuffer(part.indexHandle);
    s_buffers.ReleaseBuffer(part.vertexHandle);
}

// Depth bias against the surfaces the floor runs along (GxRs_PolygonOffset units, as the debug draw's lines).
static const float PATHING_DEPTH_BIAS = 2.0f / 65536.0f;

void WowEditSetPathing(bool show) {
    s_pathing = show;

    // Read the files again when turned on, for the ones copied in meanwhile.
    if (show) {
        ReleaseTiles();
    }
}

bool WowEditGetPathing() {
    return s_pathing;
}

void WowEditSetPathingLayer(int32_t layer, bool on) {
    if (layer >= 0 && layer < NUM_WOWEDITPATHINGLAYERS) {
        s_layers[layer].on = on;
    }
}

bool WowEditGetPathingLayer(int32_t layer) {
    return layer >= 0 && layer < NUM_WOWEDITPATHINGLAYERS && s_layers[layer].on;
}

WOWEDITPATHINGGROUP WowEditGetPathingLayerGroup(int32_t layer) {
    return s_layers[layer].group;
}

CImVector WowEditGetPathingLayerColor(int32_t layer) {
    return LayerColor(layer, 0xFF);
}

void WowEditSetPathingGroup(WOWEDITPATHINGGROUP group, bool on) {
    for (auto& layer : s_layers) {
        if (layer.group == group) {
            layer.on = on;
        }
    }
}

void WowEditSetPathingFill(WOWEDITPATHINGGROUP group, bool on) {
    s_groups[group].fill = on;
}

bool WowEditGetPathingFill(WOWEDITPATHINGGROUP group) {
    return s_groups[group].fill;
}

void WowEditSetPathingOutlines(WOWEDITPATHINGGROUP group, bool on) {
    s_groups[group].outlines = on;
}

bool WowEditGetPathingOutlines(WOWEDITPATHINGGROUP group) {
    return s_groups[group].outlines;
}

void WowEditSetPathingThrough(bool on) {
    s_through = on;
}

bool WowEditGetPathingThrough() {
    return s_through;
}

void WowEditSetPathingCull(bool on) {
    s_cull = on;
}

bool WowEditGetPathingCull() {
    return s_cull;
}

void WowEditSetPathingBuildingState(int32_t state) {
    if (state != s_buildingState) {
        s_buildingState = state;
        ReleaseTiles(); // the hidden surfaces are left out when a tile is built
    }
}

int32_t WowEditGetPathingBuildingState() {
    return s_buildingState;
}

const WowEditPathingInfo& WowEditGetPathingInfo() {
    return s_info;
}

// pathingState [n]: the destructible building state drawn (0 intact, 1..3 the MDBH alternatives, -1 all).
static int32_t CommandPathingState(const char* command, const char* arguments) {
    if (arguments && *arguments) {
        WowEditSetPathingBuildingState(atoi(arguments));
    }

    ConsolePrintf("pathingState %d (0 intact, 1-3 the alternative models, -1 all states)", s_buildingState);
    return 1;
}

// pathingGraph [0|1]: the MSCN path graph on or off; without a value it flips.
static int32_t CommandPathingGraph(const char* command, const char* arguments) {
    const bool graph = arguments && *arguments ? atoi(arguments) != 0 : !s_layers[WOWEDITPATHINGLAYER_GRAPH_LINES].on;
    WowEditSetPathingGroup(WOWEDITPATHINGGROUP_GRAPH, graph);
    ConsolePrintf("pathingGraph %d", graph ? 1 : 0);
    return 1;
}

// pathingCull [0|1]: the frustum test on or off (off draws every part of the tiles within the far clip); without a
// value it flips.
static int32_t CommandPathingCull(const char* command, const char* arguments) {
    s_cull = arguments && *arguments ? atoi(arguments) != 0 : !s_cull;
    ConsolePrintf("pathingCull %d", s_cull ? 1 : 0);
    return 1;
}

void WowEditPathingInitialize() {
    static bool registered;

    if (!registered) {
        registered = true;
        ConsoleCommandRegister("pathingState", CommandPathingState, CATEGORY_DEBUG, "WowEdit: pathingState [n]: destructible state drawn (-1 all)");
        ConsoleCommandRegister("pathingGraph", CommandPathingGraph, CATEGORY_DEBUG, "WowEdit: pathingGraph [0|1]: the MSCN path graph");
        ConsoleCommandRegister("pathingCull", CommandPathingCull, CATEGORY_DEBUG, "WowEdit: pathingCull [0|1]: skip the parts out of view");
    }
}

static int32_t TileIndex(float coordinate) {
    return static_cast<int32_t>(floorf((HALF_WORLD_SIZE - coordinate) / TILE_SIZE));
}

void WowEditDrawPathing(const C3Vector& camera, const C3Vector& viewOrigin) {
    if (!s_pathing) {
        return;
    }

    if (strcmp(s_tilesMap, CMap::mapName) != 0) {
        ReleaseTiles();
        snprintf(s_tilesMap, sizeof(s_tilesMap), "%s", CMap::mapName);
    }

    // The tiles within the far clip, around the camera's.
    const float reach = World::farClip;
    const int32_t minX = TileIndex(camera.y + reach) < 0 ? 0 : TileIndex(camera.y + reach);
    const int32_t maxX = TileIndex(camera.y - reach) >= MAP_AREAS_PER_AXIS ? MAP_AREAS_PER_AXIS - 1 : TileIndex(camera.y - reach);
    const int32_t minY = TileIndex(camera.x + reach) < 0 ? 0 : TileIndex(camera.x + reach);
    const int32_t maxY = TileIndex(camera.x - reach) >= MAP_AREAS_PER_AXIS ? MAP_AREAS_PER_AXIS - 1 : TileIndex(camera.x - reach);
    const int32_t cameraX = TileIndex(camera.y);
    const int32_t cameraY = TileIndex(camera.x);
    uint32_t loads = 0;
    uint32_t terrainBuilds = 0;
    uint32_t tiles = 0;
    uint32_t floors = 0;
    uint32_t portals = 0;
    uint32_t leaves = 0;

    CGxDevice* device = g_theGxDevicePtr;
    device->RsPush();
    device->RsSet(GxRs_DepthTest, s_through ? 0 : 1);
    device->RsSet(GxRs_DepthFunc, static_cast<int32_t>(GxCmp_LEqual));
    device->RsSet(GxRs_DepthWrite, 0);
    device->RsSet(GxRs_PolygonOffset, PATHING_DEPTH_BIAS);
    device->RsSet(GxRs_Lighting, 0);
    device->RsSet(GxRs_ColorWrite, static_cast<int32_t>(GxColorWrite_All));
    device->RsSet(GxRs_Fog, 0);
    device->RsSet(GxRs_Culling, 0);
    device->RsSet(GxRs_VertexShader, static_cast<void*>(nullptr));
    device->RsSet(GxRs_PixelShader, static_cast<void*>(nullptr));
    device->RsSet(GxRs_Texture0, static_cast<void*>(nullptr));
    device->RsSet(GxRs_BlendingMode, static_cast<int32_t>(GxBlend_Alpha));
    GxRsDefault(GxRs_AlphaRef);

    SetFrustum();
    s_partsInView = 0;
    s_partsDrawn = 0;
    s_drawCalls = 0;
    s_trianglesDrawn = 0;
    s_linesDrawn = 0;

    // Nearest tiles first, so those load first.
    const int32_t radius = (maxX - minX > maxY - minY ? maxX - minX : maxY - minY) + 1;

    for (int32_t ring = 0; ring <= radius; ring++) {
        for (int32_t y = cameraY - ring; y <= cameraY + ring; y++) {
            for (int32_t x = cameraX - ring; x <= cameraX + ring; x++) {
                const bool edge = y == cameraY - ring || y == cameraY + ring || x == cameraX - ring || x == cameraX + ring;

                if (!edge || x < minX || x > maxX || y < minY || y > maxY) {
                    continue;
                }

                PathingTile*& tile = s_tiles[x + y * MAP_AREAS_PER_AXIS];

                if (!tile) {
                    if (loads >= LOADS_PER_FRAME) {
                        continue;
                    }

                    tile = new PathingTile();
                    ReadTile(*tile, static_cast<uint32_t>(x), static_cast<uint32_t>(y));
                    loads++;
                }

                if (!tile->found) {
                    continue;
                }

                if (!tile->terrainBuilt && terrainBuilds < TERRAIN_LEAVES_PER_FRAME) {
                    terrainBuilds += BuildTerrain(*tile, TERRAIN_LEAVES_PER_FRAME - terrainBuilds);
                }

                tiles++;
                floors += tile->floors;
                portals += tile->portals;
                leaves += tile->terrainLeaves;

                // The tile's box first, then each part's.
                const C3Vector offset(tile->origin.x - viewOrigin.x, tile->origin.y - viewOrigin.y, -viewOrigin.z);

                if (!tile->hasBounds) {
                    continue;
                }

                if (s_cull && OutsideFrustum(tile->boundsMin, tile->boundsMax, offset)) {
                    s_partsInView += tile->parts.m_count;
                    continue;
                }

                C44Matrix world;
                world.Translate(offset);
                device->XformPushAndSet(GxXform_World, world);

                for (uint32_t i = 0; i < tile->parts.m_count; i++) {
                    DrawPart(*tile->parts.m_data[i], offset);
                }

                GxXformPop(GxXform_World);
            }
        }
    }

    device->RsPop();

    // What the Pathing tool window shows (WowEditGetPathingInfo).
    WowEditPathingInfo& info = s_info;
    info = WowEditPathingInfo();
    info.tileX = cameraX;
    info.tileY = cameraY;
    info.tilesInView = tiles;
    info.floorsInView = floors;
    info.portalsInView = portals;
    info.terrainCellsInView = leaves;
    info.partsInView = s_partsInView;
    info.partsDrawn = s_partsDrawn;
    info.drawCalls = s_drawCalls;
    info.trianglesDrawn = s_trianglesDrawn;
    info.linesDrawn = s_linesDrawn;

    // GxuDebugDrawText's text holds 128 characters: a line each.
    char status[2][128];
    status[1][0] = '\0';

    if (cameraX >= 0 && cameraX < MAP_AREAS_PER_AXIS && cameraY >= 0 && cameraY < MAP_AREAS_PER_AXIS) {
        const PathingTile* here = s_tiles[cameraX + cameraY * MAP_AREAS_PER_AXIS];
        info.read = here && here->read;
        info.found = here && here->found;
        TilePath(static_cast<uint32_t>(cameraX), static_cast<uint32_t>(cameraY), info.path);

        if (here && here->found) {
            info.floors = here->floors;
            info.portals = here->portals;
            info.terrainCells = here->terrainLeaves;
            info.chunksWaiting = here->chunksPending;
            info.contacts = here->contacts;
            memcpy(info.layerCounts, here->layerCounts, sizeof(info.layerCounts));
            memcpy(info.header, here->header, sizeof(info.header));
        }

        if (here && here->read && !here->found) {
            char path[260];
            TilePath(static_cast<uint32_t>(cameraX), static_cast<uint32_t>(cameraY), path);
            snprintf(status[0], sizeof(status[0]), "Pathing: no file for this tile (project folder or MPQs), %u tiles in view", tiles);
            snprintf(status[1], sizeof(status[1]), "%s", path);
        } else if (here && here->found) {
            snprintf(status[0], sizeof(status[0]), "Pathing tile %d_%d: %u floors (%u to a neighbor), %u portals, %u terrain cells (%u chunks waiting), %u contacts",
                cameraX, cameraY, here->floors, here->links, here->portals, here->terrainLeaves, here->chunksPending, here->contacts);
            snprintf(status[1], sizeof(status[1]), "In view: %u tiles, %u floors, %u portals, %u cells; drawn: %u/%u parts, %u calls, %uk tris, %uk lines",
                tiles, floors, portals, leaves, s_partsDrawn, s_partsInView, s_drawCalls, s_trianglesDrawn / 1000, s_linesDrawn / 1000);
        } else {
            snprintf(status[0], sizeof(status[0]), "Pathing: reading...");
        }
    } else {
        snprintf(status[0], sizeof(status[0]), "Pathing: outside the map's tiles.");
    }

    // With a shadow, for light ground.
    for (int32_t i = 0; i < 2; i++) {
        const float y = 0.925f + 0.025f * i;
        GxuDebugDrawText(status[i], 0.0215f, y + 0.0015f, CImVector(0x00, 0x00, 0x00, 0xFF));
        GxuDebugDrawText(status[i], 0.02f, y, CImVector(0xFF, 0xFF, 0xFF, 0xFF));
    }
}

#endif
