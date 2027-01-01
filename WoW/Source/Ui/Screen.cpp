#include "Screen.h"
#include <cstdint>
#include <cstdio>
#include "WoW/Source/Console/ConsoleVar.h"

// VERIFY: a937de73 auto
// OFFSET: 0x0050F7C0
float Screen::GetAspectRatio() {
    CVar* widescreen = CVar::Lookup("widescreen");
    CVar* resolution = CVar::Lookup("gxResolution");
    int32_t width = 4;
    int32_t height = 3;
    char separator;

    if (widescreen && widescreen->m_intValue && resolution) {
        sscanf(resolution->m_stringValue.GetString(), "%d%c%d", &width, &separator, &height);
    }

    return static_cast<float>(width) / height;
}
