#pragma blis name Combiners_Mod
#pragma blis stage pixel

#define TEXTURES 1
#include "../Include/CombinersPS.hlsli"

float4 Combine(float4 color, float4 texel) {
    return color * texel;
}
