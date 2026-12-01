#include "WowEdit/Source/App/WowEditTerrainEdits.h"

#ifdef WOWDECOMP_TOOL_FEATURES

#include <algorithm>
#include <cmath>
#include <cstring>
#include "Engine/Source/BlizzardCore/SFile2-Core.h"
#include "Engine/Source/Tempest/C3Vector.h"
#include "Engine/Source/Tempest/cmath.h"
#include "WoW/Source/WorldClient/DetailDoodad.h"
#include "WoW/Source/WorldClient/CMap.h"
#include "WoW/Source/WorldClient/CMapArea.h"
#include "WoW/Source/WorldClient/CMapChunk.h"
#include "WoW/Source/WorldClient/MapRenderChunk.h"
#include "WoW/Source/WorldClient/WorldEditHooks.h"
#include "WowEdit/Source/App/WowEditAdtFile.h"
#include "WowEdit/Source/App/WowEditUndo.h"
#include "WowEdit/Source/WowEditTerrain.h"

// See WowEditTerrainEdits.h.

// The map's vertex grid: outer vertices on the cell corners (shared by the chunks on an edge), inner ones on the cell
// centers. x counts along world -y (the ADT files' X, CMapChunk::cOffset.x), y along world -x.
static const int32_t CELLS_PER_CHUNK = TERRAIN_TILES_PER_CHUNK_AXIS;
static const int32_t OUTER_PER_AXIS = MAP_CHUNKS_PER_MAP_AXIS * CELLS_PER_CHUNK + 1;
static const int32_t INNER_PER_AXIS = MAP_CHUNKS_PER_MAP_AXIS * CELLS_PER_CHUNK;

// Brush rates (port: the 8.1 editor's are not known). The hill modes and Vert move the ground this many yards a second
// at full strength and weight; Plateau and Smooth close this part of the gap a second.
static const float RAISE_SPEED = 30.0f;
static const float LEVEL_RATE = 4.0f;

static CWowEditTerrainEdits* s_instance;

// ---- The vertex grid

struct VertexRef {
    CMapChunk* chunk;
    int32_t index; // in the chunk's MCVT and MCNR
};

static CMapChunk* LoadedChunk(int32_t chunkX, int32_t chunkY) {
    if (chunkX < 0 || chunkY < 0 || chunkX >= MAP_CHUNKS_PER_MAP_AXIS || chunkY >= MAP_CHUNKS_PER_MAP_AXIS) {
        return nullptr;
    }

    CMapArea* area = CMap::GetAreaForChunk(chunkX, chunkY);
    return area ? area->GetChunk(chunkX, chunkY) : nullptr;
}

// The loaded chunks holding an outer vertex: one, two on a chunk edge, four on a corner. With all, false when one of
// them is not loaded; otherwise false only when none is.
static bool OuterRefs(int32_t x, int32_t y, bool all, VertexRef (&refs)[4], int32_t& count) {
    count = 0;

    if (x < 0 || y < 0 || x >= OUTER_PER_AXIS || y >= OUTER_PER_AXIS) {
        return false;
    }

    int32_t chunkXs[2];
    int32_t chunkYs[2];
    int32_t countX = 0;
    int32_t countY = 0;

    if (x / CELLS_PER_CHUNK < MAP_CHUNKS_PER_MAP_AXIS) {
        chunkXs[countX++] = x / CELLS_PER_CHUNK;
    }
    if (x % CELLS_PER_CHUNK == 0 && x > 0) {
        chunkXs[countX++] = x / CELLS_PER_CHUNK - 1;
    }
    if (y / CELLS_PER_CHUNK < MAP_CHUNKS_PER_MAP_AXIS) {
        chunkYs[countY++] = y / CELLS_PER_CHUNK;
    }
    if (y % CELLS_PER_CHUNK == 0 && y > 0) {
        chunkYs[countY++] = y / CELLS_PER_CHUNK - 1;
    }

    for (int32_t j = 0; j < countY; j++) {
        for (int32_t i = 0; i < countX; i++) {
            CMapChunk* chunk = LoadedChunk(chunkXs[i], chunkYs[j]);

            if (!chunk) {
                if (all) {
                    count = 0;
                    return false;
                }

                continue;
            }

            const int32_t row = y - chunkYs[j] * CELLS_PER_CHUNK;
            const int32_t col = x - chunkXs[i] * CELLS_PER_CHUNK;
            refs[count++] = { chunk, row * TERRAIN_CHUNK_VERTEX_ROW_STRIDE + col };
        }
    }

    return count > 0;
}

