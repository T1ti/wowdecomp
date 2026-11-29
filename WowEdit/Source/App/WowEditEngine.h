#ifndef WOWEDIT_SOURCE_APP_WOWEDITENGINE_H
#define WOWEDIT_SOURCE_APP_WOWEDITENGINE_H

// WowEdit: the editor's side of the engine and its lifecycle (port), built only with WOWDECOMP_TOOL_FEATURES.
//
// Blizzard's tools linked the same engine as the game, and the world editor was a Windows application of its own
// (MFC) around it. The editor is split the same way here:
//
//   WowEdit/ (this library)             the editor core, free of any window toolkit: the engine lifecycle (this file),
//                                       the session, commands, modules and undo, the world view and the edits.
//   Tools/WowEditApp (WowEdit64.exe)    the MFC application: CWinApp, the main frame with its menus, toolbars and
//                                       control bars, the document (the open map) and the view the 3D window lives
//                                       in. It routes MFC commands (ON_COMMAND, ON_UPDATE_COMMAND_UI) to the session.
//
//   CWowEditSession (WowEditSession.h)     one per engine run: the commander, the undo stack, the area edits.
//   CWowEditCommander (WowEditCommander.h) dispatches editor commands to modules (War3 WorldEdit's CCommander).
//   CWowEditModule (WowEditModule.h)       runs commands and reports their state for one editor tool (CWEModule).
//   CWowEditUndoer (WowEditUndo.h)         the undo and redo stacks of CWowEditUndoable changes (CUndoable).
//   WowEditWorldView (WowEditWorldView.h)  the world drawn without the game, the free camera, map loading.
//
// The engine keeps the main loop (EventDoMessageLoop): the host is the application around it, not its owner.
//   - Gx creates its device window as a child of the host's view window (GxSetHostWindow), sized to it.
//   - The engine's message pump hands each message to the host first (OsGuiSetMessageFilter), for MFC's
//     PreTranslateMessage: accelerators, dialog keyboard navigation, tooltips.
//   - Once per frame the engine calls the host's idle (for MFC, CWinApp::OnIdle: the command UI updates).
//   - The host closes the editor with WowEditEngineClose, after asking to save; a close the engine gets itself
//     (the device window's system menu) goes to the host's confirmClose first.
//
// The editor reads the data folder and start position from WowEdit.ini (WowEditSettings.h) and keeps its own cvars,
// a windowed device: the device window is a child of the host's view.
//
// The editor links the engine and the world, not the game (as the Warcraft III World Editor, which has no game
// simulation in it). It has its own start-up (WowEditStartup.h) instead of the client's, and the world reaches the
// game (objects, the active player, the game camera, the interface, the loading screen, the sound interface) only
// through its game services (WoW/Source/WorldClient/WorldGameServices.h), which the client fills and the editor leaves
// empty. What the editor shows of the world beyond the map files (creatures, game objects, previews) is its own:
// models it places itself, not game objects.

#ifdef WOWDECOMP_TOOL_FEATURES

#include <cstdint>

class CWowEditSession;

struct WowEditHost {
    // The window the 3D view is a child of (an HWND), already created and sized.
    void* viewWindow;
    void* param;
    // In the engine's initialization, once the session exists; and before it is destroyed.
    void (*sessionCreated)(CWowEditSession& session, void* param);
    void (*sessionDestroying)(CWowEditSession& session, void* param);
    // Before the engine's message translation; nonzero when the host handled the message (a MSG*).
    int32_t (*preTranslateMessage)(void* message, void* param);
    // Once per frame, before the world updates.
    void (*idle)(void* param);
    // The engine was asked to close (not by WowEditEngineClose); nonzero to close now.
    int32_t (*confirmClose)(void* param);
    // The right mouse button turns the camera: the host hides the cursor over the view.
    void (*setViewportCursor)(bool looking, void* param);
};

// Runs the editor: engine start-up, the main loop until it closes, shutdown. Read the settings (WowEditLoadSettings)
// first. Returns the process exit code.
int32_t WowEditEngineRun(const WowEditHost& host);
// From the host, after it has asked to save: closes the editor at the end of this frame.
void WowEditEngineClose();

#endif

#endif
