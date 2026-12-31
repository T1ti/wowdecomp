#include "GameFiles.h"
#include <algorithm>
#include <cstdio>
#include <cstring>
#include <windows.h>
#include "Engine/Source/Storm/H/storm.h"
#include "Engine/Source/Storm/Source/MD5.h"
#include "Tools/MoPaq/h/mpqapi.h"

// Client.cpp's s_archives, without the ones that do not come with the game (alternate, development, streaming)
static const char* const s_baseArchives[] = {
    "interface.MPQ", "misc.MPQ", "model.MPQ", "texture.MPQ", "terrain.MPQ", "wmo.MPQ", "sound.MPQ", "fonts.MPQ", "dbc.MPQ", "speech.MPQ",
    "expansionloc.MPQ", "lichkingloc.MPQ", "expansionspeech.MPQ", "lichkingspeech.MPQ", "expansion.MPQ", "lichking.MPQ", "common.MPQ", "common-2.MPQ",
    "****\\locale-****.MPQ", "****\\speech-****.MPQ", "****\\expansion-locale-****.MPQ", "****\\lichking-locale-****.MPQ",
    "****\\expansion-speech-****.MPQ", "****\\lichking-speech-****.MPQ",
};

void CalculateMD5(const ByteArray& data, MD5Digest& md5) {
    MD5_CTX context;
    MD5Init(&context);
    MD5Update(&context, data.data(), static_cast<uint32_t>(data.size()));
    MD5Final(md5, &context);
}

bool FileNameLess::operator()(const std::string& left, const std::string& right) const {
    return _stricmp(left.c_str(), right.c_str()) < 0;
}

GameFiles::~GameFiles() {
    for (Archive& archive : this->m_archives) {
        MPQCloseArchive(archive.handle, nullptr);
    }
}

bool GameFiles::OpenArchives(const std::filesystem::path& gameData, const std::string& locale, const std::string& patchName) {
    // The numbered patches of both directories, by path, last first; then the two others (PatchFiles.cpp)
    std::vector<std::string> numbered;
    std::error_code error;
    std::string prefixes[2] = { "patch-", locale + "\\patch-" + locale + "-" };

    for (const std::string& prefix : prefixes) {
        std::filesystem::path pattern = gameData / (prefix + "?.MPQ");
        WIN32_FIND_DATAA data;
        HANDLE find = FindFirstFileA(pattern.string().c_str(), &data);

        if (find == INVALID_HANDLE_VALUE) {
            continue;
        }

        do {
            numbered.push_back((prefix == prefixes[0] ? "" : locale + "\\") + data.cFileName);
        } while (FindNextFileA(find, &data));

        FindClose(find);
    }

    // Where the patch goes
    bool localePatch = !_strnicmp(patchName.c_str(), ("patch-" + locale).c_str(), 6 + locale.size());
    std::string patch = (localePatch ? locale + "\\" : "") + patchName;
    auto isPatch = [&patch](const std::string& name) { return !_stricmp(name.c_str(), patch.c_str()); };

    if (std::none_of(numbered.begin(), numbered.end(), isPatch) && _stricmp(patch.c_str(), "patch.MPQ") && _stricmp(patch.c_str(), (locale + "\\patch-" + locale + ".MPQ").c_str())) {
        numbered.push_back(patch);
    }

    std::sort(numbered.begin(), numbered.end(), [](const std::string& left, const std::string& right) { return _stricmp(left.c_str(), right.c_str()) > 0; });
    numbered.push_back("patch.MPQ");
    numbered.push_back(locale + "\\patch-" + locale + ".MPQ");

    for (std::string name : s_baseArchives) {
        for (size_t position; (position = name.find("****")) != std::string::npos;) {
            name.replace(position, 4, locale);
        }

        numbered.push_back(name);
    }

    bool abovePatch = true;

    for (const std::string& name : numbered) {
        if (isPatch(name)) {
            abovePatch = false;
            continue;
        }

        std::filesystem::path path = gameData / name;

        if (!std::filesystem::exists(path, error)) {
            continue;
        }

        _HARCHIVE* handle = MPQCreateArchive(path.string().c_str(), MPQ_OPEN_EXISTING | MPQ_READ_ONLY, 0, 0, 0);

        if (!handle) {
            fprintf(stderr, "MakePatch: could not open %s (error 0x%08X)\n", path.string().c_str(), GetLastError());
            return false;
        }

        this->m_archives.push_back({ handle, name, abovePatch });
    }

    if (this->m_archives.empty()) {
        fprintf(stderr, "MakePatch: no archives of the game in %s\n", gameData.string().c_str());
        return false;
    }

    return true;
}

