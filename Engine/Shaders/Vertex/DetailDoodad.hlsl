#pragma blis name DetailDoodad
#pragma blis stage vertex

// CDetailDoodad::SetupVertexShader (DETAILDOODAD_VS_POINT_LIGHTS, DETAILDOODAD_VS_SHADOWS)
#pragma blis permute POINT_LIGHTS 0 1
#pragma blis permute SHADOWS 0 1 2

#include "../Include/VertexCommon.hlsli"

// CDetailDoodad::SShaderConstants
float4x4 worldView : register(c0);
float4x4 projection : register(c4);
float4 fogParams : register(c8);
float4 fadeParams : register(c9);    // scale, bias
float3 sunDir : register(c10);       // toward the sun, view space
float3 sunAmbient : register(c11);
float3 sunDiffuse : register(c12);
float4 sunSpecular : register(c13);
PointLight pointLights[3] : register(c14);
float3x4 shadowMatrix[4] : register(c23); // CShadowCache::SetShadowMapDetailDoodad

#define TEXTURES 1
#include "../Include/ShadowsVS.hlsli"

struct VertexInput {
    float4 position : POSITION;
    float3 normal : NORMAL;
    float4 color : COLOR0;
    float2 texCoord : TEXCOORD0;
};

struct VertexOutput {
    float4 position : POSITION;
    float4 color : COLOR0;
    float4 fade : COLOR1; // x fades out with distance
    float2 texCoord : TEXCOORD0;
#if SHADOWS
    ShadowCoords shadow : SHADOW_COORDS;
#endif
    float fog : FOG;
};

VertexOutput main(VertexInput v) {
    VertexOutput o;

    float4 viewPos = mul(float4(v.position.xyz, 1), worldView);
    float3 viewNormal = mul(v.normal, (float3x3)worldView);

    o.position = mul(viewPos, projection);
    o.fade = float4(saturate(viewPos.z * fadeParams.x + fadeParams.y), 0, 0, 0);
    o.fog = ComputeFog(viewPos.z, fogParams);

    float3 light = sunDiffuse * saturate(dot(sunDir, viewNormal)) + sunAmbient;
#if POINT_LIGHTS
    for (int i = 0; i < 3; i++) {
        light += ComputePointLight(pointLights[i], mul(pointLights[i].position, (float3x3)worldView), viewPos.xyz, viewNormal);
    }
#endif
    o.color = float4(min(light, 1) * v.color.rgb, v.color.a);
    o.texCoord = v.texCoord;

#if SHADOWS
    o.shadow = GetShadowCoords(float4(viewPos.xyz, 1), viewNormal);
#endif

    return o;
}
