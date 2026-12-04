#ifndef WOWEDIT_SOURCE_APP_WOWEDITCHUNKEDITS_H
#define WOWEDIT_SOURCE_APP_WOWEDITCHUNKEDITS_H

// WowEdit: terrain holes and impassable chunks (port).
//
// WoWEdit 4.0.0's Terrain menu and tools bar have Holes and Impassable Terrain (seen in screenshots, no behaviour
// known); these are the port's take on them: two tools that set or clear MCNK data, each with a round brush whose
// only setting is its size, the radius in yards, and which can be turned off (WowEditTerrain.h:
// WowEditTerrainSetChunkTool, WowEditTerrainSetChunkBrushOn).
//   - Brush on: while the left button is held, Shift sets and Ctrl clears (Ctrl wins when both are down) under the
//     brush each frame; a plain click does nothing, so a stray click edits nothing.
//   - Brush off: a click, with or without Shift or Ctrl, toggles the one hole or chunk under the cursor, once.
//   - Holes: the MCNK holes mask (SMChunk::holes), 4 x 4 bits per chunk, each bit a hole of 2 x 2 terrain cells, as
//     the client tests them (CMap::s_holeMask[4 * (row >> 1) + (col >> 1)] in CMapChunk::CreateIndices and the
//     terrain queries). The brush takes the hole cells whose center lies within its radius, and always the one under
//     the cursor. The cursor sees through holes (WowEditPickTerrainThroughHoles), so a hole can be clicked to fill it.
//   - Impassable Terrain: the MCNK IMPASSABLE flag (SMChunk::FLAGS::IMPASSABLE), which CMapChunk::Create turns into
//     MAPOBJ_FLAG_IMPASSABLE: the client's collision then walls the chunk in (CMap::CreateImpassableFacets). The brush
//     takes the chunks whose center lies within its radius, and always the one under the cursor.
//
// The edits change the loaded tiles' ADT data in memory, which the client reads them from (CMapChunk::header points
// into its area's copy of its file), and the chunk's MAPOBJ_FLAG_IMPASSABLE; a chunk whose holes changed gets its
// render indices rebuilt (CMapRenderChunk::RenderPrepBufs, on the next draw) and its ground clutter placed again. The
// queries (collision, heights, the cursor's pick, the occlusion buffer) read the holes as they run.
//
// As the terrain edits (WowEditTerrainEdits.h): one undo step per stroke, with one undoable per chunk it changed; each
// edited chunk's state is kept with its saved state, put back into a tile read again from its file
// (ChunkCreated), and written by Save into the tile's MCNK header (CWowEditSession::SaveChanges): the holes, and the
// IMPASSABLE bit of its flags, the other bits left as they are.

#ifdef WOWDECOMP_TOOL_FEATURES

#include <cstdint>
#include "Engine/Source/Storm/H/stpl.h"

class C3Vector;
class CMapChunk;
class CWowEditAdtView;
class CWowEditChunkChange;
class CWowEditUndoableGroup;
class CWowEditUndoer;

// What the tools edit of a chunk.
struct WowEditChunkFlags {
    uint16_t holes; // SMChunk::holes
    bool impassable; // SMChunk::FLAGS::IMPASSABLE

    bool operator==(const WowEditChunkFlags& other) const {
        return holes == other.holes && impassable == other.impassable;
    }

    bool operator!=(const WowEditChunkFlags& other) const {
        return !(*this == other);
    }
};

class CWowEditChunkEdits {
    public:
    explicit CWowEditChunkEdits(CWowEditUndoer& undoer);
    ~CWowEditChunkEdits();
    CWowEditChunkEdits(const CWowEditChunkEdits&) = delete;
    CWowEditChunkEdits& operator=(const CWowEditChunkEdits&) = delete;

    bool HasUnsavedChanges() const;
    bool IsStroking() const;

    // The left button down (with Shift or Ctrl, for the tool that is up, or any click with its brush off) and up in
    // the world view; the stroke applies each frame in between (ApplyStroke), or once with the brush off, toggling.
    // Erase: Ctrl, clearing rather than setting (the brush on). The button's release applies the
    // stroke once more in the next world update before it ends, so that a quick click, down and up between two frames,
    // still edits; EndStroke ends it at once (a lost focus, a right click, undo).
    void BeginStroke(bool erase);
    void ReleaseStroke();
    void EndStroke();
    // With the editor camera's projection set: the terrain point under the cursor, holes seen through (nullptr when
    // there is none). Ends a released stroke.
    void ApplyStroke(const C3Vector* point);

    // Back to the saved state (the application's "don't save").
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
    friend class CWowEditChunkChange;

    struct Edit {
        uint32_t key; // WowEditChunkKey
        WowEditChunkFlags saved;
        WowEditChunkFlags current;
    };

    struct StrokeChunk {
        uint32_t key;
        CWowEditChunkChange* change;
    };

    bool FindEdit(uint32_t key, uint32_t* index) const;
    // The chunk's state is now current, and before was its state before the change: keeps the edit, or drops it when
    // it is the saved state again.
    void UpdateEdit(uint32_t key, const WowEditChunkFlags& current, const WowEditChunkFlags& before);
    // Undo and redo: the chunk's state in memory (when its tile is loaded) and in the edits.
    void SetChunk(uint32_t key, const WowEditChunkFlags& flags);
    CWowEditChunkChange* StrokeChange(CMapChunk* chunk);
    // The brush at the point, for the stroke's tool.
    void ApplyBrush(const C3Vector& point);
    // One chunk of the stroke: the change recorded before it is made, then made.
    void ChangeChunk(CMapChunk* chunk, const WowEditChunkFlags& flags);

    CWowEditUndoer& m_undoer;
    TSGrowableArray<Edit> m_edits; // sorted by key

    CWowEditUndoableGroup* m_stroke = nullptr;
    TSGrowableArray<StrokeChunk> m_strokeChunks; // sorted by key
    int32_t m_strokeTool = 0; // WOWEDITCHUNKTOOL
    bool m_strokeErase = false;
    bool m_strokeReleased = false;
    bool m_strokeToggle = false; // the tool's brush off: one hole or chunk toggled
    bool m_strokeApplied = false; // the toggle made
};

#endif

#endif
