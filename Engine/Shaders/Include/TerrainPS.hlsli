// Terrain1 to Terrain3. The including shader declares the permutations and defines
//   BRANCH_SHADOWS   0: the shadow map is always sampled, 1: only where it covers the pixel
//   HW_PCF           the shadow maps are depth textures the sampler compares and filters

float4 litLayers : register(c1);     // UNLIT_LAYERS: per layer, 0 if the light must not touch it
float4 fogColor : register(c2);
float2 pcfOffsets[8] : register(c3); // CShadowCache::SetShadowMapTerrain

#if ENV_MAP
samplerCUBE texture0 : register(s0);
#else
sampler2D texture0 : register(s0);
#endif
sampler2D texture1 : register(s1);   // the other layers, then the alpha map
sampler2D texture2 : register(s2);
sampler2D texture3 : register(s3);
sampler2D texture4 : register(s4);
sampler2D shadowMap0 : register(s5);
sampler2D shadowMap1 : register(s6);
sampler2D shadowMap2 : register(s7);
sampler2D shadowMap3 : register(s8);

#if ENV_MAP
typedef float3 FirstLayerCoord;
#define SampleFirstLayer(coord) texCUBE(texture0, coord)
#else
typedef float2 FirstLayerCoord;
#define SampleFirstLayer(coord) tex2D(texture0, coord)
#endif

struct Input {
    float4 color : COLOR0;
    float4 specular : COLOR1;
    FirstLayerCoord texCoord0 : TEXCOORD0;
#if SHADOWS == 0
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
#else
    // In pairs, the second one swapped, as the vertex shader writes them.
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
#if SHADOWS == 1
    float3 shadowPos0 : TEXCOORD4;
#else
    float4 shadowPos0 : TEXCOORD4;
    float4 shadowPos1 : TEXCOORD5;
    float4 shadowPos2 : TEXCOORD6;
#endif
#endif
    float fog : FOG;
};

#if SHADOWS
#define TERRAIN 1
#if HW_PCF
#define SHADOW_MAP_UV(position) float2((position).x * 0.5 + 0.5, (position).y * 0.5 + 0.5)
#else
#define SHADOW_MAP_UV(position) ((position) * 0.5 + 0.5)
#endif
#include "PixelShadows.hlsli"

float TerrainShadow(Input i, float baked) {
#if SHADOWS == 1
    // The sharp map near the player over the one baked in the alpha map.
#if BRANCH_SHADOWS
    float shadow = baked;
    float edge = EdgeFade(MapDistance(i.shadowPos0.xy), 0.7);
    if (edge > 0) {
        shadow = min(shadow, lerp(1, ShadowTaps5(shadowMap0, i.shadowPos0.xy, i.shadowPos0.z) * 0.2, edge));
    }
    return shadow;
#else
    float edge = EdgeFade(MapDistance(i.shadowPos0.xy), 0.7);
    float shadow = ShadowTaps5(shadowMap0, i.shadowPos0.xy, i.shadowPos0.z) * 0.2;
    return min(baked, lerp(1, shadow, edge));
#endif
#elif SHADOWS == 2
    float shadow = 1;
    float edge = EdgeFade(MapDistance(i.shadowPos0.xy), 0.7);
    if (edge > 0) {
        shadow = lerp(1, ShadowTaps5(shadowMap0, i.shadowPos0.xy, i.shadowPos0.z) * 0.2, edge);
    }
    return min(shadow, OuterShadowMaps(i.shadowPos0, i.shadowPos1, i.shadowPos2));
#else
    float shadow;
    float edge = EdgeFade(MapDistance(i.shadowPos0.xy), 0.7);
    if (edge > 0) {
        shadow = ShadowTaps9(shadowMap0, i.shadowPos0.xy, i.shadowPos0.z) * (1.0 / 9.0);
    } else {
        shadow = OuterShadowMaps(i.shadowPos0, i.shadowPos1, i.shadowPos2);
    }
    return shadow;
#endif
}
#endif

float4 LightLayer(float4 texel, float3 light, float lit) {
#if UNLIT_LAYERS
    texel.rgb = lit ? texel.rgb * (light * 2) : texel.rgb;
#endif
    return texel;
}

float4 main(Input i) : COLOR0 {
#if SHADOWS == 0
#define TEXCOORD_1 i.texCoord1
#define TEXCOORD_2 i.texCoord2
#define TEXCOORD_3 i.texCoord3
#define TEXCOORD_4 i.texCoord4
#else
#if NUM_LAYERS == 1
#define TEXCOORD_1 i.texCoord1
#else
#define TEXCOORD_1 i.texCoord12.xy
#endif
#define TEXCOORD_2 i.texCoord12.wz
#if NUM_LAYERS == 3
#define TEXCOORD_3 i.texCoord3
#else
#define TEXCOORD_3 i.texCoord34.xy
#endif
#define TEXCOORD_4 i.texCoord34.wz
#endif

    float4 texel0 = SampleFirstLayer(i.texCoord0);
#if NUM_LAYERS >= 2
    float4 texel1 = tex2D(texture1, TEXCOORD_1);
#endif
#if NUM_LAYERS >= 3
    float4 texel2 = tex2D(texture2, TEXCOORD_2);
#endif
#if NUM_LAYERS >= 4
    float4 texel3 = tex2D(texture3, TEXCOORD_3);
#endif

    // The blend weights of the layers above the first, and the baked shadow in w.
#if NUM_LAYERS == 1
    float4 alpha = tex2D(texture1, TEXCOORD_1);
#elif NUM_LAYERS == 2
    float4 alpha = tex2D(texture2, TEXCOORD_2);
#elif NUM_LAYERS == 3
    float4 alpha = tex2D(texture3, TEXCOORD_3);
#else
    float4 alpha = tex2D(texture4, TEXCOORD_4);
#endif

    float4 blend = LightLayer(texel0, i.color.rgb, litLayers.x);
#if NUM_LAYERS >= 2
    texel1 = LightLayer(texel1, i.color.rgb, litLayers.y);
#endif
#if NUM_LAYERS >= 3
    texel2 = LightLayer(texel2, i.color.rgb, litLayers.z);
#endif
#if NUM_LAYERS >= 4
    texel3 = LightLayer(texel3, i.color.rgb, litLayers.w);
#endif

#if BIG_ALPHA
    // The weights are absolute and the first layer gets the rest.
    blend = blend * (1 - saturate(dot(alpha.rgb, 1)));
#if NUM_LAYERS >= 2
    blend += texel1 * alpha.r;
#endif
#if NUM_LAYERS >= 3
    blend += texel2 * alpha.g;
#endif
#if NUM_LAYERS >= 4
    blend += texel3 * alpha.b;
#endif
#else
    // Each layer covers the ones below.
#if NUM_LAYERS >= 2
    blend = lerp(blend, texel1, alpha.r);
#endif
#if NUM_LAYERS >= 3
    blend = lerp(blend, texel2, alpha.g);
#endif
#if NUM_LAYERS >= 4
    blend = lerp(blend, texel3, alpha.b);
#endif
#endif

#if SHADOWS
    float shadow = TerrainShadow(i, alpha.a);
#else
    float shadow = alpha.a;
#endif

    float3 color = blend.rgb * (shadow * 0.3 + 0.7);
#if !UNLIT_LAYERS
    color = color * i.color.rgb * 2;
#endif
    float3 specular = blend.a * i.specular.rgb;
    color += specular * shadow;
    return float4(lerp(fogColor.rgb, color, i.fog), 1);
}
