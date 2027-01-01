#include "AccountData.h"
#include <cstring>
#include <malloc.h>
#include "Engine/Source/Base/CDataStore.h"
#include "WoW/Source/Console/ConsoleVar.h"
#include "WoW/Source/Console/Types.h"
#include "Engine/Source/Storm/H/storm.h"
#include "Engine/Source/Storm/Source/MD5.h"
#include "WoW/Source/Glue/CGlueMgr.h"
#include "WoW/Source/WowSvcs/WowSvcsClient/ClientServices.h"
#include "ThirdParty/zlib/zlib.h"
#include "WoW/Source/Client.h"
#include "Engine/Source/Event/Event.h"

// STATIC: 0x00AD94E0
static AccountDataInfo s_accountData[ACCOUNT_DATA_TYPE::NUM_ACCOUNT_DATA_TYPES] = {
    { false, true, nullptr, "config-cache.wtf", "config-cache.old", "synchronizeConfig" },
    { false, false, nullptr, "config-cache.wtf", "config-cache.old", "synchronizeConfig" },
    { false, true, nullptr, "bindings-cache.wtf", "bindings-cache.old", "synchronizeBindings" },
    { false, false, nullptr, "bindings-cache.wtf", "bindings-cache.old", "synchronizeBindings" },
    { false, true, nullptr, "macros-cache.txt", "macros-cache.old", "synchronizeMacros" },
    { false, false, nullptr, "macros-cache.txt", "macros-cache.old", "synchronizeMacros" },
    { false, false, "layout-local.txt", nullptr, nullptr, nullptr, true },
    { false, false, nullptr, "chat-cache.txt", "chat-cache.old", nullptr }
};

// STATIC: 0x00C7BFF0
static uint32_t s_accountDataTime;

// STATIC: 0x00C7BFF8
static int32_t s_clearGlobalConfig;

// STATIC: 0x00C7BFFC
static int32_t s_clearCharacterConfig;

// VERIFY: 4934bdac auto
// OFFSET: 0x006B8AB0
static int32_t CopyAccountFile(bool global, const char* source, const char* dest) {
    char sourcePath[260];
    char destPath[260];

    const char* accountName = ClientServices::GetAccountName();

    if (!accountName || !source || !dest) {
        return 0;
    }

    if (global) {
        SStrPrintf(sourcePath, sizeof(sourcePath), "WTF\\Account\\%s\\%s", accountName, source);
        SStrPrintf(destPath, sizeof(destPath), "WTF\\Account\\%s\\%s", accountName, dest);
    } else {
        SStrPrintf(sourcePath, sizeof(sourcePath), "WTF\\Account\\%s\\%s\\%s\\%s", accountName, ClientServices::GetSelectedRealmName(), ClientServices::GetCharacterName(), source);
        SStrPrintf(destPath, sizeof(destPath), "WTF\\Account\\%s\\%s\\%s\\%s", accountName, ClientServices::GetSelectedRealmName(), ClientServices::GetCharacterName(), dest);
    }

    return OsCopyFile(sourcePath, destPath, 0);
}

// VERIFY: e89d2711 auto
// OFFSET: 0x006B8B90
static HOSFILE OpenAccountFile(bool global, const char* fileName, bool write) {
    char path[260];

    const char* accountName = ClientServices::GetAccountName();

    if (!accountName || !fileName) {
        return HOSFILE_INVALID;
    }

    if (global) {
        SStrPrintf(path, sizeof(path), "WTF\\Account\\%s", accountName);
    } else {
        SStrPrintf(path, sizeof(path), "WTF\\Account\\%s\\%s\\%s", accountName, ClientServices::GetSelectedRealmName(), ClientServices::GetCharacterName());
    }

    if (write && !OsDirectoryExists(path)) {
        OsCreateDirectory(path, 1);
    }

    SStrPack(path, "\\", sizeof(path));
    SStrPack(path, fileName, sizeof(path));

    if (write) {
        return OsCreateFile(path, OS_GENERIC_WRITE, 0, OS_CREATE_ALWAYS, OS_FILE_ATTRIBUTE_NORMAL, OS_FILE_TYPE_ANY);
    }

    return OsCreateFile(path, OS_GENERIC_READ, 0, OS_OPEN_EXISTING, OS_FILE_ATTRIBUTE_NORMAL, OS_FILE_TYPE_ANY);
}

