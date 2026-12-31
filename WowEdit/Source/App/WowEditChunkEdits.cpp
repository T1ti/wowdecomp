#include "WowEdit/Source/App/WowEditChunkEdits.h"

#ifdef WOWDECOMP_TOOL_FEATURES

#include <algorithm>
#include <cmath>
#include "Engine/Source/BlizzardCore/SFile2-Core.h"
#include "Engine/Source/Tempest/C3Vector.h"
#include "WoW/Source/WorldClient/CMap.h"
#include "WoW/Source/WorldClient/CMapArea.h"
#include "WoW/Source/WorldClient/CMapChunk.h"
#include "WoW/Source/WorldClient/DetailDoodad.h"
#include "WoW/Source/WorldClient/MapRenderChunk.h"
#include "WoW/Source/WorldClient/Types.h"
#include "WoW/Common/MapDefs.h"
#include "WowEdit/Source/App/WowEditAdtFile.h"
#include "WowEdit/Source/App/WowEditUndo.h"
#include "WowEdit/Source/WowEditTerrain.h"

// See WowEditChunkEdits.h.

// A hole is 2 x 2 terrain cells: 4 x 4 of them to a chunk, 4096 across the map. x counts along world -y (the ADT
// files' X, CMapChunk::cOffset.x), y along world -x.
static const int32_t HOLES_PER_MAP_AXIS = MAP_CHUNKS_PER_MAP_AXIS * TERRAIN_HOLES_PER_CHUNK_AXIS;
static const float HOLE_SIZE = TERRAIN_TILES_PER_HOLE_AXIS * SMOLTILE_SIZE;
static const float CHUNK_SIZE = TERRAIN_TILES_PER_CHUNK_AXIS * SMOLTILE_SIZE;

// ---- Chunks

static CMapChunk* LoadedChunk(int32_t chunkX, int32_t chunkY) {
    if (chunkX < 0 || chunkY < 0 || chunkX >= MAP_CHUNKS_PER_MAP_AXIS || chunkY >= MAP_CHUNKS_PER_MAP_AXIS) {
        return nullptr;
    }

    CMapArea* area = CMap::GetAreaForChunk(chunkX, chunkY);
    return area ? area->GetChunk(chunkX, chunkY) : nullptr;
}

static WowEditChunkFlags HeaderFlags(const SMChunk* header) {
    return { header->holes, (header->flags & SMChunk::FLAGS::IMPASSABLE) != 0 };
}

static void SetHeaderFlags(SMChunk* header, const WowEditChunkFlags& flags) {
    header->holes = flags.holes;
    header->flags = flags.impassable ? header->flags | SMChunk::FLAGS::IMPASSABLE : header->flags & ~SMChunk::FLAGS::IMPASSABLE;
}

// The chunk's MCNK header (in its area's copy of its file) and what CMapChunk::Create derived from its flags.
static void WriteChunk(CMapChunk* chunk, const WowEditChunkFlags& flags) {
    SetHeaderFlags(chunk->header, flags);
    chunk->flags = static_cast<MapObjFlag>(flags.impassable ? chunk->flags | MAPOBJ_FLAG_IMPASSABLE : chunk->flags & ~MAPOBJ_FLAG_IMPASSABLE);
}

// What the client derived from the holes when it batched and drew the chunk.
static void RefreshChunk(CMapChunk* chunk) {
    // The indices, refilled on the next draw (CMapRenderChunk::RenderPrepBufs); a chunk without buffers of its own
    // fills streaming ones each draw.
    if (CMapRenderChunk* renderChunk = chunk->m_renderChunk) {
        if (renderChunk->m_buf) {
            renderChunk->m_buf->m_indexBuf->m_hasData = 0;
        }
    }

    // Placed outside the holes when created: created again when next drawn.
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
static bool FileChunk(uint32_t key, WowEditChunkFlags& flags) {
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
        flags = HeaderFlags(chunk.header);
    }

    SFileUnloadFile(file);
    return found;
}

// ---- CWowEditChunkChange

// One chunk's state before and after a stroke.
class CWowEditChunkChange : public CWowEditUndoable {
    public:
    CWowEditChunkChange(CWowEditChunkEdits& edits, uint32_t key, const WowEditChunkFlags& before)
        : m_edits(edits), m_key(key), m_before(before), m_after(before) {
    }

    const char* GetName() override {
        return "Edit Chunk";
    }

    void Undo() override {
        this->m_edits.SetChunk(this->m_key, this->m_before);
    }

