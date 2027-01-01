#include <cstddef>
#include <cstdint>
#include "Engine/Source/Storm/H/storm.h"

#define UNI_REPLACEMENT_CHAR 0xFFFD
#define UNI_MAX_BMP 0xFFFF
#define UNI_MAX_UTF16 0x10FFFF
#define UNI_SUR_HIGH_START 0xD800
#define UNI_SUR_LOW_START 0xDC00
#define UNI_SUR_MASK 0x3FF
#define UNI_HALF_SHIFT 10
#define UNI_HALF_BASE 0x10000

// The bytes of UTF-8 after the first: 10xxxxxx (names inferred, as below)
#define UTF8_TRAIL_BITS 6
#define UTF8_TRAIL_DATA 0x3F
#define UTF8_TRAIL_MASK 0xC0
#define UTF8_TRAIL_MARK 0x80

// The first character that needs more than so many bytes
#define UTF8_LIMIT_1 0x80
#define UTF8_LIMIT_2 0x800
#define UTF8_LIMIT_3 0x10000

// STATIC: 0x00A3A240
static const uint32_t offsetsFromUTF8[6] = { 0x00000000, 0x00003080, 0x000E2080, 0x03C82080, 0xFA082080, 0x82082080 };

// STATIC: 0x00A3A258
static const uint8_t trailingBytesForUTF8[256] = {
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
    2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 3, 3, 3, 3, 3, 3, 3, 3, 4, 4, 4, 4, 5, 5, 5, 5
};

// STATIC: 0x00A3A358
static const uint32_t firstByteMark[7] = { 0x00, 0x00, 0xC0, 0xE0, 0xF0, 0xF8, 0xFC };

// VERIFY: 30a8cb8f manual
// OFFSET: 0x00775BD0
int32_t STORMAPI SUniConvertUTF16to8(char* dst, uint32_t dstmaxchars, const uint16_t* src, uint32_t srcmaxchars, uint32_t* dstchars, uint32_t* srcchars) {
    char* dstStart = dst;
    const uint16_t* srcStart = src;
    const uint16_t* srcEnd = srcmaxchars == STORM_MAX_STR ? reinterpret_cast<const uint16_t*>(-1) : src + srcmaxchars;
    char* dstEnd = dst + dstmaxchars;
    int32_t result;

    for (;;) {
        if (src >= srcEnd) {
            result = -1;
            break;
        }

        uint32_t ch = *src;
        uint32_t srcUnits = 1;

        if (ch - UNI_SUR_HIGH_START <= UNI_SUR_MASK) {
            if (src + 1 >= srcEnd) {
                result = -1;
                break;
            }

            uint32_t ch2 = src[1];

            if (ch2 - UNI_SUR_LOW_START <= UNI_SUR_MASK) {
                ch = ((ch - UNI_SUR_HIGH_START) << UNI_HALF_SHIFT) + (ch2 - UNI_SUR_LOW_START) + UNI_HALF_BASE;
                srcUnits = 2;
            }
        }

        uint32_t bytesToWrite;

        if (ch < UTF8_LIMIT_1) {
            bytesToWrite = 1;

            if (!ch) {
                if (dst < dstEnd) {
                    *dst++ = 0;
                    result = 0;
                } else {
                    result = bytesToWrite;
                }

                break;
            }
        } else if (ch < UTF8_LIMIT_2) {
            bytesToWrite = 2;
        } else if (ch < UTF8_LIMIT_3) {
            bytesToWrite = 3;
        } else if (ch < 0x200000) {
            bytesToWrite = 4;
        } else if (ch < 0x4000000) {
            bytesToWrite = 5;
        } else if (ch <= 0x7FFFFFFF) {
            bytesToWrite = 6;
        } else {
            bytesToWrite = 2;
            ch = UNI_REPLACEMENT_CHAR;
        }

        if (dst + bytesToWrite > dstEnd) {
            result = bytesToWrite;
            break;
        }

        dst += bytesToWrite;

        switch (bytesToWrite) {
            case 6:
                *--dst = static_cast<char>((ch & UTF8_TRAIL_DATA) | UTF8_TRAIL_MARK);
                ch >>= UTF8_TRAIL_BITS;
            case 5:
                *--dst = static_cast<char>((ch & UTF8_TRAIL_DATA) | UTF8_TRAIL_MARK);
                ch >>= UTF8_TRAIL_BITS;
            case 4:
                *--dst = static_cast<char>((ch & UTF8_TRAIL_DATA) | UTF8_TRAIL_MARK);
                ch >>= UTF8_TRAIL_BITS;
            case 3:
                *--dst = static_cast<char>((ch & UTF8_TRAIL_DATA) | UTF8_TRAIL_MARK);
                ch >>= UTF8_TRAIL_BITS;
            case 2:
                *--dst = static_cast<char>((ch & UTF8_TRAIL_DATA) | UTF8_TRAIL_MARK);
                ch >>= UTF8_TRAIL_BITS;
            case 1:
                *--dst = static_cast<char>(ch | firstByteMark[bytesToWrite]);
        }

        dst += bytesToWrite;
        src += srcUnits;
    }

    if (srcchars) {
        STORM_ASSERT((src) >= (srcStart));
        STORM_ASSERT((static_cast<ptrdiff_t>(src - srcStart)) <= 0x7FFFFFF); // 12213: "((ptrdiff_t)((src)-(srcStart))) <= 0x7FFFFFF"
        *srcchars = static_cast<uint32_t>(src - srcStart);
    }

    if (dstchars) {
        STORM_ASSERT((dst) >= (dstStart));
        STORM_ASSERT((static_cast<ptrdiff_t>(dst - dstStart)) <= 0x7FFFFFF); // 12213: "((ptrdiff_t)((dst)-(dstStart))) <= 0x7FFFFFF"
        *dstchars = static_cast<uint32_t>(dst - dstStart);
    }

    return result;
}

