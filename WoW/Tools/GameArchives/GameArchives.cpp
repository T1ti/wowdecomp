#include "GameArchives.h"
#include "Engine/Source/Base/Sort.h"
#include "Engine/Source/BlizzardCore/Source/Packages/Mopaq/Types.h"
#include "Engine/Source/Os/OsFile.h"
#include "Engine/Source/Storm/H/storm.h"
#include "WoW/Source/Client.h"

// "****" for the locale. The mask is the client's: 1 for an installation without common.MPQ (the archives before
// Burning Crusade), 2 with it.
struct GAMEARCHIVE {
    const char* m_name;
    bool m_required;
    uint32_t m_availabilityMask;
};

static const GAMEARCHIVE s_gameArchives[] = {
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

static const uint32_t ARCHIVE_FLAGS = System_SFile::ARCHIVE_FLAG_CONVERT_LEGACY_TABLES | System_SFile::ARCHIVE_FLAG_INITIALIZE_TABLES_ON_OPEN;

static void ReplaceLocale(char* path, const char* locale) {
    for (char* token = SStrStr(path, "****"); token; token = SStrStr(path, "****")) {
        memcpy(token, locale, 4);
    }
}

struct PATCHLIST {
    const char* m_directory;
    TSGrowableArray<char*>* m_paths;
};

static int32_t AddPatchArchive(OS_FILE_DATA& data, void* param) {
    auto* list = static_cast<PATCHLIST*>(param);
    char path[260];
    SStrPrintf(path, sizeof(path), "%s%s", list->m_directory, data.fileName);
    *list->m_paths->New() = SStrDupA(path, __FILE__, __LINE__);
    return 0;
}

static void ListPatchArchives(const char* directory, const char* pattern, TSGrowableArray<char*>& paths) {
    PATCHLIST list = { directory, &paths };
    OsFileList(directory, pattern, AddPatchArchive, &list, 0);
}

static int32_t ComparePathsDescending(const void* a, const void* b, void* context) {
    return -SStrCmpI(*static_cast<char* const*>(a), *static_cast<char* const*>(b), STORM_MAX_STR);
}

// As PatchFiles (WoW/Source/WowServices/PatchFiles.cpp) for an installation without a retail install path: the
// numbered patches sorted by name, then the unnumbered ones. The first one is the highest.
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

bool GameArchivesHasLocale(const char* locale) {
    char path[260];
    SStrPrintf(path, sizeof(path), "%sData\\%s\\locale-%s.MPQ", SFile::m_basePath, locale, locale);
    return OsFileExists(path) != 0;
}

bool GameArchivesOpen(const char* locale, bool openAll, GAMEARCHIVES_REPORT report, TSGrowableArray<SArchive*>& archives, uint8_t& expansionLevel) {
    TSGrowableArray<char*> patches;
    FindPatchArchives(locale, patches);
    int32_t priority = GAMEARCHIVE_PATCH_PRIORITY;

    for (uint32_t i = patches.Count(); i; i--) {
        SArchive* archive = nullptr;

        // As the client, without a patch that does not open
        if (SFile::OpenArchive(patches[i - 1], priority, ARCHIVE_FLAGS, &archive)) {
            *archives.New() = archive;
            priority++;
        } else {
            report(patches[i - 1], false);
        }

        SMemFree(patches[i - 1], __FILE__, __LINE__, 0);
    }

    char common[260];
    SStrPrintf(common, sizeof(common), "%sData\\common.MPQ", SFile::m_basePath);
    const uint32_t availability = OsFileExists(common) ? 2 : 1;
    priority = GAMEARCHIVE_BASE_PRIORITY;
    expansionLevel = EXPANSION_CLASSIC;

    for (uint32_t i = 0; i < ARRSIZE(s_gameArchives); i++, priority--) {
        const GAMEARCHIVE& entry = s_gameArchives[i];
        char path[260];
        SArchive* archive = nullptr;

        // As the client: not this installation's archive, but its priority is taken.
        if (!(entry.m_availabilityMask & availability)) {
            continue;
        }

        SStrPrintf(path, sizeof(path), "%sData\\%s", SFile::m_basePath, entry.m_name);
        ReplaceLocale(path, locale);

        if (SFile::OpenArchive(path, priority, ARCHIVE_FLAGS, &archive)) {
            *archives.New() = archive;

            if (!SStrCmpI(entry.m_name, "lichking.MPQ", STORM_MAX_STR)) {
                expansionLevel = EXPANSION_LICH_KING;
            } else if (!SStrCmpI(entry.m_name, "expansion.MPQ", STORM_MAX_STR)) {
                expansionLevel = EXPANSION_BURNING_CRUSADE;
            }
        } else if (entry.m_required || (openAll && OsFileExists(path))) {
            report(path, true);
            GameArchivesClose(archives);
            return false;
        }
    }

    return true;
}

void GameArchivesClose(TSGrowableArray<SArchive*>& archives) {
    for (uint32_t i = archives.Count(); i; i--) {
        SFile::CloseArchive(archives[i - 1]);
    }

    archives.SetCount(0);
}
