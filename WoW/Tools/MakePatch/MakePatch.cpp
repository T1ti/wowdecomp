// MakePatch: makes a patch archive for the 3.3.5 client from a directory of files, with the lists and signatures the
// client checks them by. Port addition: the pieces are Blizzard's (Tools/MoPaq, Engine/Tools/Signature, MakeSign.h), but
// nothing is known of what put their patches together.
//
//   MakePatch <directory> <patch.MPQ> -g <Data> [options]
//     <directory>     the files, as the client names them: DBFilesClient\Map.dbc, World\Maps\...
//     <patch.MPQ>     named as it will be in the game: a patch goes over those before it (patch-3.MPQ is the last of
//                     Blizzard's), and under those after it
//     -g <Data>       the game's Data directory. Nothing in it is changed, unless <patch.MPQ> is there.
//   options:
//     -k <keys>       the directory of Signature MakeClientKeys: signs the interface, the patch's addons and
//                     signaturefile, for a client built with WOWDECOMP_SIGNING_KEYS. Without it, a client that checks
//                     signatures takes everything but changes to its interface.
//     -l <locale>     the game's language (default: the one that Data has)
//     -d <file>       a list of files, one a line, to delete from the game
//     -v <build>      the version of the data, for component.wow-data.txt (component.wow-<locale>.txt in a patch-<locale>)
//     -w <directory>  writes the files the archive would have to a directory instead, and makes no archive
//     -s              signs the archive too, as the client wants wow-patch.mpq (needs -k)
//
// Files of editors (.json, .pm4, .mpq...) are left out, unless with -s: wow-patch.mpq has the programs it runs.
// Minimap tiles go in under the names they are found by: textures\Minimap\Azeroth\map32_48.blp.
//
// Exit code: 0 on success, 1 when it failed, 2 on bad usage.

#include <cstdio>
#include <cstring>
#include <set>
#include <windows.h>
#include "BakedTextures.h"
#include "GameFiles.h"
#include "MakeSign.h"
#include "Minimap.h"
#include "Tools/MoPaq/h/mpqapi.h"

struct OPTIONS {
    std::filesystem::path directory;
    std::filesystem::path archive;
    std::filesystem::path gameData;
    std::filesystem::path keys;
    std::filesystem::path deleteList;
    std::filesystem::path outputDirectory;
    std::string locale;
    uint32_t version = 0;
    bool signArchive = false;
};

static int Usage() {
    printf("MakePatch <directory> <patch.MPQ> -g <Data> [options]\n"
           "  -g <Data>       the game's Data directory\n"
           "  -k <keys>       the directory of Signature MakeClientKeys: signs what the client checks\n"
           "  -l <locale>     the game's language (default: the one that Data has)\n"
           "  -d <file>       a list of files, one a line, to delete from the game\n"
           "  -v <build>      the version of the data\n"
           "  -w <directory>  writes the files to a directory instead of the archive\n"
           "  -s              signs the archive too, as the client wants wow-patch.mpq (needs -k)\n");
    return 2;
}

static bool ParseOptions(int argc, char** argv, OPTIONS& options) {
    for (int i = 1; i < argc; i++) {
        if (argv[i][0] != '-') {
            std::filesystem::path& path = options.directory.empty() ? options.directory : options.archive;

            if (!path.empty()) {
                return false;
            }

            path = argv[i];
            continue;
        }

        if (!strcmp(argv[i], "-s")) {
            options.signArchive = true;
            continue;
        }

        if (strlen(argv[i]) != 2 || i + 1 == argc) {
            return false;
        }

        const char* value = argv[i + 1];

        switch (argv[i++][1]) {
            case 'g':
                options.gameData = value;
                break;
            case 'k':
                options.keys = value;
                break;
            case 'l':
                options.locale = value;
                break;
            case 'd':
                options.deleteList = value;
                break;
            case 'v':
                options.version = strtoul(value, nullptr, 10);
                break;
            case 'w':
                options.outputDirectory = value;
                break;
            default:
                return false;
        }
    }

    return !options.archive.empty() && !options.gameData.empty() && (!options.signArchive || !options.keys.empty());
}

static bool FindLocale(OPTIONS& options) {
    static const char* const s_locales[] = { "enUS", "enGB", "deDE", "enCN", "enTW", "esES", "esMX", "frFR", "koKR", "ruRU", "zhCN", "zhTW" };
    std::string found;

    for (const char* locale : s_locales) {
        if (!std::filesystem::exists(options.gameData / locale / (std::string("locale-") + locale + ".MPQ"))) {
            continue;
        }

        if (!options.locale.empty() ? !_stricmp(options.locale.c_str(), locale) : found.empty()) {
            found = locale;
        } else if (options.locale.empty()) {
            fprintf(stderr, "MakePatch: %s has more than one language: choose with -l\n", options.gameData.string().c_str());
            return false;
        }
    }

    if (found.empty()) {
        fprintf(stderr, "MakePatch: %s does not have the language\n", options.gameData.string().c_str());
        return false;
    }

    options.locale = found;
    return true;
}

