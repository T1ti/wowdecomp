#ifndef WOW_SOURCE_WOWSVCS_WOWSVCSCLIENT_ACCOUNTDATA_H
#define WOW_SOURCE_WOWSVCS_WOWSVCSCLIENT_ACCOUNTDATA_H

#include <cstdint>
#include "Engine/Source/Os/OsFile.h"
#include "WoW/Source/Net/Types.h"

class CDataStore;
struct CVar;

// Account data slot; indexes s_accountData (global = account-wide, character = per character).
enum ACCOUNT_DATA_TYPE : int32_t {
    ACCOUNT_DATA_GLOBAL_CONFIG = 0,
    ACCOUNT_DATA_CHARACTER_CONFIG = 1,
    ACCOUNT_DATA_GLOBAL_BINDINGS = 2,
    ACCOUNT_DATA_CHARACTER_BINDINGS = 3,
    ACCOUNT_DATA_GLOBAL_MACROS = 4,
    ACCOUNT_DATA_CHARACTER_MACROS = 5,
    // Stored only locally (layout-local.txt).
    ACCOUNT_DATA_CHARACTER_LAYOUT = 6,
    ACCOUNT_DATA_CHARACTER_CHAT = 7,
    NUM_ACCOUNT_DATA_TYPES = 8,
};

typedef void (*ACCOUNTDATALOADFUNC)(HOSFILE localFile, HOSFILE cacheFile, void* param);

struct AccountDataInfo {
    /* 0000 */ bool initialized;
    /* 0001 */ bool accountWide;
    /* 0004 */ const char* localFile;
    /* 0008 */ const char* cacheFile;
    /* 000C */ const char* oldFile;
    /* 0010 */ const char* cvarName;
    /* 0014 */ bool localOnly;
    /* 0015 */ bool downloading;
    /* 0018 */ ACCOUNTDATALOADFUNC loadFunc;
    /* 001C */ void* loadParam;
    /* 0020 */ uint32_t saveTimer;
    /* 0024 */ uint8_t md5[16];
    /* 0034 */ bool changed;
    /* 0038 */ int32_t time;
    /* 003C */ int32_t serverTime;
};

extern CVar* s_cvSynchronizeSettings;

void AccountDataInitialize(bool global);
void AccountDataInitializeBasicSystem();
void AccountDataShutdownBasicSystem();
void DownloadAccountData(int32_t type);
void LoadAccountData(int32_t type, ACCOUNTDATALOADFUNC func, void* param);
void SaveAccountData(int32_t type, ACCOUNTDATALOADFUNC func, void* param);
void AccountDataFlush();
int32_t Packet_SMSG_CHECK_FOR_BOTS(void* param, NETMESSAGE msgId, uint32_t time, CDataStore* msg);
void SetClearConfigData(int32_t clear);
void UploadAccountData(int32_t type);
void UploadAccountData();
void DownloadAccountData();

void AccountDataDestroy(bool global);

#endif
