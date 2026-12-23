// blis: HLSL source to BLS, one BLS file per source.
//
// Rebuilt after Blizzard's own tool as it is in Warcraft III: Reforged (Engine\Tools\ShaderCompiler, symbols
// included): the options, the #pragma blis lines, the macros and the order of the permutations are that tool's. World
// of Warcraft's version is not known; its files have the same structure.
#include "compiler.h"

#include <algorithm>
#include <atomic>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <memory>
#include <mutex>
#include <thread>

namespace fs = std::filesystem;

struct CmdLine {
    std::string source;
    std::string outputDir;
    std::string compiler;
    std::string shaderModel = "all";
    bool recurse = false;
    bool listing = false;
    bool skipValidation = false;
    bool debug = false;
    bool preprocess = false;
    bool writeBlob = false;
    bool singleThread = false;
};

// "dx_3_0" compiles to the profiles "vs_3_0" and "ps_3_0", which are also the client's directory names.
//
// onRequest: only for the sources that ask for it (#pragma blis require). The client has most of its shaders for
// Shader Model 2 too, but the only ones restored here are those its Shader Model 3 path uses.
struct ShaderModel {
    const char* name;
    const char* vertexTarget;
    const char* pixelTarget;
    bool onRequest;
};

static const ShaderModel s_shaderModels[] = {
    { "dx_3_0", "vs_3_0", "ps_3_0", false },
    { "dx_2_0", "vs_2_0", "ps_2_0", true },
};

static CmdLine s_cmdLine;
static Compiler* s_compiler;
static std::mutex s_outputMutex;
static std::atomic<uint32_t> s_errors;

static void Error(const std::string& filename, const std::string& message) {
    std::lock_guard<std::mutex> lock(s_outputMutex);
    fprintf(stderr, "%s : error : %s\n", filename.c_str(), message.c_str());
    s_errors++;
}

static void Usage() {
    printf(
        "Usage:\n"
        "blis sourcefile [options]\n"
        "  sourcefile : an .hlsl file, a directory of them, or a wildcard\n"
        "  -r : recurse subdirectories\n"
        "  -l : generate listing (.asm) file for each target\n"
        "  -s : skip validation (debugging only)\n"
        "  -o : <path> write output files to specified directory\n"
        "  -d : keep debug information\n"
        "  -p : generate preprocessor (.i) file for each target\n"
        "  -x : generate standalone binary files for each permute for each target\n"
        "  -st : single threaded execution\n"
        "  -c : <name> compiler to use\n"
        "  -t : <name> target to compile\n"
        "\n"
        "Compilers:\n");

    for (Compiler* compiler : GetCompilers()) {
        printf("  %s\n", compiler->m_name);
    }

    printf("\nShader Models:\n  all\n");

    for (const ShaderModel& model : s_shaderModels) {
        printf("  %s\n", model.name);
    }
}

static bool ProcessCmdLine(int argc, char** argv) {
    for (int i = 1; i < argc; i++) {
        const std::string argument = argv[i];

        if (argument == "-r") {
            s_cmdLine.recurse = true;
        } else if (argument == "-l") {
            s_cmdLine.listing = true;
        } else if (argument == "-s") {
            s_cmdLine.skipValidation = true;
        } else if (argument == "-d") {
            s_cmdLine.debug = true;
        } else if (argument == "-p") {
            s_cmdLine.preprocess = true;
        } else if (argument == "-x") {
            s_cmdLine.writeBlob = true;
        } else if (argument == "-st") {
            s_cmdLine.singleThread = true;
        } else if (argument == "-o" || argument == "-c" || argument == "-t") {
            if (++i == argc) {
                fprintf(stderr, "%s needs a value\n", argument.c_str());
                return false;
            }

            (argument == "-o" ? s_cmdLine.outputDir : argument == "-c" ? s_cmdLine.compiler : s_cmdLine.shaderModel) = argv[i];
        } else if (argument[0] == '-') {
            fprintf(stderr, "Unrecognized option: %s\n", argument.c_str());
            return false;
        } else if (s_cmdLine.source.empty()) {
            s_cmdLine.source = argument;
        } else {
            fprintf(stderr, "Only one source: %s\n", argument.c_str());
            return false;
        }
    }

    return !s_cmdLine.source.empty();
}

