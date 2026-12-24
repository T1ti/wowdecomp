#include <cstdio>
#include "Commands.h"

void AppendBytes(std::string& source, const ByteArray& bytes, const char* lineEnd) {
    char value[8];

    for (size_t i = 0; i < bytes.size(); i++) {
        if (i % 16 == 0) {
            source += lineEnd;
            source += "    ";
        } else {
            source += " ";
        }

        snprintf(value, sizeof(value), "0x%02X,", bytes[i]);
        source += value;
    }

    source += lineEnd;
}

int Export(int argc, char** argv) {
    Key key;

    if (!LoadKey(argv[1], key)) {
        return 1;
    }

    std::string source = "const uint8_t s_modulus[] = {";
    AppendBytes(source, key.m_modulus, "\n");
    source += "};\n\nconst uint8_t s_exponent[] = {";
    AppendBytes(source, key.m_pubExponent, "\n");
    source += "};\n";
    return WriteWholeFile(argv[2], source.data(), source.size()) ? 0 : Fail("could not write", argv[2]);
}
