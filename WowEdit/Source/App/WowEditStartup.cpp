#include "WowEdit/Source/App/WowEditStartup.h"

#ifdef WOWDECOMP_TOOL_FEATURES

#include "Engine/Source/Base/Base.h"
#include "Engine/Source/Base/CmdLine.h"
#include "Engine/Source/Base/Sort.h"
#include "Engine/Source/BlizzardCore/SFile2-Core.h"
#include "Engine/Source/BlizzardCore/Source/Packages/Mopaq/Types.h"
#include "Engine/Source/BlizzardCore/Source/Packages/Streaming/Streaming.h"
#include "Engine/Source/ConsoleBase/ConsoleVar.h"
#include "Engine/Source/ConsoleBase/IConsole.h"
#include "Engine/Source/Event/Event.h"
#include "Engine/Source/Gxu/GxuLight.h"
#include "Engine/Source/Os/Gui.h"
#include "Engine/Source/Model2/M2Cache.h"
#include "Engine/Source/Os/OsFile.h"
#include "Engine/Source/Os/Path.h"
#include "Engine/Source/Scrn/Scrn.h"
#include "Engine/Source/Services/AsyncFile.h"
#include "Engine/Source/Services/ModelBlob.h"
#include "Engine/Source/Services/Texture.h"
#include "Engine/Source/Storm/H/storm.h"
#include "Engine/Source/Storm/H/stpl.h"
#include "Engine/Source/Tempest/crandom.h"
#include "WoW/Source/Client.h"
#include "WoW/Source/Console/ConsoleClient.h"
#include "WoW/Source/DB/DBClient/DBClient.h"
#include "WoW/Source/DB/Rec/Startup_StringsRec.h"
#include "WoW/Source/ObjectAlloc/HeapUsage.h"
#include "WoW/Source/ObjectAlloc/ObjectAlloc.h"
#include "WoW/Source/WorldClient/World.h"
#include "WoW/Source/WorldClient/WorldParam.h"
#include "WoW/Source/WorldClient/shadow.h"

// See WowEditStartup.h.

// ---- Application globals of the shared libraries (the client defines them in WoW/Source/Client.cpp)

CRndSeed g_rndSeed(0);
WOW_LOCALE s_locale;
WowClientDB<Startup_StringsRec> g_startup_StringsDB;
uint8_t s_expansionLevel;

// ---- Data

// The client's command-line options the shared libraries read (ConsoleDevice), from the client's list (s_wowArgList).
static const _ARGLIST s_editArgList[] = {
    { 0, CMD_WINDOWED, "windowed", nullptr },
    { 0, CMD_HW_DETECT, "hwdetect", nullptr },
    { 0, CMD_CONSOLE, "console", nullptr },
    { 0x20000, CMD_GX_OVERRIDE, "gxoverride", nullptr },
};

// The client's archives (s_archives) without the alternate and streaming ones, "****" for the locale. The mask is the
// client's: 1 for an installation without common.MPQ (the archives before Burning Crusade), 2 with it.
struct EditArchive {
    const char* m_name;
    bool m_required;
    uint32_t m_availabilityMask;
};

static const EditArchive s_editArchives[] = {
    { "interface.MPQ", true, 1 },
    { "misc.MPQ", true, 1 },
    { "model.MPQ", true, 1 },
    { "texture.MPQ", true, 1 },
    { "terrain.MPQ", true, 1 },
    { "wmo.MPQ", true, 1 },
    { "sound.MPQ", true, 1 },
    { "fonts.MPQ", true, 1 },
    { "dbc.MPQ", true, 1 },
    { "speech.MPQ", true, 1 },
    { "expansionloc.MPQ", false, 1 },
    { "lichkingloc.MPQ", false, 1 },
    { "expansionspeech.MPQ", false, 1 },
    { "lichkingspeech.MPQ", false, 1 },
    { "expansion.MPQ", false, 3 },
    { "lichking.MPQ", false, 3 },
    { "common.MPQ", true, 2 },
    { "common-2.MPQ", false, 2 },
    { "****\\locale-****.MPQ", true, 2 },
    { "****\\speech-****.MPQ", true, 2 },
    { "****\\expansion-locale-****.MPQ", false, 2 },
    { "****\\lichking-locale-****.MPQ", false, 2 },
    { "****\\expansion-speech-****.MPQ", false, 2 },
    { "****\\lichking-speech-****.MPQ", false, 2 },
    { "development.MPQ", false, 1 },
};

