#ifndef ENGINE_SOURCE_TEMPEST_C4IVECTOR_H
#define ENGINE_SOURCE_TEMPEST_C4IVECTOR_H

#if defined(WOWDECOMP_TOOL_FEATURES)

#include <cstdint>

// Not in the 3.3.5a binary: a 0.5.3 type.
class C4iVector {
    public:
    /* 0000 */ int32_t x;
    /* 0004 */ int32_t y;
    /* 0008 */ int32_t z;
    /* 000C */ int32_t w;
};

#endif

#endif
