#include "shader.h"

#include <algorithm>
#include <cctype>
#include <sstream>

static const char PRAGMA_MARKER[] = "__pragma_blis__";

// What follows "#pragma blis" on a line, without a // comment; false if the line is something else.
static bool PragmaText(const std::string& line, std::string* text) {
    std::istringstream stream(line);
    std::string word;

    if (!(stream >> word)) {
        return false;
    }

    if (word == "#") {
        stream >> word;
        word.insert(0, "#");
    }

    if (word != "#pragma" || !(stream >> word) || word != "blis") {
        return false;
    }

    std::getline(stream, *text);
    text->resize(std::min(text->size(), text->find("//")));

    while (!text->empty() && isspace(static_cast<unsigned char>(text->back()))) {
        text->pop_back();
    }

    return true;
}

std::string PreparePragmas(const std::string& code, bool keep) {
    std::istringstream stream(code);
    std::string prepared;
    std::string line;
    std::string text;

    while (std::getline(stream, line)) {
        if (!PragmaText(line, &text)) {
            prepared += line;
        } else if (keep) {
            // The quotes of "foo" are optional, and there would be quotes in quotes.
            text.erase(std::remove(text.begin(), text.end(), '"'), text.end());
            prepared += std::string(PRAGMA_MARKER) + " \"" + text + "\"";
        }

        prepared += '\n';
    }

    return prepared;
}

static bool IsNumber(const std::string& text) {
    return !text.empty() && text.find_first_not_of("0123456789") == std::string::npos;
}

bool Shader::ParsePragmas(const std::string& preprocessed, std::string* error) {
    size_t position = 0;

    while ((position = preprocessed.find(PRAGMA_MARKER, position)) != std::string::npos) {
        const size_t begin = preprocessed.find('"', position);
        const size_t end = begin == std::string::npos ? begin : preprocessed.find('"', begin + 1);

        if (end == std::string::npos) {
            break;
        }

        std::istringstream stream(preprocessed.substr(begin + 1, end - begin - 1));
        std::vector<std::string> arguments = { "blis" };
        std::string word;
        position = end + 1;

        while (stream >> word) {
            arguments.push_back(word);
        }

        const std::string pragma = arguments.size() > 1 ? arguments[1] : "";

        if (pragma == "name") {
            if (arguments.size() != 3) {
                *error = "name must be: '#pragma blis name foo' or '#pragma blis name \"foo\"'";
                return false;
            }

            this->name = arguments[2];
        } else if (pragma == "entrypoint") {
            if (arguments.size() != 3) {
                *error = "entrypoint must be: '#pragma blis entrypoint foo' or '#pragma blis entrypoint \"foo\"'";
                return false;
            }

            this->entryPointName = arguments[2];
        } else if (pragma == "stage") {
            if (arguments.size() != 3) {
                *error = "stage must be: '#pragma blis stage [pixel|vertex]'";
                return false;
            }

            if (this->stage != SHADERSTAGE_NONE) {
                *error = "stage pragma can only appear once";
                return false;
            }

            if (arguments[2] == "vertex") {
                this->stage = SHADERSTAGE_VERTEX;
            } else if (arguments[2] == "pixel") {
                this->stage = SHADERSTAGE_PIXEL;
            } else {
                *error = "Unrecognized shader stage: " + arguments[2];
                return false;
            }
        } else if (pragma == "permute") {
            Permute permute;

            for (size_t i = 2; i < arguments.size(); i++) {
                if (i == 2) {
                    permute.name = arguments[i];
                } else if (IsNumber(arguments[i])) {
                    permute.values.push_back(arguments[i]);
                } else {
                    permute.values.clear();
                    break;
                }
            }

            if (permute.values.empty()) {
                *error = "permute must be: '#pragma blis permute foo <a list of numbers>'";
                return false;
            }

            this->permutes.push_back(permute);
        } else if (pragma == "require" || pragma == "disable") {
            std::vector<std::string>& targets = pragma == "require" ? this->require : this->disable;
            targets.insert(targets.end(), arguments.begin() + 2, arguments.end());
        } else {
            *error = "Unrecognized pragma: " + pragma;
            return false;
        }
    }

    if (this->stage == SHADERSTAGE_NONE) {
        *error = "Code without any shader specification";
        return false;
    }

    return true;
}

bool Shader::HasTarget(const std::string& shaderModel, bool onRequest) const {
    for (const std::string& target : this->disable) {
        if (target == shaderModel) {
            return false;
        }
    }

    for (const std::string& target : this->require) {
        if (target == shaderModel) {
            return true;
        }
    }

    return this->require.empty() && !onRequest;
}

uint32_t Shader::PermutationCount() const {
    size_t count = 1;

    for (const Permute& permute : this->permutes) {
        count *= permute.values.size();
    }

    return static_cast<uint32_t>(count);
}

// The last permute pragma varies fastest.
const std::string& Shader::GetDefineValue(uint32_t permutation, size_t permute) const {
    for (size_t i = this->permutes.size() - 1; i > permute; i--) {
        permutation /= static_cast<uint32_t>(this->permutes[i].values.size());
    }

    const std::vector<std::string>& values = this->permutes[permute].values;
    return values[permutation % values.size()];
}

const char* Shader::StageName() const {
    return this->stage == SHADERSTAGE_VERTEX ? "vertex" : "pixel";
}

Macros Shader::CreatePreprocessorMacros(const std::string& shaderModel, uint32_t permutation) const {
    Macros macros;

    for (size_t i = 0; i < this->permutes.size(); i++) {
        macros.emplace_back(this->permutes[i].name, this->GetDefineValue(permutation, i));
    }

    macros.emplace_back("SHADER_MODEL_" + shaderModel, "1");
    macros.emplace_back(std::string("STAGE_") + this->StageName(), "1");
    macros.emplace_back("__shader__", "1");
    return macros;
}