// The game locales (WOW_LOCALE, the client's s_iniLocaleNames); enGB data uses the enUS strings.
static const char* const s_editLocales[NUM_LOCALES] = { "enUS", "koKR", "frFR", "deDE", "zhCN", "zhTW", "esES", "esMX", "ruRU" };

static TSGrowableArray<SArchive*> s_archives;
static char s_archiveLocale[5];

static const uint32_t ARCHIVE_FLAGS = System_SFile::ARCHIVE_FLAG_CONVERT_LEGACY_TABLES | System_SFile::ARCHIVE_FLAG_INITIALIZE_TABLES_ON_OPEN;

void WowEditStartupSetDataPath(const char* basePath) {
    SCmdRegisterArgList(s_editArgList, sizeof(s_editArgList) / sizeof(s_editArgList[0]));
    CmdLineProcess();

    SFile::DisableSFileCheckDisk();
    SFile::EnableDirectAccess(SFILE_ACCESS_DISK); // Loose files override the archives in the editor.

    const char* path = CmdLineGetString(CMD_DATA_DIR);
    char buffer[260];

    if (!*path && basePath) {
        path = basePath;
    }

    if (!*path) {
        OsGetExePath(buffer, sizeof(buffer));
        path = buffer;
    }

    OsSetCurrentDirectory(path);
    SFile::SetBasePath(path);
    SFile::SetDataPath("Data\\");
}

static void ReplaceLocale(char* path, const char* locale) {
    for (char* token = SStrStr(path, "****"); token; token = SStrStr(path, "****")) {
        memcpy(token, locale, 4);
    }
}

static bool LocaleInstalled(const char* locale) {
    char path[260];
    SStrPrintf(path, sizeof(path), "%sData\\%s\\locale-%s.MPQ", SFile::m_basePath, locale, locale);
    return OsFileExists(path) != 0;
}

// The "locale" cvar when its data is installed, otherwise the first installed locale (as CheckAvailableLocales).
static void SelectLocale(char* locale, uint32_t size) {
    if (LocaleInstalled(locale)) {
        return;
    }

    for (int32_t i = 0; i < NUM_DB_LOCALES; i++) {
        if (LocaleInstalled(g_localeNames[i])) {
            SStrCopy(locale, g_localeNames[i], size);
            return;
        }
    }
}

static void SetGameLocale(const char* locale) {
    SStrCopy(s_localeCode, locale, sizeof(s_localeCode));
    const bool isGB = !SStrCmpI(locale, "enGB", STORM_MAX_STR);

    for (int32_t i = 0; i < NUM_LOCALES; i++) {
        if (!SStrCmpI(locale, s_editLocales[i], STORM_MAX_STR) || (isGB && i == LOCALE_en_US)) {
            s_locale = static_cast<WOW_LOCALE>(i);
            return;
        }
    }

    s_locale = LOCALE_en_US;
}

struct PatchList {
    const char* m_directory;
    TSGrowableArray<char*>* m_paths;
};

static int32_t AddPatchArchive(OS_FILE_DATA& data, void* param) {
    auto* list = static_cast<PatchList*>(param);
    char path[260];
    SStrPrintf(path, sizeof(path), "%s%s", list->m_directory, data.fileName);
    *list->m_paths->New() = SStrDupA(path, __FILE__, __LINE__);
    return 0;
}

static void ListPatchArchives(const char* directory, const char* pattern, TSGrowableArray<char*>& paths) {
    PatchList list = { directory, &paths };
    OsFileList(directory, pattern, AddPatchArchive, &list, 0);
}

static int32_t ComparePathsDescending(const void* a, const void* b, void* context) {
    return -SStrCmpI(*static_cast<char* const*>(a), *static_cast<char* const*>(b), STORM_MAX_STR);
}

// As PatchFiles (WoW/Source/WowServices/PatchFiles.cpp) for an installation without a retail install path: the
// numbered patches sorted by name, then the unnumbered ones.
static void FindPatchArchives(const char* locale, TSGrowableArray<char*>& paths) {
    char data[260];
    char directory[260];
    char pattern[260];

    SStrPrintf(data, sizeof(data), "%sData\\", SFile::m_basePath);
    SStrPrintf(directory, sizeof(directory), "%s%s\\", data, locale);
    ListPatchArchives(data, "patch-?.MPQ", paths);
    SStrPrintf(pattern, sizeof(pattern), "patch-%s-?.MPQ", locale);
    ListPatchArchives(directory, pattern, paths);
    quicksort(paths.Ptr(), paths.Count(), sizeof(char*), ComparePathsDescending, nullptr);

    ListPatchArchives(data, "patch.MPQ", paths);
    SStrPrintf(pattern, sizeof(pattern), "patch-%s.MPQ", locale);
    ListPatchArchives(directory, pattern, paths);
}