// VERIFY: 24f1c391 manual
// OFFSET: 0x00775D90
int32_t STORMAPI SUniConvertUTF8to16Len(const char* srcStart, uint32_t srcmaxchars, uint32_t* srcchars) {
    if (!srcmaxchars || !srcStart) {
        if (srcchars) {
            *srcchars = 0;
        }

        return -1;
    }

    const char* src = srcStart;
    const char* srcEnd = srcmaxchars == STORM_MAX_STR ? reinterpret_cast<const char*>(-1) : src + srcmaxchars;
    int32_t result = 0;

    for (;;) {
        if (src >= srcEnd) {
            result = -1;
            break;
        }

        uint32_t extraBytesToRead = trailingBytesForUTF8[static_cast<uint8_t>(*src)];

        if (src + extraBytesToRead >= srcEnd) {
            result = -1 - static_cast<int32_t>(extraBytesToRead);
            break;
        }

        uint32_t ch = 0;

        switch (extraBytesToRead) {
            case 5:
                ch += *src++;
                ch <<= UTF8_TRAIL_BITS;
            case 4:
                ch += *src++;
                ch <<= UTF8_TRAIL_BITS;
            case 3:
                ch += *src++;
                ch <<= UTF8_TRAIL_BITS;
            case 2:
                ch += *src++;
                ch <<= UTF8_TRAIL_BITS;
            case 1:
                ch += *src++;
                ch <<= UTF8_TRAIL_BITS;
            case 0:
                ch += *src++;
        }

        ch -= offsetsFromUTF8[extraBytesToRead];

        if (ch > UNI_MAX_BMP) {
            if (ch <= UNI_MAX_UTF16) {
                result += 2;
            } else {
                result++;
            }
        } else {
            result++;

            if (!ch) {
                break;
            }
        }
    }

    if (srcchars) {
        STORM_ASSERT((src) >= (srcStart));
        STORM_ASSERT((static_cast<ptrdiff_t>(src - srcStart)) <= 0x7FFFFFF); // 12213: "((ptrdiff_t)((src)-(srcStart))) <= 0x7FFFFFF"
        *srcchars = static_cast<uint32_t>(src - srcStart);
    }

    return result;
}

