#include "MakeSign.h"
#include <algorithm>
#include <cstdio>
#include <cstring>
#include <set>
#include "Engine/Source/Storm/Source/MD5.h"

// ---- The interface. This walks the files as the client does (LoadXML.cpp), down to what it makes of odd XML: the MD5
// is only good if both read the same files in the same order.

static bool ProcessFileForMakeSign(const GameFiles& files, MD5_CTX* md5, const std::string& filename, const std::string& basePath, uint32_t depth);

static void ProcessTocForMakeSign(const GameFiles& files, MD5_CTX* md5, const std::string& text, const std::string& basePath, uint32_t depth) {
    size_t position = 0;

    while ((position = text.find_first_not_of("\r\n", position)) != std::string::npos) {
        size_t end = std::min(text.find_first_of("\r\n", position), text.size());

        if (text[position] != '#') {
            ProcessFileForMakeSign(files, md5, text.substr(position, end - position), basePath, depth);
        }

        position = end;
    }
}

static void ParseManifestTag(const GameFiles& files, const std::string& tag, MD5_CTX* md5, const std::string& basePath, uint32_t depth) {
    static const char* const s_space = "\r\n \t";
    size_t name = tag.find_first_not_of(s_space);

    if (name == std::string::npos) {
        return;
    }

    size_t end = tag.find_first_of(s_space, name);

    if (end == std::string::npos) {
        return;
    }

    std::string element = tag.substr(name, end - name);

    if (_stricmp(element.c_str(), "Script") && _stricmp(element.c_str(), "Include")) {
        return;
    }

    // Only the names of attributes that come first are skipped, not their values: "file" is found all the same.
    while (true) {
        size_t attribute = tag.find_first_not_of(s_space, end + 1);

        if (end + 1 >= tag.size() || attribute == std::string::npos) {
            return;
        }

        end = tag.find_first_of("\r\n \t=", attribute);

        if (end == std::string::npos) {
            return;
        }

        if (!_stricmp(tag.substr(attribute, end - attribute).c_str(), "file")) {
            break;
        }
    }

    size_t value = tag.find_first_not_of("\r\n \t=\"", end + 1);

    if (value == std::string::npos) {
        return;
    }

    end = std::min(tag.find_first_of("\r\n\t\"/", value), tag.size());
    ProcessFileForMakeSign(files, md5, tag.substr(value, end - value), basePath, depth);
}

static void ProcessXMLForMakeSign(const GameFiles& files, const std::string& text, MD5_CTX* md5, const std::string& basePath, uint32_t depth) {
    size_t tag = text.find('<');

    while (tag != std::string::npos) {
        size_t end = text.find('>', tag + 1);

        if (end == std::string::npos) {
            return;
        }

        ParseManifestTag(files, text.substr(tag + 1, end - tag - 1), md5, basePath, depth);
        tag = text.find('<', end + 1);
    }
}

static bool ProcessFileForMakeSign(const GameFiles& files, MD5_CTX* md5, const std::string& filename, const std::string& basePath, uint32_t depth) {
    std::string path = basePath + filename;
    path.erase(path.find_last_not_of(' ') + 1);

    // "a\..\b"
    for (size_t dots; (dots = path.find("..")) != std::string::npos;) {
        if (dots < 2 || !strchr("\\/", path[dots - 1]) || dots + 2 >= path.size() || !strchr("\\/", path[dots + 2])) {
            break;
        }

        size_t directory = path.find_last_of("\\/", dots - 2);
        directory = directory == std::string::npos ? 0 : directory + 1;
        path.erase(directory, dots + 3 - directory);
    }

    ByteArray data;

    if (!files.Read(path, data)) {
        // The client goes on without it, and so must the MD5; but it is most likely a mistake.
        fprintf(stderr, "MakePatch: %s is listed, but not there\n", path.c_str());
        return false;
    }

    // The client would not come back from this.
    if (depth > 64) {
        fprintf(stderr, "MakePatch: %s includes itself\n", path.c_str());
        return false;
    }

    MD5Update(md5, data.data(), static_cast<uint32_t>(data.size()));
    std::string directory = path.substr(0, path.find_last_of("\\/") + 1);
    size_t dot = filename.rfind('.');
    std::string text(data.begin(), data.end());

    if (dot != std::string::npos && !_stricmp(filename.c_str() + dot, ".toc")) {
        ProcessTocForMakeSign(files, md5, text, directory, depth + 1);
    } else if (dot != std::string::npos && !_stricmp(filename.c_str() + dot, ".xml")) {
        ProcessXMLForMakeSign(files, text, md5, directory, depth + 1);
    }

    return true;
}

