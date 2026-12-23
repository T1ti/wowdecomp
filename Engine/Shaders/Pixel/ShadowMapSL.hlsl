#pragma blis name ShadowMapSL
#pragma blis stage pixel

// Drawn through CShaderEffect like any other effect, so it has all 16 permutations, but only ALPHA_TEST matters.
#include "../Include/ShaderEffectPS.hlsli"

float4 depthScale : register(c0); // w

float4 main(float2 texCoord : TEXCOORD0, float3 position : TEXCOORD1) : COLOR0 {
#if ALPHA_TEST
    AlphaTest(tex2D(texture0, texCoord).a);
#endif
    float depth = max(position.z * depthScale.w, 0);
    return float4(depth, depth, 0, 1);
}
