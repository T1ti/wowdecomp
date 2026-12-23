#ifndef ENGINE_TOOLS_SHADERCOMPILER_SHADER_H
#define ENGINE_TOOLS_SHADERCOMPILER_SHADER_H

#include "bls.h"

#include <string>
#include <utility>
#include <vector>

enum SHADERSTAGE {
    SHADERSTAGE_NONE,
    SHADERSTAGE_VERTEX,
    SHADERSTAGE_PIXEL,
};

typedef std::vector<std::pair<std::string, std::string>> Macros;

// What the #pragma blis lines of a source declare. One source is one shader, one stage and one BLS file.
class Shader {
    public:
    struct Permute {
        std::string name;
        std::vector<std::string> values;
    };

    std::string srcFilename;
    std::string name;                     // #pragma blis name; the source's own name without one
    std::string entryPointName = "main";  // #pragma blis entrypoint
    SHADERSTAGE stage = SHADERSTAGE_NONE; // #pragma blis stage
    std::vector<Permute> permutes;        // #pragma blis permute, in source order
    std::vector<std::string> require;     // #pragma blis require: the only targets to compile, if any
    std::vector<std::string> disable;     // #pragma blis disable: targets not to compile
    std::vector<Binary> binaries;

    bool ParsePragmas(const std::string& preprocessed, std::string* error);
    bool HasTarget(const std::string& shaderModel, bool onRequest) const;
    uint32_t PermutationCount() const;
    const std::string& GetDefineValue(uint32_t permutation, size_t permute) const;
    Macros CreatePreprocessorMacros(const std::string& shaderModel, uint32_t permutation) const;
    const char* StageName() const;
};

// Microsoft's preprocessor drops the pragmas it does not know. So the #pragma blis lines go through it as
// PRAGMA_MARKER "arguments", which is what ParsePragmas reads, or are taken out (keep false). The other lines keep
// their numbers either way.
std::string PreparePragmas(const std::string& code, bool keep);

#endif