// VERIFY: e5cad552 auto
// OFFSET: 0x006B8CA0
static void MD5AccountFile(const char* fileName, uint8_t* digest, bool global) {
    memset(digest, 0, 16);

    HOSFILE file = OpenAccountFile(global, fileName, false);

    if (file == HOSFILE_INVALID) {
        return;
    }

    if (OsGetFileSize(file)) {
        MD5_CTX context;
        MD5Init(&context);

        uint8_t buffer[1024];
        uint32_t bytesRead;

        do {
            OsReadFile(file, buffer, sizeof(buffer), &bytesRead);
            MD5Update(&context, buffer, bytesRead);
        } while (bytesRead);

        MD5Final(digest, &context);
    }

    OsCloseFile(file);
}

// VERIFY: 862af76a manual
// OFFSET: 0x006B8D40
static void LoadCachedChecksums(bool global) {
    uint32_t count = 0;

    for (uint32_t i = 0; i < sizeof(s_accountData) / sizeof(s_accountData[0]); i++) {
        if (s_accountData[i].accountWide == global) {
            count++;
        }
    }

    HOSFILE file = OpenAccountFile(global, "cache.md5", false);

    if (file != HOSFILE_INVALID) {
        if (OsGetFileSize(file) == (sizeof(s_accountData[0].md5) + sizeof(s_accountData[0].time)) * count) {
            for (uint32_t i = 0; i < sizeof(s_accountData) / sizeof(s_accountData[0]); i++) {
                AccountDataInfo& info = s_accountData[i];

                if (info.accountWide == global) {
                    uint32_t bytesRead;
                    OsReadFile(file, info.md5, sizeof(info.md5), &bytesRead);
                    OsReadFile(file, &info.time, sizeof(info.time), &bytesRead);
                }
            }
        }

        OsCloseFile(file);
    }

    for (uint32_t i = 0; i < sizeof(s_accountData) / sizeof(s_accountData[0]); i++) {
        AccountDataInfo& info = s_accountData[i];

        if (info.accountWide == global) {
            uint8_t digest[16];
            MD5AccountFile(info.cacheFile, digest, info.accountWide);
            info.changed = memcmp(digest, info.md5, sizeof(info.md5)) != 0;
        }
    }
}

// VERIFY: e5255567 manual
// OFFSET: 0x006B8EE0
static void SaveCachedChecksums(bool global) {
    HOSFILE file = OpenAccountFile(global, "cache.md5", true);

    if (file == HOSFILE_INVALID) {
        return;
    }

    for (uint32_t i = 0; i < sizeof(s_accountData) / sizeof(s_accountData[0]); i++) {
        AccountDataInfo& info = s_accountData[i];

        if (info.accountWide == global) {
            STORM_ASSERT(s_accountData[i].initialized);
            uint32_t bytesWritten;
            OsWriteFile(file, info.md5, sizeof(info.md5), &bytesWritten);
            OsWriteFile(file, &info.time, sizeof(info.time), &bytesWritten);
        }
    }

    OsCloseFile(file);
}

// VERIFY: f49c9f62 auto
// OFFSET: 0x006B8F50
static void UpdateCachedChecksum(int32_t type, int32_t time) {
    STORM_ASSERT(s_accountData[type].initialized);
    AccountDataInfo& info = s_accountData[type];

    uint8_t digest[16];
    MD5AccountFile(info.cacheFile, digest, info.accountWide);
    memcpy(info.md5, digest, sizeof(info.md5));

    info.changed = false;
    info.time = time;
    info.serverTime = time;

    SaveCachedChecksums(info.accountWide);
}

// VERIFY: 72a9a2be auto
// OFFSET: 0x006B8FC0
static int32_t Packet_SMSG_UPDATE_ACCOUNT_DATA_COMPLETE(void* param, NETMESSAGE msgId, uint32_t time, CDataStore* msg) {
    uint32_t type;
    msg->Get(type);
    STORM_ASSERT(type >= 0 && type < NUM_ACCOUNT_DATA_TYPES);

    uint32_t result;
    msg->Get(result);

    return 1;
}

// VERIFY: 682b8825 manual
// OFFSET: 0x006B9020
void AccountDataDestroy(bool global) {
    for (uint32_t i = 0; i < sizeof(s_accountData) / sizeof(s_accountData[0]); i++) {
        if (s_accountData[i].accountWide == global) {
            STORM_ASSERT(s_accountData[i].initialized);
            STORM_ASSERT(!s_accountData[i].saveTimer);
            s_accountData[i].initialized = false;
        }
    }
}

