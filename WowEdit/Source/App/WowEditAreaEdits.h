#ifndef WOWEDIT_SOURCE_APP_WOWEDITAREAEDITS_H
#define WOWEDIT_SOURCE_APP_WOWEDITAREAEDITS_H

// WowEdit: chunk area ID overrides painted in the editor (port).
//
// A paint stroke changes the area ID of one terrain chunk. Chunks are keyed by their map-wide chunk coordinates, which
// stay valid while tiles stream in and out. Save writes the edited MCNK area IDs into loose ADTs in the project folder.
// The sidecar of older builds beside WowEdit.ini (<ini>.map-<id>.areas) opens as unsaved edits; once they are saved, it
// is renamed to <sidecar>.imported.
//
// Clicks are queued by the view's input handlers and applied in the world update (ApplyPending), where the editor
// camera's projection is set for the pick ray. Each change is a CWowEditUndoable on the session's undo stack.

#ifdef WOWDECOMP_TOOL_FEATURES

#include <cstdint>
#include "Engine/Source/Storm/H/stpl.h"

class C3Vector;
class CMapChunk;
class CWowEditAdtView;
class CWowEditAreaChange;
class CWowEditUndoer;

class CWowEditAreaEdits {
    public:
    explicit CWowEditAreaEdits(CWowEditUndoer& undoer);

    bool OpenMap(int32_t mapId, const C3Vector* position, const char* settingsPath);
    bool HasUnsavedChanges() const;
    bool HasPendingActions() const;
    // Save, with the session (CWowEditSession::SaveChanges): the tiles to write, the edits written into a tile's ADT,
    // then, once every tile is written, the edits made the saved state.
    void CollectTiles(TSGrowableArray<uint32_t>& tiles) const;
    bool WriteTile(uint32_t tile, const CWowEditAdtView& adt) const;
    void CommitSave();
    // Back to the last saved overrides (the application's "don't save"), dropping the undo steps that made them.
    void DiscardChanges();

    int32_t AreaId(const CMapChunk& chunk) const;
    bool IsPainting() const;
    void SetPainting(bool painting);
    bool SelectArea(int32_t areaId);
    int32_t SelectedArea() const;

    // Called by the input handlers. Positions are normalized within the viewport.
    void QueuePick(float x, float y, bool sample);
    // Called with the editor camera projection set, before the shared scene update.
    void ApplyPending(const C3Vector& cameraPosition);
    void CancelPicks();

    private:
    friend class CWowEditAreaChange;

    struct Override {
        uint32_t key; // WowEditChunkKey
        int32_t areaId;
    };

    struct PendingPick {
        float x;
        float y;
        bool sample;
    };

    // Sorted by key.
    typedef TSGrowableArray<Override> Overrides;

    static bool Find(const Overrides& overrides, uint32_t key, uint32_t* index);
    static bool Load(const char* path, int32_t mapId, Overrides& overrides);
    static void Set(Overrides& overrides, uint32_t key, int32_t areaId);

    void ApplyPick(const PendingPick& pick, const C3Vector& cameraPosition);
    void SetOverride(uint32_t key, int32_t areaId);

    CWowEditUndoer& m_undoer;
    int32_t m_mapId = -1;
    bool m_painting = false;
    int32_t m_selectedAreaId = 0;
    char m_sidecarPath[300] = {};
    Overrides m_overrides;
    Overrides m_saved;
    TSGrowableArray<PendingPick> m_pending;
};

#endif

#endif
