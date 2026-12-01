#include "WowEdit/Source/App/WowEditSettings.h"

#ifdef WOWDECOMP_TOOL_FEATURES

#include <windows.h>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include "WowEdit/Source/App/WowEditAssets.h"

// See WowEditSettings.h.

static WowEditSettings s_settings;

static const char* const SECTION = "WowEdit";
static const char* const DEFAULT_PROJECT_PATH = "data";

static bool DirectoryExists(const char* path) {
    DWORD attributes = GetFileAttributesA(path);
    return attributes != INVALID_FILE_ATTRIBUTES && (attributes & FILE_ATTRIBUTE_DIRECTORY);
}

// The setting may name the Data folder or the game folder; the client wants the game folder (it opens Data\*.MPQ
// relative to it), with a trailing backslash.
static void ResolveBasePath(const char* setting, char* basePath, size_t size) {
    basePath[0] = '\0';

    if (!setting[0]) {
        return;
    }

    char path[260];
    snprintf(path, sizeof(path), "%s", setting);

    size_t length = strlen(path);

    while (length && (path[length - 1] == '\\' || path[length - 1] == '/')) {
        path[--length] = '\0';
    }

    char dataPath[300];
    snprintf(dataPath, sizeof(dataPath), "%s\\Data", path);

    if (!DirectoryExists(dataPath)) {
        // Not the game folder: the Data folder itself, so its parent.
        char* slash = strrchr(path, '\\');
        char* forward = strrchr(path, '/');

        if (forward > slash) {
            slash = forward;
        }

        if (slash) {
            *slash = '\0';
        }
    }

    snprintf(basePath, size, "%s\\", path);
}

static void WriteDefaults(const char* iniPath) {
    FILE* file = fopen(iniPath, "w");

    if (!file) {
        return;
    }

    fputs("[WowEdit]\n"
          "; The game's Data folder (holding the MPQs), or the folder holding it.\n"
          "; Empty: the folder of WowEdit64.exe, as the game does.\n"
          "DataPath=\n"
          "; The editor project's folder: loose files in the client's layout (World\\Maps\\...), read above the MPQs.\n"
          "; Save writes the edited ADTs there. Relative to the folder of WowEdit64.exe, or absolute.\n"
          "ProjectPath=data\n"
          "; Automatically reload loose project files. Set to 0 for manual reload.\n"
          "LiveReload=1\n"
          "; The map opened at start (Map.dbc ID: 0 Eastern Kingdoms, 1 Kalimdor, 530 Outland, 571 Northrend).\n"
          "MapId=0\n"
          "; The camera position at start; empty for a default (Northshire on map 0, the middle of the terrain on others).\n"
          "StartX=\n"
          "StartY=\n"
          "StartZ=\n"
          "; The movement keys: QWERTY (W A S D) or AZERTY (Z Q S D). Empty: from the keyboard layout.\n"
          "Keyboard=\n"
          "; Render distances (Window > Render Distance); empty for the editor's defaults.\n"
          "; ViewDistance: base view distance, 183 to 3200 yards (default 2400). Looking down adds camera altitude.\n"
          "; DoodadDistance: doodad and WMO fade distance scale, 0.5 to 1.5 (default 1.5).\n"
          "; Quality: the client's graphics quality, 1 Low to 5 Ultra (default 5): grass density and distance,\n"
          ";   particles, weather and the Shadows toggle's quality, as the game's Video Options.\n"
          "; GroundClutter: grass distance, 0 to 140 yards (default: the quality's, 140 at Ultra).\n"
          "; HorizonDistance: WDL horizon reach with the fog on, 3 to 6 times the view distance (default 4).\n"
          "Quality=\n"
          "ViewDistance=\n"
          "DoodadDistance=\n"
          "GroundClutter=\n"
          "HorizonDistance=\n",
        file);
    fclose(file);
}

// The editor's cvar file (WTF\WowEdit.wtf), so it keeps its own video settings apart from the game's
// Config.wtf. On the first run: windowed (the device window is a child of the application's view).
void WowEditEnsureDefaultConfig() {
    // Startup has selected the working directory, including any command-line data path.
    CreateDirectoryA("WTF", nullptr);
    char path[300];
    snprintf(path, sizeof(path), "WTF\\%s", WOWEDIT_CONFIG_FILE);

    if (GetFileAttributesA(path) != INVALID_FILE_ATTRIBUTES) {
        return;
    }

    FILE* file = fopen(path, "w");

    if (file) {
        fputs("SET gxWindow \"1\"\nSET gxMaximize \"0\"\nSET gxResolution \"1600x900\"\n", file);
        fclose(file);
    }
}

// The keyboard layout at start puts the A key where QWERTY has Q (scan code 0x10): an AZERTY keyboard.
static bool LayoutIsAzerty() {
    return MapVirtualKeyA('A', MAPVK_VK_TO_VSC) == 0x10;
}