// VERIFY: 125cc92d manual
// OFFSET: 0x00775EB0
int32_t STORMAPI SUniConvertUTF8to16(uint16_t* dst, uint32_t dstmaxchars, const char* srcIn, uint32_t srcmaxchars, uint32_t* dstchars, uint32_t* srcchars) {
    if (!srcIn || !srcmaxchars) {
        return -1;
    }

    uint16_t* dstStart = dst;
    const auto* srcStart = reinterpret_cast<const uint8_t*>(srcIn);
    const uint8_t* src = srcStart;
    const uint8_t* srcEnd = srcmaxchars == STORM_MAX_STR ? reinterpret_cast<const uint8_t*>(-1) : src + srcmaxchars;
    uint16_t* dstEnd = dst + dstmaxchars;
    int32_t result;

    for (;;) {
        if (src >= srcEnd) {
            result = -1;
            break;
        }

        uint32_t extraBytesToRead = trailingBytesForUTF8[*src];

        if (src + extraBytesToRead >= srcEnd) {
            result = -1 - static_cast<int32_t>(extraBytesToRead);
            break;
        }

        const uint8_t* next = src;
        uint32_t ch = 0;

        switch (extraBytesToRead) {
            case 5:
                ch += *next++;
                ch <<= UTF8_TRAIL_BITS;
            case 4:
                ch += *next++;
                ch <<= UTF8_TRAIL_BITS;
            case 3:
                ch += *next++;
                ch <<= UTF8_TRAIL_BITS;
            case 2:
                ch += *next++;
                ch <<= UTF8_TRAIL_BITS;
            case 1:
                ch += *next++;
                ch <<= UTF8_TRAIL_BITS;
            case 0:
                ch += *next++;
        }

        ch -= offsetsFromUTF8[extraBytesToRead];

        if (dst >= dstEnd) {
            result = 1;
            break;
        }

        if (ch > UNI_MAX_BMP) {
            if (ch <= UNI_MAX_UTF16) {
                if (dst + 1 >= dstEnd) {
                    result = 1;
                    break;
                }

                ch -= UNI_HALF_BASE;
                *dst++ = static_cast<uint16_t>((ch >> UNI_HALF_SHIFT) + UNI_SUR_HIGH_START);
                *dst++ = static_cast<uint16_t>((ch & UNI_SUR_MASK) + UNI_SUR_LOW_START);
            } else {
                *dst++ = UNI_REPLACEMENT_CHAR;
            }
        } else {
            *dst++ = static_cast<uint16_t>(ch);

            if (!ch) {
                result = 0;
                break;
            }
        }

        src = next;
    }

    if (srcchars) {
        STORM_ASSERT((src) >= (srcStart));
        STORM_ASSERT((static_cast<ptrdiff_t>(src - srcStart)) <= 0x7FFFFFF); // 12213: "((ptrdiff_t)((src)-(srcStart))) <= 0x7FFFFFF"
        *srcchars = static_cast<uint32_t>(src - srcStart);
    }

    if (dstchars) {
        STORM_ASSERT((dst) >= (dstStart));
        STORM_ASSERT((static_cast<ptrdiff_t>(dst - dstStart)) <= 0x7FFFFFF); // 12213: "((ptrdiff_t)((dst)-(dstStart))) <= 0x7FFFFFF"
        *dstchars = static_cast<uint32_t>(dst - dstStart);
    }

    return result;
}

#if defined(WOWDECOMP_TOOL_FEATURES)
// From 0.5.3 (0x00643790-0x00644130). The tables are the Windows, DOS and Mac code pages: 0x0080E6E0, 0x0080EAE0, 0x0080E8E0.
static const uint32_t CODEPAGE_CHARS = 256;

