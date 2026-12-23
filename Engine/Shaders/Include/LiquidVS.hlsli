// Constants and input of the liquid vertex shaders.

#include "VertexCommon.hlsli"

// Liquid::VSConstants
float4x4 projection : register(c0);
float4 fogParams : register(c4);
float4x4 modelView : register(c5);
float4x4 texTransforms[6] : register(c9);
float3 sunDir : register(c33);       // away from the sun, view space
float3 sunAmbient : register(c34);
float3 sunDiffuse : register(c35);
float4 sunSpecular : register(c36);  // w is WATER_SPEC_EXP
PointLight pointLights[3] : register(c37);

float2 LiquidTexCoord(float2 uv, int index) {
    return mul(float4(uv, 0, 1), texTransforms[index]).xy;
}
