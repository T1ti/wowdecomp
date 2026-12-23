#pragma blis name Combiners_Opaque_Mod2xNA_Alpha
#pragma blis stage pixel

#define TEXTURES 2
#include "../Include/CombinersPS.hlsli"

float4 Combine(float4 color, float4 texel0, float4 texel1) {
    float3 texel = lerp(texel0.rgb * texel1.rgb * 2, texel0.rgb, texel0.a);
    return float4(color.rgb * texel, color.a);
}