static const uint16_t CP1252[CODEPAGE_CHARS] = {
    0x0000, 0x0001, 0x0002, 0x0003, 0x0004, 0x0005, 0x0006, 0x0007, 0x0008, 0x0009, 0x000A, 0x000B, 0x000C, 0x000D, 0x000E, 0x000F,
    0x0010, 0x0011, 0x0012, 0x0013, 0x0014, 0x0015, 0x0016, 0x0017, 0x0018, 0x0019, 0x001A, 0x001B, 0x001C, 0x001D, 0x001E, 0x001F,
    0x0020, 0x0021, 0x0022, 0x0023, 0x0024, 0x0025, 0x0026, 0x0027, 0x0028, 0x0029, 0x002A, 0x002B, 0x002C, 0x002D, 0x002E, 0x002F,
    0x0030, 0x0031, 0x0032, 0x0033, 0x0034, 0x0035, 0x0036, 0x0037, 0x0038, 0x0039, 0x003A, 0x003B, 0x003C, 0x003D, 0x003E, 0x003F,
    0x0040, 0x0041, 0x0042, 0x0043, 0x0044, 0x0045, 0x0046, 0x0047, 0x0048, 0x0049, 0x004A, 0x004B, 0x004C, 0x004D, 0x004E, 0x004F,
    0x0050, 0x0051, 0x0052, 0x0053, 0x0054, 0x0055, 0x0056, 0x0057, 0x0058, 0x0059, 0x005A, 0x005B, 0x005C, 0x005D, 0x005E, 0x005F,
    0x0060, 0x0061, 0x0062, 0x0063, 0x0064, 0x0065, 0x0066, 0x0067, 0x0068, 0x0069, 0x006A, 0x006B, 0x006C, 0x006D, 0x006E, 0x006F,
    0x0070, 0x0071, 0x0072, 0x0073, 0x0074, 0x0075, 0x0076, 0x0077, 0x0078, 0x0079, 0x007A, 0x007B, 0x007C, 0x007D, 0x007E, 0x007F,
    0x20AC, 0xFFFF, 0x201A, 0x0192, 0x201E, 0x2026, 0x2020, 0x2021, 0x02C6, 0x2030, 0x0160, 0x2039, 0x0152, 0xFFFF, 0x017D, 0xFFFF,
    0xFFFF, 0x2018, 0x2019, 0x201C, 0x201D, 0x2022, 0x2013, 0x2014, 0x02DC, 0x2122, 0x0161, 0x203A, 0x0153, 0xFFFF, 0x017E, 0x0178,
    0x00A0, 0x00A1, 0x00A2, 0x00A3, 0x00A4, 0x00A5, 0x00A6, 0x00A7, 0x00A8, 0x00A9, 0x00AA, 0x00AB, 0x00AC, 0x00AD, 0x00AE, 0x00AF,
    0x00B0, 0x00B1, 0x00B2, 0x00B3, 0x00B4, 0x00B5, 0x00B6, 0x00B7, 0x00B8, 0x00B9, 0x00BA, 0x00BB, 0x00BC, 0x00BD, 0x00BE, 0x00BF,
    0x00C0, 0x00C1, 0x00C2, 0x00C3, 0x00C4, 0x00C5, 0x00C6, 0x00C7, 0x00C8, 0x00C9, 0x00CA, 0x00CB, 0x00CC, 0x00CD, 0x00CE, 0x00CF,
    0x00D0, 0x00D1, 0x00D2, 0x00D3, 0x00D4, 0x00D5, 0x00D6, 0x00D7, 0x00D8, 0x00D9, 0x00DA, 0x00DB, 0x00DC, 0x00DD, 0x00DE, 0x00DF,
    0x00E0, 0x00E1, 0x00E2, 0x00E3, 0x00E4, 0x00E5, 0x00E6, 0x00E7, 0x00E8, 0x00E9, 0x00EA, 0x00EB, 0x00EC, 0x00ED, 0x00EE, 0x00EF,
    0x00F0, 0x00F1, 0x00F2, 0x00F3, 0x00F4, 0x00F5, 0x00F6, 0x00F7, 0x00F8, 0x00F9, 0x00FA, 0x00FB, 0x00FC, 0x00FD, 0x00FE, 0x00FF,
};

