#include "Engine/Source/Gx/GxShaderReload.h"

#ifdef WOWDECOMP_DEBUG_FEATURES

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <windows.h>
#include <unknwn.h>
#include "Engine/Source/Gx/CGxDevice/CGxDevice.h"
#include "Engine/Source/Gx/CGxDevice/CGxShader.h"
#include "Engine/Source/Storm/H/storm.h"

// Reloads the permutations of one file. IShaderLoad says nothing when it finds no file, but clears unused_0034 (which
// nothing reads) in what it loads.
static uint32_t ReloadFile(EGxShTarget target, const char* name, CGxShader** shaders, uint32_t count, void (*failed)(const char* name)) {
    for (uint32_t i = 0; i < count; i++) {
        shaders[i]->unused_0034 = 1;
    }

    g_theGxDevicePtr->IShaderLoad(shaders, target, target == GxSh_Vertex ? "Shaders\\Vertex" : "Shaders\\Pixel", name, count);

    uint32_t reloaded = 0;
    bool ok = true;

    for (uint32_t i = 0; i < count; i++) {
        CGxShader* shader = shaders[i];

        if (shader->unused_0034) {
            shader->unused_0034 = 0;
            ok = false;
            continue;
        }

        void* oldShader = shader->apiSpecific;
        shader->apiSpecific = nullptr;
        g_theGxDevicePtr->IShaderCreate(shader);

        if (shader->valid) {
            if (oldShader) {
                static_cast<IUnknown*>(oldShader)->Release();
            }

            reloaded++;
        } else {
            shader->apiSpecific = oldShader;
            shader->valid = oldShader != nullptr;
            shader->loaded = 1;
            ok = false;
        }
    }

    if (!ok) {
        failed(name);
    }

    return reloaded;
}

uint32_t GxShadersReload(void (*failed)(const char* name)) {
    CGxDevice* device = g_theGxDevicePtr;

    // Without a context (a lost device) shaders cannot be created.
    if ((device->m_api != GxApi_D3d9 && device->m_api != GxApi_D3d9Ex) || !device->m_context) {
        return 0;
    }

    static const EGxShTarget s_targets[] = { GxSh_Vertex, GxSh_Pixel };
    uint32_t reloaded = 0;

    for (EGxShTarget target : s_targets) {
        TSHashTable<CGxShader, HASHKEY_STRI>& list = device->m_shaderList[target];

        for (CGxShader* shader = list.Head(); shader; shader = list.Next(shader)) {
            // ShaderCreate names the permutations "name:index", and a file with a single one "name".
            char name[256];
            SStrCopy(name, shader->m_key.m_str, sizeof(name));
            char* index = strrchr(name, ':');

            if (!index) {
                // The editor's own shaders (WowEditShaders.cpp) have no file: their code has no signature either.
                if (shader->inputSignature) {
                    reloaded += ReloadFile(target, name, &shader, 1, failed);
                }

                continue;
            }

            if (strcmp(index, ":0")) {
                continue;
            }

            *index = '\0';
            TSGrowableArray<CGxShader*> shaders;
            char key[256];

            while (true) {
                snprintf(key, sizeof(key), "%s:%u", name, shaders.Count());
                CGxShader* permutation = list.Ptr(key);

                if (!permutation) {
                    break;
                }

                *shaders.New() = permutation;
            }

            reloaded += ReloadFile(target, name, shaders.Ptr(), shaders.Count(), failed);
        }
    }

    // The device still has the old shaders bound.
    device->IRsForceUpdate(GxRs_VertexShader);
    device->IRsForceUpdate(GxRs_PixelShader);
    return reloaded;
}

#endif