static void CloseArchives(TSGrowableArray<SArchive*>& archives) {
    for (uint32_t i = archives.Count(); i; i--) {
        SFile::CloseArchive(archives[i - 1]);
    }
    archives.SetCount(0);
}

bool WowEditStartupOpenData() {
    CVar::Register("dbCompress", "Database compression", CVAR_FLAGS::CVAR_NONE, "-1", nullptr, CATEGORY_DEFAULT, false, nullptr, false);
    CVar* localeVar = CVar::Register("locale", "Set the game locale", CVAR_FLAGS::CVAR_NONE, "enUS", nullptr, CATEGORY_DEFAULT, false, nullptr, false);

    char locale[5];
    SStrCopy(locale, localeVar->m_stringValue.m_str, sizeof(locale));

    if (!SStrCmp(locale, "****", sizeof(locale))) {
        SStrCopy(locale, "enUS", sizeof(locale));
    }

    SelectLocale(locale, sizeof(locale));
    localeVar->Set(locale, true, false, false, true);
    SetGameLocale(locale);

    char dataPath[260];
    SStrPrintf(dataPath, sizeof(dataPath), "Data\\%s", locale);
    SFile::SetDataPathAlternate(dataPath);
    SFile::RebuildHash();
    SStrCopy(s_archiveLocale, locale, sizeof(s_archiveLocale));
    return WowEditStartupRemountArchives();
}

bool WowEditStartupRemountArchives() {
    const char* locale = s_archiveLocale;
    const bool starting = !s_archives.Count();
    TSGrowableArray<SArchive*> archives;

    // Patches above the base archives, the later ones higher (the client's priorities, from 64).
    TSGrowableArray<char*> patches;
    FindPatchArchives(locale, patches);
    int32_t priority = 64;

    for (uint32_t i = patches.Count(); i; i--) {
        SArchive* archive = nullptr;

        if (SFile::OpenArchive(patches[i - 1], priority, ARCHIVE_FLAGS, &archive)) {
            *archives.New() = archive;
            priority++;
        } else if (!starting) {
            // As at startup, a patch that does not open is skipped rather than failing the remount.
            ConsolePrintf("WowEdit: skipped patch %s, which could not be opened", patches[i - 1]);
        }

        SMemFree(patches[i - 1], __FILE__, __LINE__, 0);
    }

    // The base archives, from 63 down.
    char common[260];
    SStrPrintf(common, sizeof(common), "%sData\\common.MPQ", SFile::m_basePath);
    const uint32_t availability = OsFileExists(common) ? 2 : 1;
    int32_t basePriority = 63;
    bool hasExpansion = false;
    bool hasLichKing = false;

    for (uint32_t i = 0; i < sizeof(s_editArchives) / sizeof(s_editArchives[0]); i++) {
        char path[260];
        SStrPrintf(path, sizeof(path), "%sData\\%s", SFile::m_basePath, s_editArchives[i].m_name);
        ReplaceLocale(path, locale);

        SArchive* archive = nullptr;

        if (!(s_editArchives[i].m_availabilityMask & availability)) {
            // As the client: not this installation's archive, and no priority taken.
        } else if (SFile::OpenArchive(path, basePriority, ARCHIVE_FLAGS, &archive)) {
            *archives.New() = archive;
            hasExpansion = hasExpansion || !SStrCmpI(s_editArchives[i].m_name, "expansion.MPQ", STORM_MAX_STR);
            hasLichKing = hasLichKing || !SStrCmpI(s_editArchives[i].m_name, "lichking.MPQ", STORM_MAX_STR);
        } else if (s_editArchives[i].m_required || (!starting && OsFileExists(path))) {
            if (starting) {
                char message[300];
                SStrPrintf(message, sizeof(message), "Failed to open archive %s.", path);
                OsGuiMessageBox(nullptr, OSGUI_MESSAGE_STYLE_OK, message, "Missing or corrupted data");
            } else {
                ConsolePrintf("WowEdit: could not remount %s", path);
            }
            CloseArchives(archives);
            return false;
        }

        basePriority--;
    }

    // As the client, from the expansion archives installed.
    CloseArchives(s_archives);
    s_archives.Set(archives.Count(), archives.Ptr());
    s_expansionLevel = hasLichKing ? EXPANSION_LICH_KING : (hasExpansion ? EXPANSION_BURNING_CRUSADE : EXPANSION_CLASSIC);
    return true;
}