// What editors leave in a project's directory: their own files, unfinished saves, archives, and the server's pathing
// data with its log (MakePathing), which the client does not read.
static bool IsWorkFile(const std::filesystem::path& path) {
    static const char* const s_extensions[] = { ".bak", ".blend", ".buildings", ".json", ".mpq", ".noggitproj", ".pathlog", ".pd4", ".pm4", ".psd", ".tmp", ".wowedit-save" };
    std::string extension = path.extension().string();

    for (const char* workExtension : s_extensions) {
        if (!_stricmp(extension.c_str(), workExtension)) {
            return true;
        }
    }

    return !_stricmp(path.filename().string().c_str(), "uid.ini");
}

bool GameFiles::AddPatchFiles(const std::filesystem::path& directory, bool allFiles) {
    std::error_code error;
    std::map<std::string, uint32_t, FileNameLess> leftOut;

    for (std::filesystem::recursive_directory_iterator file(directory, error), end; !error && file != end; file.increment(error)) {
        if (!file->is_regular_file()) {
            continue;
        }

        if (!allFiles && IsWorkFile(file->path())) {
            leftOut[file->path().extension().string()]++;
            continue;
        }

        std::string name = file->path().lexically_relative(directory).string();
        this->m_patchFiles[name].path = file->path();
    }

    if (error) {
        fprintf(stderr, "MakePatch: could not read %s: %s\n", directory.string().c_str(), error.message().c_str());
    }

    for (const auto& extension : leftOut) {
        printf("Left out, not for the client: %u %s\n", extension.second, extension.first.c_str());
    }

    return !error;
}

void GameFiles::SetPatchFile(const std::string& name, const ByteArray& data) {
    PatchFile& file = this->m_patchFiles[name];
    file.path.clear();
    file.data = data;
    file.deleted = false;
}

void GameFiles::DeletePatchFile(const std::string& name) {
    this->SetPatchFile(name, ByteArray());
    this->m_patchFiles[name].deleted = true;
}

void GameFiles::RemovePatchFile(const std::string& name) {
    this->m_patchFiles.erase(name);
}

const GameFiles::Archive* GameFiles::FindArchive(const std::string& name, bool abovePatch) const {
    for (const Archive& archive : this->m_archives) {
        if (archive.abovePatch == abovePatch && (MPQFileExists(archive.handle, name.c_str()) || MPQIsDeleteMarker(archive.handle, name.c_str()))) {
            return &archive;
        }
    }

    return nullptr;
}

const char* GameFiles::FindAbovePatch(const std::string& name) const {
    const Archive* archive = this->FindArchive(name, true);
    return archive ? archive->name.c_str() : nullptr;
}

bool GameFiles::ReadPatchFile(const PatchFile& file, ByteArray& data) const {
    if (file.path.empty()) {
        data = file.data;
        return !file.deleted;
    }

    return ReadWholeFile(file.path, data);
}

bool GameFiles::Read(const std::string& name, ByteArray& data) const {
    const Archive* archive = this->FindArchive(name, true);

    if (!archive) {
        auto file = this->m_patchFiles.find(name);

        if (file != this->m_patchFiles.end()) {
            return this->ReadPatchFile(file->second, data);
        }

        archive = this->FindArchive(name, false);
    }

    return GameFiles::ReadArchiveFile(archive, name, data);
}

bool GameFiles::ReadUnderPatch(const std::string& name, ByteArray& data) const {
    return GameFiles::ReadArchiveFile(this->FindArchive(name, false), name, data);
}

bool GameFiles::Exists(const std::string& name) const {
    const Archive* archive = this->FindArchive(name, true);
    auto file = this->m_patchFiles.find(name);

    if (!archive && file != this->m_patchFiles.end()) {
        return !file->second.deleted;
    }

    archive = archive ? archive : this->FindArchive(name, false);
    return archive && !MPQIsDeleteMarker(archive->handle, name.c_str());
}

bool GameFiles::ReadArchiveFile(const Archive* archive, const std::string& name, ByteArray& data) {
    uint8_t* buffer;
    uint32_t size;

    // Fails on delete markers, too.
    if (!archive || !MPQReadFileToMemory(archive->handle, name.c_str(), &buffer, &size)) {
        return false;
    }

    data.assign(buffer, buffer + size);
    SMemFree(buffer, __FILE__, __LINE__, 0);
    return true;
}

bool GameFiles::GetMD5(const std::string& name, MD5Digest& md5) const {
    const Archive* archive = this->FindArchive(name, true);

    if (!archive && this->m_patchFiles.count(name) == 0) {
        archive = this->FindArchive(name, false);

        if (!archive) {
            return false;
        }
    }

    // Archives have them, but for those of some other tools.
    static const _MPQMD5 s_none = {};
    _MPQMD5 stored;

    if (archive && MPQFileExists(archive->handle, name.c_str()) && MPQGetFileMD5(archive->handle, name.c_str(), &stored) && memcmp(&stored, &s_none, sizeof(stored))) {
        memcpy(md5, stored.val, sizeof(md5));
        return true;
    }

    ByteArray data;

    if (!this->Read(name, data)) {
        return false;
    }

    CalculateMD5(data, md5);
    return true;
}
