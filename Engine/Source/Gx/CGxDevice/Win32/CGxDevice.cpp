#if defined(WOWDECOMP_ARCH_32)

#include <cctype>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <windows.h>
#include <d3d9.h>
#include "Engine/Source/Gx/CGxDevice/CGxDevice.h"
#include "Engine/Source/Gx/CGxDeviceD3d/CGxDeviceD3d.h"
#include "Engine/Source/Gx/CGxDeviceD3d9Ex/CGxDeviceD3d9Ex.h"

// STATIC: 0x00AD8D28
static D3DMULTISAMPLE_TYPE s_d3d9ExMultisampleTypes[9] = { D3DMULTISAMPLE_NONE, D3DMULTISAMPLE_2_SAMPLES, D3DMULTISAMPLE_4_SAMPLES, D3DMULTISAMPLE_6_SAMPLES, D3DMULTISAMPLE_8_SAMPLES, D3DMULTISAMPLE_10_SAMPLES, D3DMULTISAMPLE_12_SAMPLES, D3DMULTISAMPLE_14_SAMPLES, D3DMULTISAMPLE_16_SAMPLES };

// STATIC: 0x00AD8D4C
static D3DFORMAT s_d3d9ExDepthFormats[4] = { D3DFMT_D16, D3DFMT_D24X8, D3DFMT_D24S8, D3DFMT_D32 };

// STATIC: 0x00AD8D5C
static D3DFORMAT s_d3d9ExAdapterFormats[3] = { D3DFMT_R5G6B5, D3DFMT_X8R8G8B8, D3DFMT_A8R8G8B8 };

// VERIFY: dc464371 auto
// OFFSET: 0x00682B00
int32_t CGxDevice::AdapterFormats(EGxApi api, TSGrowableArray<CGxFormat>& formats) {
    STORM_ASSERT(api < GxApis_Last); // 3.0: "api < GxApis_Last"

    formats.SetCount(0);
    formats.m_chunk = 64;
    formats.Reserve(256, 0);

    switch (api) {
        case GxApi_OpenGl:
            CGxDevice::OpenGlAdapterFormats(formats);
            break;

        case GxApi_D3d9:
            CGxDevice::D3dAdapterFormats(formats);
            break;

        case GxApi_D3d9Ex:
            CGxDevice::D3d9ExAdapterFormats(formats);
            break;

        default:
            STORM_ASSERT(0); // 3.0: "0"
            break;
    }

    return formats.Count() != 0;
}

// VERIFY: 8fa175ce manual
// OFFSET: 0x00684D70
int32_t CGxDevice::AdjustWindowRectToWorkArea(float aspectRatio, C2iVector* adjust, tagRECT* rect) {
    POINT origin = { 0, 0 };
    HMONITOR monitor = MonitorFromPoint(origin, MONITOR_DEFAULTTOPRIMARY);

    MONITORINFO info;
    info.cbSize = sizeof(info);

    if (!GetMonitorInfoA(monitor, &info)) {
        return 0;
    }

    int32_t height = rect->bottom - rect->top;
    int32_t width = rect->right - rect->left;

    rect->top = info.rcWork.top;
    rect->left = info.rcWork.left;
    rect->right = width + info.rcWork.left + adjust->x;
    rect->bottom = height + info.rcWork.top + adjust->y;

    if (rect->right > info.rcWork.right) {
        rect->right = info.rcWork.right;

        if (aspectRatio != 0.0f) {
            int32_t workWidth = info.rcWork.right - info.rcWork.left;
            int32_t maxWidth = workWidth - adjust->x;
            int32_t newWidth = maxWidth;
            float invAspect = 1.0f / aspectRatio;

            for (; newWidth >= width / 2; newWidth--) {
                float newHeight = newWidth * invAspect;

                if (newHeight - floor(newHeight) < 0.01f) {
                    break;
                }
            }

            double newHeight;

            if (newWidth < width / 2) {
                newHeight = maxWidth / aspectRatio + 0.5f;
            } else {
                workWidth = newWidth + adjust->x;
                newHeight = newWidth * invAspect;
            }

            rect->right = info.rcWork.left + workWidth;
            rect->bottom = info.rcWork.top + static_cast<int32_t>(adjust->y + floor(newHeight));
        }
    }

    if (rect->bottom > info.rcWork.bottom) {
        rect->bottom = info.rcWork.bottom;

        if (aspectRatio != 0.0f) {
            int32_t workHeight = info.rcWork.bottom - info.rcWork.top;
            int32_t maxHeight = workHeight - adjust->y;
            int32_t newHeight = maxHeight;

            for (; newHeight >= height / 2; newHeight--) {
                float newWidth = newHeight * aspectRatio;

                if (newWidth - floor(newWidth) < 0.01f) {
                    break;
                }
            }

            int32_t newWidth;

            if (newHeight < height / 2) {
                newWidth = static_cast<int32_t>(floor(maxHeight * aspectRatio + 0.5f));
            } else {
                workHeight = adjust->y + newHeight;
                newWidth = static_cast<int32_t>(floor(newHeight * aspectRatio));
            }

            rect->right = info.rcWork.left + adjust->x + newWidth;
            rect->bottom = info.rcWork.top + workHeight;
        }
    }

    int32_t spaceY = info.rcWork.bottom - rect->bottom;
    int32_t spaceX = info.rcWork.right - rect->right;

    rect->right += spaceX / 2;
    rect->left = spaceX / 2 + info.rcWork.left;
    rect->bottom += spaceY / 2;
    rect->top = spaceY / 2 + info.rcWork.top;
    rect->right -= adjust->x;
    rect->bottom -= adjust->y;

    return 1;
}

