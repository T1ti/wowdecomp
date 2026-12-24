#include "Commands.h"

int GetHash(int argc, char** argv) {
    Key key;
    ByteArray data;
    ByteArray hash;
    std::string name;
    bool hasName;

    if (!LoadKey(argv[2], key) || !GetName(argc, argv, name, hasName)) {
        return 1;
    }

    if (!ReadWholeFile(argv[1], data)) {
        return Fail("could not read", argv[1]);
    }

    // All of it: SignAppend does not take off a signature the file has.
    if (key.GetUnsignedSize(data.data(), data.size()) != data.size()) {
        return Fail("already signed:", argv[1]);
    }

    key.GetHash(data.data(), data.size(), hasName ? name.c_str() : nullptr, hash);
    PrintHex(hash);
    return 0;
}
