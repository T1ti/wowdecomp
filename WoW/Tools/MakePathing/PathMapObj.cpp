#include "PathMapObj.h"
#include <cmath>
#include <windows.h>
#include "PathData.h"
#include "PathFloorLinks.h"
#include "PathingRules.h"
#include "PathSight.h"
#include "WoW/Source/WorldClient/CMapObj.h"
#include "WoW/Source/WorldClient/MapObjRead.h"

// The files' layouts, whatever the build
static_assert(sizeof(SMOHeader) == 0x40, "MOHD");
static_assert(sizeof(SMOGroupInfo) == 0x20, "MOGI");
static_assert(sizeof(SMOGroupHeader) == 0x44, "MOGP");
static_assert(sizeof(SMOPoly) == 2, "MOPY");
static_assert(sizeof(SMOLVert) == 8 && sizeof(SMOLTile) == 1, "MLIQ");
static_assert(sizeof(CAaBspNode) == 0x10, "MOBN");

// MLIQ starts with this, 30 bytes without padding; vertices and tiles follow (CMapObjGroup::CreateOptionalDataPointers).
#pragma pack(push, 1)
struct SMOLiquidHeader {
    /* 0000 */ uint32_t vertexColumns;
    /* 0004 */ uint32_t vertexRows;
    /* 0008 */ uint32_t tileColumns;
    /* 000C */ uint32_t tileRows;
    /* 0010 */ float corner[3];
    /* 001C */ uint16_t materialId;
};
#pragma pack(pop)

static const uint32_t MAX_LIQUID_TILES = 1024; // a side; far more than any has
// Floors of a model join when they agree in all of these.
static const uint8_t MODEL_JOIN_MASK = PATHSURFACE_0x01 | PATHSURFACE_EXTERIOR | PATHSURFACE_UNDER_LIQUID;

static char s_project[PATHDATA_MAX_NAME];
static PATHTOOL_VERSION s_version = PATHTOOL_3_3_5;

struct PATHMAPOBJVERSION : TSHashObject<PATHMAPOBJVERSION, HASHKEY_STRI> {
    PATHTOOL_VERSION version;
};

static TSHashTable<PATHMAPOBJVERSION, HASHKEY_STRI> s_versions; // only read once WMOs are loaded
CPathMapObj::COUNTS CPathMapObj::s_counts;

bool IsSegmentInBox(const C3Segment& segment, const CAaBox& box) {
    const float* from = &segment.start.x;
    const float* to = &segment.end.x;
    const float* low = &box.b.x;
    const float* high = &box.t.x;
    double enter = 0.0;
    double leave = 1.0;

    for (int32_t axis = 0; axis < 3; axis++) {
        double origin = from[axis];
        double way = to[axis] - origin;

        if (way == 0.0) {
            if (origin < low[axis] || origin > high[axis]) {
                return false;
            }

            continue;
        }

        double first = (low[axis] - origin) / way;
        double second = (high[axis] - origin) / way;
        double nearer = first < second ? first : second;
        double farther = first < second ? second : first;
        enter = nearer > enter ? nearer : enter;
        leave = farther < leave ? farther : leave;
    }

    return enter <= leave;
}

// ---- Groups

template <class T>
static void SetArray(TSFixedArray<T>& array, const PATHCHUNK& chunk) {
    array.Set(chunk.size / sizeof(T), reinterpret_cast<const T*>(chunk.data));
}

