#include "Engine/Source/Gx/GxPerf.h"

#ifdef WOWDECOMP_DEBUG_FEATURES

#include <cstdint>
#include "Engine/Source/Os/TimeManager.h"

// See GxPerf.h.

static uint32_t s_perfCountersAcc[GxPerfCounters_Last];
static uint32_t s_perfCountersLatched[GxPerfCounters_Last];

// ITexBind's CGxTex::m_frameTag, which 3.3.5's CGxTex has not: the textures counted this frame, by address.
// Room for several times the textures one frame binds (about 14000 with the editor at its farthest); a full table
// stops counting.
static const uint32_t BIND_SLOTS = 65536;
static CGxTex* s_bindTex[BIND_SLOTS];
static uint32_t s_bindFrame[BIND_SLOTS];

uint32_t GxPerfCounter(EGxPerfCounter counter) {
    if (counter >= GxPerfCounters_Last) {
        return 0;
    }

    return s_perfCountersLatched[counter];
}

void GxPerfAdd(EGxPerfCounter counter, uint32_t count) {
    s_perfCountersAcc[counter] += count;
}

void GxPerfSubtract(EGxPerfCounter counter, uint32_t count) {
    s_perfCountersAcc[counter] -= count;
}

bool GxPerfTexBind(CGxTex* texId) {
    // Frame numbers start at 1 here, so an empty slot (frame 0) never matches.
    const uint32_t frame = s_perfCountersAcc[GxPerf_FrameNum] + 1;
    uint32_t slot = static_cast<uint32_t>((reinterpret_cast<uintptr_t>(texId) >> 4) * 2654435761u) % BIND_SLOTS;

    for (uint32_t probe = 0; probe < BIND_SLOTS; probe++, slot = (slot + 1) % BIND_SLOTS) {
        if (s_bindFrame[slot] == frame && s_bindTex[slot] == texId) {
            return false;
        }

        if (s_bindFrame[slot] != frame) {
            s_bindTex[slot] = texId;
            s_bindFrame[slot] = frame;
            s_perfCountersAcc[GxPerf_TexBinds]++;
            return true;
        }
    }

    return false;
}

// 0.5.3 UpdateFrameRate (0x00591B80): frames per second over the last 8 frames, 99 when they took next to no time.
// 0.5.3 timed them in CPU ticks (CGxDevice::CpuTicks / CpuFrequency); the port in milliseconds.
static uint32_t UpdateFrameRate() {
    static uint32_t times[8];
    static uint32_t tail;
    static uint32_t start;

    const uint32_t stop = OsGetAsyncTimeMs();
    times[tail] = stop - start;
    start = stop;
    tail = (tail + 1) & 7;

    uint32_t total = 0;

    for (uint32_t i = 0; i < 8; i++) {
        total += times[i];
    }

    return total ? 8000 / total : 99;
}

// 0.5.3 CGxDevice::PerfCountersLatch (0x00595180): the counts become the last frame's, and all but the live textures'
// start over; the frame number carries on.
static void PerfCountersLatch() {
    for (uint32_t i = 0; i < GxPerfCounters_Last; i++) {
        s_perfCountersLatched[i] = s_perfCountersAcc[i];

        if (i != GxPerf_Textures && i != GxPerf_TextureBytes) {
            s_perfCountersAcc[i] = 0;
        }
    }

    s_perfCountersAcc[GxPerf_FrameNum] = s_perfCountersLatched[GxPerf_FrameNum];
}

void GxPerfScenePresent() {
    s_perfCountersAcc[GxPerf_FrameNum]++;
    s_perfCountersAcc[GxPerf_FrameRate] = UpdateFrameRate();
    PerfCountersLatch();
}

#endif