// VERIFY: b168bcce manual
// OFFSET: 0x0068C250
int32_t CGxDevice::D3d9ExAdapterFormats(TSGrowableArray<CGxFormat>& formats) {
    HINSTANCE d3dLib = nullptr;
    LPDIRECT3D9 d3d = nullptr;

    if (!CGxDeviceD3d9Ex::ILoadD3dLib(d3dLib, d3d)) {
        return 0;
    }

    for (uint32_t i = 0; i < 3; i++) {
        D3DFORMAT adapterFormat = s_d3d9ExAdapterFormats[i];
        uint32_t modeCount = d3d->GetAdapterModeCount(0, adapterFormat);

        for (uint32_t mode = 0; mode < modeCount; mode++) {
            D3DDISPLAYMODE displayMode;

            if (d3d->EnumAdapterModes(0, adapterFormat, mode, &displayMode) != D3D_OK) {
                continue;
            }

            CGxFormat format;
            memset(&format, 0, sizeof(format));

            switch (displayMode.Format) {
                case D3DFMT_A8R8G8B8:
                    format.colorFormat = CGxFormat::Fmt_Argb8888;
                    break;

                case D3DFMT_X8R8G8B8:
                    format.colorFormat = CGxFormat::Fmt_ArgbX888;
                    break;

                case D3DFMT_R5G6B5:
                    format.colorFormat = CGxFormat::Fmt_Rgb565;
                    break;

                default:
                    continue;
            }

            for (uint32_t depth = 0; depth < 4; depth++) {
                if (FAILED(d3d->CheckDeviceFormat(0, D3DDEVTYPE_HAL, displayMode.Format, D3DUSAGE_DEPTHSTENCIL, D3DRTYPE_SURFACE, s_d3d9ExDepthFormats[depth]))) {
                    continue;
                }

                switch (s_d3d9ExDepthFormats[depth]) {
                    case D3DFMT_D32:
                        format.depthFormat = CGxFormat::Fmt_Ds320;
                        break;

                    case D3DFMT_D24S8:
                        format.depthFormat = CGxFormat::Fmt_Ds248;
                        break;

                    case D3DFMT_D24X8:
                        format.depthFormat = CGxFormat::Fmt_Ds24X;
                        break;

                    case D3DFMT_D16:
                        format.depthFormat = CGxFormat::Fmt_Ds160;
                        break;

                    default:
                        break;
                }

                for (uint32_t multisample = 0; multisample < 9; multisample++) {
                    if (FAILED(d3d->CheckDeviceMultiSampleType(0, D3DDEVTYPE_HAL, displayMode.Format, FALSE, s_d3d9ExMultisampleTypes[multisample], nullptr))) {
                        continue;
                    }

                    if (FAILED(d3d->CheckDeviceMultiSampleType(0, D3DDEVTYPE_HAL, s_d3d9ExDepthFormats[depth], FALSE, s_d3d9ExMultisampleTypes[multisample], nullptr))) {
                        continue;
                    }

                    switch (s_d3d9ExMultisampleTypes[multisample]) {
                        case D3DMULTISAMPLE_NONE:
                            format.multisampleCount = 1;
                            break;

                        case D3DMULTISAMPLE_2_SAMPLES:
                            format.multisampleCount = 2;
                            break;

                        case D3DMULTISAMPLE_4_SAMPLES:
                            format.multisampleCount = 4;
                            break;

                        case D3DMULTISAMPLE_6_SAMPLES:
                            format.multisampleCount = 6;
                            break;

                        case D3DMULTISAMPLE_8_SAMPLES:
                            format.multisampleCount = 8;
                            break;

                        case D3DMULTISAMPLE_10_SAMPLES:
                            format.multisampleCount = 10;
                            break;

                        case D3DMULTISAMPLE_12_SAMPLES:
                            format.multisampleCount = 12;
                            break;

                        case D3DMULTISAMPLE_14_SAMPLES:
                            format.multisampleCount = 14;
                            break;

                        case D3DMULTISAMPLE_16_SAMPLES:
                            format.multisampleCount = 16;
                            break;

                        default:
                            break;
                    }

                    if (!CGxDevice::FormatExists(formats, format)) {
                        *formats.New() = format;
                    }
                }
            }
        }
    }

    CGxDeviceD3d9Ex::IUnloadD3dLib(d3dLib, d3d);

    return formats.Count() != 0;
}

#endif
