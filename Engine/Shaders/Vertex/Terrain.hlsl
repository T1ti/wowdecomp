#pragma blis name Terrain
#pragma blis stage vertex

// CMapRenderChunk::GetVertexShader. The names are the client's own (TERRAIN_VS_* in the 3.0.2 asserts).
#pragma blis permute POINT_LIGHTS 0 1
#pragma blis permute NUM_LAYERS 1 2 3 4 // TERRAIN_VS_ALL_TEXTURES in 3.0.2, which had two values
#pragma blis permute SPECULAR_COLOR 0 1
#pragma blis permute VERTEX_COLOR 0 1
#pragma blis permute ENV_MAP 0 1
#pragma blis permute SHADOWS 0 2        // SHADOWS_OFF, SHADOWS_ALL_MAPS: the pixel shaders use what they need

#include "../Include/VertexCommon.hlsli"

// CMapRenderChunk::SVertexShaderConstants
float4x4 worldView : register(c0);
float4x4 projection : register(c4);
float4x4 viewTranspose : register(c8);
float4 fogParams : register(c12);
float4 texOffset[5] : register(c13); // one per layer, then the alpha map; the engine only fills the first four
float4 texScale[6] : register(c18);
float4 chunkPosition : register(c23);
float3 sunDir : register(c24);       // toward the sun, view space
float3 sunAmbient : register(c25);
float3 sunDiffuse : register(c26);
float4 sunSpecular : register(c27);  // w is TERRAIN_SPEC_EXP
PointLight pointLights[3] : register(c28);
float3x4 shadowMatrix[4] : register(c37); // CShadowCache::SetShadowMapTerrain; view space to shadow map, one per band

#include "../Include/ShadowsVS.hlsli"
#include "../Include/TerrainTexCoords.hlsli"

struct VertexInput {
    float4 position : POSITION;
    float3 normal : NORMAL;
    float4 color : COLOR0;
};

struct VertexOutput {
    float4 position : POSITION;
    float4 color : COLOR0;
    float4 specular : COLOR1;
    TerrainTexCoords texCoords;
#if SHADOWS
    float3 viewPos : TEXCOORD3; // not used by the pixel shaders
    ShadowPositions shadowPositions : TEXCOORD4;
#endif
    float fog : FOG;
};

VertexOutput main(VertexInput v) {
    VertexOutput o;

    float4 viewPos = mul(float4(v.position.xyz, 1), worldView);
    float3 viewNormal = mul(v.normal, (float3x3)worldView);

    o.position = mul(viewPos, projection);
    o.fog = ComputeFog(viewPos.z, fogParams);

    // The texture axes are the world ones swapped.
    float2 chunkPos = v.position.xy - chunkPosition.xy;
    float2 texCoords[5];
    [unroll] for (int layer = 0; layer < 5; layer++) {
        texCoords[layer] = (chunkPos * texScale[layer].xy + texOffset[layer].xy).yx;
    }
    o.texCoords = SetTexCoords(texCoords);
#if ENV_MAP
    o.texCoords.firstLayer = mul(reflect(viewPos.xyz, viewNormal), (float3x3)viewTranspose).xzy;
#else
    o.texCoords.firstLayer = texCoords[0];
#endif

    float3 light = sunDiffuse * saturate(dot(sunDir, viewNormal)) + sunAmbient;
#if POINT_LIGHTS
    for (int i = 0; i < 3; i++) {
        light += ComputePointLight(pointLights[i], mul(pointLights[i].position, (float3x3)worldView), viewPos.xyz, viewNormal);
    }
#endif
    // The pixel shaders double it, so without vertex colors half is neutral.
#if VERTEX_COLOR
    float3 vertexColor = v.color.rgb;
#else
    float3 vertexColor = 0.5;
#endif
    o.color = float4(min(light, 1) * vertexColor, 1);

#if SPECULAR_COLOR
    float3 halfVector = normalize(normalize(-viewPos.xyz) + sunDir);
    o.specular = float4(pow(max(dot(halfVector, viewNormal), 0), sunSpecular.w) * sunSpecular.rgb, 1);
#else
    o.specular = 0;
#endif

#if SHADOWS
    o.viewPos = viewPos.xyz;
    o.shadowPositions = GetShadowPositions(viewPos);
#endif

    return o;
}
