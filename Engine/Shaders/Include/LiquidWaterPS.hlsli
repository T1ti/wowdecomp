// psLiquidWater and psLiquidWaterNoSpec, which differ by SPECULAR only.

float4 fogColor : register(c4); // Liquid::PSConstants

sampler2D texture0 : register(s0);
sampler2D texture1 : register(s1);

struct Input {
    float4 color : COLOR0;
#if SPECULAR
    float4 specular : COLOR1;
#endif
    float2 texCoord0 : TEXCOORD0;
    float2 texCoord1 : TEXCOORD1;
    float fog : FOG;
};

float4 main(Input i) : COLOR0 {
    float4 texel0 = tex2D(texture0, i.texCoord0);
    float4 texel1 = tex2D(texture1, i.texCoord1);

    float4 result = i.color * texel0 + float4(texel1.rgb, 0);
#if SPECULAR
    result += float4((i.specular.rgb + 0.25) * texel1.a, 0);
#endif
    result.rgb = lerp(fogColor.rgb, result.rgb, i.fog);
    return result;
}
