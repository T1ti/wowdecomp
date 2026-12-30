#include "WowEdit/Source/App/WowEditAssets.h"

#ifdef WOWDECOMP_TOOL_FEATURES

#include <windows.h>
#include <cstring>
#include "Engine/Source/BlizzardCore/SFile2-Core.h"
#include "Engine/Source/ConsoleBase/IConsole.h"
#include "Engine/Source/Os/OsFile.h"
#include "Engine/Source/Os/Path.h"
#include "Engine/Source/Services/AsyncFile.h"
#include "Engine/Source/Storm/H/storm.h"
#include "WowEdit/Source/App/WowEditSettings.h"
#include "WowEdit/Source/App/WowEditStartup.h"
#include "WowEdit/Source/App/WowEditWorldView.h"

static SArchive* s_projectArchive;
static SArchive* s_editorArchive; // WowEditData: the editor's own files, its shaders (WowEditShaders.h)
static HANDLE s_projectWatch = INVALID_HANDLE_VALUE;
static OVERLAPPED s_watchRequest;
alignas(FILE_NOTIFY_EXTENDED_INFORMATION) static BYTE s_watchBuffer[32 * 1024];
static decltype(&ReadDirectoryChangesExW) s_readDirectoryChangesEx;
static char s_projectPath[260];
static DWORD s_lastProbe;
static DWORD s_lastChange;
static bool s_projectPathChanged;
static bool s_rescan;
static bool s_remountRequested;

struct ProjectAssetPath {
    char name[260];
};

static TSGrowableArray<ProjectAssetPath> s_changedPaths;

// Files the editor wrote itself (Save), lowercased and relative to the project folder: what is in memory already has
// their changes, so the watcher skips them and the folders created for them until the notifications are in.
struct OwnWrite {
    char name[260];
    DWORD expiry;
};

static TSGrowableArray<OwnWrite> s_ownWrites;

static bool IsOwnWrite(const char* name, DWORD now) {
    const size_t length = strlen(name);
    for (uint32_t i = 0; i < s_ownWrites.Count(); i++) {
        const OwnWrite& write = s_ownWrites[i];
        if (static_cast<int32_t>(write.expiry - now) > 0 && !strncmp(write.name, name, length)
            && (!write.name[length] || write.name[length] == '\\')) {
            return true;
        }
    }
    return false;
}
static bool s_liveReload;

// Without ReadDirectoryChangesExW the notifications carry no attributes, and a removed or renamed entry is gone by the
// time it is read: the project's directories are listed instead (lowercased, relative to the project folder).
static TSGrowableArray<ProjectAssetPath> s_directories;

static void ListDirectories(const char* relative) {
    char pattern[MAX_PATH];
    if (snprintf(pattern, sizeof(pattern), "%s%s*", s_projectPath, relative) >= static_cast<int>(sizeof(pattern))) {
        return;
    }

    WIN32_FIND_DATAA data;
    HANDLE find = FindFirstFileA(pattern, &data);
    if (find == INVALID_HANDLE_VALUE) {
        return;
    }

    do {
        // Not into junctions or links: the watch does not follow them either.
        if (!(data.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) || (data.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT)
            || !strcmp(data.cFileName, ".") || !strcmp(data.cFileName, "..")) {
            continue;
        }

        ProjectAssetPath directory{};
        if (snprintf(directory.name, sizeof(directory.name), "%s%s", relative, data.cFileName) >= static_cast<int>(sizeof(directory.name) - 1)) {
            continue;
        }
        SStrLower(directory.name);
        *s_directories.New() = directory;

        char child[sizeof(directory.name) + 1];
        snprintf(child, sizeof(child), "%s\\", directory.name);
        ListDirectories(child);
    } while (FindNextFileA(find, &data));

    FindClose(find);
}

static void ListProjectDirectories() {
    s_directories.SetCount(0);
    if (!s_readDirectoryChangesEx && s_projectPath[0]) {
        ListDirectories("");
    }
}

