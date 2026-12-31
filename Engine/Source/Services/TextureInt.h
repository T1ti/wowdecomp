#ifndef ENGINE_SOURCE_SERVICES_TEXTUREINT_H
#define ENGINE_SOURCE_SERVICES_TEXTUREINT_H

#include <cstddef>
#include <cstdint>
#include "Engine/Source/BLPFile/Types.h"
#include "Engine/Source/Storm/H/stpl.h"

class CMipBitsCache {
    public:
    /* 0000 */ MipBits* m_bits;
    /* 0004 */ TSLink<CMipBitsCache> m_link;

    CMipBitsCache();
    ~CMipBitsCache();
};

// INLINED (name inferred): the faces of a cube map are side by side in the file, +X, -Z, -X, +Z, +Y, -Y.
inline uint32_t TextureCubeFaceColumn(uint32_t face) {
    switch (face) {
        case GxTex_PositiveX:
            return 0;

        case GxTex_NegativeX:
            return 2;

        case GxTex_PositiveY:
            return 4;

        case GxTex_NegativeY:
            return 5;

        case GxTex_PositiveZ:
            return 3;

        case GxTex_NegativeZ:
            return 1;
    }

    return face;
}

#endif
