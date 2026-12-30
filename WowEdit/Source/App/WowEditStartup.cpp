#include "WowEdit/Source/App/WowEditStartup.h"

#ifdef WOWDECOMP_TOOL_FEATURES

#include "Engine/Source/Base/Base.h"
#include "Engine/Source/Base/CmdLine.h"
#include "Engine/Source/BlizzardCore/SFile2-Core.h"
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
#include "WoW/Tools/GameArchives/GameArchives.h"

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

// The game locales (WOW_LOCALE, the client's s_iniLocaleNames); enGB data uses the enUS strings.
static const char* const s_editLocales[NUM_LOCALES] = { "enUS", "koKR", "frFR", "deDE", "zhCN", "zhTW", "esES", "esMX", "ruRU" };

static TSGrowableArray<SArchive*> s_archives;
static char s_archiveLocale[5];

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

// The "locale" cvar when its data is installed, otherwise the first installed locale (as CheckAvailableLocales).
static void SelectLocale(char* locale, uint32_t size) {
    if (GameArchivesHasLocale(locale)) {
        return;
    }

    for (int32_t i = 0; i < NUM_DB_LOCALES; i++) {
        if (GameArchivesHasLocale(g_localeNames[i])) {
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

static void ReportStartArchive(const char* path, bool isFatal) {
    if (isFatal) {
        char message[300];
        SStrPrintf(message, sizeof(message), "Failed to open archive %s.", path);
        OsGuiMessageBox(nullptr, OSGUI_MESSAGE_STYLE_OK, message, "Missing or corrupted data");
    }
}

static void ReportRemountArchive(const char* path, bool isFatal) {
    ConsolePrintf(isFatal ? "WowEdit: could not remount %s" : "WowEdit: skipped patch %s, which could not be opened", path);
}

bool WowEditStartupRemountArchives() {
    const bool starting = !s_archives.Count();
    TSGrowableArray<SArchive*> archives;
    uint8_t expansionLevel;

    if (!GameArchivesOpen(s_archiveLocale, !starting, starting ? ReportStartArchive : ReportRemountArchive, archives, expansionLevel)) {
        return false;
    }

    GameArchivesClose(s_archives);
    s_archives.Set(archives.Count(), archives.Ptr());
    s_expansionLevel = expansionLevel;
    return true;
}

void WowEditStartupCloseData() {
    GameArchivesClose(s_archives);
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
