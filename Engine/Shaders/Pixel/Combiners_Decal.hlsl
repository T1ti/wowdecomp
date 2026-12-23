#pragma blis name Combiners_Decal
#pragma blis stage pixel

#define TEXTURES 1
#include "../Include/CombinersPS.hlsli"

float4 Combine(float4 color, float4 texel) {
    return float4(lerp(texel.rgb, color.rgb, color.a), color.a);
}