static bool InnerRef(int32_t x, int32_t y, VertexRef& ref) {
    if (x < 0 || y < 0 || x >= INNER_PER_AXIS || y >= INNER_PER_AXIS) {
        return false;
    }

    CMapChunk* chunk = LoadedChunk(x / CELLS_PER_CHUNK, y / CELLS_PER_CHUNK);
    if (!chunk) {
        return false;
    }

    const int32_t row = y % CELLS_PER_CHUNK;
    const int32_t col = x % CELLS_PER_CHUNK;
    ref = { chunk, row * TERRAIN_CHUNK_VERTEX_ROW_STRIDE + TERRAIN_VERTICES_PER_CHUNK_AXIS + col };
    return true;
}

static float Height(const VertexRef& ref) {
    return ref.chunk->topLeftCoords.z + ref.chunk->height[ref.index];
}

// World positions, as CMapChunk::CreateVerticesWorld places the vertices.
static C3Vector OuterPosition(int32_t x, int32_t y, float height) {
    return C3Vector(HALF_WORLD_SIZE - y * SMOLTILE_SIZE, HALF_WORLD_SIZE - x * SMOLTILE_SIZE, height);
}

static C3Vector InnerPosition(int32_t x, int32_t y, float height) {
    return C3Vector(HALF_WORLD_SIZE - y * SMOLTILE_SIZE - HALF_SMOLTILE_SIZE, HALF_WORLD_SIZE - x * SMOLTILE_SIZE - HALF_SMOLTILE_SIZE, height);
}

static bool OuterPoint(int32_t x, int32_t y, C3Vector& point) {
    VertexRef refs[4];
    int32_t count;
    if (!OuterRefs(x, y, false, refs, count)) {
        return false;
    }

    point = OuterPosition(x, y, Height(refs[0]));
    return true;
}

static bool InnerPoint(int32_t x, int32_t y, C3Vector& point) {
    VertexRef ref;
    if (!InnerRef(x, y, ref)) {
        return false;
    }

    point = InnerPosition(x, y, Height(ref));
    return true;
}

// A vertex whose normal the move changes must be loaded in every chunk holding it; off the map there is nothing.
static bool OuterReady(int32_t x, int32_t y) {
    VertexRef refs[4];
    int32_t count;
    return x < 0 || y < 0 || x >= OUTER_PER_AXIS || y >= OUTER_PER_AXIS || OuterRefs(x, y, true, refs, count);
}

static bool InnerReady(int32_t x, int32_t y) {
    VertexRef ref;
    return x < 0 || y < 0 || x >= INNER_PER_AXIS || y >= INNER_PER_AXIS || InnerRef(x, y, ref);
}

// An outer vertex is in the triangles of the four cells around it, with the outer vertices next to it along x and y.
static bool CanMoveOuter(int32_t x, int32_t y) {
    VertexRef refs[4];
    int32_t count;
    return OuterRefs(x, y, true, refs, count) && OuterReady(x - 1, y) && OuterReady(x + 1, y) && OuterReady(x, y - 1)
        && OuterReady(x, y + 1) && InnerReady(x - 1, y - 1) && InnerReady(x, y - 1) && InnerReady(x - 1, y) && InnerReady(x, y);
}

// An inner vertex is in the four triangles of its cell, with the cell's corners.
static bool CanMoveInner(int32_t x, int32_t y) {
    VertexRef ref;
    return InnerRef(x, y, ref) && OuterReady(x, y) && OuterReady(x + 1, y) && OuterReady(x, y + 1) && OuterReady(x + 1, y + 1);
}

// ---- Normals

// A triangle's normal, upward, its length twice its area: summed, the larger triangles count more.
static void AddFace(C3Vector& sum, const C3Vector& a, const C3Vector& b, const C3Vector& c) {
    C3Vector normal = C3Vector::Cross(b - a, c - a);

    if (normal.z < 0.0f) {
        normal = -normal;
    }

    sum += normal;
}

static C3Vector Unit(const C3Vector& sum) {
    const float length = sum.Mag();
    return length > 0.0f ? sum * (1.0f / length) : C3Vector(0.0f, 0.0f, 1.0f);
}

// Each cell has four triangles, from its center to each of its edges (CMapChunk::CreateIndices). An outer vertex is in
// two of them in each cell around it: those along its cell edges. False when a cell around it is on the map but not
// loaded: its normal stays as it is rather than worked out from part of its triangles.
static bool OuterNormal(int32_t x, int32_t y, C3Vector& normal) {
    C3Vector vertex;
    if (!OuterPoint(x, y, vertex)) {
        return false;
    }

    C3Vector sum(0.0f, 0.0f, 0.0f);

    for (int32_t cellY = y - 1; cellY <= y; cellY++) {
        for (int32_t cellX = x - 1; cellX <= x; cellX++) {
            if (cellX < 0 || cellY < 0 || cellX >= INNER_PER_AXIS || cellY >= INNER_PER_AXIS) {
                continue;
            }

            // A cell's center and corners are in its chunk.
            C3Vector center;
            C3Vector alongX;
            C3Vector alongY;
            if (!InnerPoint(cellX, cellY, center) || !OuterPoint(cellX == x ? x + 1 : x - 1, y, alongX)
                || !OuterPoint(x, cellY == y ? y + 1 : y - 1, alongY)) {
                return false;
            }

            AddFace(sum, center, vertex, alongX);
            AddFace(sum, center, vertex, alongY);
        }
    }

    normal = Unit(sum);
    return true;
}

