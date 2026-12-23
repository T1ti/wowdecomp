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

    float4 color = i.color * texel0;
    color.rgb += texel1.rgb;
#if SPECULAR
    color.rgb += (i.specular.rgb + 0.25) * texel1.a;
#endif
    return float4(lerp(fogColor.rgb, color.rgb, i.fog), color.a);
}
