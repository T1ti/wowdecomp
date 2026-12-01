#ifndef WOWEDIT_SOURCE_APP_WOWEDITSTATS_H
#define WOWEDIT_SOURCE_APP_WOWEDITSTATS_H

// WowEdit: the frame stats, a view toggle (port; the editor's own, apart from the 0.5.3 performance display, ScrnPerf,
// a debug feature).
//
// Lines of text at the top right of the view: the frame rate with the frame time and the worst of the last half
// second, the process's memory and the device's texture memory left, the terrain chunks and doodads drawn, the
// textures the frame bound against the editor's texture limit (GxToolStats.h, WowEditRenderDistance.h), and the
// terrain the limit left out (WorldEditHooks.h).

#ifdef WOWDECOMP_TOOL_FEATURES

#include <cstdint>

// The start of each world frame: closes the last frame's counts.
void WowEditStatsBeginFrame(float elapsedSec);
// Queues the lines on the Gxu debug draw (after the world draws).
void WowEditStatsDraw();
void WowEditSetFrameStats(bool show);
// The textures the last frame bound for all but the terrain's blend textures (one a render chunk).
uint32_t WowEditStatsOtherTextures();
bool WowEditGetFrameStats();

#endif

#endif
