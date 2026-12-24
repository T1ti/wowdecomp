#ifndef WOWEDIT_SOURCE_APP_WOWEDITCOMMANDFILE_H
#define WOWEDIT_SOURCE_APP_WOWEDITCOMMANDFILE_H

// WowEdit: the command file, for scripts and agents that drive the editor (port addition, no Blizzard counterpart).
//
// A few times a second the editor takes WowEditCommands.txt next to WowEdit64.exe: it reads its lines, deletes the file
// and runs each line as a console command (any command). Empty lines and lines starting with ; or # are skipped. Write
// the file under another name and rename it, so that the editor does not read half of it.
//
// The lines run one after another, each once the one before is done: a map opened, the minimap rendered (renderMinimap),
// or "wait" over. A new file's lines go after those still waiting, except that a file starting with the line "stop" drops
// them and ends what is running.
//
// Console commands, which work in the console too:
//   openMap <ID | folder>      opens a map by its Map.dbc ID or its folder under World\Maps
//   saveEdits                  saves the map's edits (File > Save Edits)
//   discardEdits               drops the map's edits that are not saved
//   wait [seconds]             only in the command file: waits that long, or without a number until the view has loaded
//   closeEditor                closes the editor
//
// openMap and closeEditor do nothing while there are unsaved edits, as nobody may be there to answer the question about
// them. A command here that fails drops the lines after it.
//
// WowEditCamera.txt (WowEditCameraTools.h) is written when the lines have run. Its first line tells how it went: "ok", or
// "failed: " and the line. It is deleted when a file is taken, so once it is there the lines are done.

#ifdef WOWDECOMP_TOOL_FEATURES

class CWowEditSession;

// Registers the console commands (once). The session is nullptr when it is gone.
void WowEditCommandFileSetSession(CWowEditSession* session);
// Once per frame, before the world is drawn: a map can open here.
void WowEditCommandFileUpdate();

#endif

#endif