bool CPathMapObjGroup::SetLiquid(const uint8_t* data, uint32_t size) {
    const SMOLiquidHeader* header = reinterpret_cast<const SMOLiquidHeader*>(data);

    if (size < sizeof(SMOLiquidHeader) || header->tileColumns > MAX_LIQUID_TILES || header->tileRows > MAX_LIQUID_TILES
        || header->vertexColumns != header->tileColumns + 1 || header->vertexRows != header->tileRows + 1) {
        return false;
    }

    uint32_t vertexCount = header->vertexColumns * header->vertexRows;
    uint32_t tileCount = header->tileColumns * header->tileRows;

    if (size < sizeof(SMOLiquidHeader) + vertexCount * sizeof(SMOLVert) + tileCount * sizeof(SMOLTile)) {
        return false;
    }

    const SMOLVert* verts = reinterpret_cast<const SMOLVert*>(header + 1);
    this->m_liquidVerts.Set(vertexCount, verts);
    this->m_liquidTiles.Set(tileCount, reinterpret_cast<const SMOLTile*>(verts + vertexCount));
    this->m_liquidTileColumns = header->tileColumns;
    this->m_liquidTileRows = header->tileRows;
    this->m_liquidCorner = C3Vector(header->corner[0], header->corner[1], header->corner[2]);
    return true;
}

// What the queries follow blindly. Null when it is sound.
const char* CPathMapObjGroup::Check() const {
    if (this->m_indices.m_count != this->m_polys.m_count * 3) {
        return "MOVI and MOPY have different numbers of faces";
    }

    for (uint32_t i = 0; i < this->m_indices.m_count; i++) {
        if (this->m_indices.m_data[i] >= this->m_vertices.m_count) {
            return "a face has a vertex that MOVT lacks";
        }
    }

    for (uint32_t i = 0; i < this->m_nodeFaceIndices.m_count; i++) {
        if (this->m_nodeFaceIndices.m_data[i] >= this->m_polys.m_count) {
            return "MOBR has a face that MOPY lacks";
        }
    }

    // A tree: no node has two parents, and the root none.
    TSFixedArray<bool> hasParent;
    hasParent.SetCount(this->m_nodes.m_count);

    for (uint32_t i = 0; i < this->m_nodes.m_count; i++) {
        hasParent[i] = i == 0;
    }

    for (uint32_t i = 0; i < this->m_nodes.m_count; i++) {
        const CAaBspNode& node = this->m_nodes.m_data[i];

        if (node.flags & CAaBspNode::Flag_Leaf) {
            if (static_cast<uint64_t>(node.faceStart) + node.nFaces > this->m_nodeFaceIndices.m_count) {
                return "a leaf of MOBN has faces that MOBR lacks";
            }

            continue;
        }

        if ((node.flags & CAaBspNode::Flag_AxisMask) > CAaBspNode::Flag_ZAxis) {
            return "a node of MOBN has no axis";
        }

        const uint16_t children[2] = { node.negChild, node.posChild };

        for (uint32_t j = 0; j < ARRSIZE(children); j++) {
            if (children[j] == CAaBspNode::Flag_NoChild) {
                continue;
            }

            if (children[j] >= this->m_nodes.m_count || hasParent[children[j]]) {
                return "MOBN is no tree";
            }

            hasParent[children[j]] = true;
        }
    }

    return nullptr;
}

static bool HasVersion(CPathChunkReader& reader) {
    PATHCHUNK chunk;
    return reader.Next(chunk) && chunk.token == WMOTOKEN_MVER && chunk.Get<uint32_t>(0) && *chunk.Get<uint32_t>(0) == WMO_FILE_VERSION;
}