static bool MatchWildcard(const char* pattern, const char* text) {
    if (*pattern == '*') {
        return MatchWildcard(pattern + 1, text) || (*text && MatchWildcard(pattern, text + 1));
    }

    if (!*pattern || !*text) {
        return !*pattern && !*text;
    }

    return (*pattern == '?' || tolower(static_cast<unsigned char>(*pattern)) == tolower(static_cast<unsigned char>(*text))) && MatchWildcard(pattern + 1, text + 1);
}

static bool FindSources(std::vector<std::string>* sources) {
    const fs::path source = s_cmdLine.source;
    std::error_code error;

    if (fs::is_regular_file(source, error)) {
        sources->push_back(source.string());
        return true;
    }

    const bool directory = fs::is_directory(source, error);
    const fs::path root = directory ? source : source.has_parent_path() ? source.parent_path() : fs::path(".");
    const std::string pattern = directory ? "*.hlsl" : source.filename().string();

    fs::recursive_directory_iterator iterator(root, error);

    if (error) {
        return false;
    }

    for (const fs::recursive_directory_iterator end; iterator != end; iterator.increment(error)) {
        if (iterator->is_directory() && !s_cmdLine.recurse) {
            iterator.disable_recursion_pending();
        } else if (iterator->is_regular_file() && MatchWildcard(pattern.c_str(), iterator->path().filename().string().c_str())) {
            sources->push_back(iterator->path().string());
        }
    }

    std::sort(sources->begin(), sources->end());
    return !error && !sources->empty();
}

// Runs jobs 0 to count - 1. Half the processors, so that a build leaves the machine usable.
template <typename T>
static void ThreadJobs(uint32_t count, const T& job) {
    const uint32_t processors = std::max(1u, std::thread::hardware_concurrency() / 2);
    const uint32_t threadCount = s_cmdLine.singleThread ? 1 : std::min(count, processors);
    std::atomic<uint32_t> next(0);
    std::vector<std::thread> threads;

    const auto run = [&]() {
        for (uint32_t i; (i = next++) < count;) {
            job(i);
        }
    };

    for (uint32_t i = 1; i < threadCount; i++) {
        threads.emplace_back(run);
    }

    run();

    for (std::thread& thread : threads) {
        thread.join();
    }
}

static std::string DescribePermutation(const Shader& shader, uint32_t permutation) {
    std::string text = "permute " + std::to_string(permutation);

    for (size_t i = 0; i < shader.permutes.size(); i++) {
        text += (i ? " " : " (") + shader.permutes[i].name + "=" + shader.GetDefineValue(permutation, i);
    }

    return text + (shader.permutes.empty() ? "" : ")");
}

static bool WriteFile(const fs::path& path, const void* data, size_t size) {
    FILE* file = fopen(path.string().c_str(), "wb");

    if (!file) {
        return false;
    }

    const bool ok = fwrite(data, 1, size, file) == size;
    return fclose(file) == 0 && ok;
}

// One source for one target, its permutations spread over the jobs of CompileSources.
struct Output {
    Shader shader;
    const ShaderModel* model = nullptr;
    const std::string* code = nullptr;
    std::string target;
    std::vector<std::string> preprocessed;
    std::vector<std::string> listings;
    std::atomic<bool> failed { false };
};

