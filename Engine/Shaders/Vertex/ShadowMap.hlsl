#pragma blis name ShadowMap
#pragma blis stage vertex

// Draws shadow casters into the shadow map (effect ShadowMapRenderSL, read by ShadowMapSL).
#define TEXTURES 1
#include "../Include/ShaderEffectVS.hlsli"
#include "../Include/Skinning.hlsli"

float3x4 shadowView : register(c14); // CMap::RenderShadowMap (MapShadow.cpp); view space to the light's view

struct VertexInput {
    float4 position : POSITION;
    float4 blendWeights : BLENDWEIGHT;
    int4 blendIndices : BLENDINDICES;
    float4 texCoord : TEXCOORD0;
};

struct ShadowMapOutput {
    float4 position : POSITION;
    float2 texCoord : TEXCOORD0;
    float3 viewPos : TEXCOORD1;
};

ShadowMapOutput main(VertexInput v) {
    ShadowMapOutput o;

    float4 viewPos = float4(mul(BlendBones(v.blendWeights, v.blendIndices), v.position), 1);
#if BONES
    // The bone matrices end in the camera's view space.
    viewPos = float4(mul(shadowView, viewPos), 1);
#endif

    o.position = mul(projMatrix, viewPos);
    o.viewPos = viewPos.xyz;
    o.texCoord = mul(texMatrix0, v.texCoord);

    return o;
}