bool SignInterface(GameFiles& files, const char* tocFile, const char* extraFile, const Key& key) {
    MD5_CTX context;
    MD5Init(&context);

    if (!ProcessFileForMakeSign(files, &context, tocFile, "", 0)) {
        return false;
    }

    ByteArray data;

    if (extraFile && files.Read(extraFile, data)) {
        MD5Update(&context, data.data(), static_cast<uint32_t>(data.size()));
    }

    MD5Digest digest;
    MD5Final(digest, &context);

    std::string path = std::string(tocFile) + ".sig";
    std::string name = path.substr(path.find_last_of('\\') + 1);
    ByteArray signature;

    if (!key.Sign(digest, sizeof(digest), name.c_str(), signature)) {
        fprintf(stderr, "MakePatch: could not sign %s\n", path.c_str());
        return false;
    }

    signature.insert(signature.begin(), digest, digest + sizeof(digest));
    files.SetPatchFile(path, signature);
    return true;
}

bool SignAddOn(GameFiles& files, const std::string& name, const Key& key) {
    std::string path = "Interface\\AddOns\\" + name + "\\";
    // Whether there is a key, and the key (AddOns.cpp's ReadPublicKey)
    ByteArray publicKey(1, 1);
    publicKey.insert(publicKey.end(), key.m_modulus.begin(), key.m_modulus.end());
    files.SetPatchFile(path + name + ".pub", publicKey);
    return SignInterface(files, (path + name + ".toc").c_str(), (path + "Bindings.xml").c_str(), key);
}

// ---- signaturefile (Client.cpp's LoadMopaqFileSigningData): its format's and the signature's versions, the scope, then
// lines of a locale or "base", when it counts ("c" always, "e" with an expansion), the MD5 and the file.

static const char* const s_signatureFile = "signaturefile";
static const char s_signatureHeader[] = "2\r\n2\r\nRELEASE\r\n";

struct SIGNATURELINE {
    std::string locale;
    std::string when;
    std::string md5;
    std::string name;

    bool operator<(const SIGNATURELINE& other) const {
        // As Blizzard's: base first, and each part by MD5
        if (this->locale != other.locale) {
            return this->locale == "base" || (other.locale != "base" && this->locale < other.locale);
        }

        return this->when != other.when ? this->when < other.when : this->md5 < other.md5;
    }
};

// The client reads each 32 bits of it as a number, and so does everything that made them.
static std::string FormatMD5(const MD5Digest& md5) {
    char text[33];

    for (uint32_t i = 0; i < 4; i++) {
        snprintf(text + 8 * i, 9, "%02X%02X%02X%02X", md5[4 * i + 3], md5[4 * i + 2], md5[4 * i + 1], md5[4 * i]);
    }

    return text;
}