static void CompileCode(Output* output, uint32_t permutation) {
    const Shader& shader = output->shader;
    const Macros macros = shader.CreatePreprocessorMacros(output->model->name, permutation);
    std::string message;

    // War3's blis compiles this text; here it is for reading only, as Microsoft's preprocessor loses the line numbers.
    if (s_cmdLine.preprocess && !s_compiler->Preprocess(shader.srcFilename, *output->code, macros, false, &output->preprocessed[permutation], &message)) {
        output->failed = true;
        Error(shader.srcFilename, "Failed to do phase 2 preprocess, " + DescribePermutation(shader, permutation) + "\n" + message);
        return;
    }

    Binary& binary = output->shader.binaries[permutation];
    std::string warnings;

    if (!s_compiler->Compile(shader.srcFilename, *output->code, macros, shader.entryPointName, output->target, s_cmdLine.debug, s_cmdLine.skipValidation, &binary.code, &warnings, &message)) {
        output->failed = true;
        Error(shader.srcFilename, output->target + ", " + DescribePermutation(shader, permutation) + "\n" + message);
        return;
    }

    // Every permutation tends to say the same: once is enough.
    if (!warnings.empty() && permutation == 0) {
        std::lock_guard<std::mutex> lock(s_outputMutex);
        fprintf(stderr, "%s", warnings.c_str());
    }

    if (!BlsReflect(&binary, &message)) {
        output->failed = true;
        Error(shader.srcFilename, output->target + ", " + DescribePermutation(shader, permutation) + ": " + message);
        return;
    }

    if (!s_cmdLine.debug) {
        BlsStripComments(&binary.code);
    }

    if (s_cmdLine.listing) {
        s_compiler->Disassemble(binary.code, &output->listings[permutation]);
    }
}

static void Save(const Output& output) {
    const Shader& shader = output.shader;
    const fs::path directory = fs::path(s_cmdLine.outputDir) / output.target;
    std::error_code directoryError;
    fs::create_directories(directory, directoryError);

    if (directoryError) {
        Error(shader.srcFilename, "Failed to create " + directory.string());
        return;
    }

    const std::string base = (directory / shader.name).string();
    std::string message;

    if (!BlsSave(base + ".bls", shader.binaries, &message)) {
        Error(shader.srcFilename, message);
        return;
    }

    std::string listing;
    std::string preprocessed;

    for (uint32_t i = 0; i < shader.binaries.size(); i++) {
        const std::string title = "// " + DescribePermutation(shader, i) + "\n";

        if (s_cmdLine.listing) {
            listing += title + output.listings[i] + "\n";
        }

        if (s_cmdLine.preprocess) {
            preprocessed += title + output.preprocessed[i] + "\n";
        }

        const std::vector<uint8_t>& code = shader.binaries[i].code;

        if (s_cmdLine.writeBlob && !WriteFile(base + "_permute" + std::to_string(i) + ".cso", code.data(), code.size())) {
            Error(shader.srcFilename, "Error saving " + base + "_permute" + std::to_string(i) + ".cso");
        }
    }

    if (s_cmdLine.listing && !WriteFile(base + ".asm", listing.data(), listing.size())) {
        Error(shader.srcFilename, "Error saving " + base + ".asm");
    }

    if (s_cmdLine.preprocess && !WriteFile(base + ".i", preprocessed.data(), preprocessed.size())) {
        Error(shader.srcFilename, "Error saving " + base + ".i");
    }
}