static const uint16_t CP437[CODEPAGE_CHARS] = {
    0x0000, 0x0001, 0x0002, 0x0003, 0x0004, 0x0005, 0x0006, 0x0007, 0x0008, 0x0009, 0x000A, 0x000B, 0x000C, 0x000D, 0x000E, 0x000F,
    0x0010, 0x0011, 0x0012, 0x0013, 0x0014, 0x0015, 0x0016, 0x0017, 0x0018, 0x0019, 0x001A, 0x001B, 0x001C, 0x001D, 0x001E, 0x001F,
    0x0020, 0x0021, 0x0022, 0x0023, 0x0024, 0x0025, 0x0026, 0x0027, 0x0028, 0x0029, 0x002A, 0x002B, 0x002C, 0x002D, 0x002E, 0x002F,
    0x0030, 0x0031, 0x0032, 0x0033, 0x0034, 0x0035, 0x0036, 0x0037, 0x0038, 0x0039, 0x003A, 0x003B, 0x003C, 0x003D, 0x003E, 0x003F,
    0x0040, 0x0041, 0x0042, 0x0043, 0x0044, 0x0045, 0x0046, 0x0047, 0x0048, 0x0049, 0x004A, 0x004B, 0x004C, 0x004D, 0x004E, 0x004F,
    0x0050, 0x0051, 0x0052, 0x0053, 0x0054, 0x0055, 0x0056, 0x0057, 0x0058, 0x0059, 0x005A, 0x005B, 0x005C, 0x005D, 0x005E, 0x005F,
    0x0060, 0x0061, 0x0062, 0x0063, 0x0064, 0x0065, 0x0066, 0x0067, 0x0068, 0x0069, 0x006A, 0x006B, 0x006C, 0x006D, 0x006E, 0x006F,
    0x0070, 0x0071, 0x0072, 0x0073, 0x0074, 0x0075, 0x0076, 0x0077, 0x0078, 0x0079, 0x007A, 0x007B, 0x007C, 0x007D, 0x007E, 0x007F,
    0x00C7, 0x00FC, 0x00E9, 0x00E2, 0x00E4, 0x00E0, 0x00E5, 0x00E7, 0x00EA, 0x00EB, 0x00E8, 0x00EF, 0x00EE, 0x00EC, 0x00C4, 0x00C5,
    0x00C9, 0x00E6, 0x00C6, 0x00F4, 0x00F6, 0x00F2, 0x00FB, 0x00F9, 0x00FF, 0x00D6, 0x00DC, 0x00A2, 0x00A3, 0x00A5, 0x20A7, 0x0192,
    0x00E1, 0x00ED, 0x00F3, 0x00FA, 0x00F1, 0x00D1, 0x00AA, 0x00BA, 0x00BF, 0x2310, 0x00AC, 0x00BD, 0x00BC, 0x00A1, 0x00AB, 0x00BB,
    0x2591, 0x2592, 0x2593, 0x2502, 0x2524, 0x2561, 0x2562, 0x2556, 0x2555, 0x2563, 0x2551, 0x2557, 0x255D, 0x255C, 0x255B, 0x2510,
    0x2514, 0x2534, 0x252C, 0x251C, 0x2500, 0x253C, 0x255E, 0x255F, 0x255A, 0x2554, 0x2569, 0x2566, 0x2560, 0x2550, 0x256C, 0x2567,
    0x2568, 0x2564, 0x2565, 0x2559, 0x2558, 0x2552, 0x2553, 0x256B, 0x256A, 0x2518, 0x250C, 0x2588, 0x2584, 0x258C, 0x2590, 0x2580,
    0x03B1, 0x00DF, 0x0393, 0x03C0, 0x03A3, 0x03C3, 0x00B5, 0x03C4, 0x03A6, 0x0398, 0x03A9, 0x03B4, 0x221E, 0x03C6, 0x03B5, 0x2229,
    0x2261, 0x00B1, 0x2265, 0x2264, 0x2320, 0x2321, 0x00F7, 0x2248, 0x00B0, 0x2219, 0x00B7, 0x221A, 0x207F, 0x00B2, 0x25A0, 0x00A0,
};

