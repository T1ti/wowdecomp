#ifndef ENGINE_SOURCE_GX_GXTOOLSTATS_H
#define ENGINE_SOURCE_GX_GXTOOLSTATS_H

// Tool features (port): the device's count of the textures a frame binds, for the editor's texture limit and frame
// stats (WowEditStats.h); apart from the 0.5.3 performance counters (GxPerf.h, a debug feature). The Direct3D 9 driver
// draws the textures past about 8192 in a frame black. Counted by the Direct3D 9 devices only.

#ifdef WOWDECOMP_TOOL_FEATURES

#include <cstdint>

class CGxTex;

// From the devices' ISetTexture: counts the texture once a frame.
void GxToolTexBind(CGxTex* texId);
// The start of a frame: the textures the last bound.
uint32_t GxToolTexBindsBeginFrame();

// The device's texture memory left (IDirect3DDevice9::GetAvailableTextureMem), in bytes; 0 for other devices.
uint32_t GxToolAvailableTextureMem();

#endif

#endif
