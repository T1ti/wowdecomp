#pragma blis name Combiners_Opaque_AddAlpha_Alpha
#pragma blis stage pixel

#define TEXTURES 2
#include "../Include/CombinersPS.hlsli"

float4 Combine(float4 color, float4 texel0, float4 texel1) {
    // Unlike the other additions, this one is lit.
    float3 add = texel1.rgb * texel1.a * (1 - texel0.a);
    return float4(color.rgb * (texel0.rgb + add), color.a);
}
