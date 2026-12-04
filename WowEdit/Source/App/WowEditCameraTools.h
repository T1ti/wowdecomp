#ifndef WOWEDIT_SOURCE_APP_WOWEDITCAMERATOOLS_H
#define WOWEDIT_SOURCE_APP_WOWEDITCAMERATOOLS_H

// WowEdit: camera tools for scripted and agent-driven sessions (port addition, no Blizzard counterpart).
//
// Console commands (open the console with ~, or ² on AZERTY keyboards):
//   camPos                          prints the camera: position, yaw and pitch (degrees), ADT tile and chunk, PM4 cell,
//                                   and writes the same to WowEditCamera.txt next to WowEdit64.exe
//   camGoto x y z [yaw [pitch]]     moves the camera to a world position, optionally facing yaw/pitch (degrees)
//   camFace yaw pitch               turns the camera: yaw counterclockwise from +X (north), pitch up from the horizon
//   camTile x y [above [pitch]]     moves above the middle of ADT tile x_y (file naming: x along world -Y), dropped onto
//                                   the ground once it loads and lifted by "above" yards (default 150), looking down
//                                   at "pitch" degrees (default -60), facing north
//   camGround [above]               drops the camera onto the ground below, lifted by "above" yards (default 2)
//   camSpeed yards                  sets the movement speed (yards per second)
//   viewToggle <label> [0|1]        sets a view toggle by its menu label (e.g. "viewToggle Pathing 1"); without a value
//                                   it flips, without a label it lists them
//
// The command file: WowEditCommands.txt next to WowEdit64.exe. A few times a second the editor runs each of its lines
// as a console command (any command, not only the ones above), deletes the file, and writes the camera state to
// WowEditCamera.txt. An agent or a script drives the view without keyboard or mouse input by writing that file, then
// reads the camera back.
//
// The Camera Position view toggle (View > Display) shows the camera state on the view, under the toolbar.

#ifdef WOWDECOMP_TOOL_FEATURES

class CSimpleCamera;

// Registers the console commands (once).
void WowEditCameraToolsInitialize();
// Each frame, before the world update: runs the command file when there is one.
void WowEditCameraToolsUpdate(CSimpleCamera& camera);
// Queues the Camera Position text on the Gxu debug draw, when the toggle is on.
void WowEditCameraToolsDraw(const CSimpleCamera& camera);

void WowEditSetCameraInfo(bool show);
bool WowEditGetCameraInfo();

#endif

#endif
