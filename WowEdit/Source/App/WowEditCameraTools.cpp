#include "WowEdit/Source/App/WowEditCameraTools.h"

#ifdef WOWDECOMP_TOOL_FEATURES

#include <windows.h>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include "Engine/Source/ConsoleBase/ConsoleCommand.h"
#include "Engine/Source/ConsoleBase/IConsole.h"
#include "Engine/Source/Gxu/GxuDebugDraw.h"
#include "Engine/Source/Os/Time.h"
#include "Engine/Source/Tempest/C3Vector.h"
#include "Engine/Source/Tempest/CImVector.h"
#include "WoW/Common/MapDefs.h"
#include "WoW/Source/UIUtil/CSimpleCamera.h"
#include "WowEdit/Source/App/WowEditBakedNpcs.h"
#include "WowEdit/Source/App/WowEditLowDetail.h"
#include "WowEdit/Source/App/WowEditMapStitcher.h"
#include "WowEdit/Source/App/WowEditCamera.h"
#include "WowEdit/Source/App/WowEditPathing.h"
#include "WowEdit/Source/App/WowEditSettings.h"
#include "WowEdit/Source/App/WowEditViewToggles.h"
#include "WowEdit/Source/App/WowEditWorldView.h"
#include "WowEdit/Source/App/WowEditZoneMap.h"
#include "WowEdit/Source/WowEditShaders.h"

// See WowEditCameraTools.h.

static CSimpleCamera* s_camera;
static bool s_registered;
static bool s_showInfo;
static uint32_t s_lastPollMs;

static const uint32_t POLL_MS = 250;
static const char* const COMMAND_FILE = "WowEditCommands.txt";
static const char* const STATE_FILE = "WowEditCamera.txt";

static const float DEGREES = 57.29578f;
static const float TILE_SIZE = MD_AREA_POLY_SIZE;
static const float MAP_HALF = TILE_SIZE * (MAP_AREAS_PER_AXIS / 2);
static const float CHUNK_SIZE = TILE_SIZE / MAP_CHUNKS_PER_AREA_AXIS;
// The PM4 terrain grid (WowEditPathing.h): 512 cells a tile side.
static const float PM4_CELL_SIZE = TILE_SIZE / 512.0f;

static const float DEFAULT_TILE_ABOVE = 150.0f;
static const float DEFAULT_TILE_PITCH = -60.0f;
static const float DEFAULT_GROUND_ABOVE = 2.0f;

// The camera state, as one line per item (also the state file's content).
static void Describe(char* text, size_t size) {
    if (!s_camera) {
        snprintf(text, size, "no camera\n");
        return;
    }

    const C3Vector& p = s_camera->m_position;
    // From the map's corner: the ADT file's x along world -y, its y along world -x.
    const float fromCornerX = MAP_HALF - p.y;
    const float fromCornerY = MAP_HALF - p.x;
    const int32_t tileX = static_cast<int32_t>(floorf(fromCornerX / TILE_SIZE));
    const int32_t tileY = static_cast<int32_t>(floorf(fromCornerY / TILE_SIZE));
    const int32_t chunkX = static_cast<int32_t>(floorf((fromCornerX - tileX * TILE_SIZE) / CHUNK_SIZE));
    const int32_t chunkY = static_cast<int32_t>(floorf((fromCornerY - tileY * TILE_SIZE) / CHUNK_SIZE));
    const int32_t cellX = static_cast<int32_t>(floorf((fromCornerX - tileX * TILE_SIZE) / PM4_CELL_SIZE));
    const int32_t cellY = static_cast<int32_t>(floorf((fromCornerY - tileY * TILE_SIZE) / PM4_CELL_SIZE));

    snprintf(text, size,
        "map %d\n"
        "position %.2f %.2f %.2f\n"
        "yaw %.1f pitch %.1f\n"
        "tile %d_%d chunk %d %d pm4cell %d %d\n",
        WowEditWorldGetMapId(), p.x, p.y, p.z, WowEditCameraYaw() * DEGREES, WowEditCameraPitch() * DEGREES, tileX, tileY, chunkX, chunkY, cellX, cellY);
}

static void ExePath(const char* name, char* path, size_t size) {
    snprintf(path, size, "%s%s", WowEditGetSettings().m_exePath, name);
}