static C3Vector InnerNormal(int32_t x, int32_t y) {
    C3Vector center;
    if (!InnerPoint(x, y, center)) {
        return C3Vector(0.0f, 0.0f, 1.0f);
    }

    // The cell's corners, around it, in its chunk with it.
    const int32_t cornerX[4] = { x, x + 1, x + 1, x };
    const int32_t cornerY[4] = { y, y, y + 1, y + 1 };
    C3Vector corners[4];

    for (int32_t i = 0; i < 4; i++) {
        OuterPoint(cornerX[i], cornerY[i], corners[i]);
    }

    C3Vector sum(0.0f, 0.0f, 0.0f);

    for (int32_t i = 0; i < 4; i++) {
        AddFace(sum, center, corners[i], corners[(i + 1) % 4]);
    }

    return Unit(sum);
}

// MCNR: each component scaled to 127 (the client reads them times 1 / 127).
static void StoreNormal(const VertexRef& ref, const C3Vector& normal) {
    const float components[3] = { normal.x, normal.y, normal.z };

    for (int32_t i = 0; i < 3; i++) {
        const float scaled = fmaxf(-127.0f, fminf(127.0f, components[i] * 127.0f));
        ref.chunk->normals[ref.index * 3 + i] = static_cast<int8_t>(lroundf(scaled));
    }
}

// ---- Chunks

static void ReadChunk(const CMapChunk* chunk, WowEditChunkTerrain& data) {
    memcpy(data.height, chunk->height, sizeof(data.height));
    memcpy(data.normals, chunk->normals, sizeof(data.normals));
}

// By their data: the struct has padding after the normals, which memcmp would compare too.
static bool SameTerrain(const WowEditChunkTerrain& a, const WowEditChunkTerrain& b) {
    return !memcmp(a.height, b.height, sizeof(a.height)) && !memcmp(a.normals, b.normals, sizeof(a.normals));
}

static void WriteChunk(CMapChunk* chunk, const WowEditChunkTerrain& data) {
    memcpy(chunk->height, data.height, sizeof(data.height));
    memcpy(chunk->normals, data.normals, sizeof(data.normals));
}

// What the client derived from the chunk's heights and normals when it created and batched it.
static void RefreshChunk(CMapChunk* chunk) {
    chunk->CreateBounds();

    if (CMapRenderChunk* renderChunk = chunk->m_renderChunk) {
        // Its bounds from the chunks' again, and its vertices refilled from them on the next draw
        // (CMapRenderChunk::RenderPrepBufs); a chunk without buffers of its own fills streaming ones each draw.
        renderChunk->AddBatch(renderChunk->m_chunks[0], renderChunk->m_chunks[1], &renderChunk->m_vec1, renderChunk->m_batchFlags);

        if (renderChunk->m_buf) {
            renderChunk->m_buf->m_vertexBuf->m_hasData = 0;
        }
    }

    // Placed on the ground when created: created again when next drawn.
    if (chunk->detailDoodadInst) {
        CDetailDoodad::FreeInst(chunk->detailDoodadInst);
        chunk->detailDoodadInst = nullptr;
    }
}

// A loaded area's copy of its file, once the client has read it (CMapArea::ProcessIffChunks).
static bool AreaChunk(uint32_t key, WowEditAdtChunk& chunk) {
    const int32_t x = WowEditChunkKeyX(key);
    const int32_t y = WowEditChunkKeyY(key);
    CMapArea* area = CMap::GetAreaForChunk(x, y);
    CWowEditAdtView view;

    return area && area->chunkInfo && area->rawAreaData && view.Open(area->rawAreaData, static_cast<uint32_t>(area->rawAreaDataSize))
        && view.GetChunk(x % MAP_CHUNKS_PER_AREA_AXIS, y % MAP_CHUNKS_PER_AREA_AXIS, chunk);
}

