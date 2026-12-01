#ifndef ENGINE_SOURCE_BASE_RLECOMPRESS_H
#define ENGINE_SOURCE_BASE_RLECOMPRESS_H

#include <cstdint>
#include "Engine/Source/Storm/H/storm.h"

// Byte run-length coding for packed rows: a repeated byte is followed by the
// count of further repeats.

// VERIFY: 60c92aa6 auto
// OFFSET: 0x004CFBB0
inline uint8_t* DecompressRow(const uint8_t* src, uint32_t size, uint8_t* dst) {
    uint8_t* pEnd = &dst[size];
    *dst = *src;
    uint8_t* pDestByte = dst + 1;

    for (const uint8_t* p = src + 1; pDestByte < pEnd; p++) {
        *pDestByte++ = *p;

        if (*p == p[-1]) {
            int32_t run = p[1];

            while (run) {
                run--;
                *pDestByte++ = *p;
            }

            p += 2;

            if (pDestByte < pEnd) {
                *pDestByte++ = *p;
            }
        }
    }

    STORM_ASSERT(pDestByte == pEnd);
    return pDestByte;
}

// VERIFY: bbb5632f manual
// OFFSET: 0x0095D980
inline uint32_t CompressRow(const uint8_t* src, uint32_t size, uint8_t* dst) {
    uint8_t* out = dst;
    const uint8_t* end = &src[size];

    if (dst) {
        *dst = *src;
        out = dst + 1;
    }

    uint32_t count = 1;

    for (const uint8_t* p = src + 1; p < end; p++) {
        if (out) {
            *out++ = *p;
        }

        uint8_t value = *p;
        count++;

        if (*p == p[-1]) {
            p++;

            uint32_t run;

            for (run = 0; p < end; run++) {
                if (*p != value || run >= 0xFF) {
                    break;
                }

                p++;
            }

            if (out) {
                *out++ = static_cast<uint8_t>(run);
            }

            count++;

            if (p == end) {
                return count;
            }

            if (out) {
                *out++ = *p;
            }

            count++;
        }
    }

    return count;
}

#endif
