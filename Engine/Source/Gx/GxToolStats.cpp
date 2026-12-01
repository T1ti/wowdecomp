#include "Engine/Source/Gx/GxToolStats.h"

#ifdef WOWDECOMP_TOOL_FEATURES

#include "Engine/Source/Gx/Gx.h"

#if defined(_WIN32)
#include "Engine/Source/Gx/CGxDeviceD3d/CGxDeviceD3d.h"
#include "Engine/Source/Gx/CGxDeviceD3d9Ex/CGxDeviceD3d9Ex.h"
#endif

// See GxToolStats.h.

// The textures counted this frame, by address, stamped with the frame.
static const uint32_t BIND_SLOTS = 65536;
static CGxTex* s_bindTex[BIND_SLOTS];
static uint32_t s_bindFrame[BIND_SLOTS];
static uint32_t s_frame = 1;
static uint32_t s_texBinds;

void GxToolTexBind(CGxTex* texId) {
    uint32_t slot = static_cast<uint32_t>((reinterpret_cast<uintptr_t>(texId) >> 4) * 2654435761u) % BIND_SLOTS;

    for (uint32_t probe = 0; probe < BIND_SLOTS; probe++, slot = (slot + 1) % BIND_SLOTS) {
        if (s_bindFrame[slot] != s_frame) {
            s_bindTex[slot] = texId;
            s_bindFrame[slot] = s_frame;
            s_texBinds++;
            return;
        }

        if (s_bindTex[slot] == texId) {
            return;
        }
    }
}

uint32_t GxToolTexBindsBeginFrame() {
    const uint32_t texBinds = s_texBinds;
    s_texBinds = 0;
    s_frame++;
    return texBinds;
}

uint32_t GxToolAvailableTextureMem() {
#if defined(_WIN32)
    CGxDevice* device = g_theGxDevicePtr;

    if (device && device->m_api == GxApi_D3d9) {
        LPDIRECT3DDEVICE9 d3dDevice = static_cast<CGxDeviceD3d*>(device)->m_d3dDevice;
        return d3dDevice ? d3dDevice->GetAvailableTextureMem() : 0;
    }

    if (device && device->m_api == GxApi_D3d9Ex) {
        LPDIRECT3DDEVICE9 d3dDevice = static_cast<CGxDeviceD3d9Ex*>(device)->m_d3dDevice;
        return d3dDevice ? d3dDevice->GetAvailableTextureMem() : 0;
    }
#endif

    return 0;
}

#endif
