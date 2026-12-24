#include "Commands.h"

int EncryptRSA(int argc, char** argv) {
    Key key;
    ByteArray data;

    if (!LoadKey(argv[2], key) || !ParseHex(argv[1], data)) {
        return 1;
    }

    if (!key.EncryptRSA(data)) {
        return Fail("the data is not of the key's size, or this is a public key:", argv[2]);
    }

    PrintHex(data);
    return 0;
}
