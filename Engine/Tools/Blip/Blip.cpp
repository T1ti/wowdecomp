// Blip: writes BLP textures. Blizzard's tool, by Warcraft III's Blip.exe ("Blip BLP Conversion Tool Version 0.7",
// 2000-2001), whose debug information names this file.
//
//   Blip [-0|-1|-4|-8] [-s] [-n] [-v] [-d x] -o <directory> filespec
//     filespec    the textures: a file, or a pattern (*.blp)
//     -0 -1 -4 -8 the bits of alpha. Default: the source's.
//     -s          subdirectories too; they are made under the output directory as well
//     -n          no mipmaps, only the full size
//     -v          names each file
//     -d x        the format, one of 1, 3, 5 (DXT1, DXT3, DXT5) and 0 (palette of 256 colors). Default: the source's.
//     -o <directory>  where the textures go
//
// The original takes images (TGA, and later others) and writes the BLP next to them. This one takes BLP files, to
// change their format or alpha and to make their mipmaps again: hence -o, as compressing loses some of the image each
// time, and -d, as WoW's textures are mostly DXT. Left out: -j (JPEG, which the client does not read), -q and -m (they
// set up pallib, which Blip had stopped using for its own octree), and -f (the paletted textures of WoW all have the
// same preferred format).
//
// Exit code: 0 on success, 1 if a file failed, 2 on bad usage.

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <string>
#include <vector>
#include <windows.h>
#include "Engine/Source/BLPFile/blp.h"
#include "Engine/Source/Images/MippedImg.h"
#include "Engine/Source/Storm/H/storm.h"
#include "Engine/Tools/Signature/Key.h"

static const uint32_t MAX_SIZE = 4096;

struct OPTIONS {
    std::filesystem::path fileSpec;
    std::filesystem::path output;
    int32_t alphaBits = -1; // -1: the source's
    int32_t format = -1;
    bool subdirectories = false;
    bool noMips = false;
    bool verbose = false;
};

static int Usage() {
    printf("Writes textures again as BLP, in another format or with new mipmaps.\n"
           "Usage:\n"
           "   Blip [-0|-1|-4|-8] [-s] [-n] [-v] [-d x] -o <directory> filespec\n"
           "   filespec: the textures, a file or a pattern (*.blp)\n"
           "   -0    : no alpha\n"
           "   -1    : 1-bit alpha\n"
           "   -4    : 4-bit alpha\n"
           "   -8    : 8-bit alpha (default: as the source)\n"
           "   -s    : recurse into subdirectories\n"
           "   -n    : do not generate mipmaps (only write MIP 0)\n"
           "   -v    : verbose mode\n"
           "   -d x  : the format (default: as the source), where x is:\n"
           "      0  : palette of 256 colors\n"
           "      1  : DXT1 (no alpha, or 1 bit)\n"
           "      3  : DXT3\n"
           "      5  : DXT5\n"
           "   -o <directory> : where the textures go\n");
    return 2;
}

static bool ProcessCommandLine(int argc, char** argv, OPTIONS& options) {
    for (int i = 1; i < argc; i++) {
        const char* argument = argv[i];

        if (argument[0] != '-') {
            if (!options.fileSpec.empty()) {
                return false;
            }

            options.fileSpec = argument;
            continue;
        }

        if (strlen(argument) != 2) {
            return false;
        }

        switch (argument[1]) {
            case '0':
            case '1':
            case '4':
            case '8':
                if (options.alphaBits != -1) {
                    return false;
                }

                options.alphaBits = argument[1] - '0';
                break;
            case 's':
                options.subdirectories = true;
                break;
            case 'n':
                options.noMips = true;
                break;
            case 'v':
                options.verbose = true;
                break;
            case 'd':
                if (++i == argc || strlen(argv[i]) != 1 || !strchr("0135", argv[i][0])) {
                    return false;
                }

                options.format = argv[i][0] - '0';
                break;
            case 'o':
                if (++i == argc) {
                    return false;
                }

                options.output = argv[i];
                break;
            default:
                return false;
        }
    }

    return !options.fileSpec.empty() && !options.output.empty();
}

