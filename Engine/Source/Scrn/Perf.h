#ifndef ENGINE_SOURCE_SCRN_PERF_H
#define ENGINE_SOURCE_SCRN_PERF_H

// Debug feature (restoration): the performance display of the 0.5.3 client (ENGINE\Source\Scrn\PERF.CPP; also in
// 0.9.1), compiled out of 3.3.5, which keeps the Lua functions that drive it (TogglePerformanceDisplay,
// TogglePerformanceValues, ResetPerformanceValues; GameUI.cpp). A screen layer that draws lines of text at the top left
// with the device's counters of the last frame (GxPerf.h):
//   "%3u FPS, %5.1f/%5.1fMB mem,  Displaying: %s"             frame rate, memory allocated / committed, value mode
//   "%2u batches, %5u verts, %5u prims, %s"                    and the graphics API
//   "%6u VB, %6u IB"                                           vertex and index bytes written
//   "tex:%3u, %4.2fMB   ren:%3u, %3.3fMB   upd:%3u, %2.4fMB"   textures alive, drawn and uploaded, with their bytes
// then 0.5.3's seven lines of time per activity (idle, event handling, sound, paint, frame manager, world, lighting,
// models, particles, render, object manager, animation, user probes, totals), with their averages over 8 frames and
// their peaks, in the unit the value mode names, and a line of the caller's (ScrnPerfSetTextFunction).
//
// The activity lines are left out: their times came from 0.5.3's activity profiler (ActivityBegin / ActivityEnd
// around each part of the frame, IPerfGetPerfTimes), which 3.3.5 does not have. The value modes still cycle and name
// themselves on the first line. The memory, from Storm's heaps in 0.5.3 (SMemFindNextHeap), is the process's here.
// The remote logging (ScrnPerfRemote*) is left out.

#ifdef WOWDECOMP_DEBUG_FEATURES

#include <cstdint>

// 0.5.3 IPerfInitialize (0x0046C940), from ScrnInitialize: the layer and its string batch.
void IPerfInitialize();
// 0.5.3 IPerfDestroy (0x0046C930), from ScrnDestroy.
void IPerfDestroy();
// 0.5.3 0x0046DD90 / 0x0046DDA0.
void ScrnPerfEnable(int32_t enable);
int32_t ScrnPerfIsEnabled();
// 0.5.3 0x0046DE40: the next value mode (ms per frame, percentage CPU, calls per frame); resets the time peaks.
void ScrnPerfToggleDisplayedValues();
// 0.5.3 0x0046DE60.
void ScrnPerfResetTimePeaks();
// 0.5.3 0x0046DE30: a function that writes the last line.
void ScrnPerfSetTextFunction(void (*func)(char* text, int32_t size, void* param), void* param);

#endif

#endif
