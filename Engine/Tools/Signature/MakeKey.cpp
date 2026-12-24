#include <cstdlib>
#include "Commands.h"

int MakeKey(int argc, char** argv) {
    Key key;

    if (std::filesystem::exists(argv[2])) {
        return Fail("there is already a key:", argv[2]);
    }

    if (!key.Make(static_cast<uint32_t>(strtoul(argv[1], nullptr, 10)))) {
        return Fail("could not make a key of this length:", argv[1]);
    }

    return key.Save(argv[2]) ? 0 : Fail("could not write", argv[2]);
}
