#pragma blis name FFXDeath
#pragma blis stage pixel
#pragma blis require dx_2_0

// PassDeath: the gray world of the dead, tinted in the midtones.
#include "../Include/FFX.hlsli"

float4 main(float2 screenCoord : TEXCOORD0, float2 blurCoord : TEXCOORD1, float4 color : COLOR0) : COLOR0 {
    float4 blur = tex2D(texture1, blurCoord);
    float3 screen = tex2D(texture0, screenCoord).rgb + blur.rgb * blur.rgb * color.a;
    float luminance = saturate(dot(screen, float3(0.299, 0.587, 0.144)));
    float midtone = saturate(luminance * (1 - luminance) * 4);
    return float4(color.rgb * midtone + luminance, 1);
}
