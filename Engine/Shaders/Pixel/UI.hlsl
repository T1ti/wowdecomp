#pragma blis name UI
#pragma blis stage pixel

sampler2D texture0 : register(s0);

float4 main(float4 color : COLOR0, float2 texCoord : TEXCOORD0) : COLOR0 {
    return tex2D(texture0, texCoord) * color;
}