static bool ReadSignatureFile(const GameFiles& files, std::vector<SIGNATURELINE>& lines) {
    ByteArray data;

    if (!files.Read(s_signatureFile, data)) {
        fprintf(stderr, "MakePatch: the game has no signaturefile\n");
        return false;
    }

    std::string text(data.begin(), data.end());
    size_t position = sizeof(s_signatureHeader) - 1;

    if (text.compare(0, position, s_signatureHeader)) {
        fprintf(stderr, "MakePatch: the game's signaturefile is of another version\n");
        return false;
    }

    while (position < text.size() && text.compare(position, 4, "NGIS")) {
        size_t end = text.find("\r\n", position);

        // "base;c;", the MD5, ";"
        if (end == std::string::npos || end < position + 41 || text[position + 4] != ';' || text[position + 6] != ';' || text[position + 39] != ';') {
            fprintf(stderr, "MakePatch: the game's signaturefile is damaged at byte %zu\n", position);
            return false;
        }

        lines.push_back({ text.substr(position, 4), text.substr(position + 5, 1), text.substr(position + 7, 32), text.substr(position + 40, end - position - 40) });
        position = end + 2;
    }

    return true;
}

// What Blizzard's list has: the world's geometry, and all tables. Not other models, nor textures but a few.
static bool IsSignedFile(const std::string& name) {
    static const char* const s_extensions[] = { ".dbc", ".adt", ".wdt", ".wmo" };
    static const char* const s_modelPaths[] = { "World\\", "Character\\", "Cameras\\", "Environments\\", "Particles\\" };
    size_t dot = name.rfind('.');

    if (dot == std::string::npos) {
        return false;
    }

    for (const char* extension : s_extensions) {
        if (!_stricmp(name.c_str() + dot, extension)) {
            return true;
        }
    }

    for (const char* path : s_modelPaths) {
        if (!_stricmp(name.c_str() + dot, ".m2") && !_strnicmp(name.c_str(), path, strlen(path))) {
            return true;
        }
    }

    return false;
}

bool SignFileList(GameFiles& files, const std::string& locale, const Key& key) {
    std::vector<SIGNATURELINE> lines;

    if (!ReadSignatureFile(files, lines)) {
        return false;
    }

    std::vector<SIGNATURELINE> result;
    std::set<std::string, FileNameLess> listed;
    uint32_t changed = 0;
    uint32_t added = 0;

    for (SIGNATURELINE& line : lines) {
        auto file = files.m_patchFiles.find(line.name);
        bool inPatch = file != files.m_patchFiles.end();
        MD5Digest md5;

        // The other languages' tables are in archives that are not here.
        if (line.locale != "base" && line.locale != locale) {
            result.push_back(line);
            continue;
        }

        listed.insert(line.name);

        if (inPatch && file->second.deleted) {
            changed++;
            continue;
        }

        // One the game does not have stays listed: the client passes over it.
        if (files.GetMD5(line.name, md5)) {
            std::string text = FormatMD5(md5);
            changed += text != line.md5;
            line.md5 = text;
        }

        result.push_back(line);
    }

    for (const auto& file : files.m_patchFiles) {
        MD5Digest md5;

        if (file.second.deleted || listed.count(file.first) || !IsSignedFile(file.first)) {
            continue;
        }

        if (!files.GetMD5(file.first, md5)) {
            fprintf(stderr, "MakePatch: could not read %s\n", file.first.c_str());
            return false;
        }

        result.push_back({ "base", "c", FormatMD5(md5), file.first });
        added++;
    }

    std::stable_sort(result.begin(), result.end());
    std::string text = s_signatureHeader;

    for (const SIGNATURELINE& line : result) {
        text += line.locale + ";" + line.when + ";" + line.md5 + ";" + line.name + "\r\n";
    }

    ByteArray data(text.begin(), text.end());
    ByteArray signature;

    if (!key.Sign(data.data(), data.size(), nullptr, signature)) {
        fprintf(stderr, "MakePatch: could not sign signaturefile\n");
        return false;
    }

    data.insert(data.end(), signature.begin(), signature.end());
    files.SetPatchFile(s_signatureFile, data);
    printf("signaturefile: %zu files, %u changed, %u added\n", result.size(), changed, added);
    return true;
}
