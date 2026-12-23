// Terrain0 and Terrain0_env, CMap::GetPixelShader: one layer at a time, added up by the blending.
#include "Shadows.hlsli"
#include "TerrainFirstLayer.hlsli"

// Values of PASS.
#define PASS_BLEND 0 // the layer covers the ones below, alpha blended
#define PASS_BASE 1  // absolute weights: the first layer gets what the others leave
#define PASS_LAYER 2 // absolute weights: one of the others

float3 layerMask : register(c0);     // picks the layer's weight in the alpha map
float4 fogColor : register(c2);

sampler2D alphaMap : register(s1);   // the layers' weights, and the baked shadow in w

struct Input {
    float4 color : COLOR0;
    float4 specular : COLOR1;
    FirstLayerCoord texCoord : TEXCOORD0;
    float2 alphaCoord : TEXCOORD1;
    float fog : FOG;
};

float4 main(Input i) : COLOR0 {
    float4 texel = SampleFirstLayer(i.texCoord);
    float4 alpha = tex2D(alphaMap, i.alphaCoord);
    float weight = dot(alpha.rgb, layerMask);

    float3 color = texel.rgb * i.color.rgb * 2 * ShadowedLight(alpha.a);
    color += texel.a * i.specular.rgb * alpha.a;
#if PASS == PASS_BASE
    color *= 1 - saturate(dot(alpha.rgb, 1));
#elif PASS == PASS_LAYER
    color *= weight;
#endif

    return float4(lerp(fogColor.rgb, color, i.fog), PASS == PASS_BLEND ? weight : 1);
}
