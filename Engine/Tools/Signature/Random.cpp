#include <cstdio>
#include <cstdlib>
#include <windows.h>
#include <wincrypt.h>
#include "Commands.h"

int Random(int argc, char** argv) {
    ByteArray data(strtoul(argv[1], nullptr, 10) / 8);
    HCRYPTPROV provider;

    if (!CryptAcquireContextW(&provider, nullptr, nullptr, PROV_RSA_FULL, CRYPT_VERIFYCONTEXT)) {
        printf("Could not acquire context [%u]\n", GetLastError());
        return 1;
    }

    BOOL success = CryptGenRandom(provider, static_cast<DWORD>(data.size()), data.data());
    CryptReleaseContext(provider, 0);

    if (!success) {
        return 1;
    }

    PrintHex(data);
    return 0;
}
