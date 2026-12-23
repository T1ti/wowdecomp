#pragma blis name FFXComposite
#pragma blis stage pixel
#pragma blis require dx_2_0

// Not used by the client: the darker of two cube maps, on a full screen quad.
#include "../Include/FFX.hlsli"

column_major float3x3 cubeMatrix : register(c0);
samplerCUBE cubeMap0 : register(s0);
samplerCUBE cubeMap1 : register(s1);

float4 main(float2 texCoord : TEXCOORD0) : COLOR0 {
    float3 direction = mul(float3(texCoord * 2 - 1, 1), cubeMatrix);
    float4 texel0 = texCUBE(cubeMap0, direction);
    float4 texel1 = texCUBE(cubeMap1, direction);
    return min(texel0, texel1);
}