// PatchFiles.cpp looks for patch-?.MPQ and patch-<locale>-?.MPQ, and for the two without a number.
static void CheckArchiveName(const OPTIONS& options) {
    std::string name = options.archive.filename().string();
    std::string locale = "patch-" + options.locale;

    for (const std::string& prefix : { std::string("patch"), locale }) {
        if (!_strnicmp(name.c_str(), prefix.c_str(), prefix.size()) && (!_stricmp(name.c_str() + prefix.size(), ".MPQ")
            || (name.size() == prefix.size() + 6 && name[prefix.size()] == '-' && !_stricmp(name.c_str() + prefix.size() + 2, ".MPQ")))) {
            return;
        }
    }

    if (!options.signArchive) {
        fprintf(stderr, "Warning: the client does not look for %s: name it patch-4.MPQ, or another number or letter\n", name.c_str());
    }
}

static bool ReadDeleteList(const std::filesystem::path& path, GameFiles& files) {
    ByteArray data;

    if (!ReadWholeFile(path, data)) {
        fprintf(stderr, "MakePatch: could not read %s\n", path.string().c_str());
        return false;
    }

    std::string text(data.begin(), data.end());

    for (size_t position = 0; (position = text.find_first_not_of("\r\n", position)) != std::string::npos;) {
        size_t end = text.find_first_of("\r\n", position);
        end = end == std::string::npos ? text.size() : end;
        std::string name = text.substr(position, end - position);
        position = end;

        if (files.m_patchFiles.count(name)) {
            fprintf(stderr, "MakePatch: %s is both in the patch and deleted by it\n", name.c_str());
            return false;
        }

        files.DeletePatchFile(name);
    }

    return true;
}

static void AddComponentVersion(const OPTIONS& options, GameFiles& files) {
    std::string prefix = "patch-" + options.locale;
    bool localePatch = !_strnicmp(options.archive.filename().string().c_str(), prefix.c_str(), prefix.size());
    std::string component = "wow-" + (localePatch ? options.locale : "data");
    std::string text = "<componentinfo format=\"1\">\n    <component name=\"" + component + "\" version=\"" + std::to_string(options.version) + "\" />\n</componentinfo>\n";
    files.SetPatchFile("component." + component + ".txt", ByteArray(text.begin(), text.end()));
}

static bool SignFiles(const OPTIONS& options, GameFiles& files, const Key& dataKey, const Key& interfaceKey) {
    std::set<std::string, FileNameLess> addons;
    static const char s_addonPath[] = "Interface\\AddOns\\";

    for (const auto& file : files.m_patchFiles) {
        size_t end = file.first.find('\\', sizeof(s_addonPath) - 1);

        if (!_strnicmp(file.first.c_str(), s_addonPath, sizeof(s_addonPath) - 1) && end != std::string::npos) {
            addons.insert(file.first.substr(sizeof(s_addonPath) - 1, end - sizeof(s_addonPath) + 1));
        }
    }

    // These two in any case: the game's are signed with Blizzard's key.
    if (!SignInterface(files, "Interface\\GlueXML\\GlueXML.toc", nullptr, interfaceKey) || !SignInterface(files, "Interface\\FrameXML\\FrameXML.toc", "Interface\\FrameXML\\Bindings.xml", interfaceKey)) {
        return false;
    }

    for (const std::string& addon : addons) {
        ByteArray data;

        if (files.Read(s_addonPath + addon + "\\" + addon + ".toc", data) && !SignAddOn(files, addon, interfaceKey)) {
            return false;
        }
    }

    printf("Signed the interface and %zu addons\n", addons.size());

    if (const char* above = files.FindAbovePatch("signaturefile")) {
        fprintf(stderr, "MakePatch: %s goes over this patch and has a signaturefile, which the client would read instead\n", above);
        return false;
    }

    return SignFileList(files, options.locale, dataKey);
}