    void Redo() override {
        this->m_edits.SetChunk(this->m_key, this->m_after);
    }

    CWowEditChunkEdits& m_edits;
    uint32_t m_key;
    WowEditChunkFlags m_before;
    WowEditChunkFlags m_after;
};

// ---- CWowEditChunkEdits

CWowEditChunkEdits::CWowEditChunkEdits(CWowEditUndoer& undoer) : m_undoer(undoer) {
}

CWowEditChunkEdits::~CWowEditChunkEdits() {
    for (uint32_t i = 0; i < this->m_strokeChunks.Count(); i++) {
        delete this->m_strokeChunks[i].change;
    }

    delete this->m_stroke;
}

void CWowEditChunkEdits::ChunkCreated(CMapChunk* chunk) {
    uint32_t index;
    if (this->FindEdit(WowEditChunkKey(chunk->cOffset.x, chunk->cOffset.y), &index)) {
        WriteChunk(chunk, this->m_edits[index].current);
    }
}

bool CWowEditChunkEdits::HasUnsavedChanges() const {
    return this->m_edits.Count() != 0;
}

bool CWowEditChunkEdits::IsStroking() const {
    return this->m_stroke != nullptr;
}

bool CWowEditChunkEdits::FindEdit(uint32_t key, uint32_t* index) const {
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

void CWowEditChunkEdits::UpdateEdit(uint32_t key, const WowEditChunkFlags& current, const WowEditChunkFlags& before) {
    uint32_t index;

    if (!this->FindEdit(key, &index)) {
        if (current == before) {
            return;
        }

        this->m_edits.New();

        for (uint32_t i = this->m_edits.Count() - 1; i > index; i--) {
            this->m_edits[i] = this->m_edits[i - 1];
        }

        this->m_edits[index] = { key, before, current };
    }

    Edit& edit = this->m_edits[index];
    edit.current = current;

    if (edit.saved == edit.current) {
        for (uint32_t i = index + 1; i < this->m_edits.Count(); i++) {
            this->m_edits[i - 1] = this->m_edits[i];
        }

        this->m_edits.SetCount(this->m_edits.Count() - 1);
    }
}

void CWowEditChunkEdits::SetChunk(uint32_t key, const WowEditChunkFlags& flags) {
    // The state being replaced: memory (the saved state when the chunk has no edit), the edit, or the file.
    WowEditChunkFlags before = flags;
    CMapChunk* chunk = LoadedChunk(WowEditChunkKeyX(key), WowEditChunkKeyY(key));
    WowEditAdtChunk areaChunk;
    uint32_t index;
    const bool inArea = !chunk && AreaChunk(key, areaChunk);

    if (chunk) {
        before = HeaderFlags(chunk->header);
    } else if (this->FindEdit(key, &index)) {
        before = this->m_edits[index].current;
    } else if (inArea) {
        before = HeaderFlags(areaChunk.header);
    } else if (!FileChunk(key, before)) {
        // Unreadable: taken as saved but different, so the edit is kept.
        before = { static_cast<uint16_t>(~flags.holes), !flags.impassable };
    }

    if (chunk) {
        const bool holesChanged = chunk->header->holes != flags.holes;
        WriteChunk(chunk, flags);

        if (holesChanged) {
            RefreshChunk(chunk);
        }
    } else if (inArea) {
        SetHeaderFlags(areaChunk.header, flags);
    }

    this->UpdateEdit(key, flags, before);
}

CWowEditChunkChange* CWowEditChunkEdits::StrokeChange(CMapChunk* chunk) {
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

    auto* change = new CWowEditChunkChange(*this, key, HeaderFlags(chunk->header));
    this->m_strokeChunks.New();

    for (uint32_t i = this->m_strokeChunks.Count() - 1; i > low; i--) {
        this->m_strokeChunks[i] = this->m_strokeChunks[i - 1];
    }

    this->m_strokeChunks[low] = { key, change };
    return change;
}

void CWowEditChunkEdits::ChangeChunk(CMapChunk* chunk, const WowEditChunkFlags& flags) {
    const WowEditChunkFlags before = HeaderFlags(chunk->header);

    if (flags == before) {
        return;
    }

    this->StrokeChange(chunk);
    WriteChunk(chunk, flags);

    if (flags.holes != before.holes) {
        RefreshChunk(chunk);
    }

    this->UpdateEdit(WowEditChunkKey(chunk->cOffset.x, chunk->cOffset.y), flags, before);
}

// ---- Strokes

static const char* StrokeName(int32_t tool, bool erase, bool toggle) {
    if (toggle) {
        return tool == WOWEDITCHUNKTOOL_HOLES ? "Toggle Hole" : "Toggle Impassable Terrain";
    }

    if (tool == WOWEDITCHUNKTOOL_HOLES) {
        return erase ? "Fill Holes" : "Cut Holes";
    }

    return erase ? "Clear Impassable Terrain" : "Set Impassable Terrain";
}

void CWowEditChunkEdits::BeginStroke(bool erase) {
    this->EndStroke();

    const int32_t tool = WowEditTerrainGetChunkTool();
    if (tool == WOWEDITCHUNKTOOL_NONE) {
        return;
    }

    this->m_strokeTool = tool;
    this->m_strokeErase = erase;
    this->m_strokeReleased = false;
    this->m_strokeToggle = !WowEditTerrainGetChunkBrushOn(tool);
    this->m_strokeApplied = false;
    this->m_stroke = new CWowEditUndoableGroup(StrokeName(tool, erase, this->m_strokeToggle));
}

void CWowEditChunkEdits::ReleaseStroke() {
    this->m_strokeReleased = this->m_stroke != nullptr;
}

void CWowEditChunkEdits::EndStroke() {
    this->m_strokeReleased = false;

    if (!this->m_stroke) {
        return;
    }

    for (uint32_t i = 0; i < this->m_strokeChunks.Count(); i++) {
        CWowEditChunkChange* change = this->m_strokeChunks[i].change;
        const uint32_t key = this->m_strokeChunks[i].key;
        uint32_t index;

        // Its state now: in memory, or, streamed out during the stroke, in the edits (or saved again, as before).
        if (CMapChunk* chunk = LoadedChunk(WowEditChunkKeyX(key), WowEditChunkKeyY(key))) {
            change->m_after = HeaderFlags(chunk->header);
        } else if (this->FindEdit(key, &index)) {
            change->m_after = this->m_edits[index].current;
        } else {
            change->m_after = change->m_before;
        }

        if (change->m_before != change->m_after) {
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

// A map-wide grid index from a world coordinate (x along world -y, y along world -x), for cells of the given size.
static float GridCoordinate(float world, float size) {
    return (HALF_WORLD_SIZE - world) / size;
}

// The grid cells (holes or chunks) the brush takes: every one its circle touches, seen from above (the cell's nearest
// point to the brush center within its radius), so the one under the cursor too. Calls take(x, y) for each, x and y
// map-wide.
template <typename Take>
static void ForEachUnderBrush(const C3Vector& point, float radius, float size, int32_t perAxis, Take take) {
    const int32_t cursorX = static_cast<int32_t>(floorf(GridCoordinate(point.y, size)));
    const int32_t cursorY = static_cast<int32_t>(floorf(GridCoordinate(point.x, size)));
    const int32_t minX = std::max(0, static_cast<int32_t>(floorf(GridCoordinate(point.y + radius, size))));
    const int32_t maxX = std::min(perAxis - 1, static_cast<int32_t>(floorf(GridCoordinate(point.y - radius, size))));
    const int32_t minY = std::max(0, static_cast<int32_t>(floorf(GridCoordinate(point.x + radius, size))));
    const int32_t maxY = std::min(perAxis - 1, static_cast<int32_t>(floorf(GridCoordinate(point.x - radius, size))));

    for (int32_t y = minY; y <= maxY; y++) {
        for (int32_t x = minX; x <= maxX; x++) {
            // The cell's extent in world x and y, and its nearest point's distance to the brush center.
            const float maxWorldX = HALF_WORLD_SIZE - static_cast<float>(y) * size;
            const float maxWorldY = HALF_WORLD_SIZE - static_cast<float>(x) * size;
            const float dx = point.x - std::max(maxWorldX - size, std::min(point.x, maxWorldX));
            const float dy = point.y - std::max(maxWorldY - size, std::min(point.y, maxWorldY));

            if (dx * dx + dy * dy <= radius * radius || (x == cursorX && y == cursorY)) {
                take(x, y);
            }
        }
    }

    // Under the cursor but outside the box (a radius under half a cell).
    if (cursorX < minX || cursorX > maxX || cursorY < minY || cursorY > maxY) {
        if (cursorX >= 0 && cursorY >= 0 && cursorX < perAxis && cursorY < perAxis) {
            take(cursorX, cursorY);
        }
    }
}

void CWowEditChunkEdits::ApplyStroke(const C3Vector* point) {
    if (!this->m_stroke) {
        return;
    }

    // A toggle at the first point the cursor has on the terrain, then no more until the button is released.
    if (point && WowEditTerrainGetChunkTool() == this->m_strokeTool && !(this->m_strokeToggle && this->m_strokeApplied)) {
        this->ApplyBrush(*point);
        this->m_strokeApplied = true;
    }

    if (this->m_strokeReleased) {
        this->EndStroke();
    }
}

// A toggle takes the hole or chunk under the cursor alone (a radius of 0) and flips it.
void CWowEditChunkEdits::ApplyBrush(const C3Vector& point) {
    const bool toggle = this->m_strokeToggle;
    const float radius = toggle ? 0.0f : WowEditTerrainGetChunkBrushRadius(this->m_strokeTool);
    const bool set = !this->m_strokeErase;

    if (this->m_strokeTool == WOWEDITCHUNKTOOL_HOLES) {
        ForEachUnderBrush(point, radius, HOLE_SIZE, HOLES_PER_MAP_AXIS, [this, set, toggle](int32_t x, int32_t y) {
            CMapChunk* chunk = LoadedChunk(x / TERRAIN_HOLES_PER_CHUNK_AXIS, y / TERRAIN_HOLES_PER_CHUNK_AXIS);
            if (!chunk) {
                return;
            }

            const uint16_t bit = static_cast<uint16_t>(CMap::s_holeMask[TERRAIN_HOLES_PER_CHUNK_AXIS * (y % TERRAIN_HOLES_PER_CHUNK_AXIS) + x % TERRAIN_HOLES_PER_CHUNK_AXIS]);
            WowEditChunkFlags flags = HeaderFlags(chunk->header);
            flags.holes = static_cast<uint16_t>(toggle ? flags.holes ^ bit : set ? flags.holes | bit : flags.holes & ~bit);
            this->ChangeChunk(chunk, flags);
        });
    } else {
        ForEachUnderBrush(point, radius, CHUNK_SIZE, MAP_CHUNKS_PER_MAP_AXIS, [this, set, toggle](int32_t x, int32_t y) {
            CMapChunk* chunk = LoadedChunk(x, y);
            if (!chunk) {
                return;
            }

            WowEditChunkFlags flags = HeaderFlags(chunk->header);
            flags.impassable = toggle ? !flags.impassable : set;
            this->ChangeChunk(chunk, flags);
        });
    }
}

// ---- Discarding and saving

void CWowEditChunkEdits::DiscardChanges() {
    this->EndStroke();

    for (uint32_t i = 0; i < this->m_edits.Count(); i++) {
        const Edit& edit = this->m_edits[i];
        WowEditAdtChunk areaChunk;

        if (CMapChunk* chunk = LoadedChunk(WowEditChunkKeyX(edit.key), WowEditChunkKeyY(edit.key))) {
            const bool holesChanged = chunk->header->holes != edit.saved.holes;
            WriteChunk(chunk, edit.saved);

            if (holesChanged) {
                RefreshChunk(chunk);
            }
        } else if (AreaChunk(edit.key, areaChunk)) {
            SetHeaderFlags(areaChunk.header, edit.saved);
        }
    }

    this->m_edits.SetCount(0);
}

void CWowEditChunkEdits::CollectTiles(TSGrowableArray<uint32_t>& tiles) const {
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

bool CWowEditChunkEdits::WriteTile(uint32_t tile, const CWowEditAdtView& adt) const {
    for (uint32_t i = 0; i < this->m_edits.Count(); i++) {
        const Edit& edit = this->m_edits.m_data[i];
        WowEditAdtChunk chunk;

        if (WowEditChunkTile(edit.key) != tile) {
            continue;
        }

        if (!adt.GetChunk(WowEditChunkKeyX(edit.key) % MAP_CHUNKS_PER_AREA_AXIS, WowEditChunkKeyY(edit.key) % MAP_CHUNKS_PER_AREA_AXIS, chunk)) {
            return false;
        }

        SetHeaderFlags(chunk.header, edit.current);
    }

    return true;
}

// The edits become the saved state. The chunks created hold them already (their header is in their area's copy of the
// file); an area read again since the edit gets them in its copy, so that its chunks are created from what was saved.
void CWowEditChunkEdits::CommitSave() {
    for (uint32_t i = 0; i < this->m_edits.Count(); i++) {
        const Edit& edit = this->m_edits[i];
        WowEditAdtChunk areaChunk;

        if (AreaChunk(edit.key, areaChunk)) {
            SetHeaderFlags(areaChunk.header, edit.current);
        }
    }

    this->m_edits.SetCount(0);
}

#endif