static const uint16_t CP10000[CODEPAGE_CHARS] = {
    0x0000, 0x0001, 0x0002, 0x0003, 0x0004, 0x0005, 0x0006, 0x0007, 0x0008, 0x0009, 0x000A, 0x000B, 0x000C, 0x000D, 0x000E, 0x000F,
    0x0010, 0x0011, 0x0012, 0x0013, 0x0014, 0x0015, 0x0016, 0x0017, 0x0018, 0x0019, 0x001A, 0x001B, 0x001C, 0x001D, 0x001E, 0x001F,
    0x0020, 0x0021, 0x0022, 0x0023, 0x0024, 0x0025, 0x0026, 0x0027, 0x0028, 0x0029, 0x002A, 0x002B, 0x002C, 0x002D, 0x002E, 0x002F,
    0x0030, 0x0031, 0x0032, 0x0033, 0x0034, 0x0035, 0x0036, 0x0037, 0x0038, 0x0039, 0x003A, 0x003B, 0x003C, 0x003D, 0x003E, 0x003F,
    0x0040, 0x0041, 0x0042, 0x0043, 0x0044, 0x0045, 0x0046, 0x0047, 0x0048, 0x0049, 0x004A, 0x004B, 0x004C, 0x004D, 0x004E, 0x004F,
    0x0050, 0x0051, 0x0052, 0x0053, 0x0054, 0x0055, 0x0056, 0x0057, 0x0058, 0x0059, 0x005A, 0x005B, 0x005C, 0x005D, 0x005E, 0x005F,
    0x0060, 0x0061, 0x0062, 0x0063, 0x0064, 0x0065, 0x0066, 0x0067, 0x0068, 0x0069, 0x006A, 0x006B, 0x006C, 0x006D, 0x006E, 0x006F,
    0x0070, 0x0071, 0x0072, 0x0073, 0x0074, 0x0075, 0x0076, 0x0077, 0x0078, 0x0079, 0x007A, 0x007B, 0x007C, 0x007D, 0x007E, 0x007F,
    0x00C4, 0x00C5, 0x00C7, 0x00C9, 0x00D1, 0x00D6, 0x00DC, 0x00E1, 0x00E0, 0x00E2, 0x00E4, 0x00E3, 0x00E5, 0x00E7, 0x00E9, 0x00E8,
    0x00EA, 0x00EB, 0x00ED, 0x00EC, 0x00EE, 0x00EF, 0x00F1, 0x00F3, 0x00F2, 0x00F4, 0x00F6, 0x00F5, 0x00FA, 0x00F9, 0x00FB, 0x00FC,
    0x2020, 0x00B0, 0x00A2, 0x00A3, 0x00A7, 0x2022, 0x00B6, 0x00DF, 0x00AE, 0x00A9, 0x2122, 0x00B4, 0x00A8, 0x2260, 0x00C6, 0x00D8,
    0x221E, 0x00B1, 0x2264, 0x2265, 0x00A5, 0x00B5, 0x2202, 0x2211, 0x220F, 0x03C0, 0x222B, 0x00AA, 0x00BA, 0x2126, 0x00E6, 0x00F8,
    0x00BF, 0x00A1, 0x00AC, 0x221A, 0x0192, 0x2248, 0x2206, 0x00AB, 0x00BB, 0x2026, 0x00A0, 0x00C0, 0x00C3, 0x00D5, 0x0152, 0x0153,
    0x2013, 0x2014, 0x201C, 0x201D, 0x2018, 0x2019, 0x00F7, 0x25CA, 0x00FF, 0x0178, 0x2044, 0x00A4, 0x2039, 0x203A, 0xFB01, 0xFB02,
    0x2021, 0x00B7, 0x201A, 0x201E, 0x2030, 0x00C2, 0x00CA, 0x00C1, 0x00CB, 0x00C8, 0x00CD, 0x00CE, 0x00CF, 0x00CC, 0x00D3, 0x00D4,
    0xFFFF, 0x00D2, 0x00DA, 0x00DB, 0x00D9, 0x0131, 0x02C6, 0x02DC, 0x00AF, 0x02D8, 0x02D9, 0x02DA, 0x00B8, 0x02DD, 0x02DB, 0x02C7,
};

