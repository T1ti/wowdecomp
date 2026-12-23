#pragma blis name MapObjEnvMetal
#pragma blis stage pixel

#define TEXTURES 2
#include "../Include/CombinersPS.hlsli"

float4 Combine(float4 color, float4 texel0, float4 texel1) {
    // The first texture's alpha is how much it reflects, in its own color.
    return float4(color.rgb * texel0.rgb * 2 + texel1.rgb * texel0.rgb * texel0.a, color.a);
}