void WowEditStartupCloseData() {
    CloseArchives(s_archives);
    ShutdownStreamingIfTrial();
    StopStreaming();
}

// ---- Render services

// The client's texture filtering modes (textureFilteringMode 0 to 5).
static const EGxTexFilter s_textureFilterModes[] = { GxTex_LinearMipNearest, GxTex_LinearMipLinear, GxTex_Anisotropic, GxTex_Anisotropic, GxTex_Anisotropic, GxTex_Anisotropic };
static const uint32_t s_textureMaxAnisotropy[] = { 1, 1, 2, 4, 8, 16 };

// The client's model cvars (GetM2CvarFlags), without the callbacks that change them while running.
static uint32_t GetModelCacheFlags() {
    auto flag = [](const char* name, const char* help, const char* value) {
        return CVar::Register(name, help, CVAR_FLAGS::CVAR_NONE, value, nullptr, CATEGORY_GRAPHICS, false, nullptr, false)->m_intValue != 0;
    };

    uint32_t flags = flag("M2UseZFill", "z-fill transparent objects", "1") ? 1 : 0;

    if (flag("M2UseClipPlanes", "use clip planes for sorting transparent objects", "1")) {
        flags |= CM2Cache::CACHE_FLAGS::CACHE_CLIP_PLANES;
    }

    if (flag("M2UseThreads", "multithread model animations", "1")) {
        flags |= CM2Cache::CACHE_FLAGS::CACHE_ANIMATION_THREADS;
    }

    if (flag("M2BatchDoodads", "combine doodads to reduce batch count", "1")) {
        flags |= CM2Cache::CACHE_FLAGS::CACHE_BATCH_DOODADS;
    }

    if (flag("M2BatchParticles", "combine particle emitters to reduce batch count", "1")) {
        flags |= CM2Cache::CACHE_FLAGS::CACHE_BATCH_PARTICLES;
    }

    if (flag("M2ForceAdditiveParticleSort", "force all particles to sort as though they were additive", "0")) {
        flags |= CM2Cache::CACHE_FLAGS::CACHE_FORCE_ADDITIVE_PARTICLE_SORT;
    }

    return flags | CM2Cache::CACHE_FLAGS::CACHE_GPU_SHADERS;
}

// The client's InitializeEngineCallback before InitializeClient.
void WowEditStartupInitializeRenderServices() {
    STORM_ASSERT(EventIsContextInteractive());

    BaseInitializeContext();
    HeapUsageInitialize();
    AsyncFileReadInitialize(0, 100);
    TextureInitialize();
    ModelBlobLoad("world\\model.blob");

    if (SFile::IsStreamingMode()) {
        TextureLoadBlob("world\\liquid.tex");
    }

    ScrnInitialize(0);
    ConsoleScreenInitialize(nullptr);

    CVar* filtering = CVar::Register("textureFilteringMode", "Texture filtering mode", CVAR_FLAGS::CVAR_ARCHIVE, "1", CWorldParam::TextureFilteringCallback, CATEGORY_GRAPHICS, false, nullptr, false);
    CVar* cacheSize = CVar::Register("textureCacheSize", "Texture cache size in bytes", CVAR_FLAGS::CVAR_ARCHIVE, "32", nullptr, CATEGORY_GRAPHICS, false, nullptr, false);
    TextureSetCacheSize(cacheSize->m_intValue << 20);

    M2Initialize(GetModelCacheFlags(), 0);

    uint32_t mode = static_cast<uint32_t>(filtering->m_intValue);
    if (mode >= sizeof(s_textureFilterModes) / sizeof(s_textureFilterModes[0])) {
        mode = 1;
    }

    TextureSetFilterMode(s_textureFilterModes[mode]);
    TextureSetMaxAnisotropy(s_textureMaxAnisotropy[mode]);
}

// The client's DestroyEngineCallback after the game is destroyed.
void WowEditStartupDestroyRenderServices() {
    STORM_ASSERT(EventIsContextInteractive());

    ShadowDestroy();
    CWorld::Destroy();
    ConsoleScreenDestroy();
    ScrnDestroy();
    M2Destroy();
    ModelBlobDestroy();
    TextureDestroy();
    AsyncFileReadDestroy();
    GxuLightShutdown();
    HeapUsageDestroy();
    ObjectAllocDestroy();
    BaseDestroyContext();
}

#endif
