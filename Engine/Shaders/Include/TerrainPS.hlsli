// Terrain1 to Terrain3: all layers at once. The including shader declares the permutations and defines
//   BRANCH_SHADOWS   1: the first shadow map is only sampled where it covers the pixel
//   HW_PCF           see ShadowsPS.hlsli
#include "TerrainTexCoords.hlsli"

float4 litLayers : register(c1);     // UNLIT_LAYERS: per layer, 0 if the light must not touch it
float4 fogColor : register(c2);
float2 pcfOffsets[8] : register(c3); // CShadowCache::SetShadowMapTerrain

#if NUM_LAYERS >= 2
sampler2D layer1 : register(s1);
#endif
#if NUM_LAYERS >= 3
sampler2D layer2 : register(s2);
#endif
#if NUM_LAYERS >= 4
sampler2D layer3 : register(s3);
#endif
sampler2D alphaMap : register(s0[NUM_LAYERS]); // the weights of the layers above the first, and the baked shadow in w
sampler2D shadowMap0 : register(s5);
sampler2D shadowMap1 : register(s6);
sampler2D shadowMap2 : register(s7);
sampler2D shadowMap3 : register(s8);

#include "ShadowsPS.hlsli"

struct Input {
    float4 color : COLOR0;
    float4 specular : COLOR1;
    TerrainTexCoords texCoords;
#if SHADOWS
    ShadowPositions shadowPositions : TEXCOORD4;
#endif
    float fog : FOG;
};

float4 BlendLayers(float4 layers[NUM_LAYERS], float3 weights) {
    float4 blend = layers[0];
#if BIG_ALPHA
    // The weights are absolute, and the first layer gets what the others leave.
    blend *= 1 - saturate(dot(weights, 1));
#endif
#if NUM_LAYERS >= 2
    [unroll] for (int i = 1; i < NUM_LAYERS; i++) {
#if BIG_ALPHA
        blend += layers[i] * weights[i - 1];
#else
        // Each layer covers the ones below.
        blend = lerp(blend, layers[i], weights[i - 1]);
#endif
    }
#endif
    return blend;
}

float TerrainShadow(Input i, float baked) {
#if SHADOWS == SHADOWS_OFF
    return baked;
#else
    float3 position = i.shadowPositions.map0.xyz;
    float edge = EdgeFade(position.xy, FIRST_MAP_FADE_START);
    float shadow = 1;
#if SHADOWS == SHADOWS_ALL_MAPS_NO_FADE
    if (edge > 0) {
        shadow = ShadowTaps9(shadowMap0, position);
    } else {
        shadow = OuterShadowMaps(i.shadowPositions);
    }
#else
#if BRANCH_SHADOWS
    [branch] if (edge > 0) {
        shadow = lerp(1, ShadowTaps5(shadowMap0, position), edge);
    }
#else
    shadow = lerp(1, ShadowTaps5(shadowMap0, position), edge);
#endif
#if SHADOWS == SHADOWS_ONE_MAP
    shadow = min(shadow, baked);
#else
    shadow = min(shadow, OuterShadowMaps(i.shadowPositions));
#endif
#endif
    return shadow;
#endif
}

float4 main(Input i) : COLOR0 {
    float4 layers[NUM_LAYERS];
    layers[0] = SampleFirstLayer(i.texCoords.firstLayer);
#if NUM_LAYERS >= 2
    layers[1] = tex2D(layer1, GetTexCoord(i.texCoords, 1));
#endif
#if NUM_LAYERS >= 3
    layers[2] = tex2D(layer2, GetTexCoord(i.texCoords, 2));
#endif
#if NUM_LAYERS >= 4
    layers[3] = tex2D(layer3, GetTexCoord(i.texCoords, 3));
#endif
    float4 alpha = tex2D(alphaMap, GetTexCoord(i.texCoords, NUM_LAYERS));

    float3 light = i.color.rgb * 2;
#if UNLIT_LAYERS
    [unroll] for (int layer = 0; layer < NUM_LAYERS; layer++) {
        layers[layer].rgb *= litLayers[layer] ? light : 1;
    }
    light = 1;
#endif

    float4 blend = BlendLayers(layers, alpha.rgb);
    float shadow = TerrainShadow(i, alpha.a);
    float3 color = blend.rgb * light * ShadowedLight(shadow);
    color += blend.a * i.specular.rgb * shadow;

    return float4(lerp(fogColor.rgb, color, i.fog), 1);
}