// The saved state of a chunk with no edit: its tile's file, through the project folder first as the client reads it.
static bool FileChunk(uint32_t key, WowEditChunkTerrain& data) {
    char path[260];
    WowEditTilePath(WowEditChunkTile(key), path);
    void* file = nullptr;
    uint32_t size = 0;

    if (!SFileLoadFileEx(nullptr, path, &file, &size, 0, 0, nullptr)) {
        return false;
    }

    CWowEditAdtView view;
    WowEditAdtChunk chunk;
    const bool found = view.Open(file, size)
        && view.GetChunk(WowEditChunkKeyX(key) % MAP_CHUNKS_PER_AREA_AXIS, WowEditChunkKeyY(key) % MAP_CHUNKS_PER_AREA_AXIS, chunk);

    if (found) {
        memcpy(data.height, chunk.height, sizeof(data.height));
        memcpy(data.normals, chunk.normals, sizeof(data.normals));
    }

    SFileUnloadFile(file);
    return found;
}

// ---- CWowEditTerrainChange

// One chunk's terrain before and after a stroke.
class CWowEditTerrainChange : public CWowEditUndoable {
    public:
    CWowEditTerrainChange(CWowEditTerrainEdits& edits, uint32_t key) : m_edits(edits), m_key(key) {
    }

    const char* GetName() override {
        return "Edit Terrain";
    }

    void Undo() override {
        this->m_edits.SetChunk(this->m_key, this->m_before);
    }

    void Redo() override {
        this->m_edits.SetChunk(this->m_key, this->m_after);
    }

    CWowEditTerrainEdits& m_edits;
    uint32_t m_key;
    WowEditChunkTerrain m_before;
    WowEditChunkTerrain m_after;
};

// ---- CWowEditTerrainEdits

CWowEditTerrainEdits::CWowEditTerrainEdits(CWowEditUndoer& undoer) : m_undoer(undoer) {
    s_instance = this;
    WorldEditSetChunkCreated(OnChunkCreated);
}

CWowEditTerrainEdits::~CWowEditTerrainEdits() {
    WorldEditSetChunkCreated(nullptr);
    s_instance = nullptr;

    for (uint32_t i = 0; i < this->m_strokeChunks.Count(); i++) {
        delete this->m_strokeChunks[i].change;
    }
    delete this->m_stroke;

    for (uint32_t i = 0; i < this->m_edits.Count(); i++) {
        delete this->m_edits[i].saved;
        delete this->m_edits[i].current;
    }
}

// A chunk created from its area's copy of the file, read again from the file when the tile streamed out: the edits back.
void CWowEditTerrainEdits::OnChunkCreated(CMapChunk* chunk) {
    uint32_t index;
    if (!s_instance || !s_instance->FindEdit(WowEditChunkKey(chunk->cOffset.x, chunk->cOffset.y), &index)) {
        return;
    }

    WriteChunk(chunk, *s_instance->m_edits[index].current);
    chunk->CreateBounds();
}

bool CWowEditTerrainEdits::HasUnsavedChanges() const {
    return this->m_edits.Count() != 0;
}

bool CWowEditTerrainEdits::IsStroking() const {
    return this->m_stroke != nullptr;
}

bool CWowEditTerrainEdits::FindEdit(uint32_t key, uint32_t* index) const {
    uint32_t low = 0;
    uint32_t high = this->m_edits.Count();

    while (low < high) {
        const uint32_t middle = (low + high) / 2;

        if (this->m_edits.m_data[middle].key < key) {
            low = middle + 1;
        } else {
            high = middle;
        }
    }

    *index = low;
    return low < this->m_edits.Count() && this->m_edits.m_data[low].key == key;
}

void CWowEditTerrainEdits::UpdateEdit(uint32_t key, const WowEditChunkTerrain& current, const WowEditChunkTerrain& before) {
    uint32_t index;

    if (!this->FindEdit(key, &index)) {
        this->m_edits.New();

        for (uint32_t i = this->m_edits.Count() - 1; i > index; i--) {
            this->m_edits[i] = this->m_edits[i - 1];
        }

        this->m_edits[index] = { key, new WowEditChunkTerrain(before), new WowEditChunkTerrain() };
    }

    Edit& edit = this->m_edits[index];
    *edit.current = current;

    if (SameTerrain(*edit.saved, *edit.current)) {
        delete edit.saved;
        delete edit.current;

        for (uint32_t i = index + 1; i < this->m_edits.Count(); i++) {
            this->m_edits[i - 1] = this->m_edits[i];
        }

        this->m_edits.SetCount(this->m_edits.Count() - 1);
    }
}