static void WriteState() {
    char text[256];
    Describe(text, sizeof(text));
    char path[300];
    ExePath(STATE_FILE, path, sizeof(path));

    if (FILE* file = fopen(path, "w")) {
        fputs(text, file);
        fclose(file);
    }
}

// The arguments as numbers; returns how many were read.
static int32_t Numbers(const char* arguments, float* values, int32_t max) {
    int32_t count = 0;
    const char* at = arguments ? arguments : "";

    while (count < max) {
        char* end = nullptr;
        const float value = strtof(at, &end);

        if (end == at) {
            break;
        }

        values[count++] = value;
        at = end;
    }

    return count;
}

static int32_t CommandCamPos(const char* command, const char* arguments) {
    char text[256];
    Describe(text, sizeof(text));
    ConsolePrintf("%s", text);
    WriteState();
    return 1;
}

static int32_t CommandCamGoto(const char* command, const char* arguments) {
    float v[5];
    const int32_t count = Numbers(arguments, v, 5);

    if (count < 3) {
        ConsolePrintf("usage: camGoto x y z [yaw [pitch]] (degrees)");
        return 1;
    }

    WowEditWorldGoTo(C3Vector(v[0], v[1], v[2]), -1.0f);

    if (count >= 4) {
        WowEditCameraSetFacing(v[3] / DEGREES, count >= 5 ? v[4] / DEGREES : WowEditCameraPitch());
    }

    return CommandCamPos(command, "");
}

static int32_t CommandCamFace(const char* command, const char* arguments) {
    float v[2];

    if (Numbers(arguments, v, 2) < 2) {
        ConsolePrintf("usage: camFace yaw pitch (degrees; yaw from +X, counterclockwise; pitch up from the horizon)");
        return 1;
    }

    WowEditCameraSetFacing(v[0] / DEGREES, v[1] / DEGREES);
    return CommandCamPos(command, "");
}

static int32_t CommandCamTile(const char* command, const char* arguments) {
    float v[4];
    const int32_t count = Numbers(arguments, v, 4);

    if (count < 2) {
        ConsolePrintf("usage: camTile x y [above [pitch]] (ADT tile x_y; above the ground in yards; pitch in degrees)");
        return 1;
    }

    const float above = count >= 3 ? v[2] : DEFAULT_TILE_ABOVE;
    const float pitch = count >= 4 ? v[3] : DEFAULT_TILE_PITCH;
    // The middle of the tile; looking north and down, the camera is pulled back south so the middle is in view.
    const float x = MAP_HALF - (v[1] + 0.5f) * TILE_SIZE;
    const float y = MAP_HALF - (v[0] + 0.5f) * TILE_SIZE;
    const float back = pitch < -1.0f ? above / tanf(-pitch / DEGREES) : 0.0f;
    WowEditWorldGoTo(C3Vector(x - back, y, above + 500.0f), above);
    WowEditCameraSetFacing(0.0f, pitch / DEGREES);
    return CommandCamPos(command, "");
}

static int32_t CommandCamGround(const char* command, const char* arguments) {
    float v[1];
    const float above = Numbers(arguments, v, 1) ? v[0] : DEFAULT_GROUND_ABOVE;

    if (s_camera) {
        WowEditWorldGoTo(s_camera->m_position, above);
    }

    return 1;
}

static int32_t CommandCamSpeed(const char* command, const char* arguments) {
    float v[1];

    if (Numbers(arguments, v, 1)) {
        WowEditCameraSetSpeed(v[0]);
    }

    ConsolePrintf("camera speed %.0f yards per second", WowEditCameraSpeed());
    return 1;
}

// viewToggle <label> [0|1]: a view toggle by its label (as the View > Display menu names it, any case); without a value
// it flips. No label lists them.
static int32_t CommandViewToggle(const char* command, const char* arguments) {
    uint32_t count = 0;
    const WowEditViewToggle* toggles = WowEditGetViewToggles(&count);
    char label[128];
    snprintf(label, sizeof(label), "%s", arguments ? arguments : "");

    // Trailing spaces, then a trailing 0 or 1 as the value.
    size_t length = strlen(label);

    while (length && label[length - 1] == ' ') {
        label[--length] = '\0';
    }

    int32_t value = -1;

    if (length >= 2 && label[length - 2] == ' ' && (label[length - 1] == '0' || label[length - 1] == '1')) {
        value = label[length - 1] - '0';
        label[length - 2] = '\0';
    }

    for (uint32_t i = 0; label[0] && i < count; i++) {
        if (_stricmp(toggles[i].label, label) == 0) {
            const bool on = value < 0 ? !toggles[i].get() : value != 0;
            toggles[i].set(on);
            ConsolePrintf("%s %s", toggles[i].label, toggles[i].get() ? "on" : "off");
            return 1;
        }
    }

    ConsolePrintf("usage: viewToggle <label> [0|1]; the labels:");

    for (uint32_t i = 0; i < count; i++) {
        ConsolePrintf("  %s (%s)", toggles[i].label, toggles[i].get() ? "on" : "off");
    }

    return 1;
}