// Reports nothing when there is no such file: error stays null.
bool CPathMapObjGroup::Load(const char* name, CPathCrc& crc, const char*& error) {
    CPathData file;
    error = nullptr;

    if (!file.Load(name)) {
        return false;
    }

    crc.Add(file.m_data, file.m_size);
    CPathChunkReader versionReader(file.m_data, file.m_size);

    if (!HasVersion(versionReader)) {
        error = "not a WMO of version 17";
        return false;
    }

    // MVER, then the MOGP, up to the file's end. As the client, this does not use the MOGP's own size: some tools write
    // the header's alone.
    const uint32_t chunkHeaderSize = offsetof(SIffChunk, data);
    const uint32_t groupPosition = chunkHeaderSize + reinterpret_cast<const SIffChunk*>(file.m_data)->size;
    const uint32_t firstChunk = groupPosition + chunkHeaderSize + sizeof(SMOGroupHeader);

    if (file.m_size < firstChunk || reinterpret_cast<const SIffChunk*>(file.m_data + groupPosition)->token != WMOTOKEN_MOGP) {
        error = "no whole MOGP";
        return false;
    }

    const SMOGroupHeader* header = reinterpret_cast<const SMOGroupHeader*>(file.m_data + groupPosition + chunkHeaderSize);
    this->m_flags = header->flags;
    this->m_box = header->boundingBox;
    CPathChunkReader reader(file.m_data + firstChunk, file.m_size - firstChunk);
    PATHCHUNK chunk;

    while (reader.Next(chunk)) {
        switch (chunk.token) {
            case WMOTOKEN_MOPY:
                SetArray(this->m_polys, chunk);
                break;

            case WMOTOKEN_MOVI:
                SetArray(this->m_indices, chunk);
                break;

            case WMOTOKEN_MOVT:
                SetArray(this->m_vertices, chunk);
                break;

            case WMOTOKEN_MOBN:
                SetArray(this->m_nodes, chunk);
                break;

            case WMOTOKEN_MOBR:
                SetArray(this->m_nodeFaceIndices, chunk);
                break;

            case WMOTOKEN_MLIQ:
                if (!this->SetLiquid(chunk.data, chunk.size)) {
                    error = "MLIQ is broken";
                    return false;
                }

                break;
        }
    }

    error = reader.IsWhole() ? this->Check() : "its last chunk is cut off";

    if (!error && this->m_vertices.Count()) {
        this->m_vertexBox = CAaBox::Bounding(this->m_vertices.Ptr(), this->m_vertices.Count());
    }

    return !error;
}

// This is the client's walk (CAaBsp_Query_Segment) but for one step: before it looks at a node the client leaves a line
// out that is not at least 0.01 below the high side of the node's box, while 0.01 over its low side is still inside.
// Blizzard's files do not have that: development_54_21 lacks a link whose line of sight dips 0.0009 yards into its
// group's box and meets a face there, and on 46_51 a cell is covered by such a face.
void CPathMapObjGroup::QueryNode(uint32_t index, const C3Segment& segment, TSGrowableArray<uint16_t>& faces) const {
    static const float ON_PLANE = 0.01f;

    if (index == CAaBspNode::Flag_NoChild) {
        return;
    }

    const CAaBspNode& node = this->m_nodes.m_data[index];

    if (node.flags & CAaBspNode::Flag_Leaf) {
        for (uint32_t i = 0; i < node.nFaces; i++) {
            uint16_t face = this->m_nodeFaceIndices.m_data[node.faceStart + i];

            if (this->IsCollidable(face)) {
                *NewElement(faces) = face;
            }
        }

        return;
    }

    uint32_t axis = node.flags & CAaBspNode::Flag_AxisMask;
    float start = (&segment.start.x)[axis] - node.planeDist;
    float end = (&segment.end.x)[axis] - node.planeDist;

    if (fabsf(start) <= ON_PLANE || fabsf(end) <= ON_PLANE) {
        this->QueryNode(node.posChild, segment, faces);
        this->QueryNode(node.negChild, segment, faces);
    } else if (start > 0.0f && end > 0.0f) {
        this->QueryNode(node.posChild, segment, faces);
    } else if (start < 0.0f && end < 0.0f) {
        this->QueryNode(node.negChild, segment, faces);
    } else {
        C3Segment first = segment;
        C3Segment second = segment;
        first.end = segment.Lerp(start / (start - end));
        second.start = first.end;
        this->QueryNode(start < 0.0f ? node.negChild : node.posChild, first, faces);
        this->QueryNode(start < 0.0f ? node.posChild : node.negChild, second, faces);
    }
}

void CPathMapObjGroup::QueryFaces(const C3Segment& segment, TSGrowableArray<uint16_t>& faces) const {
    faces.SetCount(0);

    if (this->m_nodes.m_count && this->m_nodeFaceIndices.m_count) {
        this->QueryNode(0, segment, faces);
        return;
    }

    for (uint32_t face = 0; face < this->m_polys.m_count; face++) {
        if (this->IsCollidable(face)) {
            *NewElement(faces) = static_cast<uint16_t>(face);
        }
    }
}