// The bytes SUniConvertUTF16to8 needs, with the terminator; -1 when src ends without one.
int32_t STORMAPI SUniConvertUTF16to8Len(const uint16_t* src, uint32_t srcmaxchars, uint32_t* srcchars) {
    if (!srcmaxchars || !src) {
        if (srcchars) {
            *srcchars = 0;
        }

        return -1;
    }

    const uint16_t* srcStart = src;
    const uint16_t* srcEnd = srcmaxchars == STORM_MAX_STR ? reinterpret_cast<const uint16_t*>(-1) : src + srcmaxchars;
    int32_t bytes = 0;
    int32_t result = -1;

    while (src < srcEnd) {
        uint32_t ch = *src++;

        if (ch - UNI_SUR_HIGH_START <= UNI_SUR_MASK) {
            if (src >= srcEnd) {
                break;
            }

            uint32_t ch2 = *src;

            if (ch2 - UNI_SUR_LOW_START <= UNI_SUR_MASK) {
                ch = ((ch - UNI_SUR_HIGH_START) << UNI_HALF_SHIFT) + (ch2 - UNI_SUR_LOW_START) + UNI_HALF_BASE;
                src++;
            }
        }

        bytes += ch < UTF8_LIMIT_1 ? 1 : ch < UTF8_LIMIT_2 ? 2 : ch < UTF8_LIMIT_3 ? 3 : 4;

        if (!ch) {
            result = bytes;
            break;
        }
    }

    if (srcchars) {
        STORM_ASSERT((src) >= (srcStart));
        STORM_ASSERT((static_cast<ptrdiff_t>(src - srcStart)) <= 0x7FFFFFF); // 12213: "((ptrdiff_t)((src)-(srcStart))) <= 0x7FFFFFF"
        *srcchars = static_cast<uint32_t>(src - srcStart);
    }

    return result;
}

// Reads one character, or SUNI_END_OF_STRING or SUNI_MALFORMED.
uint32_t STORMAPI SUniSGetUTF8(const char* strptr, int32_t* chars) {
    static const int32_t UTF8_MAX_BYTES = 6;
    static const uint32_t UTF8_FIRST_MASK = 0xFE; // of a first byte, the bits that tell the longest form

    if (chars) {
        *chars = 0;
    }

    if (!strptr || !*strptr) {
        return SUNI_END_OF_STRING;
    }

    uint32_t result = static_cast<uint8_t>(*strptr++);
    int32_t trailing = 0;

    if (chars) {
        ++*chars;
    }

    if (result >= UTF8_LIMIT_1) {
        int32_t bytes = UTF8_MAX_BYTES;
        uint32_t mask = UTF8_FIRST_MASK;

        // 1111110x, 111110xx, ... 110xxxxx
        while (bytes > 1 && (result & mask) != firstByteMark[bytes]) {
            mask = (mask << 1) & UTF8_FIRST_MASK;
            bytes--;
        }

        if (bytes == 1) {
            return SUNI_MALFORMED;
        }

        result &= ~mask;
        trailing = bytes - 1;
    }

    for (; trailing; trailing--) {
        uint32_t ch = static_cast<uint8_t>(*strptr++);

        if (!ch) {
            return SUNI_END_OF_STRING;
        }

        if (chars) {
            ++*chars;
        }

        if ((ch & UTF8_TRAIL_MASK) != UTF8_TRAIL_MARK) {
            return SUNI_MALFORMED;
        }

        result = (result << UTF8_TRAIL_BITS) | (ch & UTF8_TRAIL_DATA);
    }

    return result;
}

