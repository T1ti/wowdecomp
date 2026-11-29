#ifndef WOWEDIT_SOURCE_APP_WOWEDITAREAEDITS_H
#define WOWEDIT_SOURCE_APP_WOWEDITAREAEDITS_H

// WowEdit: chunk area ID overrides painted in the editor (port).
//
// A paint stroke changes the area ID of one terrain chunk. Chunks are keyed by their map-wide chunk coordinates, which
// stay valid while tiles stream in and out. Until there is an ADT writer, the overrides are kept beside WowEdit.ini
// (<ini>.map-<id>.areas, "WOWEDIT_AREAS 1 <map>" then one "<x> <y> <area>" line per chunk) and shown by the Area IDs
// overlay through WowEditWorldGetAreaId.
//
// Clicks are queued by the view's input handlers and applied in the world update (ApplyPending), where the editor
// camera's projection is set for the pick ray. Each change is a CWowEditUndoable on the session's undo stack.

#ifdef WOWDECOMP_TOOL_FEATURES

#include <cstdint>
#include "Engine/Source/Storm/H/stpl.h"

class C3Vector;
class CMapChunk;
class CWowEditAreaChange;
class CWowEditUndoer;

class CWowEditAreaEdits {
    public:
    explicit CWowEditAreaEdits(CWowEditUndoer& undoer);

    bool OpenMap(int32_t mapId, const C3Vector* position, const char* settingsPath);
    bool HasUnsavedChanges() const;
    bool HasPendingActions() const;
    bool Save();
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
        uint32_t key; // ChunkKey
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
    static bool Equal(const Overrides& a, const Overrides& b);
    static void Copy(Overrides& dest, const Overrides& source);
    static bool Load(const char* path, int32_t mapId, Overrides& overrides);

    void ApplyPick(const PendingPick& pick, const C3Vector& cameraPosition);
    int32_t GetOverride(uint32_t key) const; // 0 when the chunk keeps its own area
    void SetOverride(uint32_t key, int32_t areaId);

    CWowEditUndoer& m_undoer;
    int32_t m_mapId = -1;
    bool m_painting = false;
    int32_t m_selectedAreaId = 0;
    char m_path[260] = {};
    Overrides m_overrides;
    Overrides m_saved;
    TSGrowableArray<PendingPick> m_pending;
};

#endif

#endif
