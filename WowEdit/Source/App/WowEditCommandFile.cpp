#include "WowEdit/Source/App/WowEditCommandFile.h"

#ifdef WOWDECOMP_TOOL_FEATURES

#include <windows.h>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include "Engine/Source/ConsoleBase/ConsoleCommand.h"
#include "Engine/Source/ConsoleBase/IConsole.h"
#include "Engine/Source/Os/Time.h"
#include "Engine/Source/Services/AsyncFile.h"
#include "Engine/Source/Storm/H/stpl.h"
#include "Engine/Source/Storm/H/storm.h"
#include "WoW/Source/DB/DBClient/DBClient.h"
#include "WoW/Source/DB/Rec/MapRec.h"
#include "WowEdit/Source/App/WowEditCameraTools.h"
#include "WowEdit/Source/App/WowEditEngine.h"
#include "WowEdit/Source/App/WowEditMapStitcher.h"
#include "WowEdit/Source/App/WowEditSession.h"
#include "WowEdit/Source/App/WowEditSettings.h"

// See WowEditCommandFile.h.

static const char* const COMMAND_FILE = "WowEditCommands.txt";
static const uint32_t POLL_MS = 250;
// Frames in a row without a file loading before the view counts as loaded: what has loaded can ask for more.
static const uint32_t LOADED_FRAMES = 5;
// A view that is still loading then is not waited for any longer.
static const uint32_t MAX_WAIT_MS = 60000;

struct CommandLine {
    char text[256];
};

static CWowEditSession* s_session;
static TSGrowableArray<CommandLine> s_lines;
static uint32_t s_next;
static uint32_t s_lastPollMs;
// Lines were taken, and the state file is not written yet.
static bool s_active;
// While a line of the file runs.
static bool s_running;
static bool s_failed;

enum WAIT {
    WAIT_NONE,
    WAIT_TIME,
    WAIT_LOADED,
};

static WAIT s_wait;
static uint32_t s_waitStartMs;
static uint32_t s_waitMs;
static uint32_t s_loadedFrames;

static bool Fail(const char* reason) {
    ConsolePrintf("WowEdit: %s", reason);
    s_failed = true;
    return false;
}

static const MapRec* FindMap(const char* name) {
    char* end;
    const long id = strtol(name, &end, 10);

    if (end != name && !*end) {
        return g_mapDB.GetRecord(id);
    }

    for (int32_t i = 0; i < g_mapDB.GetNumRecords(); i++) {
        const MapRec& map = g_mapDB.m_records[i];

        if (map.m_Directory && !SStrCmpI(map.m_Directory, name, STORM_MAX_STR)) {
            return &map;
        }
    }

    return nullptr;
}

// Unsaved edits, or clicks that are still to become edits.
static bool HasEdits() {
    return s_session->HasUnsavedChanges() || s_session->HasPendingActions();
}

static int32_t CommandOpenMap(const char* command, const char* arguments) {
    const MapRec* map = FindMap(arguments);

    if (!map) {
        Fail("openMap <ID | folder>: no such map");
    } else if (!s_session || HasEdits()) {
        Fail("openMap: save or discard the edits first (saveEdits, discardEdits)");
    } else if (map->m_ID != s_session->GetMapId() && !s_session->OpenMap(map->m_ID, nullptr)) {
        Fail("openMap: the map could not be opened");
    }

    return 1;
}

static int32_t CommandSaveEdits(const char* command, const char* arguments) {
    uint32_t tiles = 0;

    if (!s_session || !s_session->SaveChanges(&tiles)) {
        Fail("saveEdits: the edits could not be saved");
    } else {
        ConsolePrintf("WowEdit: saved %u ADTs", tiles);
    }

    return 1;
}

static int32_t CommandDiscardEdits(const char* command, const char* arguments) {
    if (s_session) {
        s_session->DiscardChanges();
    }

    return 1;
}

static int32_t CommandWait(const char* command, const char* arguments) {
    if (!s_running) {
        ConsolePrintf("WowEdit: wait is for the command file (WowEditCommands.txt)");
        return 1;
    }

    const float seconds = static_cast<float>(atof(arguments));
    s_wait = seconds > 0.0f ? WAIT_TIME : WAIT_LOADED;
    s_waitStartMs = OsGetAsyncTimeMs();
    s_waitMs = static_cast<uint32_t>(seconds * 1000.0f);
    s_loadedFrames = 0;
    return 1;
}

