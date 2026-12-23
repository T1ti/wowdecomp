// Microsoft's HLSL compiler, D3DCompiler_<n>.dll of the DirectX SDKs (the DirectX End-User Runtime installs them all;
// Windows itself only has 47).
//
// The version matters: only 40 (DirectX SDK, November 2008) gives the client's vs_3_0 and ps_3_0 bytecode. 38 and 39
// are close, 37 and older schedule the vertex shaders differently, 41 and newer compile the shadow branches
// differently.
#include "compiler.h"

#include <cstdio>
#include <map>
#include <memory>

#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

#include <d3dcommon.h>
#include <d3dcompiler.h>

bool ReadTextFile(const std::string& filename, std::string* text) {
    FILE* file = fopen(filename.c_str(), "rb");

    if (!file) {
        return false;
    }

    text->clear();
    char buffer[65536];

    for (size_t read; (read = fread(buffer, 1, sizeof(buffer), file)) != 0;) {
        text->append(buffer, read);
    }

    const bool ok = !ferror(file);
    fclose(file);
    return ok;
}

static std::string Directory(const std::string& filename) {
    const size_t slash = filename.find_last_of("/\\");
    return slash == std::string::npos ? "" : filename.substr(0, slash + 1);
}

static std::string TakeBlob(ID3DBlob* blob) {
    std::string text;

    if (blob) {
        text.assign(static_cast<const char*>(blob->GetBufferPointer()), blob->GetBufferSize());
        text.resize(text.find_last_not_of('\0') + 1);
        blob->Release();
    }

    return text;
}

// #include, relative to the file that has it.
class BlisIncludeHandler : public ID3DInclude {
    public:
    BlisIncludeHandler(const std::string& filename, bool keepPragmas) : m_directory(Directory(filename)), m_keepPragmas(keepPragmas) {}

    HRESULT __stdcall Open(D3D_INCLUDE_TYPE, LPCSTR filename, LPCVOID parentData, LPCVOID* data, UINT* bytes) override {
        const auto parent = this->m_files.find(parentData);
        const std::string path = (parent != this->m_files.end() ? parent->second.directory : this->m_directory) + filename;
        std::unique_ptr<std::string> text(new std::string);

        if (!ReadTextFile(path, text.get())) {
            return E_FAIL;
        }

        // Ends in a new line: an empty file must not give an empty buffer.
        *text = PreparePragmas(*text + "\n", this->m_keepPragmas);
        *data = text->data();
        *bytes = static_cast<UINT>(text->size());
        File& file = this->m_files[*data];
        file.directory = Directory(path);
        file.text = std::move(text);
        return S_OK;
    }

    HRESULT __stdcall Close(LPCVOID data) override {
        this->m_files.erase(data);
        return S_OK;
    }

    private:
    struct File {
        std::string directory;
        std::unique_ptr<std::string> text;
    };

    std::string m_directory;
    bool m_keepPragmas;
    std::map<LPCVOID, File> m_files;
};

static std::vector<D3D_SHADER_MACRO> Defines(const Macros& macros) {
    std::vector<D3D_SHADER_MACRO> defines;

    for (const auto& macro : macros) {
        defines.push_back({ macro.first.c_str(), macro.second.c_str() });
    }

    defines.push_back({ nullptr, nullptr });
    return defines;
}

class CompilerD3D : public Compiler {
    public:
    explicit CompilerD3D(const char* name) {
        this->m_name = name;
    }

    bool Initialize(std::string* error) override {
        this->m_module = LoadLibraryA((std::string(this->m_name) + ".dll").c_str());

        if (!this->m_module) {
            *error = std::string(this->m_name) + ".dll is not installed (it comes with the DirectX End-User Runtime)";
            return false;
        }

        // 39 and older export the same functions under longer names.
        this->m_compile = reinterpret_cast<pD3DCompile>(this->GetProc("D3DCompile", "D3DCompileFromMemory"));
        this->m_preprocess = reinterpret_cast<pD3DPreprocess>(this->GetProc("D3DPreprocess", "D3DPreprocessFromMemory"));
        this->m_disassemble = reinterpret_cast<pD3DDisassemble>(this->GetProc("D3DDisassemble", "D3DDisassembleCode"));

        if (!this->m_compile || !this->m_preprocess || !this->m_disassemble) {
            *error = std::string(this->m_name) + ".dll does not export the compiler functions";
            return false;
        }

        return true;
    }

