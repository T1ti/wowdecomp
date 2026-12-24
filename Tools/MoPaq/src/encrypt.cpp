#include "encrypt.h"

static uint32_t s_hashsource[5][256];

void InitializeHashSource() {
    if (s_hashsource[0][0]) {
        return;
    }

    uint32_t seed = 0x100001;

    for (uint32_t ch = 0; ch < 256; ch++) {
        for (uint32_t type = 0; type < 5; type++) {
            seed = (125 * seed + 3) % 0x2AAAAB;
            uint32_t high = (seed & 0xFFFF) << 16;
            seed = (125 * seed + 3) % 0x2AAAAB;
            s_hashsource[type][ch] = high | (seed & 0xFFFF);
        }
    }
}

// Types 0 to 2 are for the hash table (the place, and the two checks), 3 for the keys.
uint32_t Hash(const char* str, uint32_t type) {
    uint32_t result = 0x7FED7FED;
    uint32_t adjust = 0xEEEEEEEE;

    for (; *str; str++) {
        uint32_t ch = static_cast<uint8_t>(*str);

        if (ch >= 'a' && ch <= 'z') {
            ch -= 'a' - 'A';
        } else if (ch == '/') {
            ch = '\\';
        }

        result = s_hashsource[type][ch] ^ (result + adjust);
        adjust = ch + result + adjust + (adjust << 5) + 3;
    }

    return result;
}

void Encrypt(void* data, uint32_t bytes, uint32_t key) {
    uint32_t* value = static_cast<uint32_t*>(data);
    uint32_t adjust = 0xEEEEEEEE;

    for (bytes >>= 2; bytes; bytes--) {
        uint32_t original = *value;
        adjust += s_hashsource[4][key & 0xFF];
        *value++ = original ^ (adjust + key);
        adjust = original + adjust + (adjust << 5) + 3;
        key = (key >> 11) | ((~key << 21) + 0x11111111);
    }
}

void Decrypt(void* data, uint32_t bytes, uint32_t key) {
    uint32_t* value = static_cast<uint32_t*>(data);
    uint32_t adjust = 0xEEEEEEEE;

    for (bytes >>= 2; bytes; bytes--) {
        adjust += s_hashsource[4][key & 0xFF];
        *value ^= adjust + key;
        adjust = *value++ + adjust + (adjust << 5) + 3;
        key = (key >> 11) | ((~key << 21) + 0x11111111);
    }
}
