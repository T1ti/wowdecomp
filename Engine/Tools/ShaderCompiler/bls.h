#ifndef ENGINE_TOOLS_SHADERCOMPILER_BLS_H
#define ENGINE_TOOLS_SHADERCOMPILER_BLS_H

// BLS 1.3, the client's compiled shader file (read by IShaderLoad, Engine/Source/Gx/CGxDevice/CGxDevice.cpp):
//   BlsHeader, then per permutation a BlsPermutation, its code and padding to a multiple of 4.
//
// The field names come from asserts of the 3.0.2 client ("(psShader->inputSignature & vsShader->outputSignature) ==
// psShader->inputSignature") and, for samplerMask and pad, from Warcraft III: Reforged's Shader::Binary.

#include <cstdint>
#include <string>
#include <vector>

constexpr uint32_t BLS_MAGIC = 0x47585348; // 'GXSH'
constexpr uint32_t BLS_VERSION = 0x00010003;

struct BlsHeader {
    uint32_t magic;
    uint32_t version;
    uint32_t permutationCount;
};

struct BlsPermutation {
    uint32_t inputSignature;  // BLS_SIGNATURE bits
    uint32_t outputSignature;
    uint16_t samplerMask;     // bit n: a sampler variable starts at s<n>
    uint16_t pad;
    uint32_t codeSize;
};

static_assert(sizeof(BlsHeader) == 12 && sizeof(BlsPermutation) == 16, "BLS layout");

// What a permutation reads and writes, one bit per semantic (the 3.0.2 client's sub_5E4960 names them).
enum BLS_SIGNATURE {
    BLS_SIGNATURE_POSITION = 0,
    BLS_SIGNATURE_BLENDWEIGHTS = 1,
    BLS_SIGNATURE_BLENDINDICES = 2,
    BLS_SIGNATURE_NORMAL = 3,
    BLS_SIGNATURE_TANGENT = 4,
    BLS_SIGNATURE_BITANGENT = 5,
    BLS_SIGNATURE_PSIZE = 6,
    BLS_SIGNATURE_FOG = 7,
    BLS_SIGNATURE_DEPTH = 8,
    BLS_SIGNATURE_COLOR0 = 9,
    BLS_SIGNATURE_COLOR1 = 10,
    BLS_SIGNATURE_TEX0 = 11,
};

struct Binary {
    uint32_t inputSignature = 0;
    uint32_t outputSignature = 0;
    uint16_t samplerMask = 0;
    std::vector<uint8_t> code;
};

bool BlsLoad(const std::string& filename, std::vector<Binary>* binaries, std::string* error);
bool BlsSave(const std::string& filename, const std::vector<Binary>& binaries, std::string* error);

// Fills the signatures and the sampler mask from Shader Model 2 or 3 bytecode that still has its constant table (before
// BlsStripComments); false if it is not that.
bool BlsReflect(Binary* binary, std::string* error);

// Drops the comment tokens (constant table, debug information), which the client's files do not have.
void BlsStripComments(std::vector<uint8_t>* code);

#endif
