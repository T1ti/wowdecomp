#pragma blis name MapObjComposite
#pragma blis stage pixel

#define TEXTURES 2
#define BLEND_TEXTURES 1
#include "../Include/CombinersPS.hlsli"

float4 Combine(float4 color, float4 texel) {
    return float4(color.rgb * texel.rgb * 2, color.a * texel.a);
}