    bool Preprocess(const std::string& filename, const std::string& code, const Macros& macros, bool keepPragmas, std::string* output, std::string* error) override {
        const std::vector<D3D_SHADER_MACRO> defines = Defines(macros);
        const std::string prepared = PreparePragmas(code, keepPragmas);
        BlisIncludeHandler include(filename, keepPragmas);
        ID3DBlob* result = nullptr;
        ID3DBlob* messages = nullptr;
        const HRESULT status = this->m_preprocess(prepared.data(), prepared.size(), filename.c_str(), defines.data(), &include, &result, &messages);
        const std::string text = TakeBlob(messages);
        *output = TakeBlob(result);

        if (FAILED(status)) {
            *error = text.empty() ? "Failed to preprocess" : text;
            return false;
        }

        return true;
    }

    bool Compile(const std::string& filename, const std::string& code, const Macros& macros, const std::string& entryPoint, const std::string& profile, bool debug, bool skipValidation, std::vector<uint8_t>* output, std::string* warnings, std::string* error) override {
        // Matrices are row major throughout the client (War3's blis writes a #pragma pack_matrix(row_major) in front of
        // the code). No optimization flag: the default level is what gives the client's code.
        const std::vector<D3D_SHADER_MACRO> defines = Defines(macros);
        const UINT flags = D3DCOMPILE_PACK_MATRIX_ROW_MAJOR | (debug ? D3DCOMPILE_DEBUG : 0) | (skipValidation ? D3DCOMPILE_SKIP_VALIDATION : 0);
        const std::string prepared = PreparePragmas(code, false);
        BlisIncludeHandler include(filename, false);
        ID3DBlob* result = nullptr;
        ID3DBlob* messages = nullptr;
        const HRESULT status = this->m_compile(prepared.data(), prepared.size(), filename.c_str(), defines.data(), &include, entryPoint.c_str(), profile.c_str(), flags, 0, &result, &messages);
        const std::string text = TakeBlob(messages);

        if (FAILED(status) || !result) {
            if (result) {
                result->Release();
            }

            *error = text.empty() ? "Failed to compile" : text;
            return false;
        }

        const uint8_t* bytes = static_cast<const uint8_t*>(result->GetBufferPointer());
        output->assign(bytes, bytes + result->GetBufferSize());
        result->Release();
        *warnings = text;
        return true;
    }

    bool Disassemble(const std::vector<uint8_t>& code, std::string* output) override {
        ID3DBlob* result = nullptr;
        const HRESULT status = this->m_disassemble(code.data(), code.size(), 0, nullptr, &result);
        *output = TakeBlob(result);
        return SUCCEEDED(status);
    }

    private:
    HMODULE m_module = nullptr;
    pD3DCompile m_compile = nullptr;
    pD3DPreprocess m_preprocess = nullptr;
    pD3DDisassemble m_disassemble = nullptr;

    FARPROC GetProc(const char* name, const char* oldName) const {
        const FARPROC proc = GetProcAddress(this->m_module, name);
        return proc ? proc : GetProcAddress(this->m_module, oldName);
    }
};

const std::vector<Compiler*>& GetCompilers() {
    static CompilerD3D s_d3dCompiler40("D3DCompiler_40");
    static CompilerD3D s_d3dCompiler39("D3DCompiler_39");
    static CompilerD3D s_d3dCompiler38("D3DCompiler_38");
    static CompilerD3D s_d3dCompiler41("D3DCompiler_41");
    static CompilerD3D s_d3dCompiler42("D3DCompiler_42");
    static CompilerD3D s_d3dCompiler43("D3DCompiler_43");
    static CompilerD3D s_d3dCompiler47("D3DCompiler_47");
    static const std::vector<Compiler*> s_compilers = {
        &s_d3dCompiler40, &s_d3dCompiler39, &s_d3dCompiler38, &s_d3dCompiler41, &s_d3dCompiler42, &s_d3dCompiler43, &s_d3dCompiler47,
    };
    return s_compilers;
}
