#ifndef WOWEDIT_SOURCE_APP_WOWEDITSETTINGS_H
#define WOWEDIT_SOURCE_APP_WOWEDITSETTINGS_H

// WowEdit: settings (port; see App/WowEditEngine.h).
//
// WowEdit.ini, next to WowEdit64.exe, written with the defaults on the first run:
//   [WowEdit]
//   DataPath=C:\Games\WoW\Data   the game's Data folder (holding the MPQs), or the folder holding it; empty for
//                                the folder of the executable, as the game does. Read at start.
//   ProjectPath=data             the editor project's loose assets, above the MPQs, where Save writes ADTs;
//                                relative to the executable's folder. Default data.
//   LiveReload=1                 watch the project folder for loose asset changes.
//   MapId=0                      the map opened at start (Map.dbc ID)
//   StartX=, StartY=, StartZ=    the camera position on it; empty for a default (Northshire on map 0, the middle
//                                of the map's terrain on the others)
//   Quality=, ViewDistance=, DoodadDistance=, GroundClutter=, HorizonDistance=, TerrainTiles=, WholeTiles=,
//   TextureLimit=, TerrainOcclusion=, PortalCulling=
//                                the render distances and settings (WowEditRenderDistance.h); empty for the
//                                editor's defaults
//   Keyboard=AZERTY              the movement keys: QWERTY (W A S D) or AZERTY (Z Q S D); empty for the layout
//                                Windows has at start (View > AZERTY Movement Keys sets it)
//   [DbcDatabase], [EmulatorDatabase], [EditorDatabase]
//   Host=localhost, Port=3306, Database=, User=, Password=
//                                the MySQL/MariaDB connections (Project Settings > Database): the client tables
//                                imported from the DBC files, the server emulator's world database, and the
//                                editor's own (the change log; default wowedit). The password is kept encrypted for
//                                the Windows user (DPAPI, hex).
//   [Databases]
//   DataSource=Database          Database or Files (WOWEDITDATASOURCE); empty: asked at the next start
//   ClientLibrary=               the MySQL client library (libmariadb.dll, libmysql.dll); empty to search
//   FastImport=0                 1: Import Client DBCs relaxes the DBC server's log flushing while it runs
//                                (DbcSqlRunOptions::fastImport: the whole server's setting, needs admin rights)
//   [Patch]
//   Archive=, Keys=              Project > Export Patch: the archive it makes (empty: patch-4.MPQ next to the project's
//                                folder) and the folder of the signing keys, if any
//
// The editor keeps its cvars (video settings...) in WTF\WowEdit.wtf in the game folder, apart from the game's
// Config.wtf; the first run writes it with a 1600 x 900 window.
//
// Read before the client starts (before Storm), so it uses only Win32 and the C runtime.

#ifdef WOWDECOMP_TOOL_FEATURES

#include <cstdint>

static const char* const WOWEDIT_CONFIG_FILE = "WowEdit.wtf";

struct WowEditSettings {
    char m_iniPath[260];
    char m_basePath[260]; // the game folder (holding Data\), with a trailing backslash; empty for the exe folder
    char m_exePath[260]; // the executable's folder, with a trailing backslash
    int32_t m_mapId;
    bool m_hasStart;
    float m_start[3];
    bool m_azerty;
    bool m_liveReload;
};

// Reads WowEdit.ini (writing it first if missing).
void WowEditLoadSettings();
void WowEditEnsureDefaultConfig();
const WowEditSettings& WowEditGetSettings();
// Saves the map and camera position, for the next run.
void WowEditSaveStart(int32_t mapId, const float* position);
// Saves the movement keys.
void WowEditSaveKeyboard(bool azerty);
// Other numbers in the [WowEdit] section (the render distances, WowEditRenderDistance.h); empty or missing gives
// the fallback.
float WowEditSettingsGetFloat(const char* key, float fallback);
void WowEditSettingsSetFloat(const char* key, float value);

// The paths as WowEdit.ini has them (DataPath applies at the next start).
void WowEditGetDataPathSetting(char* path, uint32_t size);
void WowEditSetDataPathSetting(const char* path);
void WowEditGetProjectPathSetting(char* path, uint32_t size);
void WowEditSetProjectPathSetting(const char* path);
// The project folder, absolute, with a trailing backslash (made on demand by what saves there).
void WowEditGetProjectPath(char* path, uint32_t size);
// The client's Data folder in use, absolute, with a trailing backslash.
void WowEditGetClientDataPath(char* path, uint32_t size);
// Export Patch's archive and signing keys' folder, as WowEdit.ini has them.
void WowEditGetPatchSettings(char* archive, uint32_t archiveSize, char* keys, uint32_t keysSize);
void WowEditSetPatchSettings(const char* archive, const char* keys);
bool WowEditGetLiveReload();
void WowEditSetLiveReload(bool enabled);

// The MySQL/MariaDB connections.
enum WOWEDITDATABASE {
    WOWEDITDATABASE_DBC, // the client tables, imported from the DBC files and exported back to them
    WOWEDITDATABASE_EMULATOR, // the server emulator's world database (creatures, spawns...)
    WOWEDITDATABASE_EDITOR, // the editor's own: the change log (WowEditApp's ChangeLog.h), shared by its users
    NUM_WOWEDITDATABASES
};

static const uint32_t WOWEDIT_DATABASE_DEFAULT_PORT = 3306;

struct WowEditDatabaseSettings {
    char m_host[256];
    uint32_t m_port;
    char m_name[64];
    char m_user[64];
    char m_password[128];
};

// The database's settings in WowEdit.ini: missing keys give localhost, 3306, root and the database's default name.
void WowEditGetDatabaseSettings(int32_t database, WowEditDatabaseSettings& settings);
void WowEditSetDatabaseSettings(int32_t database, const WowEditDatabaseSettings& settings);

// Where the editor's data tables come from ([Databases] DataSource): asked at the first start (Project Settings >
// Database sets it later). The world editing works the same with either; the data tables are edited only in the
// database, which exports them back to DBC files for the client.
enum WOWEDITDATASOURCE {
    WOWEDITDATASOURCE_UNSET, // not chosen yet: the editor asks
    WOWEDITDATASOURCE_FILES, // the client's DBC files only; no data table editing
    WOWEDITDATASOURCE_DATABASE, // the MySQL/MariaDB databases
};

WOWEDITDATASOURCE WowEditGetDataSource();
void WowEditSetDataSource(WOWEDITDATASOURCE source);
// The MySQL client library to load ([Databases] ClientLibrary); empty to search (Tools/MySqlClient/MySqlClient.h).
void WowEditGetClientLibrary(char* path, uint32_t size);
void WowEditSetClientLibrary(const char* path);
// Whether Import Client DBCs relaxes the server's log flushing while it runs ([Databases] FastImport; off by default:
// it is the whole server's setting, which on a shared server is every user's).
bool WowEditGetFastImport();
void WowEditSetFastImport(bool fast);

#endif

#endif
