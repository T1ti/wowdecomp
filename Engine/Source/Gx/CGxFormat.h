#ifndef ENGINE_SOURCE_GX_CGXFORMAT_H
#define ENGINE_SOURCE_GX_CGXFORMAT_H

#include <cstddef>
#include <cstdint>
#include "Engine/Source/Tempest/C2iVector.h"

class CGxFormat {
    public:
    enum Format {
        Fmt_Rgb565 = 0,
        Fmt_ArgbX888 = 1,
        Fmt_Argb8888 = 2,
        Fmt_Argb2101010 = 3,
        Fmt_Ds160 = 4,
        Fmt_Ds24X = 5,
        Fmt_Ds248 = 6,
        Fmt_Ds320 = 7,
        Formats_Last = 8,
    };

    // m_maximize; named from the window style ICreateWindow picks (inferred).
    // The gxMaximize CVar only sets NONE or SCREEN.
    enum Maximize : int32_t {
        Maximize_None = 0, // overlapped window
        Maximize_Screen = 1, // visible popup sized to the screen
        Maximize_Unknown_2 = 2, // hidden popup
    };

    /* 0000 */ uint32_t apiSpecificModeID;
    /* 0004 */ bool hwTnL;
    /* 0005 */ bool hwCursor;
    /* 0006 */ int8_t fixLag;
    /* 0007 */ int8_t window;
    /* 0008 */ bool aspect;
    /* 0009 */ uint8_t unused_0009[3];
    /* 000C */ int32_t maximize; // Maximize
    /* 0010 */ CGxFormat::Format depthFormat;
    /* 0014 */ C2iVector size;
    /* 001C */ uint32_t backBufferCount;
    /* 0020 */ uint32_t multisampleCount;
    /* 0024 */ float multisampleQuality;
    /* 0028 */ CGxFormat::Format colorFormat;
    /* 002C */ uint32_t refreshRate;
    /* 0030 */ uint32_t vsync;
    /* 0034 */ bool stereoEnabled;
    /* 0035 */ uint8_t unused_0035[3];
    /* 0038 */ int32_t fixedFunction [6];
    /* 0050 */ C2iVector pos;

    CGxFormat();
    CGxFormat(bool window, const C2iVector& size, CGxFormat::Format colorFormat, CGxFormat::Format depthFormat, uint32_t refreshRate, uint32_t vsync, bool hwTnL, bool fixLag, bool hwCursor, bool aspect, int32_t maximize);
};

#endif
