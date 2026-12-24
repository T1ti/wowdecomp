#include "WowEdit/Source/App/WowEditSettings.h"

#ifdef WOWDECOMP_TOOL_FEATURES

#include <windows.h>
#include <wincrypt.h>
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

void WowEditGetPatchSettings(char* archive, uint32_t archiveSize, char* keys, uint32_t keysSize) {
    GetPrivateProfileStringA("Patch", "Archive", "", archive, archiveSize, s_settings.m_iniPath);
    GetPrivateProfileStringA("Patch", "Keys", "", keys, keysSize, s_settings.m_iniPath);
}

void WowEditSetPatchSettings(const char* archive, const char* keys) {
    if (s_settings.m_iniPath[0]) {
        WritePrivateProfileStringA("Patch", "Archive", archive, s_settings.m_iniPath);
        WritePrivateProfileStringA("Patch", "Keys", keys, s_settings.m_iniPath);
    }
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

// ---- Databases

#pragma comment(lib, "crypt32.lib")

struct DatabaseSection {
    const char* section;
    const char* defaultName;
};

static const DatabaseSection s_databases[NUM_WOWEDITDATABASES] = {
    { "DbcDatabase", "wowedit_dbc" },
    { "EmulatorDatabase", "world" },
    { "EditorDatabase", "wowedit" },
};

// The password, encrypted for the Windows user (DPAPI) and written as hex: WowEdit.ini can be copied or shown
// without giving it away. Another user or machine reads it as empty.
static void EncryptPassword(const char* password, char* hex, uint32_t size) {
    hex[0] = '\0';

    if (!password[0]) {
        return;
    }

    DATA_BLOB in = { static_cast<DWORD>(strlen(password)), reinterpret_cast<BYTE*>(const_cast<char*>(password)) };
    DATA_BLOB out = {};

    if (!CryptProtectData(&in, L"WowEdit database", nullptr, nullptr, nullptr, CRYPTPROTECT_UI_FORBIDDEN, &out)) {
        return;
    }

    if (out.cbData * 2 < size) {
        for (DWORD i = 0; i < out.cbData; i++) {
            snprintf(hex + i * 2, 3, "%02x", out.pbData[i]);
        }
    }

    LocalFree(out.pbData);
}

static void DecryptPassword(const char* hex, char* password, uint32_t size) {
    password[0] = '\0';
    const size_t length = strlen(hex);

    if (!length || length % 2) {
        return;
    }

    BYTE* bytes = static_cast<BYTE*>(malloc(length / 2));

    if (!bytes) {
        return;
    }

    for (size_t i = 0; i < length / 2; i++) {
        char pair[3] = { hex[i * 2], hex[i * 2 + 1], '\0' };
        bytes[i] = static_cast<BYTE>(strtoul(pair, nullptr, 16));
    }

    DATA_BLOB in = { static_cast<DWORD>(length / 2), bytes };
    DATA_BLOB out = {};

    if (CryptUnprotectData(&in, nullptr, nullptr, nullptr, nullptr, CRYPTPROTECT_UI_FORBIDDEN, &out)) {
        if (out.cbData < size) {
            memcpy(password, out.pbData, out.cbData);
            password[out.cbData] = '\0';
        }

        SecureZeroMemory(out.pbData, out.cbData);
        LocalFree(out.pbData);
    }

    free(bytes);
}

void WowEditGetDatabaseSettings(int32_t database, WowEditDatabaseSettings& settings) {
    memset(&settings, 0, sizeof(settings));

    if (database < 0 || database >= NUM_WOWEDITDATABASES) {
        return;
    }

    const DatabaseSection& section = s_databases[database];
    const char* ini = s_settings.m_iniPath;
    GetPrivateProfileStringA(section.section, "Host", "localhost", settings.m_host, sizeof(settings.m_host), ini);
    settings.m_port = GetPrivateProfileIntA(section.section, "Port", WOWEDIT_DATABASE_DEFAULT_PORT, ini);
    GetPrivateProfileStringA(section.section, "Database", section.defaultName, settings.m_name, sizeof(settings.m_name), ini);
    GetPrivateProfileStringA(section.section, "User", "root", settings.m_user, sizeof(settings.m_user), ini);

    char hex[1024];
    GetPrivateProfileStringA(section.section, "Password", "", hex, sizeof(hex), ini);
    DecryptPassword(hex, settings.m_password, sizeof(settings.m_password));
}

void WowEditSetDatabaseSettings(int32_t database, const WowEditDatabaseSettings& settings) {
    if (database < 0 || database >= NUM_WOWEDITDATABASES || !s_settings.m_iniPath[0]) {
        return;
    }

    const char* section = s_databases[database].section;
    const char* ini = s_settings.m_iniPath;
    char port[16];
    snprintf(port, sizeof(port), "%u", settings.m_port ? settings.m_port : WOWEDIT_DATABASE_DEFAULT_PORT);
    WritePrivateProfileStringA(section, "Host", settings.m_host[0] ? settings.m_host : "localhost", ini);
    WritePrivateProfileStringA(section, "Port", port, ini);
    WritePrivateProfileStringA(section, "Database", settings.m_name, ini);
    WritePrivateProfileStringA(section, "User", settings.m_user, ini);

    char hex[1024];
    EncryptPassword(settings.m_password, hex, sizeof(hex));
    WritePrivateProfileStringA(section, "Password", hex, ini);
}

static const char* const DATABASES_SECTION = "Databases";

WOWEDITDATASOURCE WowEditGetDataSource() {
    char value[32];
    GetPrivateProfileStringA(DATABASES_SECTION, "DataSource", "", value, sizeof(value), s_settings.m_iniPath);

    if (!_stricmp(value, "Database")) {
        return WOWEDITDATASOURCE_DATABASE;
    }

    if (!_stricmp(value, "Files")) {
        return WOWEDITDATASOURCE_FILES;
    }

    return WOWEDITDATASOURCE_UNSET;
}

void WowEditSetDataSource(WOWEDITDATASOURCE source) {
    if (s_settings.m_iniPath[0]) {
        const char* value = source == WOWEDITDATASOURCE_DATABASE ? "Database" : source == WOWEDITDATASOURCE_FILES ? "Files" : "";
        WritePrivateProfileStringA(DATABASES_SECTION, "DataSource", value, s_settings.m_iniPath);
    }
}

void WowEditGetClientLibrary(char* path, uint32_t size) {
    GetPrivateProfileStringA(DATABASES_SECTION, "ClientLibrary", "", path, size, s_settings.m_iniPath);
}

void WowEditSetClientLibrary(const char* path) {
    if (s_settings.m_iniPath[0]) {
        WritePrivateProfileStringA(DATABASES_SECTION, "ClientLibrary", path, s_settings.m_iniPath);
    }
}

bool WowEditGetFastImport() {
    return GetPrivateProfileIntA(DATABASES_SECTION, "FastImport", 0, s_settings.m_iniPath) != 0;
}

void WowEditSetFastImport(bool fast) {
    if (s_settings.m_iniPath[0]) {
        WritePrivateProfileStringA(DATABASES_SECTION, "FastImport", fast ? "1" : "0", s_settings.m_iniPath);
    }
}

#endif