static int32_t CommandCloseEditor(const char* command, const char* arguments) {
    if (s_session && HasEdits()) {
        Fail("closeEditor: save or discard the edits first (saveEdits, discardEdits)");
    } else {
        WowEditEngineRequestClose();
    }

    return 1;
}

void WowEditCommandFileSetSession(CWowEditSession* session) {
    static bool registered;
    s_session = session;

    if (!registered) {
        registered = true;
        ConsoleCommandRegister("openMap", CommandOpenMap, CATEGORY_DEBUG, "WowEdit: openMap <ID | folder>: open a map");
        ConsoleCommandRegister("saveEdits", CommandSaveEdits, CATEGORY_DEBUG, "WowEdit: save the map's edits");
        ConsoleCommandRegister("discardEdits", CommandDiscardEdits, CATEGORY_DEBUG, "WowEdit: drop the map's unsaved edits");
        ConsoleCommandRegister("wait", CommandWait, CATEGORY_DEBUG, "WowEdit: wait [seconds]: in the command file, wait that long or until the view has loaded");
        ConsoleCommandRegister("closeEditor", CommandCloseEditor, CATEGORY_DEBUG, "WowEdit: close the editor");
    }
}

static void TakeFile() {
    char path[300];
    snprintf(path, sizeof(path), "%s%s", WowEditGetSettings().m_exePath, COMMAND_FILE);

    if (GetFileAttributesA(path) == INVALID_FILE_ATTRIBUTES) {
        return;
    }

    FILE* file = fopen(path, "r");

    if (!file) {
        return;
    }

    WowEditCameraDeleteState();
    s_active = true;
    bool first = true;
    CommandLine line;

    while (fgets(line.text, sizeof(line.text), file)) {
        line.text[strcspn(line.text, "\r\n")] = '\0';

        if (!line.text[0] || line.text[0] == ';' || line.text[0] == '#') {
            continue;
        }

        if (first && !SStrCmpI(line.text, "stop", STORM_MAX_STR)) {
            s_lines.SetCount(0);
            s_next = 0;
            s_wait = WAIT_NONE;
            WowEditMapStitcherStop();
        } else {
            s_lines.Add(1, &line);
        }

        first = false;
    }

    fclose(file);
    DeleteFileA(path);
}

static bool IsBusy() {
    if (WowEditMapStitcherIsRunning()) {
        return true;
    }

    const uint32_t waited = OsGetAsyncTimeMs() - s_waitStartMs;

    if (s_wait == WAIT_TIME && waited >= s_waitMs) {
        s_wait = WAIT_NONE;
    } else if (s_wait == WAIT_LOADED) {
        s_loadedFrames = AsyncFileReadIsReading() ? 0 : s_loadedFrames + 1;

        if (s_loadedFrames >= LOADED_FRAMES || waited >= MAX_WAIT_MS) {
            s_wait = WAIT_NONE;
        }
    }

    return s_wait != WAIT_NONE;
}

void WowEditCommandFileUpdate() {
    const uint32_t now = OsGetAsyncTimeMs();

    if (now - s_lastPollMs >= POLL_MS) {
        s_lastPollMs = now;
        TakeFile();
    }

    if (!s_active || IsBusy()) {
        return;
    }

    while (s_next < s_lines.Count()) {
        const CommandLine line = s_lines[s_next++];
        ConsolePrintf("WowEdit: %s: %s", COMMAND_FILE, line.text);
        s_failed = false;
        s_running = true;
        ConsoleCommandExecute(line.text, 0);
        s_running = false;

        if (s_failed) {
            char status[300];
            snprintf(status, sizeof(status), "failed: %s", line.text);
            s_lines.SetCount(0);
            s_next = 0;
            s_active = false;
            WowEditCameraWriteState(status);
            return;
        }

        if (IsBusy()) {
            return;
        }
    }

    s_lines.SetCount(0);
    s_next = 0;
    s_active = false;
    WowEditCameraWriteState("ok");
}

#endif
