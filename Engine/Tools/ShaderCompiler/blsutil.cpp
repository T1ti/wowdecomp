// blsutil: looks into BLS files, and compares two of them or two directories. Not a Blizzard tool.
#include "compiler.h"

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <map>

namespace fs = std::filesystem;

enum MATCH {
    MATCH_IDENTICAL,
    MATCH_LITERALS,  // the same instructions with the same values, but the def constants sit in other registers
    MATCH_DIFFERENT, // other instructions
    MATCH_INTERFACE, // other signatures or samplers: the client would bind it differently
    NUM_MATCHES,
};

static uint32_t Word(const std::vector<uint8_t>& code, size_t index) {
    uint32_t word = 0;
    memcpy(&word, &code[index * 4], 4);
    return word;
}

// The code with every def constant read replaced by the values read, and the def instructions left out.
static std::vector<uint32_t> ResolveLiterals(const std::vector<uint8_t>& code) {
    const size_t count = code.size() / 4;
    std::map<uint32_t, std::vector<uint32_t>> literals;
    std::vector<uint32_t> resolved;

    for (int pass = 0; pass < 2; pass++) {
        if (pass == 1 && count) {
            resolved.push_back(Word(code, 0));
        }

        for (size_t i = 1; i < count;) {
            const uint32_t instruction = Word(code, i);
            const uint32_t opcode = instruction & 0xFFFF;

            if (opcode == 0xFFFF) {
                break;
            }

            const size_t length = opcode == 0xFFFE ? (instruction >> 16) & 0x7FFF : (instruction >> 24) & 0xF;

            if (i + length >= count) {
                break;
            }

            if (opcode == 0x51) { // def
                if (pass == 0) {
                    literals[Word(code, i + 1) & 0x7FF] = { Word(code, i + 2), Word(code, i + 3), Word(code, i + 4), Word(code, i + 5) };
                }
            } else if (pass == 1 && opcode != 0xFFFE) {
                // The raw operands of defi, defb and dcl are not registers to look up.
                const bool plain = opcode == 0x30 || opcode == 0x2F || opcode == 0x1F;
                const uint32_t writeMask = length ? (Word(code, i + 1) >> 16) & 0xF : 0xF;
                // Component by component: the components that are not written are not read either.
                const bool componentwise = opcode == 0x01 || opcode == 0x02 || opcode == 0x04 || opcode == 0x05 || opcode == 0x0A || opcode == 0x0B || opcode == 0x12 || opcode == 0x58;
                resolved.push_back(instruction);

                for (size_t j = 1; j <= length; j++) {
                    const uint32_t operand = Word(code, i + j);
                    const uint32_t type = ((operand >> 28) & 0x7) | ((operand >> 8) & 0x18);
                    const auto literal = literals.find(operand & 0x7FF);

                    if (plain || type != 2 || (operand & 0x2000) || literal == literals.end()) {
                        resolved.push_back(operand);
                        continue;
                    }

                    const uint32_t modifier = (operand >> 24) & 0xF;

                    // Marks a literal, so that it cannot be taken for a register.
                    resolved.push_back(0xFFFF0000 | (modifier > 1 ? modifier : 0));

                    for (uint32_t component = 0; component < 4; component++) {
                        if (componentwise && !(writeMask & (1 << component))) {
                            continue;
                        }

                        uint32_t value = literal->second[(operand >> (16 + 2 * component)) & 3];

                        if (modifier == 1) {
                            value ^= 0x80000000;
                        }

                        resolved.push_back(value == 0x80000000 ? 0 : value);
                    }
                }
            }

            i += 1 + length;
        }
    }

    return resolved;
}

static MATCH Compare(const Binary& a, const Binary& b) {
    if (a.inputSignature != b.inputSignature || a.outputSignature != b.outputSignature || a.samplerMask != b.samplerMask) {
        return MATCH_INTERFACE;
    }

    if (a.code == b.code) {
        return MATCH_IDENTICAL;
    }

    return ResolveLiterals(a.code) == ResolveLiterals(b.code) ? MATCH_LITERALS : MATCH_DIFFERENT;
}

struct Totals {
    uint32_t files = 0;
    uint32_t identicalFiles = 0;
    uint32_t missing = 0;
    uint32_t permutations[NUM_MATCHES] = {};
};

static std::string List(const std::vector<uint32_t>& permutations) {
    std::string text;

    for (size_t i = 0; i < permutations.size() && i < 12; i++) {
        text += (i ? " " : "") + std::to_string(permutations[i]);
    }

    return text + (permutations.size() > 12 ? " ..." : "");
}

