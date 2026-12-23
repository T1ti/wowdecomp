#pragma blis name Combiners_Mod2x_Mod2x
#pragma blis stage pixel

#define TEXTURES 2
#include "../Include/CombinersPS.hlsli"

float4 Combine(float4 color, float4 texel0, float4 texel1) {
    return color * texel0 * texel1 * 4;
}
