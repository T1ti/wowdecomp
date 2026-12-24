#include "Minimap.h"
#include <algorithm>
#include <cstdio>
#include <cstring>

static const char s_minimapPath[] = "textures\\Minimap\\";
static const char s_translateFile[] = "textures\\Minimap\\md5translate.trs";

struct MINIMAPDIRECTORY {
    std::string name;
    std::map<std::string, std::string, FileNameLess> tiles;
    // As they were listed; the order is only kept to keep the rest of the file as it was.
    std::vector<std::string> order;
};

static std::string GetDirectory(const std::string& path) {
    size_t slash = path.find_last_of('\\');
    return slash == std::string::npos ? "" : path.substr(0, slash);
}

static MINIMAPDIRECTORY& FindDirectory(std::vector<MINIMAPDIRECTORY>& directories, const std::string& name) {
    for (MINIMAPDIRECTORY& directory : directories) {
        if (!_stricmp(directory.name.c_str(), name.c_str())) {
            return directory;
        }
    }

    directories.push_back({ name });
    return directories.back();
}

static void AddTile(MINIMAPDIRECTORY& directory, const std::string& tile, const std::string& md5Name) {
    if (!directory.tiles.count(tile)) {
        directory.order.push_back(tile);
    }

    directory.tiles[tile] = md5Name;
}

static void ReadTranslateFile(const std::string& text, std::vector<MINIMAPDIRECTORY>& directories) {
    size_t position = 0;

    while ((position = text.find_first_not_of("\r\n", position)) != std::string::npos) {
        size_t end = std::min(text.find_first_of("\r\n", position), text.size());
        std::string line = text.substr(position, end - position);
        size_t tab = line.find('\t');
        position = end;

        if (!line.compare(0, 5, "dir: ")) {
            directories.push_back({ line.substr(5) });
        } else if (tab != std::string::npos && !directories.empty()) {
            AddTile(directories.back(), line.substr(0, tab), line.substr(tab + 1));
        }
    }
}

bool TranslateMinimaps(GameFiles& files) {
    std::vector<std::string> tiles;

    for (const auto& file : files.m_patchFiles) {
        const std::string& name = file.first;

        // In a directory: the ones that are not have their MD5 names already.
        if (!file.second.deleted && !_strnicmp(name.c_str(), s_minimapPath, sizeof(s_minimapPath) - 1) && name.find('\\', sizeof(s_minimapPath) - 1) != std::string::npos
            && name.size() > 4 && !_stricmp(name.c_str() + name.size() - 4, ".blp")) {
            tiles.push_back(name);
        }
    }

    if (tiles.empty()) {
        return true;
    }

    ByteArray data;
    std::vector<MINIMAPDIRECTORY> directories;

    if (files.Read(s_translateFile, data)) {
        ReadTranslateFile(std::string(data.begin(), data.end()), directories);
    }

    for (const std::string& name : tiles) {
        MD5Digest md5;

        if (!ReadWholeFile(files.m_patchFiles[name].path, data)) {
            fprintf(stderr, "MakePatch: could not read %s\n", name.c_str());
            return false;
        }

        CalculateMD5(data, md5);
        char md5Name[37];

        for (uint32_t i = 0; i < 16; i++) {
            snprintf(md5Name + 2 * i, 3, "%02x", md5[i]);
        }

        strcpy(md5Name + 32, ".blp");
        std::string tile = name.substr(sizeof(s_minimapPath) - 1);
        AddTile(FindDirectory(directories, GetDirectory(tile)), tile, md5Name);
        files.SetPatchFile(std::string(s_minimapPath) + md5Name, data);
        files.RemovePatchFile(name);
    }

    std::string text;

    for (const MINIMAPDIRECTORY& directory : directories) {
        text += "dir: " + directory.name + "\r\n";

        for (const std::string& tile : directory.order) {
            text += tile + "\t" + directory.tiles.at(tile) + "\r\n";
        }
    }

    files.SetPatchFile(s_translateFile, ByteArray(text.begin(), text.end()));
    printf("md5translate.trs: %zu tiles of the patch\n", tiles.size());
    return true;
}
