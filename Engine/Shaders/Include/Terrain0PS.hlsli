// Terrain0 and Terrain0_env, CMap::GetPixelShader: one layer at a time, added up by the blending.

float3 layerMask : register(c0);     // picks the layer's weight in the alpha map
float4 fogColor : register(c2);

#if ENV_MAP
samplerCUBE texture0 : register(s0);
#else
sampler2D texture0 : register(s0);
#endif
sampler2D alphaMap : register(s1);

struct Input {
    float4 color : COLOR0;
    float4 specular : COLOR1;
#if ENV_MAP
    float3 texCoord0 : TEXCOORD0;
#else
    float2 texCoord0 : TEXCOORD0;
#endif
    float2 texCoord1 : TEXCOORD1;
    float fog : FOG;
};

float4 main(Input i) : COLOR0 {
    float4 result;
#if PASS != PASS_BLEND
#if ENV_MAP
    float4 texel = texCUBE(texture0, i.texCoord0);
#else
    float4 texel = tex2D(texture0, i.texCoord0);
#endif
#endif
    float4 alpha = tex2D(alphaMap, i.texCoord1);
#if PASS == PASS_BLEND
    // The layer covers the ones below, alpha blended.
    result.a = dot(alpha.rgb, layerMask);
    float4 texel = tex2D(texture0, i.texCoord0);
#else
    result.a = 1;
#endif

    float3 color = texel.rgb * (alpha.a * 0.3 + 0.7);
    color = color * i.color.rgb * 2;
    float3 specular = texel.a * i.specular.rgb;
    color += specular * alpha.a;
#if PASS == PASS_BASE
    // Absolute weights: the first layer gets the rest.
    color *= 1 - saturate(dot(alpha.rgb, 1));
#elif PASS == PASS_LAYER
    color *= dot(alpha.rgb, layerMask);
#endif
    result.rgb = lerp(fogColor.rgb, color, i.fog);
    return result;
}