void CWowEditTerrainEdits::SetChunk(uint32_t key, const WowEditChunkTerrain& data) {
    // The data being replaced: memory (the saved state when the chunk has no edit), the edit, or the file.
    WowEditChunkTerrain before;
    CMapChunk* chunk = LoadedChunk(WowEditChunkKeyX(key), WowEditChunkKeyY(key));
    WowEditAdtChunk areaChunk;
    uint32_t index;
    const bool inArea = !chunk && AreaChunk(key, areaChunk);

    if (chunk) {
        ReadChunk(chunk, before);
    } else if (this->FindEdit(key, &index)) {
        before = *this->m_edits[index].current;
    } else if (inArea) {
        memcpy(before.height, areaChunk.height, sizeof(before.height));
        memcpy(before.normals, areaChunk.normals, sizeof(before.normals));
    } else if (!FileChunk(key, before)) {
        // Unreadable: taken as saved, so the edit is kept.
        memset(&before, 0, sizeof(before));
    }

    if (chunk) {
        WriteChunk(chunk, data);
        RefreshChunk(chunk);
    } else if (inArea) {
        memcpy(areaChunk.height, data.height, sizeof(data.height));
        memcpy(areaChunk.normals, data.normals, sizeof(data.normals));
    }

    this->UpdateEdit(key, data, before);
}

CWowEditTerrainChange* CWowEditTerrainEdits::StrokeChange(CMapChunk* chunk) {
    const uint32_t key = WowEditChunkKey(chunk->cOffset.x, chunk->cOffset.y);
    uint32_t low = 0;
    uint32_t high = this->m_strokeChunks.Count();

    while (low < high) {
        const uint32_t middle = (low + high) / 2;

        if (this->m_strokeChunks[middle].key < key) {
            low = middle + 1;
        } else {
            high = middle;
        }
    }

    if (low < this->m_strokeChunks.Count() && this->m_strokeChunks[low].key == key) {
        return this->m_strokeChunks[low].change;
    }

    auto* change = new CWowEditTerrainChange(*this, key);
    ReadChunk(chunk, change->m_before);
    this->m_strokeChunks.New();

    for (uint32_t i = this->m_strokeChunks.Count() - 1; i > low; i--) {
        this->m_strokeChunks[i] = this->m_strokeChunks[i - 1];
    }

    this->m_strokeChunks[low] = { key, change };
    return change;
}

// ---- Strokes

static const char* StrokeName(int32_t mode, bool lower) {
    switch (mode) {
        case WOWEDITBRUSHMODE_PLATEAU:
            return "Flatten Terrain";

        case WOWEDITBRUSHMODE_SMOOTH:
            return "Smooth Terrain";

        default:
            return lower ? "Lower Terrain" : "Raise Terrain";
    }
}

void CWowEditTerrainEdits::BeginStroke(bool lower) {
    this->EndStroke();

    const WowEditBrushSettings brush = WowEditTerrainGetBrush();
    this->m_strokeMode = brush.mode;
    this->m_strokeLower = lower;
    this->m_hasPlateau = false;
    this->m_stroke = new CWowEditUndoableGroup(StrokeName(brush.mode, lower));
}

void CWowEditTerrainEdits::EndStroke() {
    if (!this->m_stroke) {
        return;
    }

    for (uint32_t i = 0; i < this->m_strokeChunks.Count(); i++) {
        CWowEditTerrainChange* change = this->m_strokeChunks[i].change;
        const uint32_t key = this->m_strokeChunks[i].key;
        uint32_t index;

        // Its data now: in memory, or, streamed out during the stroke, in the edits (or saved again, as before).
        if (CMapChunk* chunk = LoadedChunk(WowEditChunkKeyX(key), WowEditChunkKeyY(key))) {
            ReadChunk(chunk, change->m_after);
        } else if (this->FindEdit(key, &index)) {
            change->m_after = *this->m_edits[index].current;
        } else {
            change->m_after = change->m_before;
        }

        if (!SameTerrain(change->m_before, change->m_after)) {
            this->m_stroke->Add(change);
        } else {
            delete change;
        }
    }

    this->m_strokeChunks.SetCount(0);

    if (this->m_stroke->IsEmpty()) {
        delete this->m_stroke;
    } else {
        this->m_undoer.Add(this->m_stroke);
    }

    this->m_stroke = nullptr;
}

// The brush's weight at a distance from its center: full inside the falloff radius, then down to nothing at its edge.
// The curves are the port's: Hill Soft eases out (half a cosine), Hill Medium is linear, Hill Strong keeps more height
// and drops at the edge, Vert has no falloff; Plateau and Smooth ease out as Hill Soft.
static float BrushWeight(const WowEditBrushSettings& brush, int32_t mode, float distance) {
    const float inner = brush.radius * brush.innerFraction;

    if (distance >= brush.radius) {
        return 0.0f;
    }

    if (distance <= inner || mode == WOWEDITBRUSHMODE_VERT) {
        return 1.0f;
    }

    const float t = (distance - inner) / (brush.radius - inner);

    switch (mode) {
        case WOWEDITBRUSHMODE_HILL_MEDIUM:
            return 1.0f - t;

        case WOWEDITBRUSHMODE_HILL_STRONG:
            return 1.0f - t * t;

        default:
            return 0.5f * (1.0f + cosf(PI * t));
    }
}