bool CPathMapObjGroup::FindLiquidOver(const CPathPolygon& polygon, float& height) const {
    for (uint32_t i = 0; i < polygon.Count(); i++) {
        const C3Vector& p = polygon[i];
        int32_t column = static_cast<int32_t>(floor((static_cast<double>(p.x) - this->m_liquidCorner.x) / SMOLTILE_SIZE));
        int32_t row = static_cast<int32_t>(floor((static_cast<double>(p.y) - this->m_liquidCorner.y) / SMOLTILE_SIZE));

        if (column < 0 || row < 0 || column >= this->m_liquidTileColumns || row >= this->m_liquidTileRows
            || (this->m_liquidTiles.m_data[row * this->m_liquidTileColumns + column].flags & SMOLTile::LIQUID_TYPE_MASK) == SMOLTile::LIQUID_TYPE_NONE) {
            continue;
        }

        height = this->m_liquidVerts.m_data[row * (this->m_liquidTileColumns + 1) + column].m_waterVert.height;

        if (static_cast<double>(height) - p.z > PATH_WADE_DEPTH) {
            return true;
        }
    }

    return false;
}

// ---- The WMO

CPathMapObj::~CPathMapObj() {
    this->Unload();
}

bool CPathMapObj::Load() {
    CPathData file;
    CPathCrc crc;
    this->m_crc = 0;

    if (!file.Load(this->m_name)) {
        PathReport("%s: no such file", this->m_name);
        return false;
    }

    crc.Add(file.m_data, file.m_size);
    CPathChunkReader reader(file.m_data, file.m_size);
    PATHCHUNK chunk;
    const SMOHeader* header = nullptr;
    const SMOGroupInfo* infos = nullptr;
    uint32_t infoCount = 0;

    if (!HasVersion(reader)) {
        PathReport("%s: not a WMO of version 17", this->m_name);
        return false;
    }

    while (reader.Next(chunk)) {
        if (chunk.token == WMOTOKEN_MOHD) {
            header = chunk.Get<SMOHeader>(0);
        } else if (chunk.token == WMOTOKEN_MOGI) {
            infos = reinterpret_cast<const SMOGroupInfo*>(chunk.data);
            infoCount = chunk.size / sizeof(SMOGroupInfo);
        }
    }

    const char* extension = SStrChrR(this->m_name, '.');

    if (!header || !reader.IsWhole() || header->nGroups > 0xFFFF || !extension) {
        PathReport("%s: not a whole WMO", this->m_name);
        return false;
    }

    for (uint32_t i = 0; i < infoCount; i++) {
        this->m_box = i ? this->m_box | infos[i].boundingBox : infos[i].boundingBox;
    }

    uint32_t groupCount = header->nGroups;
    uint32_t loaded = 0;
    this->m_groups.SetCount(groupCount);
    this->m_memory = sizeof(CPathMapObj);

    for (uint32_t i = 0; i < groupCount; i++) {
        char name[PATHDATA_MAX_NAME];
        const char* error;
        CPathMapObjGroup& group = this->m_groups[loaded];
        SStrPrintf(name, sizeof(name), "%.*s_%03u.wmo", static_cast<int>(extension - this->m_name), this->m_name, i);

        if (group.Load(name, crc, error)) {
            loaded++;
            this->m_memory += sizeof(CPathMapObjGroup) + group.m_vertices.Count() * sizeof(C3Vector) + group.m_indices.Count() * sizeof(uint16_t) + group.m_polys.Count() * sizeof(SMOPoly)
                + group.m_nodes.Count() * sizeof(CAaBspNode) + group.m_nodeFaceIndices.Count() * sizeof(uint16_t) + group.m_liquidVerts.Count() * sizeof(SMOLVert)
                + group.m_liquidTiles.Count() * sizeof(SMOLTile);
        } else if (error) {
            PathReport("%s: %s", name, error);
            this->Unload();
            return false;
        }
    }

    if (loaded != groupCount) {
        PathReport("%s: %u of its groups are missing", this->m_name, groupCount - loaded);
        this->m_groups.SetCount(loaded);
    }

    // Its floors depend on the version as on the files.
    const PATHMAPOBJVERSION* entry = s_versions.Ptr(this->m_name);
    this->m_version = entry ? entry->version : s_version;

    if (this->m_version != PATHTOOL_3_3_5) {
        crc.Add(this->m_version);
    }

    this->m_crc = crc.Get();
    return true;
}