static bool IsProjectDirectory(const char* name, DWORD action) {
    if (action != FILE_ACTION_REMOVED && action != FILE_ACTION_RENAMED_OLD_NAME) {
        char path[MAX_PATH];
        if (snprintf(path, sizeof(path), "%s%s", s_projectPath, name) < static_cast<int>(sizeof(path))) {
            const DWORD attributes = GetFileAttributesA(path);
            if (attributes != INVALID_FILE_ATTRIBUTES) {
                return (attributes & FILE_ATTRIBUTE_DIRECTORY) != 0;
            }
        }
    }

    for (uint32_t i = 0; i < s_directories.Count(); i++) {
        if (!strcmp(s_directories[i].name, name)) {
            return true;
        }
    }
    return false;
}

static void CloseProjectWatch() {
    if (s_projectWatch != INVALID_HANDLE_VALUE) {
        CancelIoEx(s_projectWatch, &s_watchRequest);
        DWORD bytes;
        GetOverlappedResult(s_projectWatch, &s_watchRequest, &bytes, TRUE);
        CloseHandle(s_projectWatch);
        s_projectWatch = INVALID_HANDLE_VALUE;
    }
    if (s_watchRequest.hEvent) {
        CloseHandle(s_watchRequest.hEvent);
    }
    s_watchRequest = {};
}

static bool OpenProjectArchive() {
    return s_projectPath[0] && SFile::OpenDirectoryArchive(s_projectPath, INT32_MAX, &s_projectArchive);
}

static bool ReadProjectChanges() {
    ResetEvent(s_watchRequest.hEvent);
    constexpr DWORD filter = FILE_NOTIFY_CHANGE_FILE_NAME | FILE_NOTIFY_CHANGE_DIR_NAME |
        FILE_NOTIFY_CHANGE_LAST_WRITE | FILE_NOTIFY_CHANGE_SIZE;
    if (s_readDirectoryChangesEx) {
        if (s_readDirectoryChangesEx(s_projectWatch, s_watchBuffer, sizeof(s_watchBuffer), TRUE,
            filter, nullptr, &s_watchRequest, nullptr, ReadDirectoryNotifyExtendedInformation)) {
            return true;
        }
        const DWORD error = GetLastError();
        if (error != ERROR_INVALID_FUNCTION && error != ERROR_INVALID_PARAMETER && error != ERROR_NOT_SUPPORTED) {
            return false;
        }
        s_readDirectoryChangesEx = nullptr;
        ListProjectDirectories();
    }
    return ReadDirectoryChangesW(s_projectWatch, s_watchBuffer, sizeof(s_watchBuffer), TRUE,
        filter, nullptr, &s_watchRequest, nullptr) != FALSE;
}

static void OpenProjectWatch() {
    s_projectWatch = CreateFileA(s_projectPath, FILE_LIST_DIRECTORY,
        FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING,
        FILE_FLAG_BACKUP_SEMANTICS | FILE_FLAG_OVERLAPPED, nullptr);
    if (s_projectWatch == INVALID_HANDLE_VALUE) {
        return;
    }
    s_readDirectoryChangesEx = reinterpret_cast<decltype(s_readDirectoryChangesEx)>(
        GetProcAddress(GetModuleHandleW(L"kernel32.dll"), "ReadDirectoryChangesExW"));
    if (!s_readDirectoryChangesEx) {
        ListProjectDirectories();
    }
    s_watchRequest.hEvent = CreateEventW(nullptr, TRUE, FALSE, nullptr);
    if (!s_watchRequest.hEvent || !ReadProjectChanges()) {
        CloseHandle(s_projectWatch);
        s_projectWatch = INVALID_HANDLE_VALUE;
        CloseProjectWatch();
    }
}

