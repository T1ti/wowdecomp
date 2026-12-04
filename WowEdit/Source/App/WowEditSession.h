#ifndef WOWEDIT_SOURCE_APP_WOWEDITSESSION_H
#define WOWEDIT_SOURCE_APP_WOWEDITSESSION_H

// WowEdit: the editing session (port; see App/WowEditEngine.h).
//
// One session per initialized engine. Create and destroy it in the interactive context while Gx is alive. The
// application's document wraps it: the document's undo and redo and its saved state are the session's, and the
// application's tools (Tools/WowEditApp/EditTools.h) work on what it holds.
//
// This header carries no engine or Storm types, so the MFC application can include it (WowEditEngine.h).

#ifdef WOWDECOMP_TOOL_FEATURES

#include <cstdint>

class C3Vector;
class CWowEditUndoable;

class CWowEditSession {
    public:
    CWowEditSession();
    ~CWowEditSession();

    CWowEditSession(const CWowEditSession&) = delete;
    CWowEditSession& operator=(const CWowEditSession&) = delete;

    // The undo stack (WowEditUndo.h).
    bool CanUndo();
    bool CanRedo();
    void Undo();
    void Redo();
    // For the Edit menu ("Undo Paint Area"); nullptr when there is nothing to undo or redo.
    const char* GetUndoName();
    const char* GetRedoName();
    // A step of the application's own (the Spawn Tool's database edits), which the stack then owns.
    void AddUndo(CWowEditUndoable* undoable);
    CWowEditUndoable* GetNextUndo();

    // False when the map's data or its saved edits cannot be read, or the current map has unsaved edits.
    bool OpenMap(int32_t mapId, const C3Vector* position);
    int32_t GetMapId();

    // Painting chunk area overrides with the clicks in the world view (WowEditAreaEdits.h).
    bool IsAreaPainting();
    void SetAreaPainting(bool painting);

    // The current map's edits (WowEditAreaEdits.h, WowEditTerrainEdits.h, WowEditChunkEdits.h).
    bool HasUnsavedChanges();
    // Clicks not yet applied (they apply in the next frame); nothing can be saved until then.
    bool HasPendingActions();
    // Saved: the number of ADTs written (0 when there was nothing to save).
    bool SaveChanges(uint32_t* savedTiles = nullptr);
    void DiscardChanges();

    struct Members;

    private:
    Members* m_members;
};

#endif

#endif
