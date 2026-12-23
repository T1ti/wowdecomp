#include "bls.h"

#include <cstdio>
#include <cstring>

#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

static constexpr uint32_t D3DSIO_DCL = 0x1F;
static constexpr uint32_t D3DSIO_COMMENT = 0xFFFE;
static constexpr uint32_t D3DSIO_END = 0xFFFF;
static constexpr uint32_t D3DSIO_DEF = 0x51;
static constexpr uint32_t D3DSIO_DEFB = 0x2F;
static constexpr uint32_t D3DSIO_DEFI = 0x30;

static constexpr uint32_t D3DSPR_INPUT = 1;
static constexpr uint32_t D3DSPR_TEXTURE = 3; // ps_2_0
static constexpr uint32_t D3DSPR_RASTOUT = 4; // vs_2_0: position, fog, point size
static constexpr uint32_t D3DSPR_ATTROUT = 5; // vs_2_0: colors
static constexpr uint32_t D3DSPR_OUTPUT = 6; // vs_2_0: texture coordinates
static constexpr uint32_t D3DSPR_COLOROUT = 8;
static constexpr uint32_t D3DSPR_DEPTHOUT = 9;

static constexpr uint32_t CTAB_FOURCC = 0x42415443; // "CTAB"
static constexpr uint32_t CTAB_HEADER_WORDS = 7;    // D3DXSHADER_CONSTANTTABLE
static constexpr uint32_t CTAB_INFO_WORDS = 5;      // D3DXSHADER_CONSTANTINFO
static constexpr uint32_t D3DXRS_SAMPLER = 3;

static uint32_t RegisterType(uint32_t token) {
    return ((token >> 28) & 0x7) | ((token >> 8) & 0x18);
}

static uint32_t RegisterIndex(uint32_t token) {
    return token & 0x7FF;
}

// D3DDECLUSAGE and its index to a signature bit, -1 if the client has none for it.
static int32_t SignatureBit(uint32_t usage, uint32_t index) {
    switch (usage) {
        case 0: return index == 0 ? BLS_SIGNATURE_POSITION : -1;
        case 1: return index == 0 ? BLS_SIGNATURE_BLENDWEIGHTS : -1;
        case 2: return index == 0 ? BLS_SIGNATURE_BLENDINDICES : -1;
        case 3: return index == 0 ? BLS_SIGNATURE_NORMAL : -1;
        case 4: return index == 0 ? BLS_SIGNATURE_PSIZE : -1;
        case 5: return index < 16 ? BLS_SIGNATURE_TEX0 + static_cast<int32_t>(index) : -1;
        case 6: return index == 0 ? BLS_SIGNATURE_TANGENT : -1;
        case 7: return index == 0 ? BLS_SIGNATURE_BITANGENT : -1;
        case 10: return index < 2 ? BLS_SIGNATURE_COLOR0 + static_cast<int32_t>(index) : -1;
        case 11: return index == 0 ? BLS_SIGNATURE_FOG : -1;
        case 12: return index == 0 ? BLS_SIGNATURE_DEPTH : -1;
        default: return -1;
    }
}

static std::vector<uint32_t> Tokens(const std::vector<uint8_t>& code) {
    std::vector<uint32_t> tokens(code.size() / 4);
    memcpy(tokens.data(), code.data(), tokens.size() * 4);
    return tokens;
}

// One bit per sampler variable of the constant table, at its first register: an array only has that one. That is what
// the client's psLiquidProcWater has, whose code samples s5 too.
static void ReflectSamplers(const uint32_t* table, size_t words, Binary* binary) {
    if (words < CTAB_HEADER_WORDS) {
        return;
    }

    const size_t count = table[3];
    const size_t first = table[4] / 4;

    for (size_t i = 0; i < count && first + (i + 1) * CTAB_INFO_WORDS <= words; i++) {
        const uint32_t registers = table[first + i * CTAB_INFO_WORDS + 1];

        if ((registers & 0xFFFF) == D3DXRS_SAMPLER) {
            binary->samplerMask |= static_cast<uint16_t>(1u << (registers >> 16));
        }
    }
}