// VERIFY: 58c5c9b7 auto
// OFFSET: 0x006B9050
void LoadAccountData(int32_t type, ACCOUNTDATALOADFUNC func, void* param) {
    AccountDataInfo& info = s_accountData[type];

    if (info.downloading) {
        info.loadFunc = func;
        info.loadParam = param;
        return;
    }

    HOSFILE localFile = OpenAccountFile(info.accountWide, info.localFile, false);
    HOSFILE cacheFile = OpenAccountFile(info.accountWide, info.cacheFile, false);

    func(localFile, cacheFile, param);

    if (localFile != HOSFILE_INVALID) {
        OsCloseFile(localFile);
    }

    if (cacheFile != HOSFILE_INVALID) {
        OsCloseFile(cacheFile);
    }
}

// VERIFY: ac27b46e auto
// OFFSET: 0x006B90E0
void SetClearConfigData(int32_t clear) {
    s_clearGlobalConfig = clear;
    s_clearCharacterConfig = clear;
}

// VERIFY: 61aba3c9 manual
// OFFSET: 0x006B9100
void UploadAccountData(int32_t type) {
    STORM_ASSERT(s_accountData[type].initialized);

    HOSFILE file = OpenAccountFile(s_accountData[type].accountWide, s_accountData[type].cacheFile, false);
    uint32_t size = file == HOSFILE_INVALID ? 0 : static_cast<uint32_t>(OsGetFileSize(file));

    uint32_t time = s_accountDataTime++;

    CDataStore msg;
    msg.Put(static_cast<uint32_t>(CMSG_UPDATE_ACCOUNT_DATA));
    msg.Put(static_cast<uint32_t>(type));
    msg.Put(time);
    msg.Put(size);

    if (size) {
        void* allocated = nullptr;
        uint8_t* uncompressed;

        if (size > 0x1000) {
            allocated = SMemAlloc(size, __FILE__, __LINE__, 0);
            uncompressed = static_cast<uint8_t*>(allocated);
        } else {
            uncompressed = static_cast<uint8_t*>(alloca(size));
        }

        STORM_ASSERT(uncompressed);

        uint32_t bytesRead;
        OsReadFile(file, uncompressed, size, &bytesRead);
        STORM_ASSERT(bytesRead == size);

        uint32_t compressedSize = compressBound(size);
        uint8_t* compressedAllocated = nullptr;
        uint8_t* compressed;

        if (compressedSize > 0x2000) {
            compressedAllocated = static_cast<uint8_t*>(SMemAlloc(compressedSize, __FILE__, __LINE__, 0));
            compressed = compressedAllocated;
        } else {
            compressed = static_cast<uint8_t*>(alloca(compressedSize));
        }

        STORM_ASSERT(compressed);
#if defined(WOWDECOMP_ASSERTIONS)
        int32_t res = zlib_compress(compressed, &compressedSize, uncompressed, size, 1);
        STORM_ASSERT(res == 0);
#else
        zlib_compress(compressed, &compressedSize, uncompressed, size, 1);
#endif
        msg.PutData(compressed, compressedSize);

        if (allocated) {
            SMemFree(allocated, __FILE__, __LINE__, 0);
        }

        if (compressedAllocated) {
            SMemFree(compressedAllocated, __FILE__, __LINE__, 0);
        }
    }

    msg.Finalize();
    ClientServices::Send2(&msg);

    if (file != HOSFILE_INVALID) {
        OsCloseFile(file);
    }

    UpdateCachedChecksum(type, time);
}

// VERIFY: 7b7683e2 manual
// OFFSET: 0x006B92C0
void DownloadAccountData(int32_t type) {
    STORM_ASSERT(s_accountData[type].initialized);

    CDataStore msg;
    msg.Put(static_cast<uint32_t>(CMSG_REQUEST_ACCOUNT_DATA));
    msg.Put(static_cast<uint32_t>(type));
    msg.Finalize();
    ClientServices::Send2(&msg);

    s_accountData[type].downloading = true;
}

// VERIFY: e1dd25e9 manual
// OFFSET: 0x006B9340
static int32_t SaveTimerHandler(const void* data, void* param) {
    int32_t type = static_cast<int32_t>(reinterpret_cast<intptr_t>(param));
    STORM_ASSERT(s_accountData[type].initialized);
    AccountDataInfo& info = s_accountData[type];
    uint8_t digest[16];
    MD5AccountFile(info.cacheFile, digest, info.accountWide);

    if (!memcmp(digest, info.md5, sizeof(digest))) {
        info.changed = false;
        info.time = info.serverTime;
        SaveCachedChecksums(info.accountWide);
    } else {
        UploadAccountData(type);
    }

    info.saveTimer = 0;
    return 1;
}

