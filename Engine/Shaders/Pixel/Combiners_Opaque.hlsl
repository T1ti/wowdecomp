#pragma blis name Combiners_Opaque
#pragma blis stage pixel

#define TEXTURES 1
#include "../Include/CombinersPS.hlsli"

float4 Combine(float4 color, float4 texel) {
    return float4(color.rgb * texel.rgb, color.a);
}