static bool CollectProjectChanges(DWORD bytes, DWORD now) {
    if (!bytes) {
        // Windows discarded the changes after the notification buffer overflowed.
        s_rescan = true;
        return true;
    }

    bool changed = false;
    for (DWORD offset = 0; offset < bytes;) {
        const auto* change = reinterpret_cast<const FILE_NOTIFY_INFORMATION*>(s_watchBuffer + offset);
        const auto* extended = reinterpret_cast<const FILE_NOTIFY_EXTENDED_INFORMATION*>(change);
        const wchar_t* name = s_readDirectoryChangesEx ? extended->FileName : change->FileName;
        const DWORD nameBytes = s_readDirectoryChangesEx ? extended->FileNameLength : change->FileNameLength;
        ProjectAssetPath path{};
        BOOL usedDefault = FALSE;
        const bool utf8 = GetACP() == CP_UTF8;
        const int length = WideCharToMultiByte(CP_ACP, utf8 ? 0 : WC_NO_BEST_FIT_CHARS, name,
            nameBytes / sizeof(wchar_t), path.name, sizeof(path.name) - 1, nullptr, utf8 ? nullptr : &usedDefault);
        const bool converted = length && !usedDefault;
        if (converted) {
            SStrLower(path.name);
        }
        if (converted && IsOwnWrite(path.name, now)) {
            // A folder Save created: still listed, so a later rename or removal of it is seen.
            if (!s_readDirectoryChangesEx && change->Action != FILE_ACTION_REMOVED && change->Action != FILE_ACTION_RENAMED_OLD_NAME
                && IsProjectDirectory(path.name, change->Action)) {
                ListProjectDirectories();
            }
        } else if (converted) {
            const char* extension = strrchr(path.name, '.');
            const bool hasExtension = extension && !strchr(extension, '\\');
            const bool directory = s_readDirectoryChangesEx ? (extended->FileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0
                : IsProjectDirectory(path.name, change->Action);
            if (directory && change->Action != FILE_ACTION_MODIFIED) {
                s_rescan = true;
                ListProjectDirectories();
                return true;
            }
            if (!directory && hasExtension && (!strcmp(extension, ".blp") || !strcmp(extension, ".tga") ||
                !strcmp(extension, ".m2") || !strcmp(extension, ".skin") || !strcmp(extension, ".anim") ||
                !strcmp(extension, ".wmo") || !strcmp(extension, ".adt") ||
                !strcmp(extension, ".wdt") || !strcmp(extension, ".wdl"))) {
                changed = true;
                bool queued = false;
                for (uint32_t i = 0; i < s_changedPaths.Count(); i++) {
                    if (!strcmp(path.name, s_changedPaths[i].name)) {
                        queued = true;
                        break;
                    }
                }
                if (!queued) {
                    if (s_changedPaths.Count() == 1024) {
                        s_rescan = true;
                        return true;
                    }
                    *s_changedPaths.New() = path;
                }
            }
        }
        if (!change->NextEntryOffset) {
            break;
        }
        offset += change->NextEntryOffset;
    }
    return changed;
}

// After the watch failed: changes may have been lost, so one rescan. The watch is armed again first when it can be, so
// the rescan sees everything written after it and the probe does not refresh a second time; at most once a second, so
// a watch that keeps failing does not reopen every frame (the probe then reopens it, and refreshes for the gap).
static void RestartProjectWatch(DWORD now) {
    if (now - s_lastProbe >= 1000) {
        s_lastProbe = now;
        OpenProjectWatch();
    }
    s_rescan = true;
    s_lastChange = now;
}

static void OpenEditorArchive() {
    char path[MAX_PATH];
    snprintf(path, sizeof(path), "%sWowEditData\\", WowEditGetSettings().m_exePath);
    // Above the client's archives and below the project folder.
    SFile::OpenDirectoryArchive(path, INT32_MAX - 1, &s_editorArchive);
}

void WowEditAssetsInitialize() {
    OpenEditorArchive();
    WowEditGetProjectPath(s_projectPath, sizeof(s_projectPath));
    s_liveReload = WowEditGetLiveReload();
    if (OpenProjectArchive() && s_liveReload) {
        OpenProjectWatch();
    }
    s_lastProbe = GetTickCount();
}

void WowEditAssetsShutdown() {
    CloseProjectWatch();
    if (s_projectArchive) {
        SFile::CloseArchive(s_projectArchive);
        s_projectArchive = nullptr;
    }
    if (s_editorArchive) {
        SFile::CloseArchive(s_editorArchive);
        s_editorArchive = nullptr;
    }
    s_projectPath[0] = '\0';
    s_projectPathChanged = false;
    s_changedPaths.SetCount(0);
    s_ownWrites.SetCount(0);
    s_directories.SetCount(0);
    s_rescan = false;
    s_remountRequested = false;
}

void WowEditAssetsProjectPathChanged() {
    s_projectPathChanged = true;
}

void WowEditAssetsRequestReload() {
    s_remountRequested = true;
}

void WowEditAssetsSetLiveReload(bool enabled) {
    s_liveReload = enabled;
    if (enabled) {
        s_lastProbe = GetTickCount() - 1000;
    } else {
        CloseProjectWatch();
        s_changedPaths.SetCount(0);
        s_directories.SetCount(0);
        s_rescan = false;
    }
}

void WowEditAssetsOwnWrite(const char* path) {
    // Long enough for the notifications of a save, short enough not to hide a later edit of the file.
    const DWORD now = GetTickCount();
    for (uint32_t i = s_ownWrites.Count(); i; i--) {
        if (static_cast<int32_t>(s_ownWrites[i - 1].expiry - now) <= 0) {
            s_ownWrites[i - 1] = s_ownWrites[s_ownWrites.Count() - 1];
            s_ownWrites.SetCount(s_ownWrites.Count() - 1);
        }
    }

    OwnWrite* write = s_ownWrites.New();
    SStrCopy(write->name, path, sizeof(write->name));
    SStrLower(write->name);
    write->expiry = now + 3000;
}

void WowEditCreateFileFolder(const char* file) {
    char folder[520];
    SStrCopy(folder, file, sizeof(folder));
    OsPathStripFilename(folder);

    // Unchanged: a name without a folder.
    if (SStrCmp(folder, file, STORM_MAX_STR)) {
        OsCreateDirectory(folder, 1);
    }
}

void WowEditAssetsUpdate() {
    const DWORD now = GetTickCount();
    bool reload = false;

    if (s_projectPathChanged) {
        const bool remountRequested = s_remountRequested;
        AsyncFileReadWaitAll();
        WowEditAssetsShutdown();
        WowEditAssetsInitialize();
        s_remountRequested = remountRequested;
        reload = true;
    }

    if (s_projectWatch != INVALID_HANDLE_VALUE) {
        DWORD bytes;
        if (GetOverlappedResult(s_projectWatch, &s_watchRequest, &bytes, FALSE)) {
            if (CollectProjectChanges(bytes, now)) {
                s_lastChange = now;
            }
            if (!ReadProjectChanges()) {
                CloseHandle(s_projectWatch);
                s_projectWatch = INVALID_HANDLE_VALUE;
                CloseProjectWatch();
                RestartProjectWatch(now);
            }
        } else if (GetLastError() != ERROR_IO_INCOMPLETE) {
            CloseProjectWatch();
            RestartProjectWatch(now);
        }
    } else if (s_projectPath[0] && now - s_lastProbe >= 1000) {
        s_lastProbe = now;
        if (!s_projectArchive && OpenProjectArchive()) {
            reload = true;
        }
        if (s_projectArchive && s_liveReload) {
            OpenProjectWatch();
            // Files written while there was no watch were not seen: refresh once the watch is back.
            reload = reload || s_projectWatch != INVALID_HANDLE_VALUE;
        }
    }

    if (s_remountRequested) {
        s_remountRequested = false;
        AsyncFileReadWaitAll();
        if (WowEditStartupRemountArchives()) {
            ConsolePrintf("WowEdit: refreshed client MPQ mounts, including newly available archives");
        }
        reload = true;
    }

    if (reload || (s_rescan && now - s_lastChange >= 500)) {
        WowEditWorldReloadAssets();
        s_rescan = false;
        s_changedPaths.SetCount(0);
    } else if (!s_rescan && s_changedPaths.Count() && now - s_lastChange >= 500) {
        bool reopenMap = false;
        bool refreshPlacement = false;
        for (uint32_t i = 0; i < s_changedPaths.Count(); i++) {
            WowEditWorldReloadAsset(s_changedPaths[i].name, reopenMap, refreshPlacement);
        }
        WowEditWorldFinishAssetReload(reopenMap, refreshPlacement);
        s_changedPaths.SetCount(0);
    }
}

#endif
