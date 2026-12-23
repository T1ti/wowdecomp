#pragma blis name Combiners_Add_Opaque
#pragma blis stage pixel

#define TEXTURES 2
#include "../Include/CombinersPS.hlsli"

float4 Combine(float4 color, float4 texel0, float4 texel1) {
    return float4((color.rgb + texel0.rgb) * texel1.rgb, color.a + texel0.a);
}
