#pragma blis name psLiquidMagma
#pragma blis stage pixel

float4 fogColor : register(c4); // Liquid::PSConstants

sampler2D texture0 : register(s0);

float4 main(float4 color : COLOR0, float2 texCoord : TEXCOORD0, float fog : FOG) : COLOR0 {
    float3 result = color.rgb * tex2D(texture0, texCoord).rgb;
    return float4(lerp(fogColor.rgb, result, fog), 1);
}