// Writes one character and a terminator. Returns the place of the terminator.
char* STORMAPI SUniSPutUTF8(uint32_t c, char* strptr) {
    if (!strptr) {
        return nullptr;
    }

    static const uint32_t UTF8_LIMIT_4 = 0x200000;
    static const uint32_t UTF8_LIMIT_5 = 0x400000; // as in 0.5.3; the five byte form could go to 0x4000000
    static const uint32_t UTF8_LIMIT_6 = 0x80000000;
    int32_t bytes = c < UTF8_LIMIT_1 ? 1 : c < UTF8_LIMIT_2 ? 2 : c < UTF8_LIMIT_3 ? 3 : c < UTF8_LIMIT_4 ? 4 : c < UTF8_LIMIT_5 ? 5 : c < UTF8_LIMIT_6 ? 6 : 0;

    if (bytes == 1) {
        *strptr++ = static_cast<char>(c);
    } else if (bytes) {
        *strptr++ = static_cast<char>((c >> (UTF8_TRAIL_BITS * (bytes - 1))) | firstByteMark[bytes]);

        for (int32_t i = bytes - 2; i >= 0; i--) {
            *strptr++ = static_cast<char>(((c >> (UTF8_TRAIL_BITS * i)) & UTF8_TRAIL_DATA) | UTF8_TRAIL_MARK);
        }
    }

    *strptr = 0;
    return strptr;
}

static int32_t FindUTF8Character(const char* utf8String, int32_t index, int32_t direction) {
    while (index > 0 && (utf8String[index] & UTF8_TRAIL_MASK) == UTF8_TRAIL_MARK) {
        index += direction;
    }

    return index;
}

int32_t STORMAPI SUniFindUTF8ChrStart(const char* utf8String, int32_t index) {
    return FindUTF8Character(utf8String, index, -1);
}

int32_t STORMAPI SUniFindAfterUTF8Chr(const char* utf8String, int32_t index) {
    return FindUTF8Character(utf8String, index + 1, 1);
}

// Characters the code page does not have become '?'. Returns the characters written, with the terminator if it fits.
static uint32_t SUniConvertUTF16ToCP(const uint16_t* codepage, char* dest, const uint16_t* source, uint32_t destsize) {
    char* destStart = dest;

    for (; *source && destsize; source++, destsize--) {
        uint32_t ch = *source;

        if (ch >= CODEPAGE_CHARS || codepage[ch] != ch) {
            uint32_t i = CODEPAGE_CHARS - 1;

            while (i && codepage[i] != ch) {
                i--;
            }

            ch = i ? i : '?';
        }

        *dest++ = static_cast<char>(ch);
    }

    if (destsize) {
        *dest++ = 0;
    }

    return static_cast<uint32_t>(dest - destStart);
}

static uint32_t SUniConvertCPToUTF16(const uint16_t* codepage, uint16_t* dest, const char* source, uint32_t destsize) {
    uint16_t* destStart = dest;

    for (; *source && destsize; source++, destsize--) {
        *dest++ = codepage[static_cast<uint8_t>(*source)];
    }

    if (destsize) {
        *dest++ = 0;
    }

    return static_cast<uint32_t>(dest - destStart);
}

uint32_t STORMAPI SUniConvertDosToUTF16(uint16_t* dest, const char* source, uint32_t destsize) {
    return SUniConvertCPToUTF16(CP437, dest, source, destsize);
}

uint32_t STORMAPI SUniConvertUTF16ToDos(char* dest, const uint16_t* source, uint32_t destsize) {
    return SUniConvertUTF16ToCP(CP437, dest, source, destsize);
}

uint32_t STORMAPI SUniConvertMacToUTF16(uint16_t* dest, const char* source, uint32_t destsize) {
    return SUniConvertCPToUTF16(CP10000, dest, source, destsize);
}

uint32_t STORMAPI SUniConvertUTF16ToMac(char* dest, const uint16_t* source, uint32_t destsize) {
    return SUniConvertUTF16ToCP(CP10000, dest, source, destsize);
}

uint32_t STORMAPI SUniConvertWinToUTF16(uint16_t* dest, const char* source, uint32_t destsize) {
    return SUniConvertCPToUTF16(CP1252, dest, source, destsize);
}

uint32_t STORMAPI SUniConvertUTF16ToWin(char* dest, const uint16_t* source, uint32_t destsize) {
    return SUniConvertUTF16ToCP(CP1252, dest, source, destsize);
}
#endif
