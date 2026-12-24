#ifndef WOW_TOOLS_MAKEPATCH_GAMEFILES_H
#define WOW_TOOLS_MAKEPATCH_GAMEFILES_H

// The files the client will find once the patch is in its Data directory: those of the archives that go over the patch,
// the patch's own, and those of the archives under it, in the order of Client.cpp's OpenArchives. What is signed is
// what the client reads, which is not all in the patch.

#include <cstdint>
#include <filesystem>
#include <map>
#include <string>
#include <vector>
#include "Engine/Tools/Signature/Key.h"

struct _HARCHIVE;

typedef uint8_t MD5Digest[16];

// Names in archives, whatever their case
struct FileNameLess {
    bool operator()(const std::string& left, const std::string& right) const;
};

class GameFiles {
    public:
    GameFiles() = default;
    GameFiles(const GameFiles&) = delete;
    ~GameFiles();

    // patchName is the file name of the patch; one that is there already is not read.
    bool OpenArchives(const std::filesystem::path& gameData, const std::string& locale, const std::string& patchName);
    // Without the files that are not for the client, unless allFiles
    bool AddPatchFiles(const std::filesystem::path& directory, bool allFiles);
    void SetPatchFile(const std::string& name, const ByteArray& data);
    void DeletePatchFile(const std::string& name);
    void RemovePatchFile(const std::string& name);

    bool Exists(const std::string& name) const;
    bool Read(const std::string& name, ByteArray& data) const;
    // As the game has it without the patch
    bool ReadUnderPatch(const std::string& name, ByteArray& data) const;
    bool GetMD5(const std::string& name, MD5Digest& md5) const;
    // The archive over the patch that has the file, or null
    const char* FindAbovePatch(const std::string& name) const;

    struct PatchFile {
        std::filesystem::path path; // empty: data has it
        ByteArray data;
        bool deleted = false;
    };

    // By name
    std::map<std::string, PatchFile, FileNameLess> m_patchFiles;

    private:
    struct Archive {
        _HARCHIVE* handle;
        std::string name;
        bool abovePatch;
    };

    // First the one the client looks in first
    std::vector<Archive> m_archives;

    const Archive* FindArchive(const std::string& name, bool abovePatch) const;
    static bool ReadArchiveFile(const Archive* archive, const std::string& name, ByteArray& data);
    bool ReadPatchFile(const PatchFile& file, ByteArray& data) const;
};

void CalculateMD5(const ByteArray& data, MD5Digest& md5);

#endif