bool BlsReflect(Binary* binary, std::string* error) {
    const std::vector<uint32_t> tokens = Tokens(binary->code);

    const uint32_t version = tokens.empty() ? 0 : tokens[0];

    if (version != 0xFFFE0300 && version != 0xFFFF0300 && version != 0xFFFE0200 && version != 0xFFFF0200) {
        *error = "not Shader Model 2 or 3 code";
        return false;
    }

    // Shader Model 2 has fixed registers instead of semantics, for the vertex outputs and the pixel inputs.
    const bool vertex2 = version == 0xFFFE0200;
    const bool pixel2 = version == 0xFFFF0200;

    binary->inputSignature = 0;
    binary->outputSignature = 0;
    binary->samplerMask = 0;

    size_t i = 1;

    while (i < tokens.size() && (tokens[i] & 0xFFFF) != D3DSIO_END) {
        const uint32_t opcode = tokens[i] & 0xFFFF;

        if (opcode == D3DSIO_COMMENT) {
            const size_t words = (tokens[i] >> 16) & 0x7FFF;

            if (words && i + words < tokens.size() && tokens[i + 1] == CTAB_FOURCC) {
                ReflectSamplers(&tokens[i + 2], words - 1, binary);
            }

            i += 1 + ((tokens[i] >> 16) & 0x7FFF);
            continue;
        }

        const size_t length = (tokens[i] >> 24) & 0xF;

        if (i + length >= tokens.size()) {
            *error = "truncated code";
            return false;
        }

        if (opcode == D3DSIO_DCL) {
            const uint32_t reg = tokens[i + 2];

            if (pixel2) {
                if (RegisterType(reg) == D3DSPR_INPUT) {
                    binary->inputSignature |= 1u << (BLS_SIGNATURE_COLOR0 + RegisterIndex(reg));
                } else if (RegisterType(reg) == D3DSPR_TEXTURE) {
                    binary->inputSignature |= 1u << (BLS_SIGNATURE_TEX0 + RegisterIndex(reg));
                }
            } else if (RegisterType(reg) == D3DSPR_INPUT || RegisterType(reg) == D3DSPR_OUTPUT) {
                const uint32_t usage = tokens[i + 1] & 0x1F;
                const uint32_t index = (tokens[i + 1] >> 16) & 0xF;
                const int32_t bit = SignatureBit(usage, index);

                if (bit < 0) {
                    *error = "semantic without a signature bit (usage " + std::to_string(usage) + ", index " + std::to_string(index) + ")";
                    return false;
                }

                if (RegisterType(reg) == D3DSPR_INPUT) {
                    binary->inputSignature |= 1u << bit;
                } else {
                    binary->outputSignature |= 1u << bit;
                }
            }
        } else if (length && opcode != D3DSIO_DEF && opcode != D3DSIO_DEFB && opcode != D3DSIO_DEFI) {
            // Outputs without a declaration: the first operand is the destination.
            const uint32_t type = RegisterType(tokens[i + 1]);
            const uint32_t index = RegisterIndex(tokens[i + 1]);

            if (vertex2 && type == D3DSPR_RASTOUT) {
                binary->outputSignature |= 1u << (index == 0 ? BLS_SIGNATURE_POSITION : index == 1 ? BLS_SIGNATURE_FOG : BLS_SIGNATURE_PSIZE);
            } else if (vertex2 && type == D3DSPR_ATTROUT) {
                binary->outputSignature |= 1u << (BLS_SIGNATURE_COLOR0 + index);
            } else if (vertex2 && type == D3DSPR_OUTPUT) {
                binary->outputSignature |= 1u << (BLS_SIGNATURE_TEX0 + index);
            } else if (type == D3DSPR_COLOROUT) {
                binary->outputSignature |= 1u << (BLS_SIGNATURE_COLOR0 + index);
            } else if (type == D3DSPR_DEPTHOUT) {
                binary->outputSignature |= 1u << BLS_SIGNATURE_DEPTH;
            }
        }

        i += 1 + length;
    }

    return true;
}

