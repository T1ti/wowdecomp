#ifndef ENGINE_TOOLS_SHADERCOMPILER_COMPILER_H
#define ENGINE_TOOLS_SHADERCOMPILER_COMPILER_H

#include "shader.h"

#include <cstdint>
#include <string>
#include <vector>

// A backend: preprocesses and compiles HLSL. Every method may be called from several threads at once.
class Compiler {
    public:
    const char* m_name = nullptr;

    virtual ~Compiler() = default;
    virtual bool Initialize(std::string* error) = 0;
    // keepPragmas: see PreparePragmas.
    virtual bool Preprocess(const std::string& filename, const std::string& code, const Macros& macros, bool keepPragmas, std::string* output, std::string* error) = 0;
    // warnings gets what the compiler printed even if it succeeded.
    virtual bool Compile(const std::string& filename, const std::string& code, const Macros& macros, const std::string& entryPoint, const std::string& profile, bool debug, bool skipValidation, std::vector<uint8_t>* output, std::string* warnings, std::string* error) = 0;
    virtual bool Disassemble(const std::vector<uint8_t>& code, std::string* output) = 0;
};

// The first one is the default.
const std::vector<Compiler*>& GetCompilers();

bool ReadTextFile(const std::string& filename, std::string* text);

#endif