static bool CompareFiles(const std::string& name, const std::string& original, const std::string& built, bool verbose, Totals* totals) {
    std::vector<Binary> a;
    std::vector<Binary> b;
    std::string error;

    if (!BlsLoad(original, &a, &error) || !BlsLoad(built, &b, &error)) {
        printf("%-32s %s\n", name.c_str(), error.c_str());
        totals->missing++;
        return false;
    }

    totals->files++;

    if (a.size() != b.size()) {
        printf("%-32s %u permutations, not %u\n", name.c_str(), static_cast<uint32_t>(b.size()), static_cast<uint32_t>(a.size()));
        totals->permutations[MATCH_INTERFACE] += static_cast<uint32_t>(a.size());
        return false;
    }

    std::vector<uint32_t> matches[NUM_MATCHES];

    for (uint32_t i = 0; i < a.size(); i++) {
        matches[Compare(a[i], b[i])].push_back(i);
    }

    for (int i = 0; i < NUM_MATCHES; i++) {
        totals->permutations[i] += static_cast<uint32_t>(matches[i].size());
    }

    const bool identical = matches[MATCH_IDENTICAL].size() == a.size();
    totals->identicalFiles += identical;

    if (verbose || !identical) {
        printf("%-32s %3u of %3u identical", name.c_str(), static_cast<uint32_t>(matches[MATCH_IDENTICAL].size()), static_cast<uint32_t>(a.size()));

        if (!matches[MATCH_LITERALS].empty()) {
            printf("; literal registers only: %s", List(matches[MATCH_LITERALS]).c_str());
        }

        if (!matches[MATCH_DIFFERENT].empty()) {
            printf("; different: %s", List(matches[MATCH_DIFFERENT]).c_str());
        }

        if (!matches[MATCH_INTERFACE].empty()) {
            printf("; DIFFERENT INTERFACE: %s", List(matches[MATCH_INTERFACE]).c_str());
        }

        printf("\n");
    }

    return matches[MATCH_INTERFACE].empty();
}

static int CompareCommand(const std::string& original, const std::string& built, bool verbose, bool onlyBuilt) {
    Totals totals;
    bool same = true;

    if (fs::is_directory(original)) {
        std::vector<std::string> names;

        for (const auto& entry : fs::directory_iterator(original)) {
            if (entry.is_regular_file() && entry.path().extension() == ".bls") {
                names.push_back(entry.path().filename().string());
            }
        }

        std::sort(names.begin(), names.end());

        for (const std::string& name : names) {
            const std::string a = (fs::path(original) / name).string();
            const std::string b = (fs::path(built) / name).string();

            if (onlyBuilt && !fs::exists(b)) {
                continue;
            }

            if (fs::file_size(a) == 0 && !fs::exists(b)) {
                printf("%-32s empty in the client too\n", name.c_str());
            } else if (!fs::exists(b)) {
                printf("%-32s no such shader here\n", name.c_str());
                totals.missing++;
                same = false;
            } else {
                same = CompareFiles(name, a, b, verbose, &totals) && same;
            }
        }
    } else {
        same = CompareFiles(fs::path(original).filename().string(), original, built, true, &totals);
    }

    printf("%u of %u files identical, %u missing; permutations: %u identical, %u with literal registers only, %u different, %u with another interface\n",
        totals.identicalFiles, totals.files, totals.missing,
        totals.permutations[MATCH_IDENTICAL], totals.permutations[MATCH_LITERALS], totals.permutations[MATCH_DIFFERENT], totals.permutations[MATCH_INTERFACE]);
    return same ? 0 : 1;
}

static int DumpCommand(const std::string& filename, int permutation) {
    std::vector<Binary> binaries;
    std::string error;

    if (!BlsLoad(filename, &binaries, &error)) {
        fprintf(stderr, "%s: %s\n", filename.c_str(), error.c_str());
        return 1;
    }

    Compiler* disassembler = nullptr;

    for (Compiler* compiler : GetCompilers()) {
        if (!disassembler && compiler->Initialize(&error)) {
            disassembler = compiler;
        }
    }

    printf("%s: %u permutations\n", filename.c_str(), static_cast<uint32_t>(binaries.size()));

    for (int i = 0; i < static_cast<int>(binaries.size()); i++) {
        if (permutation >= 0 && i != permutation) {
            continue;
        }

        const Binary& binary = binaries[i];
        std::string text;
        printf("\npermute %d: inputSignature %05X outputSignature %05X samplerMask %04X, %u bytes\n", i, binary.inputSignature, binary.outputSignature, binary.samplerMask, static_cast<uint32_t>(binary.code.size()));

        if (disassembler && disassembler->Disassemble(binary.code, &text)) {
            printf("%s\n", text.c_str());
        }
    }

    return 0;
}

