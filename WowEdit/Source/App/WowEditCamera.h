#ifndef WOWEDIT_SOURCE_APP_WOWEDITCAMERA_H
#define WOWEDIT_SOURCE_APP_WOWEDITCAMERA_H

// WowEdit: the free camera's controls (port).
//
// The world frame (WowEditWorldView.cpp) owns the camera; this drives it from the input layer (WowEditInput.cpp):
// right mouse button held to look around; W/S forward and back, A/D sideways, E/Q up and down (arrow keys too); Shift
// four times faster; the mouse wheel changes the speed. AZERTY keyboards get the same places: Z/S, Q/D, E/A.
// The camera has no roll: a yaw around Z from +X (north) and a pitch up from the horizon.

#ifdef WOWDECOMP_TOOL_FEATURES

#include <cstdint>
#include "Engine/Source/Event/Types.h"

class C3Vector;
class CSimpleCamera;

void WowEditCameraAttach(CSimpleCamera* camera);

C3Vector WowEditCameraForward();
float WowEditCameraYaw();
float WowEditCameraPitch();
void WowEditCameraSetFacing(float yaw, float pitch);
// Movement speed in yards per second (2 to 2000; the mouse wheel scales it).
float WowEditCameraSpeed();
void WowEditCameraSetSpeed(float yardsPerSecond);
// Moves the camera by the movement keys held, over elapsedSec.
void WowEditCameraMove(float elapsedSec);

// A movement key pressed or released; false if the key does not move the camera.
bool WowEditCameraKey(KEY key, bool down);
void WowEditCameraReleaseKeys();

// Looking around: from a cursor position (NDC), by the cursor's moves.
void WowEditCameraStartLook(float x, float y);
bool WowEditCameraLookTo(float x, float y); // false when not looking
void WowEditCameraStopLook();
bool WowEditCameraIsLooking();
void WowEditCameraWheel(float distance);

void WowEditCameraSetAzerty(bool azerty);
bool WowEditCameraGetAzerty();

#endif

#endif