// The grid index nearest a world coordinate (x along world -y, y along world -x).
static float GridCoordinate(float world) {
    return (HALF_WORLD_SIZE - world) / SMOLTILE_SIZE;
}

// A vertex of the grid, packed: x, y and whether it is an inner vertex.
static uint32_t PackVertex(bool inner, int32_t x, int32_t y) {
    return (inner ? 1u << 28 : 0u) | (static_cast<uint32_t>(y) << 14) | static_cast<uint32_t>(x);
}

struct VertexMove {
    bool inner;
    int32_t x;
    int32_t y;
    float height;
};

void CWowEditTerrainEdits::ApplyStroke(const C3Vector* point, float elapsedSec) {
    const WowEditBrushSettings brush = WowEditTerrainGetBrush();

    if (!this->m_stroke || !point || elapsedSec <= 0.0f || !brush.enabled || brush.radius <= 0.0f || brush.strength <= 0.0f) {
        return;
    }

    const int32_t mode = this->m_strokeMode;

    if (mode == WOWEDITBRUSHMODE_PLATEAU && !this->m_hasPlateau) {
        this->m_plateau = point->z;
        this->m_hasPlateau = true;
    }

    const float raise = (this->m_strokeLower ? -RAISE_SPEED : RAISE_SPEED) * brush.strength * elapsedSec;
    const float level = LEVEL_RATE * brush.strength * elapsedSec;
    const int32_t minX = std::max(0, static_cast<int32_t>(floorf(GridCoordinate(point->y + brush.radius))));
    const int32_t maxX = std::min(OUTER_PER_AXIS - 1, static_cast<int32_t>(ceilf(GridCoordinate(point->y - brush.radius))));
    const int32_t minY = std::max(0, static_cast<int32_t>(floorf(GridCoordinate(point->x + brush.radius))));
    const int32_t maxY = std::min(OUTER_PER_AXIS - 1, static_cast<int32_t>(ceilf(GridCoordinate(point->x - brush.radius))));

    // The new heights, all worked out from the heights before this step.
    static TSGrowableArray<VertexMove> s_moves;
    s_moves.SetCount(0);

    for (int32_t pass = 0; pass < 2; pass++) {
        const bool inner = pass == 1;

        for (int32_t y = inner ? minY - 1 : minY; y <= maxY; y++) {
            for (int32_t x = inner ? minX - 1 : minX; x <= maxX; x++) {
                const C3Vector position = inner ? InnerPosition(x, y, 0.0f) : OuterPosition(x, y, 0.0f);
                const float dx = position.x - point->x;
                const float dy = position.y - point->y;
                const float weight = BrushWeight(brush, mode, sqrtf(dx * dx + dy * dy));

                if (weight <= 0.0f || !(inner ? CanMoveInner(x, y) : CanMoveOuter(x, y))) {
                    continue;
                }

                VertexRef refs[4];
                int32_t count;
                if (inner) {
                    InnerRef(x, y, refs[0]);
                } else {
                    OuterRefs(x, y, true, refs, count);
                }

                const float height = Height(refs[0]);
                float moved = height;

                if (mode == WOWEDITBRUSHMODE_PLATEAU) {
                    moved = height + (this->m_plateau - height) * fminf(1.0f, weight * level);
                } else if (mode == WOWEDITBRUSHMODE_SMOOTH) {
                    // The neighbors: an inner vertex's cell corners; an outer vertex's neighbors along x and y and the
                    // centers of its cells.
                    float sum = 0.0f;
                    int32_t neighbors = 0;
                    C3Vector neighbor;

                    if (inner) {
                        const int32_t cornerX[4] = { x, x + 1, x, x + 1 };
                        const int32_t cornerY[4] = { y, y, y + 1, y + 1 };

                        for (int32_t i = 0; i < 4; i++) {
                            if (OuterPoint(cornerX[i], cornerY[i], neighbor)) {
                                sum += neighbor.z;
                                neighbors++;
                            }
                        }
                    } else {
                        const int32_t sideX[4] = { x - 1, x + 1, x, x };
                        const int32_t sideY[4] = { y, y, y - 1, y + 1 };
                        const int32_t cellX[4] = { x - 1, x, x - 1, x };
                        const int32_t cellY[4] = { y - 1, y - 1, y, y };

                        for (int32_t i = 0; i < 4; i++) {
                            if (OuterPoint(sideX[i], sideY[i], neighbor)) {
                                sum += neighbor.z;
                                neighbors++;
                            }

                            if (InnerPoint(cellX[i], cellY[i], neighbor)) {
                                sum += neighbor.z;
                                neighbors++;
                            }
                        }
                    }

                    if (neighbors) {
                        moved = height + (sum / neighbors - height) * fminf(1.0f, weight * level);
                    }
                } else {
                    moved = height + raise * weight;
                }

                if (moved != height) {
                    *s_moves.New() = { inner, x, y, moved };
                }
            }
        }
    }

    if (!s_moves.Count()) {
        return;
    }

    // The vertices whose normals change: the moved ones and those sharing a triangle with one.
    static TSGrowableArray<uint32_t> s_normals;
    s_normals.SetCount(0);

    for (uint32_t i = 0; i < s_moves.Count(); i++) {
        const VertexMove& move = s_moves[i];

        if (move.inner) {
            *s_normals.New() = PackVertex(true, move.x, move.y);
            *s_normals.New() = PackVertex(false, move.x, move.y);
            *s_normals.New() = PackVertex(false, move.x + 1, move.y);
            *s_normals.New() = PackVertex(false, move.x, move.y + 1);
            *s_normals.New() = PackVertex(false, move.x + 1, move.y + 1);
        } else {
            *s_normals.New() = PackVertex(false, move.x, move.y);

            if (move.x > 0) {
                *s_normals.New() = PackVertex(false, move.x - 1, move.y);
            }
            if (move.x + 1 < OUTER_PER_AXIS) {
                *s_normals.New() = PackVertex(false, move.x + 1, move.y);
            }
            if (move.y > 0) {
                *s_normals.New() = PackVertex(false, move.x, move.y - 1);
            }
            if (move.y + 1 < OUTER_PER_AXIS) {
                *s_normals.New() = PackVertex(false, move.x, move.y + 1);
            }

            for (int32_t cellY = move.y - 1; cellY <= move.y; cellY++) {
                for (int32_t cellX = move.x - 1; cellX <= move.x; cellX++) {
                    if (cellX >= 0 && cellY >= 0 && cellX < INNER_PER_AXIS && cellY < INNER_PER_AXIS) {
                        *s_normals.New() = PackVertex(true, cellX, cellY);
                    }
                }
            }
        }
    }

    std::sort(s_normals.Ptr(), s_normals.Ptr() + s_normals.Count());
    s_normals.SetCount(static_cast<uint32_t>(std::unique(s_normals.Ptr(), s_normals.Ptr() + s_normals.Count()) - s_normals.Ptr()));

    // Every chunk the step writes, recorded for the undo step before it changes.
    static TSGrowableArray<CMapChunk*> s_touched;
    s_touched.SetCount(0);

    for (uint32_t i = 0; i < s_normals.Count(); i++) {
        const uint32_t vertex = s_normals[i];
        const int32_t x = static_cast<int32_t>(vertex & 0x3FFF);
        const int32_t y = static_cast<int32_t>((vertex >> 14) & 0x3FFF);
        VertexRef refs[4];
        int32_t count = 0;

        if (vertex >> 28) {
            count = InnerRef(x, y, refs[0]) ? 1 : 0;
        } else {
            OuterRefs(x, y, false, refs, count);
        }

        for (int32_t j = 0; j < count; j++) {
            *s_touched.New() = refs[j].chunk;
        }
    }

    std::sort(s_touched.Ptr(), s_touched.Ptr() + s_touched.Count());
    s_touched.SetCount(static_cast<uint32_t>(std::unique(s_touched.Ptr(), s_touched.Ptr() + s_touched.Count()) - s_touched.Ptr()));

    // And its data before this step, the saved state of a chunk with no edit (one may have been dropped earlier in the
    // stroke, its data the saved state again).
    static TSGrowableArray<WowEditChunkTerrain> s_before;
    s_before.SetCount(s_touched.Count());

    for (uint32_t i = 0; i < s_touched.Count(); i++) {
        this->StrokeChange(s_touched[i]);
        ReadChunk(s_touched[i], s_before[i]);
    }

    // The heights, in every chunk holding the vertex (each from its own MCNK position).
    for (uint32_t i = 0; i < s_moves.Count(); i++) {
        const VertexMove& move = s_moves[i];
        VertexRef refs[4];
        int32_t count = 0;

        if (move.inner) {
            count = InnerRef(move.x, move.y, refs[0]) ? 1 : 0;
        } else {
            OuterRefs(move.x, move.y, true, refs, count);
        }

        for (int32_t j = 0; j < count; j++) {
            refs[j].chunk->height[refs[j].index] = move.height - refs[j].chunk->topLeftCoords.z;
        }
    }

    // Then the normals, from the new heights.
    for (uint32_t i = 0; i < s_normals.Count(); i++) {
        const uint32_t vertex = s_normals[i];
        const int32_t x = static_cast<int32_t>(vertex & 0x3FFF);
        const int32_t y = static_cast<int32_t>((vertex >> 14) & 0x3FFF);
        VertexRef refs[4];
        int32_t count = 0;
        C3Vector normal;

        if (vertex >> 28) {
            count = InnerRef(x, y, refs[0]) ? 1 : 0;
            normal = InnerNormal(x, y);
        } else if (OuterNormal(x, y, normal)) {
            OuterRefs(x, y, false, refs, count);
        }

        for (int32_t j = 0; j < count; j++) {
            StoreNormal(refs[j], normal);
        }
    }

    for (uint32_t i = 0; i < s_touched.Count(); i++) {
        CMapChunk* chunk = s_touched[i];
        RefreshChunk(chunk);

        WowEditChunkTerrain current;
        ReadChunk(chunk, current);
        this->UpdateEdit(WowEditChunkKey(chunk->cOffset.x, chunk->cOffset.y), current, s_before[i]);
    }
}