void CPathMapObj::Unload() {
    this->m_groups.Clear();
    delete this->m_floors;
    this->m_floors = nullptr;
    this->m_hasFloors = false;
}

// ---- Its floors

void CPathMapObj::SetFloorFiles(const char* project) {
    SStrCopy(s_project, project ? project : "", sizeof(s_project));
}

void CPathMapObj::SetVersion(PATHTOOL_VERSION version) {
    s_version = version;
}

bool CPathMapObj::LoadVersions(const char* path) {
    TSGrowableArray<uint8_t> data;

    if (!PathLoadFile(path, data)) {
        PathReport("no file %s", path);
        return false;
    }

    *data.New() = 0;
    uint32_t number = 1;

    for (char* line = reinterpret_cast<char*>(data.Ptr()); line; number++) {
        char* next = SStrChr(line, '\n');

        if (next) {
            *next++ = 0;
        }

        for (char* c = line; *c; c++) {
            *c = *c == '/' ? '\\' : *c == '\r' ? 0 : *c;
        }

        if (*line) {
            PATHTOOL_VERSION version;
            char* name = SStrChr(line, ' ');

            if (name) {
                *name++ = 0;
            }

            if (!name || !CPathCutMath::FindVersion(line, version)) {
                PathReport("%s: line %u is not a version and a WMO", path, number);
                return false;
            }

            PATHMAPOBJVERSION* entry = s_versions.Ptr(name);
            entry = entry ? entry : s_versions.New(name, 0, 0);
            entry->version = version;
        }

        line = next;
    }

    return true;
}

// The part of a face over (side 1) or under (-1) a level; none is left on the wrong side.
static bool SplitAtLevel(const CPathPolygon& face, float level, float side, CPathPolygon& part) {
    bool isBeyond = false;
    part.SetCount(0);

    for (uint32_t i = 0; i < face.Count(); i++) {
        const C3Vector* p = &face[i];
        const C3Vector* q = &face.GetNext(i);
        float a = side * (p->z - level);
        float b = side * (q->z - level);

        if (a >= 0.0f) {
            part.AddVertex(*p);
            isBeyond |= a > 0.0f;
        }

        if ((a > 0.0f && b < 0.0f) || (a < 0.0f && b > 0.0f)) {
            // From the lower corner: one place for the two faces that share the edge
            C3Vector crossing = p->z > q->z ? GetCrossing(*q, b, *p, a) : GetCrossing(*p, a, *q, b);
            crossing.z = level;
            part.AddVertex(crossing);
        }
    }

    return part.Count() >= 3 && isBeyond;
}

static void AddFace(CPathFloorList& floors, const CPathPolygon& polygon, uint8_t flags, float liquidHeight, float walkableZ) {
    CPathFloor* floor = new CPathFloor;
    floor->m_polygon = polygon;
    floor->m_flags = flags;
    floor->m_liquidHeight = liquidHeight;
    CPathPolygon whole = polygon;

    // Neither floor nor cutter: a face too steep, or one that would not stay whole
    if (GetPolygonNormalZ(polygon) >= (floor->IsUnderLiquid() ? PATH_SWIMMABLE_Z : walkableZ) && FinishPolygon(whole, false)) {
        floors.Add(floor);
    } else {
        delete floor;
    }
}

