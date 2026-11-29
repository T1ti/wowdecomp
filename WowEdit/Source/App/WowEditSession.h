#ifndef WOWEDIT_SOURCE_APP_WOWEDITSESSION_H
#define WOWEDIT_SOURCE_APP_WOWEDITSESSION_H

// WowEdit: the editing session (port; see App/WowEditEngine.h).
//
// One session per initialized engine. Create and destroy it in the interactive context while Gx is alive. The
// application's document wraps it: every editor command goes through DoCommand and GetCommandStatus, and the
// document's saved state is the session's.
//
// This header carries no engine or Storm types, so the MFC application can include it (WowEditEngine.h).

#ifdef WOWDECOMP_TOOL_FEATURES

#include <cstdint>

class C3Vector;

class CWowEditSession {
    public:
    explicit CWowEditSession(void (*setViewportCursor)(bool looking));
    ~CWowEditSession();

    CWowEditSession(const CWowEditSession&) = delete;
    CWowEditSession& operator=(const CWowEditSession&) = delete;

    // WOWEDITCMD (WowEditCommands.h).
    bool DoCommand(int32_t command);
    void GetCommandStatus(int32_t command, bool* enabled, bool* checked);
    // For the Edit menu ("Undo Paint Area"); nullptr when there is nothing to undo or redo.
    const char* GetUndoName();
    const char* GetRedoName();

    // False when the map's data or its saved edits cannot be read, or the current map has unsaved edits.
    bool OpenMap(int32_t mapId, const C3Vector* position);
    int32_t GetMapId();

    // The current map's edits (WowEditAreaEdits.h).
    bool HasUnsavedChanges();
    // Clicks not yet applied (they apply in the next frame); nothing can be saved until then.
    bool HasPendingActions();
    bool SaveChanges();
    void DiscardChanges();

    private:
    struct Members;
    Members* m_members;
};

#endif

#endif
