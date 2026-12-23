#pragma blis name Terrain
#pragma blis stage vertex

// CMapRenderChunk::GetVertexShader. The names are the client's own (TERRAIN_VS_* in the 3.0.2 asserts).
#pragma blis permute POINT_LIGHTS 0 1
#pragma blis permute NUM_LAYERS 1 2 3 4 // TERRAIN_VS_ALL_TEXTURES in 3.0.2, which had two values
#pragma blis permute SPECULAR_COLOR 0 1
#pragma blis permute VERTEX_COLOR 0 1
#pragma blis permute ENV_MAP 0 1
#pragma blis permute SHADOWS 0 1        // not in 3.0.2 yet; name inferred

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

#include "../Include/ShadowPosition.hlsli"

struct VertexInput {
    float4 position : POSITION;
    float3 normal : NORMAL;
#if VERTEX_COLOR
    float4 color : COLOR0;
#endif
};

// texCoord[0] is the first layer (the reflection vector with ENV_MAP) and the last one is the alpha map. The shadow
// permutations need the interpolators, so there the others go in pairs, the second one swapped (read it as .wz).
struct VertexOutput {
    float4 position : POSITION;
    float4 color : COLOR0;
    float4 specular : COLOR1;
#if ENV_MAP
    float3 texCoord0 : TEXCOORD0;
#else
    float2 texCoord0 : TEXCOORD0;
#endif
#if SHADOWS
#if NUM_LAYERS == 1
    float2 texCoord1 : TEXCOORD1;
#else
    float4 texCoord12 : TEXCOORD1;
#endif
#if NUM_LAYERS == 3
    float2 texCoord3 : TEXCOORD2;
#elif NUM_LAYERS == 4
    float4 texCoord34 : TEXCOORD2;
#endif
    float3 viewPos : TEXCOORD3;
    float4 shadowPos0 : TEXCOORD4;
    float4 shadowPos1 : TEXCOORD5;
    float4 shadowPos2 : TEXCOORD6;
#else
    float2 texCoord1 : TEXCOORD1;
#if NUM_LAYERS >= 2
    float2 texCoord2 : TEXCOORD2;
#endif
#if NUM_LAYERS >= 3
    float2 texCoord3 : TEXCOORD3;
#endif
#if NUM_LAYERS >= 4
    float2 texCoord4 : TEXCOORD4;
#endif
#endif
    float fog : FOG;
};

// The texture axes are the world ones swapped.
float2 ChunkTexCoord(float2 position, int index) {
    return (position * texScale[index].xy + texOffset[index].xy).yx;
}

VertexOutput main(VertexInput v) {
    VertexOutput o;

    float4 viewPos = mul(float4(v.position.xyz, 1), worldView);
    float3 viewNormal = mul(v.normal, (float3x3)worldView);

    o.position = mul(viewPos, projection);

    float2 chunkPos = v.position.xy - chunkPosition.xy;
#if ENV_MAP
    o.texCoord0 = mul(reflect(viewPos.xyz, viewNormal), (float3x3)viewTranspose).xzy;
#else
    o.texCoord0 = ChunkTexCoord(chunkPos, 0);
#endif
#if SHADOWS
#if NUM_LAYERS == 1
    o.texCoord1 = ChunkTexCoord(chunkPos, 1);
#else
    o.texCoord12.xy = ChunkTexCoord(chunkPos, 1);
    o.texCoord12.wz = ChunkTexCoord(chunkPos, 2);
#endif
#if NUM_LAYERS == 3
    o.texCoord3 = ChunkTexCoord(chunkPos, 3);
#elif NUM_LAYERS == 4
    o.texCoord34.xy = ChunkTexCoord(chunkPos, 3);
    o.texCoord34.wz = ChunkTexCoord(chunkPos, 4);
#endif
#else
    o.texCoord1 = ChunkTexCoord(chunkPos, 1);
#if NUM_LAYERS >= 2
    o.texCoord2 = ChunkTexCoord(chunkPos, 2);
#endif
#if NUM_LAYERS >= 3
    o.texCoord3 = ChunkTexCoord(chunkPos, 3);
#endif
#if NUM_LAYERS >= 4
    o.texCoord4 = ChunkTexCoord(chunkPos, 4);
#endif
#endif

    o.fog = ComputeFog(viewPos.z, fogParams);

#if SPECULAR_COLOR
    float3 halfVector = normalize(normalize(-viewPos.xyz) + sunDir);
    o.specular = float4(pow(max(dot(halfVector, viewNormal), 0), sunSpecular.w) * sunSpecular.rgb, 1);
#else
    o.specular = 0;
#endif

    float3 light = sunDiffuse * saturate(dot(sunDir, viewNormal)) + sunAmbient;
#if POINT_LIGHTS
    for (int i = 0; i < 3; i++) {
        light += ComputePointLight(pointLights[i], mul(pointLights[i].position, (float3x3)worldView), viewPos.xyz, viewNormal);
    }
#endif
    light = min(light, 1);
#if VERTEX_COLOR
    o.color = float4(light * v.color.rgb, 1);
#else
    o.color = float4(light * 0.5, 1);
#endif

#if SHADOWS
    WRITE_SHADOW_POSITIONS(o, viewPos)
#endif

    return o;
}
