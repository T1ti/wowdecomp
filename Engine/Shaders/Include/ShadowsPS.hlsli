// Pixel side of the shadow maps: how much of a pixel is lit, from 0 to 1.
//
// The including shader declares pcfOffsets[8] and shadowMap0 to shadowMap3, whose registers differ, and has HW_PCF: the
// maps are depth textures, which the sampler compares and filters by itself.
#include "Shadows.hlsli"

#if SHADOWS
// 1 where the map has nothing nearer to the light, for four texels at once.
float4 IsLit(float4 texels, float depth) {
#if HW_PCF
    return texels; // compared already
#else
    return texels >= depth;
#endif
}

float SampleShadowMap(sampler2D shadowMap, float2 uv, float depth) {
    return tex2Dlod(shadowMap, float4(uv, HW_PCF ? depth : 0, 0)).x;
}

// How many of four neighbors of a pixel are lit (CShadowCache::s_pcfOffsets has eight).
float LitNeighbors(sampler2D shadowMap, float2 uv, float depth, int first, int step) {
    float4 texels;
    [unroll] for (int i = 0; i < 4; i++) {
        texels[i] = SampleShadowMap(shadowMap, uv + pcfOffsets[first + i * step], depth);
    }
    return dot(IsLit(texels, depth), 1);
}

// The lit part of a pixel, from it and four or all eight of its neighbors.
float ShadowTaps5(sampler2D shadowMap, float3 position) {
    float2 uv = position.xy * 0.5 + 0.5;
    float lit = IsLit(SampleShadowMap(shadowMap, uv, position.z), position.z).x;
    lit += LitNeighbors(shadowMap, uv, position.z, 0, 2);
    return lit / 5;
}

float ShadowTaps9(sampler2D shadowMap, float3 position) {
    float2 uv = position.xy * 0.5 + 0.5;
    float lit = IsLit(SampleShadowMap(shadowMap, uv, position.z), position.z).x;
    lit += LitNeighbors(shadowMap, uv, position.z, 0, 1);
    lit += LitNeighbors(shadowMap, uv, position.z, 4, 1);
    return lit / 9;
}

// Distance from a map's center: below 1 the map covers the pixel.
float MapDistance(float2 position) {
    return max(abs(position.x), abs(position.y));
}

// 1 up to start, 0 from the map's border on (99% of its half width).
float EdgeFade(float2 position, float start) {
    return saturate((0.99 - MapDistance(position)) / (0.99 - start));
}

#define FIRST_MAP_FADE_START 0.7
#define LAST_MAP_FADE_START 0.9

#if SHADOWS != SHADOWS_ONE_MAP
// The three wider maps: the nearest one that covers the pixel. The last one fades out.
float OuterShadowMaps(ShadowPositions positions) {
    float shadow;
    if (MapDistance(positions.map1.xy) < 1) {
        shadow = ShadowTaps5(shadowMap1, positions.map1.xyz);
    } else if (MapDistance(positions.map2.xy) < 1) {
        shadow = ShadowTaps5(shadowMap2, positions.map2.xyz);
    } else {
        float3 map3 = float3(positions.map0.w, positions.map1.w, positions.map2.w);
        shadow = lerp(1, ShadowTaps5(shadowMap3, map3), EdgeFade(map3.xy, LAST_MAP_FADE_START));
    }
    return shadow;
}
#endif
#endif
