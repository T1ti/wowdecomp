#include <cstdio>
#include "Commands.h"

int Verify(int argc, char** argv) {
    Key key;
    ByteArray data;
    std::string name;
    bool hasName;

    if (!LoadKey(argv[2], key) || !GetName(argc, argv, name, hasName)) {
        return 1;
    }

    if (!ReadWholeFile(argv[1], data)) {
        return Fail("could not read", argv[1]);
    }

    bool valid = key.Verify(data.data(), data.size(), hasName ? name.c_str() : nullptr);
    printf("%s: %s\n", argv[1], valid ? "valid" : "NOT VALID");
    return valid ? 0 : 1;
}
