#ifndef WOWEDIT_SOURCE_APP_WOWEDITTERRAINEDITS_H
#define WOWEDIT_SOURCE_APP_WOWEDITTERRAINEDITS_H

// WowEdit: terrain height edits (port).
//
// The Terrain tool's brush (WowEditTerrain.h: mode, radius, falloff, strength) edits the heights while the left button
// is held: the hill modes and Vert raise the ground (lower it with Ctrl), Plateau flattens it to the height under the
// cursor where the stroke started, Smooth evens it out. A stroke changes the loaded tiles' ADT data in memory, which
// the chunks draw from (CMapChunk::height and normals point into their area's copy of its file), then refreshes what
// the client derived from it:
//   - the normals (MCNR, stored in the file as the client reads them) of the vertices whose triangles moved, the
//     moved vertices and the ones next to them, worked out from the terrain's triangles (four per cell, around its
//     center vertex) as the area-weighted sum of their face normals;
//   - each touched chunk's bounds (CMapChunk::CreateBounds), its render chunk's bounds and vertices (refilled from the
//     chunk on the next draw, as when the client streams them), and its ground clutter, placed again on the new ground.
// Collision, the cursor's pick and the occlusion buffer read the heights as they draw or query.
//
// A vertex on a chunk's edge is stored in every chunk that has it (two, four at a corner), across tiles too: they move
// together, and their normals are worked out across the edge. A vertex moves only when every chunk holding it or a
// vertex whose normal it changes is loaded, so that no copy is left behind.
//
// Undo: one step per stroke, with one undoable per chunk the stroke touched (its heights, or along the stroke's edge
// only normals) holding the chunk's heights and normals before and after; undo and redo put those back with no new
// computation. Unsaved: each edited chunk's data is kept here with its saved state, so that a tile read again from its
// file (streaming, an asset reload) gets the edits back when its chunks are created (ChunkCreated), and Save
// writes them into the tiles' MCVT and MCNR (CWowEditSession::SaveChanges, with the area edits). Strokes edit memory
// only; files change on save.

#ifdef WOWDECOMP_TOOL_FEATURES

#include <cstdint>
#include "Engine/Source/Storm/H/stpl.h"
#include "WoW/Common/MapDefs.h"

class C3Vector;
class CMapChunk;
class CWowEditAdtView;
class CWowEditTerrainChange;
class CWowEditUndoableGroup;
class CWowEditUndoer;

// A chunk's terrain data as the ADT stores it: MCVT and MCNR.
struct WowEditChunkTerrain {
    float height[TERRAIN_CHUNK_VERTEX_COUNT]; // from the MCNK position's z
    int8_t normals[TERRAIN_CHUNK_VERTEX_COUNT * 3];
};

class CWowEditTerrainEdits {
    public:
    explicit CWowEditTerrainEdits(CWowEditUndoer& undoer);
    ~CWowEditTerrainEdits();
    CWowEditTerrainEdits(const CWowEditTerrainEdits&) = delete;
    CWowEditTerrainEdits& operator=(const CWowEditTerrainEdits&) = delete;

    bool HasUnsavedChanges() const;
    bool IsStroking() const;

    // The left button down and up in the world view; the stroke applies each frame in between (ApplyStroke).
    void BeginStroke(bool lower);
    void EndStroke();
    // With the editor camera's projection set: the terrain point under the cursor (nullptr when there is none).
    void ApplyStroke(const C3Vector* point, float elapsedSec);

    // Back to the saved heights (the application's "don't save").
    void DiscardChanges();

    // Save, with the session (CWowEditSession::SaveChanges): the tiles to write, the edits written into a tile's ADT,
    // then, once every tile is written, the edits made the saved state.
    void CollectTiles(TSGrowableArray<uint32_t>& tiles) const;
    bool WriteTile(uint32_t tile, const CWowEditAdtView& adt) const;
    void CommitSave();

    // From the session's chunk-created hook (WorldEditSetChunkCreated): a chunk created from its area's copy of its
    // file, read again from the file when its tile streamed out, gets its edits back.
    void ChunkCreated(CMapChunk* chunk);

    private:
    friend class CWowEditTerrainChange;

    struct Edit {
        uint32_t key; // WowEditChunkKey
        WowEditChunkTerrain* saved;
        WowEditChunkTerrain* current;
    };

    struct StrokeChunk {
        uint32_t key;
        CWowEditTerrainChange* change;
    };

    bool FindEdit(uint32_t key, uint32_t* index) const;
    // The chunk's data is now current, and before was its data before the change (its saved state when it had no
    // edit): keeps the edit, or drops it when it is the saved state again.
    void UpdateEdit(uint32_t key, const WowEditChunkTerrain& current, const WowEditChunkTerrain& before);
    // Undo and redo: the chunk's data in memory (when its tile is loaded) and in the edits.
    void SetChunk(uint32_t key, const WowEditChunkTerrain& data);
    CWowEditTerrainChange* StrokeChange(CMapChunk* chunk);

    CWowEditUndoer& m_undoer;
    TSGrowableArray<Edit> m_edits; // sorted by key

    CWowEditUndoableGroup* m_stroke = nullptr;
    TSGrowableArray<StrokeChunk> m_strokeChunks; // sorted by key
    int32_t m_strokeMode = 0;
    bool m_strokeLower = false;
    bool m_hasPlateau = false;
    float m_plateau = 0.0f;
};

#endif

#endif