// VERIFY: c002fa95 auto
// OFFSET: 0x006B9440
static void ScheduleAccountDataSave(int32_t type) {
    STORM_ASSERT(s_accountData[type].initialized);
    AccountDataInfo& info = s_accountData[type];
    info.changed = true;

    if (!s_cvSynchronizeSettings->m_intValue) {
        return;
    }

    CVar* cvar = CVar::Lookup(info.cvarName);

    if ((cvar && !cvar->m_intValue) || info.localOnly) {
        return;
    }

    STORM_ASSERT(s_accountData[type].initialized);

    if (info.saveTimer) {
        ClientKillTimer(info.saveTimer, SaveTimerHandler, "SaveTimerHandler");
        info.saveTimer = 0;
    }

    info.saveTimer = ClientSetTimer(30000, SaveTimerHandler, reinterpret_cast<void*>(static_cast<intptr_t>(type)));
}

// VERIFY: fe34ba05 manual
// OFFSET: 0x006B94C0
static int32_t Packet_SMSG_ACCOUNT_DATA_TIMES(void* param, NETMESSAGE msgId, uint32_t time, CDataStore* msg) {
    uint32_t serverTime = 0;
    msg->Get(serverTime);
    s_accountDataTime = serverTime;

    uint8_t unk;
    msg->Get(unk);

    uint32_t mask;
    msg->Get(mask);

    uint32_t numTimeBits = 0;

    for (uint32_t i = 0; i < sizeof(s_accountData) / sizeof(s_accountData[0]); i++) {
        if (mask & (1 << i)) {
            numTimeBits++;
        }
    }

    int32_t remaining = msg->m_size - msg->m_pos;
    STORM_ASSERT(remaining >= 0);

    if (static_cast<uint32_t>(remaining) != numTimeBits * sizeof(uint32_t)) {
        STORM_ASSERT(uint32_t(remaining) == sizeof(uint32_t) * numTimeBits);  // 12213: "uint(remaining) == sizeof(UINT)*numTimeBits"
        return 1;
    }

    for (int32_t i = 0; i < static_cast<int32_t>(sizeof(s_accountData) / sizeof(s_accountData[0])); i++) {
        AccountDataInfo& info = s_accountData[i];

        if (info.localOnly) {
            if (mask & (1 << i)) {
                uint32_t discard = 0;
                msg->Get(discard);
            }
        } else {
            if (!(mask & (1 << i))) {
                continue;
            }

            STORM_ASSERT(s_accountData[i].initialized);
            uint32_t typeTime = 0;
            msg->Get(typeTime);
            info.serverTime = typeTime;
        }

        if (!info.initialized) {
            continue;
        }

        if (!unk && info.accountWide && info.serverTime < info.time) {
            info.serverTime = info.time;
        }

        info.downloading = false;

        if (s_cvSynchronizeSettings->m_intValue) {
            CVar* var = CVar::Lookup(info.cvarName);

            if ((!var || var->m_intValue) && !info.localOnly) {
                if (info.changed || info.time > info.serverTime) {
                    UploadAccountData(i);
                } else if (info.time < info.serverTime) {
                    DownloadAccountData(i);
                }
            }
        }

        if (!info.downloading && info.loadFunc) {
            LoadAccountData(i, info.loadFunc, info.loadParam);
        }
    }

    return 1;
}

