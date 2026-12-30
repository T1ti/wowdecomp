#include "PathFile.h"
#include "PathFloorLinks.h"
#include "PathVertexPool.h"

// ---- Surfaces

// Vertices of the very same place are one in the file, in the order of their first use. -0 is 0.
class CPathVertexSet {
    public:
    explicit CPathVertexSet(TSGrowableArray<C3Vector>& vertices) : m_vertices(vertices) {
    }

    uint32_t Add(const C3Vector& vertex) {
        uint32_t hash = CPathVertexHash::Hash(GetBits(vertex.x), GetBits(vertex.y), GetBits(vertex.z));

        for (uint32_t i = this->m_hash.First(hash); i != CPathVertexHash::END; i = this->m_hash.Next(i)) {
            if (this->m_vertices[i] == vertex) {
                return i;
            }
        }

        this->m_hash.Add(hash);
        *NewElement(this->m_vertices) = vertex;
        return this->m_vertices.Count() - 1;
    }

    private:
    TSGrowableArray<C3Vector>& m_vertices;
    CPathVertexHash m_hash;

    static uint32_t GetBits(float value) {
        uint32_t bits;
        value += 0.0f;
        memcpy(&bits, &value, sizeof(bits));
        return bits;
    }
};

static uint32_t GetWholeYards(float low, float high) {
    return static_cast<int32_t>(static_cast<double>(high) - low) + 1;
}

bool CPathFile::SetSurfaces(CPathFloorList& floors, const CAaBox& box) {
    if (floors.Count() > PATHSURFACE_MAX_SURFACES) {
        return false;
    }

    // The order of the ADT placements
    this->m_header.size[0] = GetWholeYards(box.b.y, box.t.y);
    this->m_header.size[1] = GetWholeYards(box.b.z, box.t.z);
    this->m_header.size[2] = GetWholeYards(box.b.x, box.t.x);

    CPathVertexSet vertices(this->m_vertices);
    CPathVertexPool portals(floors.GetTree());
    CPathVertexPool connections(floors.GetTree());

    for (CPathFloor* floor = floors.Head(); floor; floor = floors.Next(floor)) {
        SMPathSurface* surface = NewElement(this->m_surfaces);
        surface->flags = floor->m_flags;
        surface->vertexCount = static_cast<uint8_t>(floor->m_vertices.Count());
        surface->linkCount = static_cast<uint8_t>(floor->m_links.Count() < PATHSURFACE_MAX_LINKS ? floor->m_links.Count() : PATHSURFACE_MAX_LINKS);
        surface->unused_0003 = 0;
        surface->normal = floor->m_plane.n;
        surface->distance = floor->m_plane.d;
        surface->firstIndex = this->m_indices.Count();
        surface->firstLink = this->m_links.Count();
        surface->height = floor->m_height;
        *NewElement(this->m_graphPoints) = floor->m_point;

        for (uint32_t i = 0; i < floor->m_vertices.Count(); i++) {
            *NewElement(this->m_indices) = vertices.Add(floor->m_vertices[i]);
        }

        portals.SetFloor(floor);
        connections.SetFloor(floor);

        for (uint32_t i = 0; i < surface->linkCount; i++) {
            const PATHFLOORLINK& from = floor->m_links[i];
            SMPathLink* link = NewElement(this->m_links);
            memset(link, 0, sizeof(*link));
            link->flags = from.flags;
            link->edge = from.edge;
            link->firstPortalIndex = from.portal.Count() ? this->m_portalIndices.Count() : PATHLINK_NO_PORTAL;
            link->portalVertexCount = from.portal.Count();
            link->tile = from.target->m_tile;
            link->surface = static_cast<uint16_t>(from.target->m_surface);
            link->unknown_0012 = 0x8000;

            for (uint32_t j = 0; j < from.portal.Count(); j++) {
                *NewElement(this->m_portalIndices) = portals.Add(from.portal[j]);
            }

            link->connection = connections.Add(GetLinkPoint(floor, from));
        }
    }

    this->m_portalVertices.Add(portals.GetVertices().m_count, portals.GetVertices().m_data);
    this->m_graphPoints.Add(connections.GetVertices().m_count, connections.GetVertices().m_data);
    return true;
}

void CPathFile::KeepSurfaces() {
    this->m_portalVertices.Clear();
    this->m_portalIndices.Clear();
    this->m_graphPoints.Clear();
    this->m_links.Clear();
}

// ---- Bytes

static bool HasCrc(uint32_t version) {
    return version == PATHINGVERSION_6_0;
}

static void AddBytes(TSGrowableArray<uint8_t>& data, const void* bytes, uint32_t size) {
    if (data.UnusedCount() < size) {
        data.Reserve(size > data.Count() ? size : data.Count(), 0);
    }

    data.Add(size, static_cast<const uint8_t*>(bytes));
}