// Reads a source and its pragmas, and adds one output per target.
static void DoFile(const std::string& filename, const std::vector<const ShaderModel*>& models, std::vector<std::unique_ptr<std::string>>* codes, std::vector<std::unique_ptr<Output>>* outputs) {
    std::unique_ptr<std::string> code(new std::string);

    if (!ReadTextFile(filename, code.get())) {
        Error(filename, "Failed to read file");
        return;
    }

    for (const ShaderModel* model : models) {
        // Phase 1 only collects the pragmas: the stage is not known yet, and vertex is what blis assumes.
        const Macros macros = { { std::string("SHADER_MODEL_") + model->name, "1" }, { "STAGE_vertex", "1" } };
        std::string preprocessed;
        std::string message;
        Shader shader;
        shader.srcFilename = filename;
        shader.name = fs::path(filename).stem().string();

        if (!s_compiler->Preprocess(filename, *code, macros, true, &preprocessed, &message) || !shader.ParsePragmas(preprocessed, &message)) {
            Error(filename, message);
            return;
        }

        if (!shader.HasTarget(model->name, model->onRequest)) {
            continue;
        }

        std::unique_ptr<Output> output(new Output);
        const uint32_t count = shader.PermutationCount();
        shader.binaries.resize(count);
        output->shader = shader;
        output->model = model;
        output->code = code.get();
        output->target = shader.stage == SHADERSTAGE_VERTEX ? model->vertexTarget : model->pixelTarget;
        output->preprocessed.resize(s_cmdLine.preprocess ? count : 0);
        output->listings.resize(s_cmdLine.listing ? count : 0);
        outputs->push_back(std::move(output));
    }

    codes->push_back(std::move(code));
}

static bool CompileSources(const std::vector<std::string>& sources, const std::vector<const ShaderModel*>& models) {
    std::vector<std::unique_ptr<std::string>> codes;
    std::vector<std::unique_ptr<Output>> outputs;

    for (const std::string& source : sources) {
        DoFile(source, models, &codes, &outputs);
    }

    std::vector<std::pair<Output*, uint32_t>> jobs;

    for (const std::unique_ptr<Output>& output : outputs) {
        for (uint32_t i = 0; i < output->shader.binaries.size(); i++) {
            jobs.emplace_back(output.get(), i);
        }
    }

    ThreadJobs(static_cast<uint32_t>(jobs.size()), [&](uint32_t i) {
        CompileCode(jobs[i].first, jobs[i].second);
    });

    uint32_t saved = 0;

    for (const std::unique_ptr<Output>& output : outputs) {
        if (!output->failed) {
            Save(*output);
            saved++;
        }
    }

    if (s_errors) {
        fprintf(stderr, "%u error(s)\n", s_errors.load());
        return false;
    }

    printf("%u shaders, %u permutations (%s)\n", saved, static_cast<uint32_t>(jobs.size()), s_compiler->m_name);
    return true;
}

static bool SelectCompiler() {
    if (!s_cmdLine.compiler.empty()) {
        for (Compiler* compiler : GetCompilers()) {
            if (_stricmp(compiler->m_name, s_cmdLine.compiler.c_str()) == 0) {
                std::string error;

                if (!compiler->Initialize(&error)) {
                    fprintf(stderr, "%s\n", error.c_str());
                    return false;
                }

                s_compiler = compiler;
                return true;
            }
        }

        fprintf(stderr, "Unrecognized compiler: %s\n", s_cmdLine.compiler.c_str());
        return false;
    }

    // The shaders work with any of them, so a missing one is not an error, but the code is then not the client's.
    for (Compiler* compiler : GetCompilers()) {
        std::string error;

        if (compiler->Initialize(&error)) {
            s_compiler = compiler;
            return true;
        }

        fprintf(stderr, "warning : %s\n", error.c_str());
    }

    return false;
}

int main(int argc, char** argv) {
    if (!ProcessCmdLine(argc, argv)) {
        Usage();
        return 1;
    }

    std::vector<const ShaderModel*> models;

    for (const ShaderModel& model : s_shaderModels) {
        if (s_cmdLine.shaderModel == "all" || s_cmdLine.shaderModel == model.name) {
            models.push_back(&model);
        }
    }

    if (models.empty()) {
        fprintf(stderr, "Unrecognized target: %s\n", s_cmdLine.shaderModel.c_str());
        return 1;
    }

    std::vector<std::string> sources;

    if (!FindSources(&sources)) {
        fprintf(stderr, "No source: %s\n", s_cmdLine.source.c_str());
        return 1;
    }

    return SelectCompiler() && CompileSources(sources, models) ? 0 : 1;
}