void WowEditLoadSettings() {
    char exePath[260];
    GetModuleFileNameA(nullptr, exePath, sizeof(exePath));
    char* slash = strrchr(exePath, '\\');

    if (slash) {
        slash[1] = '\0';
    }

    snprintf(s_settings.m_exePath, sizeof(s_settings.m_exePath), "%s", exePath);
    snprintf(s_settings.m_iniPath, sizeof(s_settings.m_iniPath), "%sWowEdit.ini", exePath);

    if (GetFileAttributesA(s_settings.m_iniPath) == INVALID_FILE_ATTRIBUTES) {
        WriteDefaults(s_settings.m_iniPath);
    }

    char value[260];
    GetPrivateProfileStringA(SECTION, "DataPath", "", value, sizeof(value), s_settings.m_iniPath);
    ResolveBasePath(value, s_settings.m_basePath, sizeof(s_settings.m_basePath));
    s_settings.m_liveReload = GetPrivateProfileIntA(SECTION, "LiveReload", 1, s_settings.m_iniPath) != 0;

    s_settings.m_mapId = GetPrivateProfileIntA(SECTION, "MapId", 0, s_settings.m_iniPath);

    const char* const keys[3] = { "StartX", "StartY", "StartZ" };
    s_settings.m_hasStart = true;

    for (int32_t i = 0; i < 3; i++) {
        GetPrivateProfileStringA(SECTION, keys[i], "", value, sizeof(value), s_settings.m_iniPath);

        if (!value[0]) {
            s_settings.m_hasStart = false;
            break;
        }

        s_settings.m_start[i] = static_cast<float>(atof(value));
    }

    GetPrivateProfileStringA(SECTION, "Keyboard", "", value, sizeof(value), s_settings.m_iniPath);
    s_settings.m_azerty = value[0] ? _stricmp(value, "AZERTY") == 0 : LayoutIsAzerty();
}

const WowEditSettings& WowEditGetSettings() {
    return s_settings;
}

void WowEditSaveStart(int32_t mapId, const float* position) {
    if (!s_settings.m_iniPath[0]) {
        return;
    }

    char value[64];
    snprintf(value, sizeof(value), "%d", mapId);
    WritePrivateProfileStringA(SECTION, "MapId", value, s_settings.m_iniPath);

    const char* const keys[3] = { "StartX", "StartY", "StartZ" };

    for (int32_t i = 0; i < 3; i++) {
        snprintf(value, sizeof(value), "%.2f", position[i]);
        WritePrivateProfileStringA(SECTION, keys[i], value, s_settings.m_iniPath);
    }
}

void WowEditGetDataPathSetting(char* path, uint32_t size) {
    GetPrivateProfileStringA(SECTION, "DataPath", "", path, size, s_settings.m_iniPath);
}

void WowEditSetDataPathSetting(const char* path) {
    if (s_settings.m_iniPath[0]) {
        WritePrivateProfileStringA(SECTION, "DataPath", path, s_settings.m_iniPath);
    }
}

void WowEditGetProjectPathSetting(char* path, uint32_t size) {
    GetPrivateProfileStringA(SECTION, "ProjectPath", DEFAULT_PROJECT_PATH, path, size, s_settings.m_iniPath);

    if (!path[0]) {
        snprintf(path, size, "%s", DEFAULT_PROJECT_PATH);
    }
}

void WowEditSetProjectPathSetting(const char* path) {
    if (s_settings.m_iniPath[0]) {
        char setting[260];
        WowEditGetProjectPathSetting(setting, sizeof(setting));
        if (_stricmp(setting, path) && WritePrivateProfileStringA(SECTION, "ProjectPath", path, s_settings.m_iniPath)) {
            WowEditAssetsProjectPathChanged();
        }
    }
}

// An absolute path (a drive or a UNC path) as it is; a relative one from the executable's folder.
static void Absolute(const char* path, char* result, uint32_t size) {
    char joined[520];
    const bool absolute = (path[0] && path[1] == ':') || (path[0] == '\\' && path[1] == '\\');
    if (snprintf(joined, sizeof(joined), "%s%s", absolute ? "" : s_settings.m_exePath, path) >= sizeof(joined)) {
        result[0] = '\0';
        return;
    }

    const DWORD length = GetFullPathNameA(joined, size, result, nullptr);
    if (!length || length >= size) {
        result[0] = '\0';
        return;
    }

    if (result[length - 1] != '\\' && result[length - 1] != '/') {
        if (length + 1 >= size) {
            result[0] = '\0';
            return;
        }
        result[length] = '\\';
        result[length + 1] = '\0';
    }
}

void WowEditGetProjectPath(char* path, uint32_t size) {
    char setting[260];
    WowEditGetProjectPathSetting(setting, sizeof(setting));
    Absolute(setting, path, size);
}

void WowEditGetClientDataPath(char* path, uint32_t size) {
    char data[300];
    snprintf(data, sizeof(data), "%sData", s_settings.m_basePath[0] ? s_settings.m_basePath : s_settings.m_exePath);
    Absolute(data, path, size);
}

bool WowEditGetLiveReload() {
    return s_settings.m_liveReload;
}

void WowEditSetLiveReload(bool enabled) {
    if (enabled != WowEditGetLiveReload() &&
        WritePrivateProfileStringA(SECTION, "LiveReload", enabled ? "1" : "0", s_settings.m_iniPath)) {
        s_settings.m_liveReload = enabled;
        WowEditAssetsSetLiveReload(enabled);
    }
}

float WowEditSettingsGetFloat(const char* key, float fallback) {
    char value[64];
    GetPrivateProfileStringA(SECTION, key, "", value, sizeof(value), s_settings.m_iniPath);
    return value[0] ? static_cast<float>(atof(value)) : fallback;
}

void WowEditSettingsSetFloat(const char* key, float value) {
    if (!s_settings.m_iniPath[0]) {
        return;
    }

    char text[64];
    snprintf(text, sizeof(text), "%.2f", value);
    WritePrivateProfileStringA(SECTION, key, text, s_settings.m_iniPath);
}

void WowEditSaveKeyboard(bool azerty) {
    s_settings.m_azerty = azerty;

    if (s_settings.m_iniPath[0]) {
        WritePrivateProfileStringA(SECTION, "Keyboard", azerty ? "AZERTY" : "QWERTY", s_settings.m_iniPath);
    }
}

#endif
