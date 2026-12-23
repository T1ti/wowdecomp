#pragma blis name FFXGlow
#pragma blis stage pixel
#pragma blis require dx_2_0

// PassGlow: the blurred screen over the sharp one.
#include "../Include/FFX.hlsli"

float4 main(float2 screenCoord : TEXCOORD0, float2 blurCoord : TEXCOORD1, float4 color : COLOR0) : COLOR0 {
    float4 screen = tex2D(texture0, screenCoord);
    float4 blur = tex2D(texture1, blurCoord);
    return Glow(screen.rgb, blur.rgb, color);
}