static void AddChunk(TSGrowableArray<uint8_t>& data, uint32_t token, const void* bytes, uint32_t size) {
    const uint32_t header[2] = { token, size };
    AddBytes(data, header, sizeof(header));
    AddBytes(data, bytes, size);
}

template <class T>
static void AddChunk(TSGrowableArray<uint8_t>& data, uint32_t token, const TSGrowableArray<T>& entries) {
    AddChunk(data, token, entries.m_data, entries.m_count * sizeof(T));
}

void CPathFile::Write(TSGrowableArray<uint8_t>& data) const {
    AddChunk(data, PATHINGTOKEN_MVER, &this->m_version, sizeof(this->m_version));

    if (HasCrc(this->m_version)) {
        AddChunk(data, PATHINGTOKEN_MCRC, &this->m_crc, sizeof(this->m_crc));
    }

    if (this->m_isTile) {
        AddChunk(data, PATHINGTOKEN_MPRL, this->m_contacts);
        AddChunk(data, PATHINGTOKEN_MPRR, this->m_cells);

        AddChunk(data, PATHINGTOKEN_MDBH, &this->m_buildings.m_count, sizeof(uint32_t));

        for (uint32_t i = 0; i < this->m_buildings.m_count; i++) {
            const PATHBUILDING& building = this->m_buildings.m_data[i];
            AddChunk(data, PATHINGTOKEN_MDBI, &building.uniqueId, sizeof(building.uniqueId));

            for (uint32_t j = 0; j < ARRSIZE(building.states); j++) {
                uint32_t length = static_cast<uint32_t>(SStrLen(building.states[j]));
                AddChunk(data, PATHINGTOKEN_MDBF, building.states[j], length ? length + 1 : 0);
            }
        }
    }

    AddChunk(data, PATHINGTOKEN_MSHD, &this->m_header, sizeof(this->m_header));
    AddChunk(data, PATHINGTOKEN_MSPV, this->m_portalVertices);
    AddChunk(data, PATHINGTOKEN_MSPI, this->m_portalIndices);
    AddChunk(data, PATHINGTOKEN_MSCN, this->m_graphPoints);
    AddChunk(data, PATHINGTOKEN_MSLK, this->m_links);
    AddChunk(data, PATHINGTOKEN_MSVT, this->m_vertices);
    AddChunk(data, PATHINGTOKEN_MSVI, this->m_indices);
    AddChunk(data, PATHINGTOKEN_MSUR, this->m_surfaces);

    if (this->m_isTile) {
        AddChunk(data, PATHINGTOKEN_MDOS, this->m_buildingStates);
        AddChunk(data, PATHINGTOKEN_MDSF, this->m_buildingSurfaces);
    }
}

template <class T>
static bool SetEntries(const PATHCHUNK& chunk, TSGrowableArray<T>& entries) {
    entries.SetCount(0);
    entries.Reserve(chunk.size / sizeof(T), 0);
    entries.Add(chunk.size / sizeof(T), reinterpret_cast<const T*>(chunk.data));
    return chunk.size % sizeof(T) == 0;
}

template <class T>
static bool SetEntry(const PATHCHUNK& chunk, T& entry) {
    if (chunk.size == sizeof(T)) {
        entry = *chunk.Get<T>(0);
    }

    return chunk.size == sizeof(T);
}

bool CPathFile::ReadSurfaces(const uint8_t* data, uint32_t size) {
    CPathChunkReader reader(data, size);
    PATHCHUNK chunk;
    bool isSound = size != 0;

    while (isSound && reader.Next(chunk)) {
        switch (chunk.token) {
            case PATHINGTOKEN_MVER:
                isSound = SetEntry(chunk, this->m_version);
                break;

            case PATHINGTOKEN_MCRC:
                isSound = SetEntry(chunk, this->m_crc);
                break;

            case PATHINGTOKEN_MSVT:
                isSound = SetEntries(chunk, this->m_vertices);
                break;

            case PATHINGTOKEN_MSVI:
                isSound = SetEntries(chunk, this->m_indices);
                break;

            case PATHINGTOKEN_MSUR:
                isSound = SetEntries(chunk, this->m_surfaces);
                break;
        }
    }

    for (uint32_t i = 0; isSound && i < this->m_indices.Count(); i++) {
        isSound = this->m_indices[i] < this->m_vertices.Count();
    }

    for (uint32_t i = 0; isSound && i < this->m_surfaces.Count(); i++) {
        const SMPathSurface& surface = this->m_surfaces[i];
        isSound = static_cast<uint64_t>(surface.firstIndex) + surface.vertexCount <= this->m_indices.Count();
    }

    return isSound && reader.IsWhole();
}

// ---- On disk

bool CPathFile::Save(const char* project, const char* name, uint32_t* crc) const {
    TSGrowableArray<uint8_t> data;
    this->Write(data);

    if (crc) {
        CPathCrc dataCrc;
        dataCrc.Add(data.Ptr(), data.Count());
        *crc = dataCrc.Get();
    }

    return PathSaveFile(project, name, data.Ptr(), data.Count());
}
