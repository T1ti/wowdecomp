#ifndef ENGINE_SOURCE_GX_GXSHADERRELOAD_H
#define ENGINE_SOURCE_GX_GXSHADERRELOAD_H

// Debug feature: reads the shaders in use again from their BLS files, to see an edited shader (Engine/Shaders) without
// starting the client again. Console command reloadShaders, of the
// client (Client_Debug.cpp) and of the editor (WowEditShaders.cpp).
//
// The original had something like it: every device still has an IShaderReload (0x006A5D50 in CGxDeviceD3d), which
// nothing calls in 3.3.5. It only reads a file's first permutation, so this does not go through it. The names here are
// the port's.

#if defined(WOWDECOMP_DEBUG_FEATURES) || defined(WOWDECOMP_TOOL_FEATURES)

#include <cstdint>

// A shader that cannot be read (no file, wrong number of permutations) or that the device refuses keeps its old code,
// and failed is called with its name. Returns the number of permutations reloaded. Direct3D 9 only: 0 on the others.
uint32_t GxShadersReload(void (*failed)(const char* name));

#endif

#endif
