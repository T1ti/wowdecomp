#pragma blis name FFXNetherCombine
#pragma blis stage pixel
#pragma blis require dx_2_0

// PassNetherCombine: the blurred screen, half gray and tinted, fading in over the sharp one.
#include "../Include/FFX.hlsli"

float4 tint : register(c0); // w is PassNetherCombine::m_fade

float4 main(float2 screenCoord : TEXCOORD0, float2 blurCoord : TEXCOORD1) : COLOR0 {
    float4 blur = tex2D(texture1, blurCoord);
    float4 screen = tex2D(texture0, screenCoord);
    float3 color = screen.rgb * 0.5 + blur.rgb;
    color = (color * 0.5 + dot(color, 1) * 0.333333 * 0.5) * tint.rgb;
    return float4(lerp(screen.rgb, color, tint.w), 1);
}
