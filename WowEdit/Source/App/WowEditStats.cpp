#include "WowEdit/Source/App/WowEditStats.h"

#ifdef WOWDECOMP_TOOL_FEATURES

#include <cstdarg>
#include <cstring>
#include "Engine/Source/Gx/GxToolStats.h"
#include "Engine/Source/Gxu/GxuDebugDraw.h"
#include "Engine/Source/Storm/H/storm.h"
#include "Engine/Source/Tempest/CImVector.h"
#include "WoW/Source/WorldClient/World.h"
#include "WoW/Source/WorldClient/WorldEditHooks.h"
#include "WowEdit/Source/App/WowEditRenderDistance.h"

#if defined(_WIN32)
#include <windows.h>
#include <psapi.h>
#endif

// See WowEditStats.h.

// At the top right of the view, clear of the 0.5.3 display at the top left; screen text y runs down from the top.
static const float LINE_X = 0.60f;
static const float FIRST_LINE_Y = 0.02f;
static const float LINE_STEP = 0.025f;
// How often the frame rate, the memory and the texture memory are sampled.
static const float SAMPLE_SEC = 0.5f;

static const CImVector NORMAL_COLOR(0xFF, 0xFF, 0xFF, 0xFF);
// CImVector is b, g, r, a: red, past the limit.
static const CImVector OVER_COLOR(0x40, 0x40, 0xFF, 0xFF);
// Yellow: working as asked, but leaving terrain out.
static const CImVector LEFT_OUT_COLOR(0x40, 0xFF, 0xFF, 0xFF);

static bool s_show;
static uint32_t s_texBinds;
static WorldEditTerrainStats s_terrain;

static float s_sampleTime;
static uint32_t s_sampleFrames;
static float s_worstFrameSec;
static float s_fps;
static float s_frameMs;
static float s_worstFrameMs;
static float s_memoryMB;
static float s_texMemoryMB;
static uint32_t s_line;

static void Sample() {
#if defined(_WIN32)
    PROCESS_MEMORY_COUNTERS_EX counters;
    counters.cb = sizeof(counters);

    if (GetProcessMemoryInfo(GetCurrentProcess(), reinterpret_cast<PROCESS_MEMORY_COUNTERS*>(&counters), sizeof(counters))) {
        s_memoryMB = static_cast<float>(counters.PrivateUsage) / (1024.0f * 1024.0f);
    }
#endif

    s_texMemoryMB = static_cast<float>(GxToolAvailableTextureMem()) / (1024.0f * 1024.0f);
}

void WowEditStatsBeginFrame(float elapsedSec) {
    // The device counts from one frame start to the next. The terrain counts while the world draws, after this: what
    // it holds now is the last frame's. Both every frame, for the texture limit, shown or not.
    s_texBinds = GxToolTexBindsBeginFrame();
    s_terrain = g_worldEditTerrainStats;
    memset(&g_worldEditTerrainStats, 0, sizeof(g_worldEditTerrainStats));

    if (!s_show) {
        return;
    }

    s_sampleTime += elapsedSec;
    s_sampleFrames++;

    if (elapsedSec > s_worstFrameSec) {
        s_worstFrameSec = elapsedSec;
    }

    if (s_sampleTime >= SAMPLE_SEC) {
        s_fps = static_cast<float>(s_sampleFrames) / s_sampleTime;
        s_frameMs = 1000.0f * s_sampleTime / static_cast<float>(s_sampleFrames);
        s_worstFrameMs = 1000.0f * s_worstFrameSec;
        s_sampleTime = 0.0f;
        s_sampleFrames = 0;
        s_worstFrameSec = 0.0f;
        Sample();
    }
}

static void Line(const CImVector& color, const char* format, ...) {
    // GxuDebugDrawText's text holds 128 characters.
    char text[128];
    va_list args;
    va_start(args, format);
    SStrVPrintf(text, sizeof(text), format, args);
    va_end(args);
    GxuDebugDrawText(text, LINE_X, FIRST_LINE_Y + LINE_STEP * s_line, color);
    s_line++;
}

void WowEditStatsDraw() {
    if (!s_show) {
        return;
    }

    s_line = 0;

    const bool leftOut = s_terrain.chunksInTilesLeftOut || s_terrain.chunksAtLimit;

    Line(NORMAL_COLOR, "%3.0f FPS, %.1f ms (worst %.1f)", s_fps, s_frameMs, s_worstFrameMs);
    Line(NORMAL_COLOR, "mem %.0f MB, texture mem left %.0f MB", s_memoryMB, s_texMemoryMB);
    Line(NORMAL_COLOR, "terrain chunks %u, doodads %u", CWorldScene::s_chunksRendered, CWorldScene::nDoodadsRendered);
    Line(s_texBinds > WOWEDIT_TEXTURE_LIMIT ? OVER_COLOR : NORMAL_COLOR, "textures %u of %u: terrain blend %u, other %u", s_texBinds, WOWEDIT_TEXTURE_LIMIT, s_terrain.renderChunksDrawn, WowEditStatsOtherTextures());
    Line(leftOut ? LEFT_OUT_COLOR : NORMAL_COLOR, "terrain left out: %u in farther tiles, %u at the limit", s_terrain.chunksInTilesLeftOut, s_terrain.chunksAtLimit);
}

void WowEditSetFrameStats(bool show) {
    if (show && !s_show) {
        s_sampleTime = 0.0f;
        s_sampleFrames = 0;
        s_worstFrameSec = 0.0f;
        Sample();
    }

    s_show = show;
}

bool WowEditGetFrameStats() {
    return s_show;
}

uint32_t WowEditStatsOtherTextures() {
    return s_texBinds > s_terrain.renderChunksDrawn ? s_texBinds - s_terrain.renderChunksDrawn : 0;
}

#endif