// Relative to the directory of the pattern
static void AddSourceMask(const std::filesystem::path& directory, const std::filesystem::path& relative, const std::string& pattern, bool recurse, std::vector<std::filesystem::path>& sourceList) {
    WIN32_FIND_DATAA data;
    HANDLE find = FindFirstFileA((directory / relative / pattern).string().c_str(), &data);

    if (find != INVALID_HANDLE_VALUE) {
        do {
            if (!(data.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) {
                sourceList.push_back(relative / data.cFileName);
            }
        } while (FindNextFileA(find, &data));

        FindClose(find);
    }

    std::error_code error;

    if (recurse) {
        const std::filesystem::path current = directory / relative;

        for (const auto& entry : std::filesystem::directory_iterator(current.empty() ? "." : current, error)) {
            if (entry.is_directory(error)) {
                AddSourceMask(directory, relative / entry.path().filename(), pattern, true, sourceList);
            }
        }
    }
}

static const char* BLPConvert(const std::filesystem::path& source, const std::filesystem::path& target, const OPTIONS& options) {
    ByteArray data;

    if (!ReadWholeFile(source, data)) {
        return "could not read it";
    }

    // The client reads the header whole, palette or not.
    BLPHeader header;

    if (data.size() < sizeof(header)) {
        return "not a BLP2 texture";
    }

    memcpy(&header, data.data(), sizeof(header));

    if (!CBLPFile::ValidateHeader(header)) {
        return "not a BLP2 texture";
    }

    if (!header.width || !header.height || header.width > MAX_SIZE || header.height > MAX_SIZE) {
        return "its size is not one the client takes";
    }

    const uint32_t pixels = header.width * header.height;
    const uint32_t blocks = ((header.width + 3) / 4) * ((header.height + 3) / 4);
    uint32_t size;

    if (header.colorEncoding == COLOR_PAL) {
        size = pixels + pixels * header.alphaSize / 8;
    } else if (header.colorEncoding == COLOR_DXT && (header.preferredFormat == PIXEL_DXT1 || header.preferredFormat == PIXEL_DXT3 || header.preferredFormat == PIXEL_DXT5)) {
        size = blocks * (header.preferredFormat == PIXEL_DXT1 ? 8 : 16);
    } else if (header.colorEncoding == COLOR_RAW) {
        size = 4 * pixels;
    } else {
        return "an encoding this does not read";
    }

    if (header.mipOffsets[0] > data.size() || size > data.size() - header.mipOffsets[0] || header.mipSizes[0] < size) {
        return "it is cut short";
    }

    // Level 0 only: the others are made again.
    CBLPFile file;
    MipBits* images = nullptr;
    reinterpret_cast<BLPHeader*>(data.data())->hasMips = 0;

    if (!file.Source(data.data()) || !file.LockChain2(source.string().c_str(), PIXEL_ARGB8888, images, 0, 0)) {
        if (images) {
            SMemFree(images, __FILE__, __LINE__, 0);
        }

        return "could not decompress it";
    }

    const uint32_t alphaBits = options.alphaBits != -1 ? options.alphaBits : header.alphaSize;
    PIXEL_FORMAT dxtFormat = static_cast<PIXEL_FORMAT>(header.preferredFormat);
    COLOR_FILE_FORMAT format = header.colorEncoding == COLOR_DXT ? COLOR_DXT : COLOR_PAL;

    if (options.format != -1) {
        format = options.format ? COLOR_DXT : COLOR_PAL;
        dxtFormat = options.format == 1 ? PIXEL_DXT1 : options.format == 3 ? PIXEL_DXT3 : PIXEL_DXT5;
    }

    const char* error = nullptr;
    CBLPFile blp;
    blp.SetHasMips(!options.noMips);

    if (format == COLOR_DXT && dxtFormat == PIXEL_DXT1 && alphaBits > ALPHA_1) {
        error = "DXT1 has 1 bit of alpha at most: choose with -0, -1, or -d 5";
    } else if (!blp.SetImage(images->mip[0], header.width, header.height, alphaBits, 0)) {
        error = "could not take the image";
    } else if (!blp.GenerateMipLevels()) {
        error = "mipmaps need a width and height that are powers of 2 (-n writes it without)";
    } else {
        std::error_code ignored;
        std::filesystem::create_directories(target.parent_path(), ignored);

        if (!blp.Write(target.string().c_str(), format, dxtFormat)) {
            error = "could not write it";
        }
    }

    SMemFree(images, __FILE__, __LINE__, 0);
    return error;
}

int main(int argc, char** argv) {
    OPTIONS options;

    if (!ProcessCommandLine(argc, argv, options)) {
        return Usage();
    }

    std::vector<std::filesystem::path> sourceList;
    const std::filesystem::path directory = options.fileSpec.parent_path();
    AddSourceMask(directory, "", options.fileSpec.filename().string(), options.subdirectories, sourceList);

    if (sourceList.empty()) {
        fprintf(stderr, "Blip: no such file: %s\n", options.fileSpec.string().c_str());
        return 1;
    }

    size_t failed = 0;

    for (const std::filesystem::path& source : sourceList) {
        const std::filesystem::path target = options.output / source;
        std::error_code ignored;
        const char* error;

        if (std::filesystem::equivalent(directory / source, target, ignored)) {
            error = "the output directory is the texture's own";
        } else {
            error = BLPConvert(directory / source, target, options);
        }

        if (error) {
            fprintf(stderr, "Blip: %s: %s\n", (directory / source).string().c_str(), error);
            failed++;
        } else if (options.verbose) {
            printf("%s\n", source.string().c_str());
        }
    }

    printf("%zu file(s) processed\n", sourceList.size() - failed);
    return failed ? 1 : 0;
}
