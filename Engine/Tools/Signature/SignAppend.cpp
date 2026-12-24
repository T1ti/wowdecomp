#include <cstdio>
#include "Commands.h"

int SignAppend(int argc, char** argv) {
    ByteArray signature;

    if (!ParseHex(argv[1], signature)) {
        return 1;
    }

    FILE* file = _wfopen(std::filesystem::path(argv[2]).c_str(), L"r+b");

    if (!file) {
        return Fail("could not open", argv[2]);
    }

    bool success = !fseek(file, 0, SEEK_END) && fwrite("NGIS", 1, 4, file) == 4 && fwrite(signature.data(), 1, signature.size(), file) == signature.size();
    success = !fclose(file) && success;
    return success ? 0 : Fail("could not write", argv[2]);
}
