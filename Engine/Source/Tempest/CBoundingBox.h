#ifndef ENGINE_SOURCE_TEMPEST_CBOUNDINGBOX_H
#define ENGINE_SOURCE_TEMPEST_CBOUNDINGBOX_H

#include <cstddef>
#include <cstdint>
#include "Engine/Source/Tempest/CRange.h"

class CBoundingBox {
    public:
    /* 0000 */ CRange x;
    /* 0008 */ CRange y;
    /* 0010 */ CRange z;
};

#endif