void WowEditCameraToolsInitialize() {
    if (s_registered) {
        return;
    }

    s_registered = true;
    WowEditPathingInitialize();
    WowEditShadersRegisterCommands();
    WowEditBakedNpcsInitialize();
    WowEditLowDetailInitialize();
    WowEditZoneMapInitialize();
    WowEditMapStitcherInitialize();
    ConsoleCommandRegister("camPos", CommandCamPos, CATEGORY_DEBUG, "WowEdit: print the camera state (and write WowEditCamera.txt)");
    ConsoleCommandRegister("camGoto", CommandCamGoto, CATEGORY_DEBUG, "WowEdit: camGoto x y z [yaw [pitch]]");
    ConsoleCommandRegister("camFace", CommandCamFace, CATEGORY_DEBUG, "WowEdit: camFace yaw pitch (degrees)");
    ConsoleCommandRegister("camTile", CommandCamTile, CATEGORY_DEBUG, "WowEdit: camTile x y [above [pitch]]");
    ConsoleCommandRegister("camGround", CommandCamGround, CATEGORY_DEBUG, "WowEdit: camGround [above]");
    ConsoleCommandRegister("camSpeed", CommandCamSpeed, CATEGORY_DEBUG, "WowEdit: camSpeed yards");
    ConsoleCommandRegister("viewToggle", CommandViewToggle, CATEGORY_DEBUG, "WowEdit: viewToggle <label> [0|1]");
}

// Runs the command file's lines and deletes it.
static void RunCommandFile() {
    char path[300];
    ExePath(COMMAND_FILE, path, sizeof(path));

    if (GetFileAttributesA(path) == INVALID_FILE_ATTRIBUTES) {
        return;
    }

    FILE* file = fopen(path, "r");

    if (!file) {
        return;
    }

    char lines[32][256];
    int32_t count = 0;

    while (count < 32 && fgets(lines[count], sizeof(lines[count]), file)) {
        char* line = lines[count];
        line[strcspn(line, "\r\n")] = '\0';

        if (line[0] && line[0] != ';' && line[0] != '#') {
            count++;
        }
    }

    fclose(file);
    DeleteFileA(path);

    for (int32_t i = 0; i < count; i++) {
        ConsolePrintf("WowEdit: %s: %s", COMMAND_FILE, lines[i]);
        ConsoleCommandExecute(lines[i], 0);
    }

    WriteState();
}

void WowEditCameraToolsUpdate(CSimpleCamera& camera) {
    s_camera = &camera;
    const uint32_t now = OsGetAsyncTimeMs();

    if (now - s_lastPollMs >= POLL_MS) {
        s_lastPollMs = now;
        RunCommandFile();
    }
}

void WowEditCameraToolsDraw(const CSimpleCamera& camera) {
    if (!s_showInfo) {
        return;
    }

    char text[256];
    Describe(text, sizeof(text));

    // A line each, with a shadow for light ground. Screen text y runs down from the top of the view.
    float y = 0.06f;
    char* line = text;

    while (*line) {
        char* end = strchr(line, '\n');

        if (end) {
            *end = '\0';
        }

        GxuDebugDrawText(line, 0.6015f, y + 0.0015f, CImVector(0x00, 0x00, 0x00, 0xFF));
        GxuDebugDrawText(line, 0.6f, y, CImVector(0xFF, 0xFF, 0x80, 0xFF));
        y += 0.025f;

        if (!end) {
            break;
        }

        line = end + 1;
    }
}

void WowEditSetCameraInfo(bool show) {
    s_showInfo = show;
}

bool WowEditGetCameraInfo() {
    return s_showInfo;
}

#endif
