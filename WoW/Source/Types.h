#ifndef WOW_SOURCE_TYPES_H
#define WOW_SOURCE_TYPES_H

#include <cstddef>
#include <cstdint>
#include "Engine/Source/Gx/Types.h"

struct CGxFormat;
struct CpuHardware;
struct SoundHardware;
class VideoHardwareRec;

struct DefaultSettings {
    /* 0000 */ float farClip;
    /* 0004 */ uint32_t terrainShadowLOD;
    /* 0008 */ uint32_t detailDoodadDensity;
    /* 000C */ uint32_t detailDoodadAlpha;
    /* 0010 */ bool animatingDoodads;
    /* 0011 */ bool trilinear;
    /* 0012 */ uint8_t unused_0012[2];
    /* 0014 */ uint32_t numLights;
    /* 0018 */ bool specularity;
    /* 0019 */ bool pixelShaders; // the card has them (name inferred)
    /* 001A */ bool specular;
    /* 001B */ uint8_t unused_001B[1];
    /* 001C */ uint32_t waterLOD;
    /* 0020 */ float particleDensity;
    /* 0024 */ float unitDrawDist;
    /* 0028 */ float smallCull;
    /* 002C */ float distCull;
    /* 0030 */ const CGxFormat* format;
    /* 0034 */ uint32_t baseMipLevel;
    /* 0038 */ uint32_t numChannels;
    /* 003C */ bool fivePointOne;
    /* 003D */ uint8_t unused_003D[3];
};

struct Hardware {
    struct Device {
        /* 0000 */ uint16_t vendorID;
        /* 0002 */ uint16_t deviceID;
        /* 0004 */ uint32_t driverVersionHi;
        /* 0008 */ uint32_t driverVersionLo;
    };

    /* 0000 */ Hardware::Device videoDevice;
    /* 000C */ Hardware::Device soundDevice;
    /* 0018 */ uint32_t cpuIdx;
    /* 001C */ uint32_t videoIdx;
    /* 0020 */ uint32_t soundIdx;
    /* 0024 */ uint32_t memIdx;
    /* 0028 */ const VideoHardwareRec* videoHw;
    /* 002C */ const CpuHardware* cpuHw;
    /* 0030 */ const SoundHardware* soundHw;
};

#endif