// The shader names of an effect file, one pair per effect: "VertexShader(foo);" and "PixelShader(foo);".
static std::vector<std::pair<std::string, std::string>> EffectShaders(const std::string& text) {
    std::vector<std::pair<std::string, std::string>> effects;

    for (size_t position = 0; (position = text.find("VertexShader(", position)) != std::string::npos; position++) {
        const size_t vertex = position + strlen("VertexShader(");
        const size_t pixel = text.find("PixelShader(", position);

        if (pixel == std::string::npos) {
            break;
        }

        const size_t pixelName = pixel + strlen("PixelShader(");
        effects.emplace_back(text.substr(vertex, text.find(')', vertex) - vertex), text.substr(pixelName, text.find(')', pixelName) - pixelName));
    }

    return effects;
}

// The client says nothing of an effect whose shader does not exist, and Direct3D nothing of an interpolator that nobody
// writes. shaders is the output directory of the Shaders target.
static int EffectsCommand(const std::string& effectsDir, const std::string& shaders) {
    uint32_t effects = 0;
    uint32_t errors = 0;

    for (const auto& entry : fs::directory_iterator(effectsDir)) {
        std::string text;

        if (entry.path().extension() != ".wfx" || !ReadTextFile(entry.path().string(), &text)) {
            continue;
        }

        for (const auto& names : EffectShaders(text)) {
            std::vector<Binary> vertex;
            std::vector<Binary> pixel;
            std::string error;
            effects++;

            if (!BlsLoad(shaders + "/Vertex/vs_3_0/" + names.first + ".bls", &vertex, &error)) {
                fprintf(stderr, "%s : error : no vertex shader %s\n", entry.path().string().c_str(), names.first.c_str());
                errors++;
                continue;
            }

            if (!BlsLoad(shaders + "/Pixel/ps_3_0/" + names.second + ".bls", &pixel, &error)) {
                fprintf(stderr, "%s : error : no pixel shader %s\n", entry.path().string().c_str(), names.second.c_str());
                errors++;
                continue;
            }

            for (uint32_t i = 0; i < pixel.size(); i++) {
                const bool provided = std::any_of(vertex.begin(), vertex.end(), [&](const Binary& binary) {
                    return (pixel[i].inputSignature & ~binary.outputSignature) == 0;
                });

                if (!provided) {
                    fprintf(stderr, "%s : error : no permutation of %s writes all that %s reads in permute %u\n", entry.path().string().c_str(), names.first.c_str(), names.second.c_str(), i);
                    errors++;
                    break;
                }
            }
        }
    }

    printf("%u effects, %u error(s)\n", effects, errors);
    return errors || !effects ? 1 : 0;
}

int main(int argc, char** argv) {
    const std::string command = argc > 1 ? argv[1] : "";

    if (command == "compare" && argc >= 4) {
        bool verbose = false;
        bool onlyBuilt = false;
        bool known = true;

        for (int i = 4; i < argc; i++) {
            if (strcmp(argv[i], "-v") == 0) {
                verbose = true;
            } else if (strcmp(argv[i], "-b") == 0) {
                onlyBuilt = true;
            } else {
                known = false;
            }
        }

        if (known) {
            return CompareCommand(argv[2], argv[3], verbose, onlyBuilt);
        }
    }

    if (command == "effects" && argc == 4) {
        return EffectsCommand(argv[2], argv[3]);
    }

    if (command == "dump" && (argc == 3 || argc == 4)) {
        return DumpCommand(argv[2], argc == 4 ? atoi(argv[3]) : -1);
    }

    printf(
        "Usage:\n"
        "blsutil compare <original> <built> [-v] [-b] : two BLS files, or two directories of them; fails if a\n"
        "                                          file is missing or has other permutations, signatures or samplers\n"
        "                                          -v: lists the identical files too, -b: skips what was not built\n"
        "blsutil effects <Effects> <Shaders>     : checks that the shaders of the .wfx files exist and fit together\n"
        "blsutil dump <file> [permutation]       : signatures and disassembly\n");
    return 1;
}