static bool WriteFiles(const OPTIONS& options, const GameFiles& files) {
    for (const auto& file : files.m_patchFiles) {
        ByteArray data = file.second.data;

        if (file.second.deleted) {
            continue;
        }

        if ((!file.second.path.empty() && !ReadWholeFile(file.second.path, data)) || !WriteWholeFile(options.outputDirectory / file.first, data.data(), data.size())) {
            fprintf(stderr, "MakePatch: could not write %s\n", file.first.c_str());
            return false;
        }
    }

    printf("%s: %zu files\n", options.outputDirectory.string().c_str(), files.m_patchFiles.size());
    return true;
}

static bool WriteArchive(const OPTIONS& options, const GameFiles& files) {
    // Next to it, so that a failure leaves the one that was there.
    std::filesystem::path temporary = options.archive;
    temporary += ".tmp";
    std::error_code error;

    if (temporary.has_parent_path()) {
        std::filesystem::create_directories(temporary.parent_path(), error);
    }

    uint32_t count = static_cast<uint32_t>(files.m_patchFiles.size());
    _HARCHIVE* archive = MPQCreateArchive(temporary.string().c_str(), MPQ_CREATE_ALWAYS | MPQ_MAINTAIN_LISTFILE, count + count / 2 + 2, MPQ_ATTRIBUTE_ALL, 0);

    if (!archive) {
        fprintf(stderr, "MakePatch: could not create %s (error 0x%08X)\n", temporary.string().c_str(), GetLastError());
        return false;
    }

    bool success = true;

    for (const auto& file : files.m_patchFiles) {
        const char* name = file.first.c_str();
        const char* extension = strrchr(name, '.');
        uint32_t flags = extension && (!_stricmp(extension, ".mp3") || !_stricmp(extension, ".avi")) ? 0 : MPQ_FILE_COMPRESSED;
        bool added;

        if (file.second.deleted) {
            added = MPQAddDeleteMarker(archive, name);
        } else if (file.second.path.empty()) {
            added = MPQCreateFileFromMemory(archive, name, flags, file.second.data.data(), static_cast<uint32_t>(file.second.data.size()));
        } else {
            added = MPQAddFile(archive, file.second.path.string().c_str(), name, flags);
        }

        if (!added) {
            fprintf(stderr, "MakePatch: could not add %s (error 0x%08X)\n", name, GetLastError());
            success = false;
            break;
        }
    }

    std::string keyFile = (options.keys / "data.key").string();
    success = MPQCloseArchive(archive, success && options.signArchive ? keyFile.c_str() : nullptr) && success;

    if (success) {
        std::filesystem::rename(temporary, options.archive, error);
        success = !error;
    }

    if (!success) {
        fprintf(stderr, "MakePatch: could not make %s%s%s\n", options.archive.string().c_str(), error ? ": " : "", error ? error.message().c_str() : "");
        std::filesystem::remove(temporary, error);
        return false;
    }

    printf("%s: %u files\n", options.archive.string().c_str(), count);
    return true;
}

int main(int argc, char** argv) {
    OPTIONS options;
    // In order with the warnings when WowEdit reads both
    setvbuf(stdout, nullptr, _IONBF, 0);

    if (!ParseOptions(argc, argv, options)) {
        return Usage();
    }

    Key dataKey;
    Key interfaceKey;
    GameFiles files;

    if (!options.keys.empty() && (!dataKey.Load(options.keys / "data.key") || !interfaceKey.Load(options.keys / "interface.key"))) {
        fprintf(stderr, "MakePatch: %s does not have the keys (Signature MakeClientKeys makes them)\n", options.keys.string().c_str());
        return 1;
    }

    if (!FindLocale(options) || !files.OpenArchives(options.gameData, options.locale, options.archive.filename().string()) || !files.AddPatchFiles(options.directory, options.signArchive)
        || (!options.deleteList.empty() && !ReadDeleteList(options.deleteList, files)) || !TranslateMinimaps(files)) {
        return 1;
    }

    if (options.outputDirectory.empty()) {
        CheckArchiveName(options);
    }

    CheckBakedTextures(files);

    if (options.version) {
        AddComponentVersion(options, files);
    }

    if (!options.keys.empty()) {
        if (!SignFiles(options, files, dataKey, interfaceKey)) {
            return 1;
        }
    } else {
        for (const auto& file : files.m_patchFiles) {
            if (!_strnicmp(file.first.c_str(), "Interface\\GlueXML\\", 18) || !_strnicmp(file.first.c_str(), "Interface\\FrameXML\\", 19)) {
                fprintf(stderr, "Warning: %s changes the interface: a client that checks signatures calls it corrupt, unless signed (-k)\n", file.first.c_str());
                break;
            }
        }
    }

    return (options.outputDirectory.empty() ? WriteArchive(options, files) : WriteFiles(options, files)) ? 0 : 1;
}