// VERIFY: d5e85999 manual
// OFFSET: 0x006B9730
static int32_t Packet_SMSG_UPDATE_ACCOUNT_DATA(void* param, NETMESSAGE msgId, uint32_t time, CDataStore* msg) {
    WOWGUID guid;
    msg->Get(guid.m_guid);

    uint32_t type;
    msg->Get(type);
    STORM_ASSERT(type >= 0 && type < NUM_ACCOUNT_DATA_TYPES);
    STORM_ASSERT(s_accountData[type].initialized);

    AccountDataInfo& info = s_accountData[type];

    if ((guid != CGlueMgr::GetActive() && !info.accountWide) || !info.downloading) {
        msg->m_pos = msg->m_size;
        return 1;
    }

    uint32_t serverTime = 0;
    msg->Get(serverTime);

    if (info.changed || info.time < static_cast<int32_t>(serverTime)) {
        HOSFILE file = OpenAccountFile(info.accountWide, info.cacheFile, true);

        if (file != HOSFILE_INVALID) {
            uint32_t size;
            msg->Get(size);

            if (size) {
                uint32_t compressedSize = msg->m_size - msg->m_pos;
                void* compressed;
                msg->GetDataInSitu(compressed, compressedSize);

                uint8_t* buffer;
                bool stackBuffer;

                if (size >= 0x2000) {
                    buffer = static_cast<uint8_t*>(SMemAlloc(size, __FILE__, __LINE__, 0));
                    stackBuffer = false;
                } else {
                    buffer = static_cast<uint8_t*>(alloca(size));
                    stackBuffer = true;
                }

                uint32_t destSize = size;

                if (!zlib_uncompress(buffer, &destSize, static_cast<const uint8_t*>(compressed), compressedSize)) {
                    uint32_t bytesWritten;
                    OsWriteFile(file, buffer, destSize, &bytesWritten);
                    STORM_ASSERT(bytesWritten == destSize);
                }

                if (!stackBuffer) {
                    SMemFree(buffer, __FILE__, __LINE__, 0);
                }
            }

            OsCloseFile(file);
            UpdateCachedChecksum(type, serverTime);
        }
    } else {
        msg->m_pos = msg->m_size;
    }

    info.downloading = false;

    if (info.loadFunc) {
        LoadAccountData(type, info.loadFunc, info.loadParam);
    }

    return 1;
}

#if defined(WOWDECOMP_ASSERTIONS)
// INLINED
static bool IsAccountWideData(ACCOUNT_DATA_TYPE type) {
    return type == ACCOUNT_DATA_GLOBAL_CONFIG || type == ACCOUNT_DATA_GLOBAL_BINDINGS || type == ACCOUNT_DATA_GLOBAL_MACROS;
}
#endif

// VERIFY: d11d72c6 auto
// OFFSET: 0x006B9900
void AccountDataInitializeBasicSystem() {
#if defined(WOWDECOMP_ASSERTIONS)
    for (uint32_t i = 0; i < sizeof(s_accountData) / sizeof(s_accountData[0]); i++) {
        STORM_ASSERT(s_accountData[i].accountWide == IsAccountWideData((ACCOUNT_DATA_TYPE)i)); // 12213: "s_accountData[i].accountWide == IsAccountWideData((ACCOUNT_DATA)i)"
    }
#endif

    s_cvSynchronizeSettings = CVar::Register("synchronizeSettings", "Whether client settings should be stored on the server", CVAR_FLAGS::CVAR_NONE, "1", nullptr, CATEGORY_DEFAULT, false, nullptr, false);
    ClientServices::SetMessageHandler(SMSG_ACCOUNT_DATA_TIMES, Packet_SMSG_ACCOUNT_DATA_TIMES, nullptr);
    ClientServices::SetMessageHandler(SMSG_UPDATE_ACCOUNT_DATA, Packet_SMSG_UPDATE_ACCOUNT_DATA, nullptr);
    ClientServices::SetMessageHandler(SMSG_UPDATE_ACCOUNT_DATA_COMPLETE, Packet_SMSG_UPDATE_ACCOUNT_DATA_COMPLETE, nullptr);
    ClientServices::SetMessageHandler(SMSG_CHECK_FOR_BOTS, Packet_SMSG_CHECK_FOR_BOTS, nullptr);
}

// VERIFY: 04a1fda3 auto
// OFFSET: 0x006B8FF0
void AccountDataShutdownBasicSystem() {
    ClientServices::ClearMessageHandler(SMSG_ACCOUNT_DATA_TIMES);
    ClientServices::ClearMessageHandler(SMSG_UPDATE_ACCOUNT_DATA);
    ClientServices::ClearMessageHandler(SMSG_UPDATE_ACCOUNT_DATA_COMPLETE);
    ClientServices::ClearMessageHandler(SMSG_CHECK_FOR_BOTS);
}

