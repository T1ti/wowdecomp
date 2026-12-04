#include "WowEdit/Source/App/WowEditCamera.h"

#ifdef WOWDECOMP_TOOL_FEATURES

#include <cmath>
#include "Engine/Source/ConsoleBase/IConsole.h"
#include "Engine/Source/Tempest/C3Vector.h"
#include "WoW/Source/UIUtil/CSimpleCamera.h"

// See WowEditCamera.h.

static CSimpleCamera* s_camera;
static float s_yaw;
static float s_pitch;
static float s_speed = 30.0f; // yards per second
static bool s_looking;
static float s_lookX; // the cursor at the last look step (NDC)
static float s_lookY;
// Movement keys for an AZERTY keyboard (the keys arrive as the layout names them, not by position).
static bool s_azerty;

static const float MAX_PITCH = 1.55f;

enum MOVE_KEY {
    MOVE_FORWARD,
    MOVE_BACK,
    MOVE_LEFT,
    MOVE_RIGHT,
    MOVE_UP,
    MOVE_DOWN,
    MOVE_FAST,
    NUM_MOVE_KEYS,
};

static bool s_moveKeys[NUM_MOVE_KEYS];

void WowEditCameraAttach(CSimpleCamera* camera) {
    s_camera = camera;
    s_looking = false;
    WowEditCameraReleaseKeys();
}

C3Vector WowEditCameraForward() {
    const float c = cosf(s_pitch);
    return C3Vector(c * cosf(s_yaw), c * sinf(s_yaw), sinf(s_pitch));
}

float WowEditCameraYaw() {
    return s_yaw;
}

float WowEditCameraPitch() {
    return s_pitch;
}

float WowEditCameraSpeed() {
    return s_speed;
}

void WowEditCameraSetSpeed(float yardsPerSecond) {
    s_speed = yardsPerSecond < 2.0f ? 2.0f : (yardsPerSecond > 2000.0f ? 2000.0f : yardsPerSecond);
}

static void ApplyFacing() {
    if (s_camera) {
        s_camera->SetFacing(WowEditCameraForward(), C3Vector(0.0f, 0.0f, 1.0f));
    }
}

void WowEditCameraSetFacing(float yaw, float pitch) {
    s_yaw = yaw;
    s_pitch = pitch > MAX_PITCH ? MAX_PITCH : (pitch < -MAX_PITCH ? -MAX_PITCH : pitch);
    ApplyFacing();
}

void WowEditCameraMove(float elapsedSec) {
    if (!s_camera) {
        return;
    }

    const C3Vector forward = WowEditCameraForward();
    const C3Vector right(sinf(s_yaw), -cosf(s_yaw), 0.0f);
    C3Vector move(0.0f, 0.0f, 0.0f);

    if (s_moveKeys[MOVE_FORWARD]) {
        move += forward;
    }

    if (s_moveKeys[MOVE_BACK]) {
        move -= forward;
    }

    if (s_moveKeys[MOVE_RIGHT]) {
        move += right;
    }

    if (s_moveKeys[MOVE_LEFT]) {
        move -= right;
    }

    if (s_moveKeys[MOVE_UP]) {
        move.z += 1.0f;
    }

    if (s_moveKeys[MOVE_DOWN]) {
        move.z -= 1.0f;
    }

    const float step = s_speed * elapsedSec * (s_moveKeys[MOVE_FAST] ? 4.0f : 1.0f);
    s_camera->m_position += move * step;
}

// QWERTY: W A S D to move, E up, Q down. AZERTY, the same places: Z Q S D to move, E up, A down.
static int32_t MoveKeyFor(KEY key) {
    if (s_azerty) {
        switch (key) {
            case KEY_Z:
                return MOVE_FORWARD;
            case KEY_Q:
                return MOVE_LEFT;
            case KEY_A:
                return MOVE_DOWN;
            case KEY_W:
                return -1;
            default:
                break;
        }
    }

    switch (key) {
        case KEY_W:
        case KEY_UP:
            return MOVE_FORWARD;
        case KEY_S:
        case KEY_DOWN:
            return MOVE_BACK;
        case KEY_A:
        case KEY_LEFT:
            return MOVE_LEFT;
        case KEY_D:
        case KEY_RIGHT:
            return MOVE_RIGHT;
        case KEY_E:
            return MOVE_UP;
        case KEY_Q:
            return MOVE_DOWN;
        case KEY_LSHIFT:
        case KEY_RSHIFT:
            return MOVE_FAST;
        default:
            return -1;
    }
}

bool WowEditCameraKey(KEY key, bool down) {
    const int32_t move = MoveKeyFor(key);

    if (move < 0) {
        return false;
    }

    s_moveKeys[move] = down;
    return true;
}

void WowEditCameraReleaseKeys() {
    for (bool& held : s_moveKeys) {
        held = false;
    }
}

// The cursor stays free (not the engine's relative mouse mode, which holds it in place): the view turns by the
// cursor's moves, and the brush stays under the cursor.
void WowEditCameraStartLook(float x, float y) {
    s_looking = true;
    s_lookX = x;
    s_lookY = y;
}

// The view turns at the cursor's pace: by the angle the cursor's move spans at the middle of the view (the mouse
// positions are NDC, 0 to 1 across the view, y up), whatever the window size.
bool WowEditCameraLookTo(float x, float y) {
    if (!s_looking || !s_camera) {
        return false;
    }

    const float viewHeight = 2.0f * tanf(s_camera->FOV() * 0.3f);
    const float yaw = s_yaw - (x - s_lookX) * viewHeight * s_camera->m_aspect;
    const float pitch = s_pitch + (y - s_lookY) * viewHeight;
    s_lookX = x;
    s_lookY = y;
    WowEditCameraSetFacing(yaw, pitch);
    return true;
}

void WowEditCameraStopLook() {
    s_looking = false;
}

bool WowEditCameraIsLooking() {
    return s_looking;
}

void WowEditCameraWheel(float distance) {
    s_speed *= distance > 0.0f ? 1.25f : 0.8f;
    s_speed = s_speed < 2.0f ? 2.0f : (s_speed > 2000.0f ? 2000.0f : s_speed);
    ConsolePrintf("WowEdit: camera speed %.0f yards per second", s_speed);
}

void WowEditCameraSetAzerty(bool azerty) {
    s_azerty = azerty;
    WowEditCameraReleaseKeys();
}

bool WowEditCameraGetAzerty() {
    return s_azerty;
}

#endif
