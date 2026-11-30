#include "WowEdit/Source/App/WowEditStartup.h"

#ifdef WOWDECOMP_TOOL_FEATURES

#include "Engine/Source/Event/Event.h"
#include "WoW/Source/Client.h"
#include "WoW/Source/GameClientCommands.h"
#include "WoW/Source/LoadingScreen.h"
#include "WoW/Source/WowSvcs/WowSvcsClient/AccountData.h"
#include "WoW/Source/WowSvcs/WowSvcsClient/FriendList.h"

// The editor's side of what each program linking the client libraries supplies (port).
//
// The client libraries (WorldClient, ObjectClient, Ui, Glue, WowSvcsClient...) call back into their program for its
// start-up state, timers, loading screen and bot check. The client defines these in its own executable's sources, not
// in a library: the 0.5.3 client builds Client.obj and LoadingScreen.obj in the executable's project
// (WoW\Source\Release_Assertions_Enabled), beside WorldClient.lib and the others. A tool linking the same libraries
// supplies its own, as here (WowEditStartup.cpp holds the rest of them): the editor has no login, realm, loading screen
// or anti-cheat, so these keep the state of a client that never logged in.

// ---- Client.cpp

CVar* g_accountListVar;
CVar* g_accountNameVar;
CVar* g_accountUsesTokenVar;
CVar* g_checkAddonVersionVar;
CVar* g_lastCharacterIndexVar;
CVar* g_readContestVar;
CVar* g_readEULAVar;
CVar* g_readScanningVar;
CVar* g_readTerminationWithoutNoticeVar;
CVar* g_readTOSVar;
bool g_hasIsoLocale[NUM_DB_LOCALES];
const char* s_iniLocaleNames[NUM_LOCALES] = { "enUS", "koKR", "frFR", "deDE", "zhCN", "zhTW", "esES", "esMX", "ruRU" };
uint32_t s_localeIds[NUM_LOCALES] = { 'enUS', 'koKR', 'frFR', 'deDE', 'zhCN', 'zhTW', 'esES', 'esMX', 'ruRU' };
char s_localeCode[5];
int32_t s_isPvPRealm;
int32_t s_region;
CommandManager* StaticSingleton<CommandManager>::m_instance = nullptr;

// WowEditStartupOpenData checks the archives itself.
bool CheckDataFilesExist() {
    return true;
}

uint8_t GetClientExpansionLevel() {
    return s_expansionLevel;
}

uint32_t ClientSetTimer(uint32_t delay, EVENTHANDLERFUNC handler, void* param) {
    return EventSetTimer(delay, handler, param);
}

uint32_t ClientSetTimer(uint32_t delay, EVENTHANDLERGUIDFUNC handler, uint64_t guid, void* param) {
    return EventSetTimer(delay, handler, guid, param);
}

void ClientKillTimer(uint32_t id, EVENTHANDLERFUNC handler, const char* name) {
    EventKillTimer(id, handler, name);
}

void ClientPostClose(STARTUP_STRING_ID reason) {
    EventPostClose();
}

// No game to enter or leave: the editor opens maps itself (WowEditWorldView.h).
void ClientInitializeGame(uint32_t mapId, C3Vector position) {
}

void ClientDestroyGame(int32_t charSelect, int32_t resumeGlue, int32_t loginError) {
}

void ClientUpdateTaxiBenchmarkMode() {
}

void ListInterfaceArchive(const char* prefix, int32_t (*callback)(const char* fileName, void* param), void* param) {
}

void CheckAndSendBotDetected() {
}

// ---- BotCheck.cpp

void AdditionalCheck1() {
}

void InitTokenSeed(const uint8_t* key) {
}

void LoadEncryptedModule(const uint8_t* key, uint32_t length, void (*callback)()) {
}

int32_t Packet_SMSG_CHECK_FOR_BOTS(void* param, NETMESSAGE msgId, uint32_t time, CDataStore* msg) {
    return 1;
}

// ---- LoadingScreen.cpp: the editor loads maps behind its own view, with no loading screen.

bool LoadingScreenDrawing() {
    return false;
}

void LoadingScreenEnable(int32_t mapID, bool loadingWorld) {
}

void LoadingScreenEnableShipLeg(int32_t entryId, uint32_t leg) {
}

void LoadingScreenDisable() {
}

void LoadingScreenMiniDisable() {
}

void LoadingScreenMiniUpdate(float progress) {
}

void LoadingScreenSetScreenTipForRaceData(bool show) {
}

void LoadingScreenSetTip(const char* tip) {
}

void LoadingScreenSetTransparent(bool transparent) {
}

void LoadingScreenSpellUpdateProgress(float progress) {
}

void LoadingScreenWorldCallback(float progress, void* param) {
}

void LoadingScreenAsyncCallback(float progress, void* param) {
}

void LoadingScreenXMLCallback(float progress, void* param) {
}

#endif
