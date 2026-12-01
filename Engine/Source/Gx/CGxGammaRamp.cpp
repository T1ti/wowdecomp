#include <cmath>
#include <cstdint>
#include "Engine/Source/Gx/CGxGammaRamp.h"
#include "Engine/Source/Tempest/cmath.h"

// VERIFY: aa5b02d7 manual
// OFFSET: 0x00684070
void CGxGammaRamp::Set(float gamma) {
    for (uint32_t i = 0; i < 256; i++) {
        uint16_t value = static_cast<uint16_t>(pow(i * ONE_OVER_255, gamma) * 65535.0f);
        this->red[i] = value;
        this->green[i] = value;
        this->blue[i] = value;
    }
}
