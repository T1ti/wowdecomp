#include "Commands.h"

int MakePublic(int argc, char** argv) {
    Key key;

    if (!LoadKey(argv[1], key)) {
        return 1;
    }

    return key.SavePublic(argv[2]) ? 0 : Fail("could not write", argv[2]);
}