void BlsStripComments(std::vector<uint8_t>* code) {
    const std::vector<uint32_t> tokens = Tokens(*code);
    std::vector<uint32_t> stripped;

    for (size_t i = 0; i < tokens.size();) {
        size_t length = 1;

        if (i > 0) {
            if ((tokens[i] & 0xFFFF) == D3DSIO_COMMENT) {
                i += 1 + ((tokens[i] >> 16) & 0x7FFF);
                continue;
            }

            if ((tokens[i] & 0xFFFF) != D3DSIO_END) {
                length += (tokens[i] >> 24) & 0xF;
            }
        }

        for (size_t j = 0; j < length && i + j < tokens.size(); j++) {
            stripped.push_back(tokens[i + j]);
        }

        i += length;
    }

    code->resize(stripped.size() * 4);
    memcpy(code->data(), stripped.data(), code->size());
}

bool BlsLoad(const std::string& filename, std::vector<Binary>* binaries, std::string* error) {
    binaries->clear();
    FILE* file = fopen(filename.c_str(), "rb");

    if (!file) {
        *error = "Failed to open file";
        return false;
    }

    std::vector<uint8_t> data;
    uint8_t buffer[65536];

    for (size_t read; (read = fread(buffer, 1, sizeof(buffer), file)) != 0;) {
        data.insert(data.end(), buffer, buffer + read);
    }

    fclose(file);

    // The client ships a few empty files: shaders that a target does not have.
    if (data.empty()) {
        return true;
    }

    BlsHeader header;

    if (data.size() < sizeof(header)) {
        *error = "Failed to read file";
        return false;
    }

    memcpy(&header, data.data(), sizeof(header));

    if (header.magic != BLS_MAGIC || header.version != BLS_VERSION) {
        *error = "not a BLS 1.3 file";
        return false;
    }

    size_t offset = sizeof(header);

    for (uint32_t i = 0; i < header.permutationCount; i++) {
        BlsPermutation permutation;

        if (data.size() - offset < sizeof(permutation)) {
            *error = "truncated file";
            return false;
        }

        memcpy(&permutation, &data[offset], sizeof(permutation));
        offset += sizeof(permutation);

        if (data.size() - offset < permutation.codeSize) {
            *error = "truncated file";
            return false;
        }

        Binary binary;
        binary.inputSignature = permutation.inputSignature;
        binary.outputSignature = permutation.outputSignature;
        binary.samplerMask = permutation.samplerMask;
        binary.code.assign(data.begin() + offset, data.begin() + offset + permutation.codeSize);
        binaries->push_back(binary);

        offset += (permutation.codeSize + 3) & ~3u;
        offset = offset < data.size() ? offset : data.size();
    }

    return true;
}

bool BlsSave(const std::string& filename, const std::vector<Binary>& binaries, std::string* error) {
    // Written under a temporary name first, so an interrupted build never leaves half a shader.
    const std::string temporary = filename.substr(0, filename.size() - 3) + "tbls";
    FILE* file = fopen(temporary.c_str(), "wb");

    if (!file) {
        *error = "Error saving " + temporary;
        return false;
    }

    const BlsHeader header = { BLS_MAGIC, BLS_VERSION, static_cast<uint32_t>(binaries.size()) };
    bool written = fwrite(&header, sizeof(header), 1, file) == 1;

    for (const Binary& binary : binaries) {
        const uint32_t codeSize = static_cast<uint32_t>(binary.code.size());
        const BlsPermutation permutation = { binary.inputSignature, binary.outputSignature, binary.samplerMask, 0, codeSize };
        const uint8_t padding[4] = {};
        const size_t paddingSize = (4 - codeSize % 4) % 4;

        written = written && fwrite(&permutation, sizeof(permutation), 1, file) == 1;
        written = written && fwrite(binary.code.data(), 1, codeSize, file) == codeSize;
        written = written && fwrite(padding, 1, paddingSize, file) == paddingSize;
    }

    written = fclose(file) == 0 && written;

    if (!written) {
        remove(temporary.c_str());
        *error = "Error saving " + temporary;
        return false;
    }

    if (!MoveFileExA(temporary.c_str(), filename.c_str(), MOVEFILE_REPLACE_EXISTING)) {
        *error = "Error renaming '" + temporary + "' to '" + filename + "'";
        return false;
    }

    return true;
}
