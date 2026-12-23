#pragma blis name FFXGlowWave
#pragma blis stage pixel
#pragma blis require dx_2_0

// PassGlowWave::SHADER_VARIANT: without the signed GxTex_Uv88 format the wave is stored from 0 to 1.
#pragma blis permute UNSIGNED_WAVE 0 1

// PassGlowWave: the glow, seen through waves.
#include "../Include/FFX.hlsli"

float4 screenScale : register(c0); // x and w: a 2x2 matrix, like the bump environment matrix of ps_1_1
float4 blurScale : register(c1);

float4 main(float2 waveCoord : TEXCOORD0, float2 screenCoord : TEXCOORD1, float2 blurCoord : TEXCOORD2, float4 color : COLOR0) : COLOR0 {
    float2 wave = tex2D(texture0, waveCoord).xy;
#if UNSIGNED_WAVE
    wave = (wave - 0.5) * 2;
#endif
    float4 screen = tex2D(texture1, screenCoord + wave * screenScale.xw);
    float4 blur = tex2D(texture2, blurCoord + wave * blurScale.xw);
    return float4(lerp(screen.rgb, blur.rgb, color.b) + blur.rgb * blur.rgb * color.a, 1);
}