// ---- Discarding and saving

void CWowEditTerrainEdits::DiscardChanges() {
    this->EndStroke();

    for (uint32_t i = 0; i < this->m_edits.Count(); i++) {
        const Edit& edit = this->m_edits[i];
        WowEditAdtChunk areaChunk;

        if (CMapChunk* chunk = LoadedChunk(WowEditChunkKeyX(edit.key), WowEditChunkKeyY(edit.key))) {
            WriteChunk(chunk, *edit.saved);
            RefreshChunk(chunk);
        } else if (AreaChunk(edit.key, areaChunk)) {
            memcpy(areaChunk.height, edit.saved->height, sizeof(edit.saved->height));
            memcpy(areaChunk.normals, edit.saved->normals, sizeof(edit.saved->normals));
        }

        delete edit.saved;
        delete edit.current;
    }

    this->m_edits.SetCount(0);
}

void CWowEditTerrainEdits::CollectTiles(TSGrowableArray<uint32_t>& tiles) const {
    for (uint32_t i = 0; i < this->m_edits.Count(); i++) {
        const uint32_t tile = WowEditChunkTile(this->m_edits.m_data[i].key);
        bool listed = false;

        for (uint32_t j = 0; j < tiles.Count() && !listed; j++) {
            listed = tiles[j] == tile;
        }

        if (!listed) {
            *tiles.New() = tile;
        }
    }
}

