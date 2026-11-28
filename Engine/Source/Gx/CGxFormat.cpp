#include <cstdint>
#include "Engine/Source/Gx/CGxFormat.h"

// VERIFY: f33003a7 auto
// OFFSET: 0x00681950
CGxFormat::CGxFormat() {
    this->size.x = 0;
    this->size.y = 0;
    this->pos.x = 0;
    this->pos.y = 0;
    this->multisampleQuality = 0.0f;
    this->maximize = CGxFormat::Maximize_None;
    this->stereoEnabled = false;
    this->multisampleCount = 1;
    this->aspect = true;

    for (uint32_t i = 0; i < 6; i++) {
        this->fixedFunction[i] = -1;
    }
}

// VERIFY: 22ad4f7a auto
// OFFSET: 0x00681990
CGxFormat::CGxFormat(bool window, const C2iVector& size, CGxFormat::Format colorFormat, CGxFormat::Format depthFormat, uint32_t refreshRate, uint32_t vsync, bool hwTnL, bool fixLag, bool hwCursor, bool aspect, int32_t maximize) {
    this->pos.x = 0;
    this->pos.y = 0;
    this->hwTnL = hwTnL;
    this->hwCursor = hwCursor;
    this->fixLag = fixLag;
    this->window = window;
    this->depthFormat = depthFormat;
    this->size = size;
    this->multisampleQuality = 0.0f;
    this->colorFormat = colorFormat;
    this->refreshRate = refreshRate;
    this->vsync = vsync;
    this->aspect = aspect;
    this->stereoEnabled = false;
    this->maximize = maximize;
    this->backBufferCount = 1;
    this->multisampleCount = 1;

    for (uint32_t i = 0; i < 6; i++) {
        this->fixedFunction[i] = -1;
    }
}
