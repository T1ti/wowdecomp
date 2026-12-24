#include "Commands.h"

int Sign(int argc, char** argv) {
    Key key;
    std::string name;
    bool hasName;

    if (!LoadKey(argv[2], key) || !GetName(argc, argv, name, hasName)) {
        return 1;
    }

    return key.SignFile(argv[1], hasName ? name.c_str() : nullptr) ? 0 : Fail("could not sign", argv[1]);
}