bool CWowEditTerrainEdits::WriteTile(uint32_t tile, const CWowEditAdtView& adt) const {
    for (uint32_t i = 0; i < this->m_edits.Count(); i++) {
        const Edit& edit = this->m_edits.m_data[i];
        WowEditAdtChunk chunk;

        if (WowEditChunkTile(edit.key) != tile) {
            continue;
        }

        if (!adt.GetChunk(WowEditChunkKeyX(edit.key) % MAP_CHUNKS_PER_AREA_AXIS, WowEditChunkKeyY(edit.key) % MAP_CHUNKS_PER_AREA_AXIS, chunk)) {
            return false;
        }

        // MCVT, and MCNR's normals (its padding left as it is).
        memcpy(chunk.height, edit.current->height, sizeof(edit.current->height));
        memcpy(chunk.normals, edit.current->normals, sizeof(edit.current->normals));
    }

    return true;
}

// The edits become the saved state. The chunks created hold them already (their data is their area's copy of its
// file); an area read again since the edit, whose chunks are not all created, gets them in its copy (complete, as the
// save waited for the reads in flight), so that its chunks are created from what was saved.
void CWowEditTerrainEdits::CommitSave() {
    for (uint32_t i = 0; i < this->m_edits.Count(); i++) {
        const Edit& edit = this->m_edits[i];
        const int32_t x = WowEditChunkKeyX(edit.key);
        const int32_t y = WowEditChunkKeyY(edit.key);
        CMapArea* area = CMap::GetAreaForChunk(x, y);
        CWowEditAdtView view;
        WowEditAdtChunk data;

        if (area && area->rawAreaData && view.Open(area->rawAreaData, static_cast<uint32_t>(area->rawAreaDataSize))
            && view.GetChunk(x % MAP_CHUNKS_PER_AREA_AXIS, y % MAP_CHUNKS_PER_AREA_AXIS, data)) {
            memcpy(data.height, edit.current->height, sizeof(edit.current->height));
            memcpy(data.normals, edit.current->normals, sizeof(edit.current->normals));
        }

        delete edit.saved;
        delete edit.current;
    }

    this->m_edits.SetCount(0);
}

#endif
