#pragma blis name Desaturate
#pragma blis stage pixel

sampler2D texture0 : register(s0);

float4 main(float4 color : COLOR0, float2 texCoord : TEXCOORD0) : COLOR0 {
    float4 texel = tex2D(texture0, texCoord);
    float luminance = dot(texel.rgb, float3(0.299, 0.587, 0.114));
    return float4(luminance.xxx, texel.a * color.a);
}
