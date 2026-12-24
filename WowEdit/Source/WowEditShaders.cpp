#include "WowEdit/Source/WowEditShaders.h"

#include "Engine/Source/ConsoleBase/ConsoleCommand.h"
#include "Engine/Source/ConsoleBase/IConsole.h"
#include "Engine/Source/Gx/CGxDevice/CGxDevice.h"
#include "Engine/Source/Gx/CGxDevice/CGxShader.h"
#include "Engine/Source/Gx/GxShaderReload.h"

// See WowEditShaders.h.

// The BLS files, whose permutations are consecutive WOWEDITSHADERs.
struct WowEditShaderFile {
    const char* m_name;
    EGxShTarget m_target;
    uint32_t m_first;
    uint32_t m_permutations;
};

static const WowEditShaderFile s_shaderFiles[] = {
    { "WowEditTerrain_internal", GxSh_Vertex, WOWEDITSHADER_TERRAIN_VS, 1 },
    { "WowEditGrid_internal", GxSh_Pixel, WOWEDITSHADER_GRID0, 4 },
    { "WowEditImpassableSlopes_internal", GxSh_Pixel, WOWEDITSHADER_SLOPES, 1 },
    { "WowEditTerrainBrush_internal", GxSh_Pixel, WOWEDITSHADER_BRUSH, 1 },
    { "WowEditOverlays_internal", GxSh_Pixel, WOWEDITSHADER_OVERLAYS, 1 },
    { "WowEditHoleGrid_internal", GxSh_Pixel, WOWEDITSHADER_HOLE_GRID, 1 },
};

static CGxShader* s_shaders[NUM_WOWEDITSHADERS];
static bool s_loadFailed[NUM_WOWEDITSHADERS];

bool WowEditShadersSupported(const char** reason) {
    CGxDevice* device = g_theGxDevicePtr;
    const char* why = nullptr;

    if (!device) {
        why = "no graphics device";
    } else if (device->DeviceApi() != GxApi_D3d9 && device->DeviceApi() != GxApi_D3d9Ex) {
        why = "the editor shaders need the Direct3D device (gxApi d3d or d3d9ex)";
    }

    if (reason) {
        *reason = why;
    }

    return why == nullptr;
}

static void LoadShaders(const WowEditShaderFile& file) {
    CGxDevice* device = g_theGxDevicePtr;
    CGxShader** shaders = &s_shaders[file.m_first];

    // The editor shaders are only built for Shader Model 3. The device's target can be lower than what the card runs (the
    // hardware detection and the pixel shader override lower it for the client's shaders), so ask for 3.0 whatever it is:
    // Direct3D refuses the code if the card cannot run it.
    int32_t& shaderTarget = device->m_caps.m_shaderTargets[file.m_target];
    const int32_t clientTarget = shaderTarget;
    shaderTarget = file.m_target == GxSh_Vertex ? static_cast<int32_t>(GxShVS_vs_3_0) : static_cast<int32_t>(GxShPS_ps_3_0);
    device->ShaderCreate(shaders, file.m_target, file.m_target == GxSh_Vertex ? "Shaders\\Vertex" : "Shaders\\Pixel", file.m_name, file.m_permutations);
    shaderTarget = clientTarget;

    const char* why = nullptr;

    for (uint32_t i = 0; i < file.m_permutations; i++) {
        if (!shaders[i]->code.Count()) {
            why = "not found in WowEditData\\Shaders, or another number of permutations; rebuild the WowEditShaders project and restart the editor";
        } else if (!shaders[i]->Valid() && !why) {
            why = "refused by the device: the card does not run Shader Model 3";
        }
    }

    if (!why) {
        return;
    }

    ConsoleWriteA("WowEdit: %s: %s", ERROR_COLOR, file.m_name, why);

    for (uint32_t i = 0; i < file.m_permutations; i++) {
        device->ShaderDestroy(shaders[i]);
        s_loadFailed[file.m_first + i] = true;
    }
}

CGxShader* WowEditShaderGet(WOWEDITSHADER id) {
    if (id >= NUM_WOWEDITSHADERS || s_loadFailed[id] || !WowEditShadersSupported(nullptr)) {
        return nullptr;
    }

    if (!s_shaders[id]) {
        for (const WowEditShaderFile& file : s_shaderFiles) {
            if (id >= file.m_first && id < file.m_first + file.m_permutations) {
                LoadShaders(file);
                break;
            }
        }
    }

    return s_shaders[id];
}

static uint32_t s_reloadsFailed;

static void ReloadFailed(const char* name) {
    s_reloadsFailed++;
    ConsoleWriteA("%s was not reloaded: no BLS file, another number of permutations, or refused by the device", ERROR_COLOR, name);
}

uint32_t WowEditShadersReload(uint32_t& failed) {
    s_reloadsFailed = 0;
    const uint32_t reloaded = GxShadersReload(ReloadFailed);
    ConsoleWriteA("%u shader permutations reloaded", DEFAULT_COLOR, reloaded);
    failed = s_reloadsFailed;
    return reloaded;
}

static int32_t CommandReloadShaders(const char* command, const char* arguments) {
    uint32_t failed;
    WowEditShadersReload(failed);
    return 1;
}

void WowEditShadersRegisterCommands() {
    ConsoleCommandRegister("reloadShaders", CommandReloadShaders, CATEGORY_GRAPHICS, "Reads the shaders in use again from their BLS files");
}