// VERIFY: bc2420a0 manual
// OFFSET: 0x006B9970
void AccountDataInitialize(bool global) {
    for (uint32_t i = 0; i < sizeof(s_accountData) / sizeof(s_accountData[0]); i++) {
        CVar::Register(s_accountData[i].cvarName, nullptr, CVAR_FLAGS::CVAR_NONE, "1", nullptr, CATEGORY_DEFAULT, false, nullptr, false);
    }

    for (uint32_t i = 0; i < sizeof(s_accountData) / sizeof(s_accountData[0]); i++) {
        AccountDataInfo& info = s_accountData[i];

        if (info.accountWide == global) {
            info.downloading = true;
            memset(info.md5, 0, sizeof(info.md5));
            info.time = 0;
            info.serverTime = 0;
            info.initialized = true;
        }
    }

    LoadCachedChecksums(global);

    for (uint32_t i = 0; i < sizeof(s_accountData) / sizeof(s_accountData[0]); i++) {
        AccountDataInfo& info = s_accountData[i];

        if (info.accountWide != global) {
            continue;
        }

        HOSFILE file = OpenAccountFile(info.accountWide, info.oldFile, false);

        if (file == HOSFILE_INVALID) {
            CopyAccountFile(info.accountWide, info.cacheFile, info.oldFile);
        } else {
            OsCloseFile(file);
        }
    }

    uint32_t bytesWritten;

    if (global) {
        if (s_clearGlobalConfig) {
            HOSFILE file = OpenAccountFile(s_accountData[ACCOUNT_DATA_GLOBAL_CONFIG].accountWide, s_accountData[ACCOUNT_DATA_GLOBAL_CONFIG].cacheFile, true);

            if (file != HOSFILE_INVALID) {
                OsWriteFile(file, "", 0, &bytesWritten);
                OsCloseFile(file);
            }

            s_accountData[ACCOUNT_DATA_GLOBAL_CONFIG].changed = true;
            s_accountData[ACCOUNT_DATA_GLOBAL_CONFIG].downloading = false;
        }
    } else if (s_clearCharacterConfig) {
        HOSFILE file = OpenAccountFile(s_accountData[ACCOUNT_DATA_CHARACTER_CONFIG].accountWide, s_accountData[ACCOUNT_DATA_CHARACTER_CONFIG].cacheFile, true);

        if (file != HOSFILE_INVALID) {
            OsWriteFile(file, "", 0, &bytesWritten);
            OsCloseFile(file);
        }

        s_accountData[ACCOUNT_DATA_CHARACTER_CONFIG].downloading = false;
        s_accountData[ACCOUNT_DATA_CHARACTER_CONFIG].changed = true;
    }
}

// VERIFY: 8182067a auto
// OFFSET: 0x006B9B90
void AccountDataFlush() {
    for (int32_t i = 0; i < static_cast<int32_t>(sizeof(s_accountData) / sizeof(s_accountData[0])); i++) {
        if (s_accountData[i].saveTimer) {
            ClientKillTimer(s_accountData[i].saveTimer, SaveTimerHandler, "SaveTimerHandler");
            SaveTimerHandler(nullptr, reinterpret_cast<void*>(static_cast<intptr_t>(i)));
        }
    }
}

// VERIFY: aad4b10d auto
// OFFSET: 0x006B9BE0
void SaveAccountData(int32_t type, ACCOUNTDATALOADFUNC func, void* param) {
    AccountDataInfo& info = s_accountData[type];

    if (info.downloading) {
        return;
    }

    HOSFILE localFile = OpenAccountFile(info.accountWide, info.localFile, true);
    HOSFILE cacheFile = OpenAccountFile(info.accountWide, info.cacheFile, true);
    func(localFile, cacheFile, param);

    if (localFile != HOSFILE_INVALID) {
        OsCloseFile(localFile);
    }

    if (cacheFile != HOSFILE_INVALID) {
        OsCloseFile(cacheFile);
    }

    ScheduleAccountDataSave(type);
}

// VERIFY: 7c0bceb5 manual
// OFFSET: 0x006B9C60
void UploadAccountData() {
    AccountDataFlush();

    for (uint32_t i = 0; i < sizeof(s_accountData) / sizeof(s_accountData[0]); i++) {
        AccountDataInfo& info = s_accountData[i];
        info.downloading = false;

        if (info.changed || info.time != info.serverTime) {
            UploadAccountData(i);
        }
    }
}

// VERIFY: 5a1491a5 manual
// OFFSET: 0x006B9CA0
void DownloadAccountData() {
    AccountDataFlush();

    for (uint32_t i = 0; i < sizeof(s_accountData) / sizeof(s_accountData[0]); i++) {
        AccountDataInfo& info = s_accountData[i];

        if ((info.changed || info.time != info.serverTime) && !info.downloading) {
            DownloadAccountData(i);
        }
    }
}