void CPathMapObj::AddFaces(const CPathMapObjGroup& group, CPathFloorList& floors) const {
    float walkableZ = CPathCutMath(this->m_version).GetWalkableZ();
    uint8_t flags = 0;

    if (group.m_flags & CMapObjGroup::F_EXTERIOR) {
        flags |= PATHSURFACE_EXTERIOR;
    }

    if (group.m_flags & CMapObjGroup::F_UNKNOWN_0x8000) {
        flags |= PATHSURFACE_0x01;
    }

    CPathPolygon polygon;
    CPathPolygon part;

    for (uint32_t face = 0; face < group.m_polys.m_count; face++) {
        if (!group.IsCollidable(face)) {
            continue;
        }

        polygon.SetCount(0);

        for (uint32_t corner = 0; corner < 3; corner++) {
            polygon.AddVertex(group.GetVertex(face, corner));
        }

        float height;

        if (!group.m_liquidTiles.m_count || GetPolygonNormalZ(polygon) <= 0.0 || !group.FindLiquidOver(polygon, height)) {
            AddFace(floors, polygon, flags, 0.0f, walkableZ);
            continue;
        }

        // What is over the liquid stays an ordinary face; what is under it one swims over.
        if (SplitAtLevel(polygon, height, 1.0f, part)) {
            AddFace(floors, part, flags, 0.0f, walkableZ);
        }

        if (SplitAtLevel(polygon, height, -1.0f, part)) {
            AddFace(floors, part, flags | PATHSURFACE_UNDER_LIQUID, height, walkableZ);
        }
    }
}

CPathFile* CPathMapObj::MakeFloors() const {
    CPathFloorList floors(CPathFloorTree::KIND_MODEL, this->m_box, MODEL_JOIN_MASK, this->m_version);

    for (uint32_t i = 0; i < this->m_groups.m_count; i++) {
        this->AddFaces(this->m_groups.m_data[i], floors);
    }

    floors.Make();
    CPathMapObjSight sight(this);
    MakeFloorLinks(floors, nullptr, sight);

    // A floor that no other one of the model leads to goes; what stands in the way is the model itself.
    for (CPathFloor *floor = floors.Head(), *next; floor; floor = next) {
        next = floors.Next(floor);

        if (!floor->m_links.Count()) {
            floors.Delete(floor);
        }
    }

    floors.MakeSurfaces();

    for (CPathFloor* floor = floors.Head(); floor; floor = floors.Next(floor)) {
        floor->m_height = floor->m_liquidHeight;
    }

    CPathFile* file = new CPathFile;
    file->m_version = PATHINGVERSION_6_0;

    if (!file->SetSurfaces(floors, this->m_box)) {
        delete file;
        return nullptr;
    }

    return file;
}

const CPathFile* CPathMapObj::GetFloors() {
    this->m_floorLock.Enter();

    if (this->m_hasFloors) {
        this->m_floorLock.Leave();
        return this->m_floors;
    }

    CPathCrc crc;
    crc.Add(PATH_GENERATOR_VERSION);
    crc.Add(this->m_crc);
    uint32_t stamp = crc.Get();
    char name[PATHDATA_MAX_NAME];
    SStrPrintf(name, sizeof(name), "%.*s.pd4", static_cast<int>(SStrChrR(this->m_name, '.') - this->m_name), this->m_name);
    CPathData data;
    CPathFile* file = nullptr;

    if (data.Load(name)) {
        file = new CPathFile;

        if (!file->ReadSurfaces(data.m_data, data.m_size) || file->m_version != PATHINGVERSION_6_0 || file->m_crc != stamp) {
            delete file;
            file = nullptr;
        }
    }

    if (file) {
        InterlockedIncrement(&s_counts.read);
    } else {
        file = this->MakeFloors();
        InterlockedIncrement(&s_counts.made);

        if (!file) {
            PathReport("%s: it has too many floors", this->m_name);
        } else if (s_project[0]) {
            file->m_crc = stamp;
            file->Save(s_project, name, nullptr);
        }

        if (file) {
            file->KeepSurfaces();
        }
    }

    this->m_floors = file;
    this->m_hasFloors = true;
    this->m_floorLock.Leave();
    return file;
}
