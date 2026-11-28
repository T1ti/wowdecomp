#ifndef WOW_SOURCE_WORLDCLIENT_PARTICULATE_H
#define WOW_SOURCE_WORLDCLIENT_PARTICULATE_H

#include <cstddef>
#include <cstdint>
#include "Engine/Source/Tempest/C3Vector.h"

class CTexture;

struct LiquidParticle {
    /* 0000 */ C3Vector m_position;
    /* 000C */ float m_size;
};

class Particulate {
    public:
    Particulate(float particleSize, float spawnAreaSize, const char* textureName);
    ~Particulate();
    void InitParticles(uint32_t count);
    void Render();
    void Update();
    void SetScale(float scale);
    void SetTexture(const char* textureName);

    private:
    friend class CWorldScene; // Access inferred from UpdateViewerLiquid.

    C3Vector ComputeMovement(float elapsed);
    void InitMovement();

    struct Movement {
        /* 0000 */ C3Vector dir; // Normalized direction of the sinusoidal displacement.
        /* 000C */ float freq; // Frequency: phase in cycles is elapsed time multiplied by this value.
        /* 0010 */ float time; // Elapsed time since InitMovement last reset the motion.
        /* 0014 */ float amplitude; // Amplitude of the per-update displacement.
    };

    /* 0000 */ LiquidParticle particles [4000];
    /* FA00 */ uint32_t maxParticles;
    /* FA04 */ C3Vector prevCameraPos;
    /* FA10 */ CTexture* texture;
    /* FA14 */ uint8_t enabled;
    /* FA15 */ uint8_t padding [3];
    /* FA18 */ float particleSize;
    /* FA1C */ float spawnAreaSize;
    /* FA20 */ float unkFloat1;
    /* FA24 */ uint32_t liquidType;
    /* FA28 */ Movement movement;
};

#endif
