#pragma blis name FFXFogCombine
#pragma blis stage pixel
#pragma blis require dx_2_0

// PassFogCombine: the swirling fog over the screen, which it grays and brightens.
#include "../Include/FFX.hlsli"

float3 density : register(c0);
float3 minimum : register(c1);

float4 main(float2 fogCoord : TEXCOORD0, float2 screenCoord : TEXCOORD1) : COLOR0 {
    float4 screen = tex2D(texture1, screenCoord);
    float4 fog = tex2D(texture0, fogCoord);
    float3 color = lerp(screen.rgb, dot(screen.rgb, 0.333333), saturate(density));
    color = lerp(color, 1, saturate(minimum));
    return float4(lerp(color, fog.rgb, fog.a), 1);
}
